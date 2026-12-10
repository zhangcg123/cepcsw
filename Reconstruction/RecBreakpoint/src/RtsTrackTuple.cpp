#include "RtsTrackTuple.h"
#include "TrackState.h"
#include "TTree.h"
#include <cmath>
#include <limits>
#include <stdexcept>

namespace breakpoint {
void RtsTrackTuple::Endpoint::book(TTree& tree, const std::string& prefix, const std::string& ipPrefix) {
  tree.Branch((prefix + "pt").c_str(), &pt);
  tree.Branch((prefix + "pt_error").c_str(), &ptError);
  tree.Branch((prefix + "resolved_ecal_sum_applied").c_str(), &resolvedEcalSum);
  tree.Branch((ipPrefix + "ip_parameters").c_str(), &parameters);
  tree.Branch((ipPrefix + "ip_covariance").c_str(), &covariance);
  tree.Branch((prefix + "kick_s_mm").c_str(), &kickSMm);
  tree.Branch((prefix + "fitted_log_loss").c_str(), &loss);
  tree.Branch((prefix + "fitted_log_loss_variance").c_str(), &lossVariance);
}

void RtsTrackTuple::Endpoint::assign(const FitResult& fit, double bz) {
  const auto& ip = fit.ip;
  pt = std::abs(bz * 2.99792458e-4 / ip.omega);
  ptError = transverseMomentumError(ip, bz);
  resolvedEcalSum = fit.resolvedEcalSum;
  kickSMm = fit.kickSMm;
  parameters = {ip.D0, ip.phi, ip.omega, ip.Z0, ip.tanLambda};
  covariance.assign(ip.covMatrix.begin(), ip.covMatrix.end());
  for (const auto& item : fit.breakpoints) {
    loss.push_back(item.b);
    lossVariance.push_back(0.); // Conditional on the supplied kick.
  }
}

void RtsTrackTuple::States::book(TTree& tree, const std::string& prefix) {
  tree.Branch((prefix + "parameters").c_str(), &parameters);
  tree.Branch((prefix + "covariance").c_str(), &covariance);
}

void RtsTrackTuple::States::assign(const std::vector<TrackState>& states) {
  for (const auto& state : states) {
    for (int row = 0; row < 5; ++row) {
      parameters.push_back(state.mean(row, 0));
      for (int column = 0; column < 5; ++column)
        covariance.push_back(state.covariance(row, column));
    }
  }
}

void RtsTrackTuple::book(TTree& tree, const std::string& prefix, bool bp110) {
  tree.Branch((prefix + "result_status").c_str(), &m_status);
  tree.Branch((prefix + "rts_index").c_str(), &m_rtsIndex);
  tree.Branch((prefix + "kf_chi2").c_str(), &m_kfChi2);
  m_rts.book(tree, prefix + "rts_", prefix + (bp110 ? "electron_" : "rts_"));
  tree.Branch((prefix + "breakpoint_interval").c_str(), &m_intervals);
  tree.Branch((prefix + "breakpoint_path_length_mm").c_str(), &m_kickPathLengths);
  tree.Branch((prefix + "forward_chi2").c_str(), &m_forwardChi2);
  tree.Branch((prefix + "smoothed_chi2").c_str(), &m_smoothedChi2);
  tree.Branch((prefix + "smoothed_chi2_status").c_str(), &m_smoothedStatus);
  tree.Branch((prefix + "smoothed_chi2_error").c_str(), &m_smoothedError);
  tree.Branch((prefix + "forward_local_chi2").c_str(), &m_forwardLocal);
  tree.Branch((prefix + "smoothed_local_chi2").c_str(), &m_smoothedLocal);
  tree.Branch((prefix + "smoothed_measurement_chi2").c_str(), &m_smoothedMeasurement);
  tree.Branch((prefix + "smoothed_process_chi2").c_str(), &m_smoothedProcess);
  tree.Branch((prefix + "smoothed_native_measurement_chi2").c_str(), &m_smoothedNative);
  tree.Branch((prefix + "smoothed_seed_chi2").c_str(), &m_smoothedSeed);
  m_forwardPredicted.book(tree, prefix + "forward_predicted_");
  m_forwardFiltered.book(tree, prefix + "forward_filtered_");
  m_smoothed.book(tree, prefix + "smoothed_");
}

void RtsTrackTuple::reset() {
  // Assignment preserves member addresses registered with ROOT.
  *this = RtsTrackTuple{};
  const double nan = std::numeric_limits<double>::quiet_NaN();
  m_rts.pt = m_forwardChi2 = m_smoothedChi2 = nan;
  m_rts.ptError = nan;
  m_kfChi2 = nan;
  m_smoothedSeed = nan;
}

void RtsTrackTuple::assignKF(const edm4hep::Track& track, double bz,
                            int rtsIndex) {
  reset();
  for (const auto& ip : track.getTrackStates()) {
    if (ip.location != 1 || !std::isfinite(ip.omega) || ip.omega == 0) continue;
    m_rts.pt = std::abs(bz * 2.99792458e-4 / ip.omega);
    m_rts.ptError = transverseMomentumError(ip, bz);
    m_rts.parameters = {ip.D0, ip.phi, ip.omega, ip.Z0, ip.tanLambda};
    m_rts.covariance.assign(ip.covMatrix.begin(), ip.covMatrix.end());
    m_kfChi2 = track.getChi2();
    m_status = 3; m_rtsIndex = rtsIndex;
    // CompleteTracks does not supply these per-hit smoother diagnostics.
    // Leave them empty/NaN, never borrow a failed breakpoint fit's values.
    m_smoothedError = "Input KF fallback: breakpoint per-hit scores unavailable";
    return;
  }
  throw std::runtime_error("Input KF fallback has no valid IP state");
}

void RtsTrackTuple::assign(const FitResult& fit, double bz, int status,
                          int rtsIndex) {
  reset();
  m_rts.assign(fit, bz);
  m_status = status; m_rtsIndex = rtsIndex;
  m_forwardChi2 = fit.chi2;
  m_smoothedChi2 = fit.smoothedTotalChi2;
  m_smoothedStatus = fit.smoothedChi2Status;
  m_smoothedError = fit.smoothedChi2Error;
  for (const auto& loss : fit.breakpoints) {
    m_intervals.push_back(loss.index);
    m_kickPathLengths.push_back(loss.sMm);
  }
  m_forwardLocal = fit.localChi2;
  m_smoothedLocal = fit.smoothedChi2;
  m_smoothedMeasurement = fit.smoothedMeasurementChi2;
  m_smoothedProcess = fit.smoothedProcessChi2;
  m_smoothedNative = fit.smoothedNativeMeasurementChi2;
  m_smoothedSeed = fit.smoothedSeedChi2;
  m_forwardPredicted.assign(fit.predicted);
  m_forwardFiltered.assign(fit.filtered);
  m_smoothed.assign(fit.smoothed);
}
} // namespace breakpoint
