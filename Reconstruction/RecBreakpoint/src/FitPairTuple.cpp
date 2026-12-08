#include "FitPairTuple.h"
#include "TrackState.h"
#include "TTree.h"
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace breakpoint {
void FitPairTuple::Endpoint::book(TTree& tree, const std::string& prefix, const std::string& ipPrefix) {
  tree.Branch((prefix + "pt").c_str(), &pt);
  tree.Branch((prefix + "pt_error").c_str(), &ptError);
  tree.Branch((prefix + "resolved_ecal_sum_applied").c_str(), &resolvedEcalSum);
  tree.Branch((ipPrefix + "ip_parameters").c_str(), &parameters);
  tree.Branch((ipPrefix + "ip_covariance").c_str(), &covariance);
  tree.Branch((prefix + "kick_s_mm").c_str(), &kickSMm);
  tree.Branch((prefix + "fitted_log_loss").c_str(), &loss);
  tree.Branch((prefix + "fitted_log_loss_variance").c_str(), &lossVariance);
}

void FitPairTuple::Endpoint::assign(const FitResult& fit, double bz) {
  const auto& ip = fit.ip;
  pt = std::abs(bz * 2.99792458e-4 / ip.omega);
  ptError = transverseMomentumError(ip, bz);
  resolvedEcalSum = fit.resolvedEcalSum;
  kickSMm = fit.kickSMm;
  parameters = {ip.D0, ip.phi, ip.omega, ip.Z0, ip.tanLambda};
  covariance.assign(ip.covMatrix.begin(), ip.covMatrix.end());
  for (const auto& item : fit.breakpoints) {
    loss.push_back(item.fittedLogLoss);
    lossVariance.push_back(item.fittedVariance);
  }
}

void FitPairTuple::States::book(TTree& tree, const std::string& prefix) {
  tree.Branch((prefix + "parameters").c_str(), &parameters);
  tree.Branch((prefix + "covariance").c_str(), &covariance);
}

void FitPairTuple::States::assign(const std::vector<TrackState>& states) {
  for (const auto& state : states) {
    for (int row = 0; row < 5; ++row) {
      parameters.push_back(state.mean(row, 0));
      for (int column = 0; column < 5; ++column)
        covariance.push_back(state.covariance(row, column));
    }
  }
}

void FitPairTuple::book(TTree& tree, const std::string& prefix, bool includeBackward, bool includeIndices, bool perHit, bool bp110) {
  m_perHit = perHit;
  tree.Branch((prefix + "result_status").c_str(), &m_status);
  if (includeIndices) tree.Branch((prefix + "rts_index").c_str(), &m_rtsIndex);
  if (includeIndices && includeBackward) tree.Branch((prefix + "backward_index").c_str(), &m_backwardIndex);
  tree.Branch((prefix + "kf_chi2").c_str(), &m_kfChi2);
  m_rts.book(tree, prefix + "rts_", prefix + (bp110 ? "electron_" : "rts_"));
  if (includeBackward) m_backward.book(tree, prefix + "backward_", prefix + "backward_");
  tree.Branch((prefix + "breakpoint_interval").c_str(), &m_intervals);
  tree.Branch((prefix + "breakpoint_path_length_mm").c_str(), &m_kickPathLengths);
  tree.Branch((prefix + "forward_chi2").c_str(), &m_forwardChi2);
  if (includeBackward) tree.Branch((prefix + "backward_chi2").c_str(), &m_backwardChi2);
  tree.Branch((prefix + "smoothed_chi2").c_str(), &m_smoothedChi2);
  tree.Branch((prefix + "smoothed_chi2_status").c_str(), &m_smoothedStatus);
  tree.Branch((prefix + "smoothed_chi2_error").c_str(), &m_smoothedError);
  if (!perHit) return;
  tree.Branch((prefix + "forward_local_chi2").c_str(), &m_forwardLocal);
  if (includeBackward) tree.Branch((prefix + "backward_local_chi2").c_str(), &m_backwardLocal);
  tree.Branch((prefix + "smoothed_local_chi2").c_str(), &m_smoothedLocal);
  tree.Branch((prefix + "smoothed_measurement_chi2").c_str(), &m_smoothedMeasurement);
  tree.Branch((prefix + "smoothed_process_chi2").c_str(), &m_smoothedProcess);
  tree.Branch((prefix + "smoothed_native_measurement_chi2").c_str(), &m_smoothedNative);
  tree.Branch((prefix + "smoothed_seed_chi2").c_str(), &m_smoothedSeed);
  m_forwardPredicted.book(tree, prefix + "forward_predicted_");
  m_forwardFiltered.book(tree, prefix + "forward_filtered_");
  m_smoothed.book(tree, prefix + "smoothed_");
  if (includeBackward) {
    m_backwardPredicted.book(tree, prefix + "backward_predicted_");
    m_backwardFiltered.book(tree, prefix + "backward_filtered_");
  }
}

void FitPairTuple::reset() {
  // Assignment preserves member addresses registered with ROOT.
  const bool perHit = m_perHit;
  *this = FitPairTuple{};
  m_perHit = perHit;
  const double nan = std::numeric_limits<double>::quiet_NaN();
  m_rts.pt = m_backward.pt = m_forwardChi2 = m_backwardChi2 = m_smoothedChi2 = nan;
  m_rts.ptError = m_backward.ptError = nan;
  m_kfChi2 = nan;
  m_smoothedSeed = nan;
}

void FitPairTuple::assignKF(const edm4hep::Track& track, double bz,
                            int rtsIndex, int backwardIndex) {
  reset();
  for (const auto& ip : track.getTrackStates()) {
    if (ip.location != 1 || !std::isfinite(ip.omega) || ip.omega == 0) continue;
    m_rts.pt = std::abs(bz * 2.99792458e-4 / ip.omega);
    m_rts.ptError = transverseMomentumError(ip, bz);
    m_rts.parameters = {ip.D0, ip.phi, ip.omega, ip.Z0, ip.tanLambda};
    m_rts.covariance.assign(ip.covMatrix.begin(), ip.covMatrix.end());
    if (backwardIndex >= 0) m_backward = m_rts;
    m_kfChi2 = track.getChi2();
    m_status = 3; m_rtsIndex = rtsIndex; m_backwardIndex = backwardIndex;
    // CompleteTracks does not supply these per-hit smoother diagnostics.
    // Leave them empty/NaN, never borrow a failed breakpoint fit's values.
    m_smoothedError = "Input KF fallback: breakpoint per-hit scores unavailable";
    return;
  }
  throw std::runtime_error("Input KF fallback has no valid IP state");
}

void FitPairTuple::assign(const PairedFitResult& pair, double bz, int status,
                          int rtsIndex, int backwardIndex) {
  reset();
  m_rts.assign(pair.rts, bz);
  if (pair.backward && backwardIndex >= 0) m_backward.assign(*pair.backward, bz);
  m_status = status; m_rtsIndex = rtsIndex; m_backwardIndex = backwardIndex;
  m_forwardChi2 = pair.rts.chi2;
  if (pair.backward && backwardIndex >= 0)
    m_backwardChi2 = std::accumulate(pair.backward->backwardChi2.begin(), pair.backward->backwardChi2.end(), 0.);
  m_smoothedChi2 = pair.rts.smoothedTotalChi2;
  m_smoothedStatus = pair.rts.smoothedChi2Status;
  m_smoothedError = pair.rts.smoothedChi2Error;
  for (const auto& loss : pair.rts.breakpoints) {
    m_intervals.push_back(loss.index);
    m_kickPathLengths.push_back(loss.sMm);
  }
  if (!m_perHit) return;
  m_forwardLocal = pair.rts.localChi2;
  if (pair.backward && backwardIndex >= 0) m_backwardLocal = pair.backward->backwardChi2;
  m_smoothedLocal = pair.rts.smoothedChi2;
  m_smoothedMeasurement = pair.rts.smoothedMeasurementChi2;
  m_smoothedProcess = pair.rts.smoothedProcessChi2;
  m_smoothedNative = pair.rts.smoothedNativeMeasurementChi2;
  m_smoothedSeed = pair.rts.smoothedSeedChi2;
  m_forwardPredicted.assign(pair.rts.predicted);
  m_forwardFiltered.assign(pair.rts.filtered);
  m_smoothed.assign(pair.rts.smoothed);
  if (pair.backward && backwardIndex >= 0) {
    m_backwardPredicted.assign(pair.backward->backwardPredicted);
    m_backwardFiltered.assign(pair.backward->backwardFiltered);
  }
}
} // namespace breakpoint
