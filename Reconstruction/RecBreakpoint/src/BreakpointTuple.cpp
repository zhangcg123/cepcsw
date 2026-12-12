#include "BeamSpotFsrTuple.h"
#include "BreakpointFitter.h"
#include "CaloStateTuple.h"
#include "CalorimeterFitTuple.h"
#include "FreeLossTuple.h"
#include "LikelihoodTuple.h"
#include "Null110Reference.h"
#include "PhotonCaloProjection.h"
#include "RecoAssociationTuple.h"
#include "RtsTrackTuple.h"
#include "TrackState.h"
#include "TrackTruthMatch.h"
#include "TruthBreakpointTuple.h"
#include "TruthLayerOwnership.h"

#include "TTree.h"
#include "edm4hep/EDM4hepVersion.h"
#include "edm4hep/TrackState.h"

#include <cmath>
#include <limits>
#include <map>
#include <set>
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
  if (fit.breakpoint) {
    loss.push_back(fit.breakpoint->b);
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
  if (fit.breakpoint) {
    m_intervals.push_back(fit.breakpoint->index);
    m_kickPathLengths.push_back(fit.breakpoint->sMm);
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

void CaloStateTuple::book(TTree& tree, const std::string& prefix) {
  tree.Branch((prefix + "calo_status").c_str(), &m_status);
  tree.Branch((prefix + "calo_error").c_str(), &m_error);
  tree.Branch((prefix + "calo_pt").c_str(), &m_pt);
  tree.Branch((prefix + "calo_pt_error").c_str(), &m_ptError);
  tree.Branch((prefix + "calo_p").c_str(), &m_p);
  tree.Branch((prefix + "calo_parameters").c_str(), &m_parameters);
  tree.Branch((prefix + "calo_covariance").c_str(), &m_covariance);
  tree.Branch((prefix + "calo_reference_point_mm").c_str(), &m_referencePoint);
}

void CaloStateTuple::reset() {
  m_status = 0;
  m_error.clear();
  m_pt = m_ptError = m_p = std::numeric_limits<double>::quiet_NaN();
  m_parameters.clear();
  m_covariance.clear();
  m_referencePoint.clear();
}

void CaloStateTuple::assign(const edm4hep::TrackState& state, double bz, int status) {
  if (state.location != edm4hep::TrackState::AtCalorimeter ||
      !std::isfinite(state.omega) || state.omega == 0 ||
      !std::isfinite(state.tanLambda) || !std::isfinite(bz))
    throw std::runtime_error("Invalid AtCalorimeter track state");
  reset();
  m_status = status;
  m_parameters = {state.D0, state.phi, state.omega, state.Z0, state.tanLambda};
  m_covariance.assign(state.covMatrix.begin(), state.covMatrix.end());
  m_referencePoint = {state.referencePoint.x, state.referencePoint.y, state.referencePoint.z};
  m_pt = std::abs(bz * 2.99792458e-4 / state.omega);
  m_ptError = transverseMomentumError(state, bz);
  m_p = m_pt * std::hypot(1.0, static_cast<double>(state.tanLambda));
}

void CaloStateTuple::assignFromTrack(const edm4hep::Track& track, double bz, int status) {
  for (const auto& state : track.getTrackStates())
    if (state.location == edm4hep::TrackState::AtCalorimeter) {
      try { assign(state, bz, status); }
      catch (const std::exception& error) { fail(error.what()); }
      return;
    }
  fail("Input track has no AtCalorimeter state");
}

void CaloStateTuple::fail(const std::string& error) {
  reset();
  m_status = -1;
  m_error = error;
}

void PhotonCaloTuple::book(TTree& tree, const std::string& prefix, bool entranceOnly) {
  m_entranceOnly = entranceOnly;
  auto branch=[&](const char* name, auto* value) { tree.Branch((prefix+name).c_str(),value); };
  branch("status", &m_status); branch("error", &m_error);
  branch("position_mm", &m_position); branch("surface_index", &m_surface);
  branch("origin_mm", &m_origin); branch("direction", &m_direction);
  branch("energy_GeV", &m_energy);
  if (m_entranceOnly) return;
  branch("breakpoint_hit", &m_hit);
  branch("fitted_log_loss", &m_b);
  branch("covariance_mm2", &m_covariance);
  branch("z_phi_covariance", &m_zPhiCovariance);
  branch("source_mean", &m_mean); branch("source_covariance", &m_sourceCovariance);
  branch("source_pivot_mm", &m_pivot); branch("position_derivative", &m_derivative);
}

void PhotonCaloTuple::reset() {
  m_status=0; m_hit=m_surface=-1; m_error.clear();
  m_b=m_energy=std::numeric_limits<double>::quiet_NaN();
  for (auto* v : {&m_origin,&m_direction,&m_position,&m_covariance,&m_zPhiCovariance,
                  &m_mean,&m_sourceCovariance,&m_pivot,&m_derivative}) v->clear();
}

void PhotonCaloTuple::assign(const FitResult& fit, const KalmanAdapter& adapter) {
  reset();
  if (!fit.breakpoint) return;
  if (fit.breakpoint->b == 0.) {
    if (m_entranceOnly) m_energy = 0.;
    return;
  }
  try {
    const auto& kick=*fit.breakpoint;
    m_hit=kick.index;
    if (m_hit<0 || m_hit>=static_cast<int>(fit.smoothed.size()))
      throw std::runtime_error("Photon source has no smoothed upstream state");
    const auto& source=fit.smoothed[m_hit];
    m_b=kick.b;
    const double before=std::hypot(1.,source.mean(4,0))/std::abs(source.mean(2,0));
    m_energy=before*(-std::expm1(-m_b));
    const auto projection=projectPhotonToCalorimeter(source,adapter.calorimeterSurfaces(),
                                                      kick.offsetMm,adapter.bz(),!m_entranceOnly);
    m_surface=projection.surface;
    auto xyz=[](const TVector3& v) { return std::vector<double>{v.X(),v.Y(),v.Z()}; };
    m_origin=xyz(projection.origin); m_direction=xyz(projection.direction);
    m_position=xyz(projection.position);
    m_status=1;
    if (m_entranceOnly) return;
    m_pivot={source.pivot.x,source.pivot.y,source.pivot.z};
    auto flatten=[](const TMatrixD& matrix, std::vector<double>& output) {
      for (int i=0;i<matrix.GetNrows();++i)
        for (int j=0;j<matrix.GetNcols();++j) output.push_back(matrix(i,j));
    };
    flatten(source.mean,m_mean); flatten(source.covariance,m_sourceCovariance);
    flatten(projection.derivative,m_derivative); flatten(projection.covariance,m_covariance);
    flatten(projection.zPhiCovariance,m_zPhiCovariance);
  } catch (const std::exception& error) {
    const double fittedEnergy=m_energy;
    reset(); m_status=-1; m_error=error.what();
    if (m_entranceOnly) m_energy=fittedEnergy;
  }
}

void LikelihoodTuple::book(TTree& tree, const std::string& prefix) {
  tree.Branch((prefix + "status").c_str(), &m_status);
  tree.Branch((prefix + "nll2").c_str(), &m_nll2);
  tree.Branch((prefix + "quadratic").c_str(), &m_quadratic);
  tree.Branch((prefix + "logdet").c_str(), &m_logdet);
  tree.Branch((prefix + "measurement_dimensions").c_str(), &m_measurementDimensions);
  tree.Branch((prefix + "latent_dimensions").c_str(), &m_latentDimensions);
  tree.Branch((prefix + "error").c_str(), &m_error);
}

void LikelihoodTuple::reset() {
  m_status = 0;
  m_nll2 = m_quadratic = m_logdet = std::numeric_limits<double>::quiet_NaN();
  m_measurementDimensions = m_latentDimensions = 0;
  m_error.clear();
}

void LikelihoodTuple::invalidate(const std::string& error) {
  reset();
  m_status = -1;
  m_error = error;
}

void LikelihoodTuple::assign(const TrackLikelihoodResult& result) {
  if (!std::isfinite(result.nll2) || !std::isfinite(result.quadratic) ||
      !std::isfinite(result.logDeterminant) || result.measurementDimensions <= 0)
    throw std::runtime_error("Invalid normalized track likelihood");
  m_status = 1;
  m_nll2 = result.nll2;
  m_quadratic = result.quadratic;
  m_logdet = result.logDeterminant;
  m_measurementDimensions = result.measurementDimensions;
  m_latentDimensions = result.latentDimensions;
  m_error.clear();
}

void LikelihoodTuple::assign(const FitResult& result) {
  try {
    assign(evaluateFitLikelihood(result));
  } catch (const std::exception& error) {
    invalidate(error.what()); // a diagnostic must not discard the track
  }
}

void FreeLossTuple::book(TTree& tree, const std::string& base, bool bp110) {
  const std::string prefix = bp110 ? base + "optimizer_" : base;
  auto branch = [&](const char* suffix, auto* address) {
    tree.Branch((prefix + suffix).c_str(), address);
  };
  branch("enabled", &m_enabled);
  branch("max_log_loss", &m_maxLogLoss);
  branch("max_calls_per_start", &m_maxCalls);
  branch("tolerance", &m_tolerance);
  branch("applied", &m_applied);
  branch("status", &m_status);
  branch("interval", &m_interval);
  if (bp110) {
    tree.Branch((base + "ebrem_log_loss").c_str(), &m_b);
    tree.Branch((base + "ebrem_path_length_mm").c_str(), &m_sMm);
    tree.Branch((base + "minus2_log_likelihood").c_str(), &m_nll2);
  } else {
    branch("b", &m_b);
    branch("s_mm", &m_sMm);
    branch("nll2", &m_nll2);
  }
  branch("solver", &m_solver);
  branch("location_active", &m_locationActive);
  branch("calls", &m_calls);
  branch("attempts", &m_attempts);
  branch("converged", &m_converged);
  branch("iterations", &m_iterations);
  branch("treatment", &m_lossTreatment);
  branch("prior_mean_log_loss", &m_unavailable);
  branch("b_error", &m_unavailable);
  branch("minuit_status", &m_minuitStatus);
  branch("edm", &m_unavailable);
  branch("quadratic", &m_quadratic);
  branch("logdet", &m_logdet);
  branch("objective_nll2", &m_nll2);
  branch("charged_ecal_predicted_energy", &m_chargedEcalPredicted);
  branch("charged_ecal_residual", &m_chargedEcalResidual);
  branch("charged_ecal_innovation_variance", &m_chargedEcalVariance);
  branch("charged_ecal_chi2", &m_chargedEcalChi2);
  branch("neutral_ecal_energy", &m_neutral.energy);
  branch("neutral_ecal_delayed_update", &m_neutral.delayed);
  branch("neutral_ecal_energy_error", &m_neutral.sigma);
  branch("neutral_ecal_predicted_energy", &m_neutral.predictedEnergy);
  branch("neutral_ecal_predicted_error", &m_neutral.predictedError);
  branch("neutral_ecal_filtered_energy", &m_neutral.filteredEnergy);
  branch("neutral_ecal_filtered_error", &m_neutral.filteredError);
  branch("neutral_ecal_smoothed_energy", &m_neutral.smoothedEnergy);
  branch("neutral_ecal_smoothed_error", &m_neutral.smoothedError);
  branch("neutral_ecal_smoothed_affine_energy", &m_neutral.smoothedAffineEnergy);
  branch("neutral_ecal_residual", &m_neutral.residual);
  branch("neutral_ecal_innovation_variance", &m_neutral.innovationVariance);
  branch("neutral_ecal_chi2", &m_neutral.chi2);
  branch("neutral_ecal_smoothed_chi2", &m_neutral.smoothedChi2);
  branch("neutral_ecal_predicted_state", &m_neutralPredictedState);
  branch("neutral_ecal_filtered_state", &m_neutralFilteredState);
  branch("neutral_ecal_smoothed_state", &m_neutralSmoothedState);
  branch("neutral_ecal_predicted_covariance", &m_neutralPredictedCov);
  branch("neutral_ecal_filtered_covariance", &m_neutralFilteredCov);
  branch("neutral_ecal_smoothed_covariance", &m_neutralSmoothedCov);
  branch("lower_bound", &m_lower);
  branch("upper_bound", &m_upper);
  branch("covariance_conditional", &m_applied);
  branch("error", &m_error);
  branch("trial_s_mm", &m_trialSMm);
  branch("trial_b", &m_trialB);
  branch("trial_nll2", &m_trialNll2); // includes all enabled KF measurements
  branch("trial_objective_nll2", &m_trialNll2);
  branch("trial_valid", &m_trialValid);
  branch("trial_phase", &m_trialPhase);
  branch("trial_error", &m_trialError);
}

void FreeLossTuple::reset(bool enabled, const FreeLossSettings& controls) {
  m_enabled = enabled;
  m_solver = controls.kickSolver;
  m_locationActive = false;
  m_calls = m_iterations = m_attempts = m_converged = 0;
  m_maxLogLoss = controls.maxLogLoss;
  m_maxCalls = controls.maxCallsPerStart;
  m_tolerance = controls.tolerance;
  m_applied = m_lower = m_upper = false;
  m_status = 0; m_interval = -1; m_minuitStatus = -99;
  const double nan = std::numeric_limits<double>::quiet_NaN();
  m_sMm = m_b = m_nll2 = m_quadratic = m_logdet = nan;
  m_chargedEcalPredicted = m_chargedEcalResidual = m_chargedEcalVariance = m_chargedEcalChi2 = nan;
  m_neutral = NeutralEnergyMeasurement{};
  m_neutralPredictedState.clear(); m_neutralFilteredState.clear(); m_neutralSmoothedState.clear();
  m_neutralPredictedCov.clear(); m_neutralFilteredCov.clear(); m_neutralSmoothedCov.clear();
  m_error.clear();
  m_trialSMm.clear(); m_trialB.clear(); m_trialNll2.clear();
  m_trialValid.clear(); m_trialPhase.clear(); m_trialError.clear();
}

void FreeLossTuple::assign(const FreeLossDiagnostics& diagnostic) {
  m_status = int(diagnostic.status);
  m_interval = diagnostic.interval;
  m_applied = applied();
  m_solver = diagnostic.solver;
  m_sMm = diagnostic.sMm;
  m_locationActive = diagnostic.locationActive;
  m_calls = diagnostic.calls;
  m_iterations = diagnostic.iterations;
  m_attempts = diagnostic.attempts;
  m_converged = diagnostic.converged;
  m_minuitStatus = diagnostic.minuitStatus;
  m_b = diagnostic.b;
  m_lower = diagnostic.lowerBound; m_upper = diagnostic.upperBound;
  m_error = diagnostic.error;
  if (m_applied) {
    if (diagnostic.neutralEcal) {
      m_neutral = *diagnostic.neutralEcal;
      auto flatten = [](const TMatrixD& matrix, std::vector<double>& values) {
        values.assign(matrix.GetMatrixArray(), matrix.GetMatrixArray() + matrix.GetNoElements());
      };
      flatten(m_neutral.predicted.mean, m_neutralPredictedState);
      flatten(m_neutral.filtered.mean, m_neutralFilteredState);
      flatten(m_neutral.smoothed.mean, m_neutralSmoothedState);
      flatten(m_neutral.predicted.covariance, m_neutralPredictedCov);
      flatten(m_neutral.filtered.covariance, m_neutralFilteredCov);
      flatten(m_neutral.smoothed.covariance, m_neutralSmoothedCov);
    }
    m_nll2 = diagnostic.likelihood.nll2;
    m_quadratic = diagnostic.likelihood.quadratic;
    m_logdet = diagnostic.likelihood.logDeterminant;
    m_chargedEcalPredicted = diagnostic.chargedEcalPredictedEnergy;
    m_chargedEcalResidual = diagnostic.chargedEcalResidual;
    m_chargedEcalVariance = diagnostic.chargedEcalInnovationVariance;
    m_chargedEcalChi2 = diagnostic.chargedEcalChi2;
  }
  for (const auto& trial : diagnostic.trials) {
    m_trialSMm.push_back(trial.sMm);
    m_trialB.push_back(trial.b); m_trialNll2.push_back(trial.likelihood.nll2);
    m_trialValid.push_back(trial.valid); m_trialPhase.push_back(int(trial.phase));
    m_trialError.push_back(trial.error);
  }
}

void Null110Reference::book(TTree& tree, const std::string& prefix) {
  auto branch=[&](const char* suffix, auto* value) {
    tree.Branch((prefix+suffix).c_str(),value);
  };
  branch("status",&status);

  branch("fit_status",&fitStatus);
  branch("resolved_ecal_sum_applied",&resolvedEcalSum);
  branch("attempt_status",&attemptStatus);

  branch("measurement_dimensions",&measurementDimensions);
  branch("chi2",&chi2); branch("log_determinant",&logDeterminant);
  branch("pt",&pt); branch("pt_error",&ptError);
  branch("electron_ip_parameters",&ipParameters);
  branch("electron_ip_covariance",&ipCovariance);
  branch("ip_reference_point",&ipReferencePoint); branch("ip_time",&ipTime);
  branch("ip_location",&ipLocation);

  branch("error",&error);
}

void Null110Reference::appendIP(const edm4hep::TrackState* state) {
  if (state) {
    ipParameters.insert(ipParameters.end(), {state->D0,state->phi,state->omega,state->Z0,state->tanLambda});
    ipCovariance.insert(ipCovariance.end(),state->covMatrix.begin(),state->covMatrix.end());
    ipReferencePoint.insert(ipReferencePoint.end(),
        {state->referencePoint.x,state->referencePoint.y,state->referencePoint.z});
    ipTime.push_back(state->time); ipLocation.push_back(state->location);
  } else {
    const double nan=std::numeric_limits<double>::quiet_NaN();
    ipParameters.insert(ipParameters.end(),5,nan);
    ipCovariance.insert(ipCovariance.end(),21,nan);
    ipReferencePoint.insert(ipReferencePoint.end(),3,nan);
    ipTime.push_back(nan); ipLocation.push_back(-1);
  }
}

void TruthBreakpointTuple::book(TTree& tree) {
  tree.Branch("truth_layer_association_status", &status);
  tree.Branch("truth_ebrem_no_unique_owner_count", &noUniqueOwner);
  tree.Branch("truth_ebrem_ineligible_count", &ineligible);
  tree.Branch("truth_ebrem_step", &step);
  tree.Branch("truth_ebrem_owner_status", &owner);
  tree.Branch("truth_ebrem_breakpoint_status", &eligibility);
  tree.Branch("truth_ebrem_owner_system", &system);
  tree.Branch("truth_ebrem_owner_layer", &layer);
  tree.Branch("truth_ebrem_breakpoint_hit", &hit);
  tree.Branch("truth_ebrem_owner_key", &ownerKey);
  tree.Branch("truth_ebrem_effective_owner_rule", &effectiveRule);
  tree.Branch("truth_ebrem_material_path", &materialPath);
  tree.Branch("truth_ebrem_candidate_layer_offset", &candidateOffset);
  tree.Branch("truth_ebrem_candidate_layer", &candidateLayer);
  tree.Branch("truth_ebrem_x", &x); tree.Branch("truth_ebrem_y", &y); tree.Branch("truth_ebrem_z", &z);
  tree.Branch("truth_ebrem_momentum_before", &momentumBefore);
  tree.Branch("truth_ebrem_momentum_loss", &loss);
}
void TruthBreakpointTuple::reset() { *this = TruthBreakpointTuple{}; }
void TruthBreakpointTuple::assign(const TruthBreakpointMatch& match) {
  reset(); status = 1; candidateOffset.push_back(0);
  for (const auto& e : match.emissions) {
    step.push_back(e.stepNumber); owner.push_back(static_cast<int>(e.owner));
    eligibility.push_back(static_cast<int>(e.status));
    system.push_back(e.system); layer.push_back(e.layer); hit.push_back(e.hitIndex);
    ownerKey.push_back(e.ownerKey); materialPath.push_back(e.materialPath);
    effectiveRule.push_back(e.owner == TruthLossOwner::Passive ?
        effectiveOwnerRule(e.ownerKey) : 0);
    x.push_back(e.position.x); y.push_back(e.position.y); z.push_back(e.position.z);
    momentumBefore.push_back(e.momentumBefore); loss.push_back(e.momentumLoss);
    candidateLayer.insert(candidateLayer.end(), e.candidateLayers.begin(), e.candidateLayers.end());
    candidateOffset.push_back(static_cast<int>(candidateLayer.size()));
    if (e.owner != TruthLossOwner::Sensitive && e.owner != TruthLossOwner::Passive) ++noUniqueOwner;
    if (e.status != TruthBreakpointStatus::Eligible) ++ineligible;
  }
}

namespace {
int particleCode(const edm4hep::ReconstructedParticle& pfo) {
#if edm4hep_VERSION >= EDM4HEP_VERSION(1, 0, 0)
  return pfo.getPDG();
#else
  return pfo.getType();
#endif
}

std::set<edm4hep::Cluster> ecalObjects(const edm4hep::ClusterCollection& clusters) {
  std::set<edm4hep::Cluster> result;
  for (const auto& cluster : clusters) result.insert(cluster);
  return result;
}
} // namespace

void PreEcalTuple::book(TTree& tree) {
  tree.Branch("pre_ecal_available", &m_available);
  tree.Branch("pre_ecal_cluster_index", &m_clusterIndex);
  tree.Branch("pre_ecal_cluster_hit_count", &m_clusterHitCount);
  tree.Branch("pre_ecal_cluster_energy", &m_energy);
  tree.Branch("pre_ecal_cluster_x", &m_x);
  tree.Branch("pre_ecal_cluster_y", &m_y);
  tree.Branch("pre_ecal_cluster_z", &m_z);
  tree.Branch("pre_ecal_pfo_charge", &m_pfoCharge);
  tree.Branch("pre_ecal_pfo_track_pfo_index", &m_trackPfoIndex);
  tree.Branch("pre_ecal_pfo_track_input_index", &m_trackInputIndex);
  tree.Branch("pre_ecal_pfo_cluster_pfo_index", &m_clusterPfoIndex);
  tree.Branch("pre_ecal_pfo_cluster_index", &m_pfoClusterIndex);
}

void PreEcalTuple::assign(const edm4hep::TrackCollection& tracks,
                          const edm4hep::ReconstructedParticleCollection* pfos,
                          const edm4hep::ClusterCollection* clusters) {
  m_available = 0;
  m_clusterIndex.clear(); m_clusterHitCount.clear();
  m_energy.clear(); m_x.clear(); m_y.clear(); m_z.clear(); m_pfoCharge.clear();
  m_trackPfoIndex.clear(); m_trackInputIndex.clear();
  m_clusterPfoIndex.clear(); m_pfoClusterIndex.clear();
  if (bool(pfos) != bool(clusters))
    throw std::runtime_error("Incomplete pre-reclustering ECAL/PFO snapshot");
  if (!clusters) return;
  m_available = 1;
  for (const auto& cluster : *clusters) {
    const auto position = cluster.getPosition();
    m_clusterIndex.push_back(cluster.id().index);
    m_clusterHitCount.push_back(cluster.hits_size());
    m_energy.push_back(cluster.getEnergy());
    m_x.push_back(position.x); m_y.push_back(position.y); m_z.push_back(position.z);
  }
  for (const auto& pfo : *pfos) {
    m_pfoCharge.push_back(pfo.getCharge());
    for (const auto& track : pfo.getTracks()) {
      if (!track.isAvailable() || track.id().collectionID != tracks.getID() ||
          track.id().index < 0 || size_t(track.id().index) >= tracks.size())
        throw std::runtime_error("Pre-reclustering PFO has an invalid CompleteTracks link");
      m_trackPfoIndex.push_back(pfo.id().index);
      m_trackInputIndex.push_back(track.id().index);
    }
    for (const auto& cluster : pfo.getClusters()) {
      if (!cluster.isAvailable())
        throw std::runtime_error("Pre-reclustering PFO has an unavailable cluster link");
      if (cluster.id().collectionID != clusters->getID()) continue;
      if (cluster.id().index < 0 || size_t(cluster.id().index) >= clusters->size())
        throw std::runtime_error("Pre-reclustering PFO has an invalid ECAL cluster link");
      m_clusterPfoIndex.push_back(pfo.id().index);
      m_pfoClusterIndex.push_back(cluster.id().index);
    }
  }
}

void TrackRecoTuple::book(TTree& tree) {
  tree.Branch("truth_pt", &m_truthPt);
  tree.Branch("truth_match_status", &m_truthStatus); // 0 no match, 1 unique best, 2 tied best
  tree.Branch("truth_mc_index", &m_truthMCIndex);
  tree.Branch("truth_pdg", &m_truthPDG);
  tree.Branch("truth_generator_status", &m_truthGeneratorStatus);
  tree.Branch("truth_simulator_status", &m_truthSimulatorStatus);
  tree.Branch("truth_energy", &m_truthEnergy);
  tree.Branch("truth_px", &m_truthPx);
  tree.Branch("truth_py", &m_truthPy);
  tree.Branch("truth_pz", &m_truthPz);
  tree.Branch("truth_charge", &m_truthCharge);
  tree.Branch("truth_vertex_x", &m_truthVertexX);
  tree.Branch("truth_vertex_y", &m_truthVertexY);
  tree.Branch("truth_vertex_z", &m_truthVertexZ);
  tree.Branch("truth_endpoint_x", &m_truthEndpointX);
  tree.Branch("truth_endpoint_y", &m_truthEndpointY);
  tree.Branch("truth_endpoint_z", &m_truthEndpointZ);
  tree.Branch("truth_ecal_entry_status", &m_truthEcalStatus);
  tree.Branch("truth_ecal_entry_g4_track_id", &m_truthEcalTrackID);
  tree.Branch("truth_ecal_entry_step_number", &m_truthEcalStep);
  tree.Branch("truth_ecal_entry_x", &m_truthEcalX);
  tree.Branch("truth_ecal_entry_y", &m_truthEcalY);
  tree.Branch("truth_ecal_entry_z", &m_truthEcalZ);
  tree.Branch("truth_ecal_entry_px", &m_truthEcalPx);
  tree.Branch("truth_ecal_entry_py", &m_truthEcalPy);
  tree.Branch("truth_ecal_entry_pz", &m_truthEcalPz);
  tree.Branch("truth_parent_mc_index", &m_truthParentMCIndex);
  tree.Branch("truth_track_hit_count", &m_truthTrackHitCount);
  tree.Branch("truth_best_mc_hit_count", &m_truthBestHitCount);
  tree.Branch("truth_linked_hit_count", &m_truthLinkedHitCount);
  tree.Branch("truth_match_purity", &m_truthPurity);
  tree.Branch("charged_pfo_count", &m_chargedPfoCount);
  tree.Branch("charged_pfo_index", &m_chargedPfoIndex);
  tree.Branch("charged_pfo_pdg", &m_chargedPfoPDG);
  tree.Branch("charged_pfo_energy", &m_chargedPfoEnergy);
  tree.Branch("charged_pid_pfo_index", &m_chargedPidPfoIndex);
  tree.Branch("charged_pid_pdg", &m_chargedPidPDG);
  tree.Branch("charged_pid_likelihood", &m_chargedPidLikelihood);
  tree.Branch("charged_ecal_cluster_count", &m_chargedEcalClusterCount);
  tree.Branch("charged_ecal_cluster_pfo_index", &m_chargedEcalClusterPfoIndex);
  tree.Branch("charged_ecal_cluster_index", &m_chargedEcalClusterIndex);
  tree.Branch("charged_ecal_cluster_energy", &m_chargedEcalClusterEnergy);
  tree.Branch("charged_ecal_cluster_x", &m_chargedEcalClusterX);
  tree.Branch("charged_ecal_cluster_y", &m_chargedEcalClusterY);
  tree.Branch("charged_ecal_cluster_z", &m_chargedEcalClusterZ);
}

void TrackRecoTuple::assign(const edm4hep::Track& track,
                            const edm4hep::MCRecoTrackParticleAssociationCollection& associations,
                            const edm4hep::ReconstructedParticleCollection& pfos,
                            const edm4hep::ClusterCollection& ecalClusters,
                            const gsftruth::G4MaterialStepCollection* steps,
                            const gsftruth::SimTrackerHitG4StepLinkCollection* links) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  m_truthPt = m_truthEnergy = m_truthPurity = nan;
  m_truthPx = m_truthPy = m_truthPz = m_truthCharge = nan;
  m_truthVertexX = m_truthVertexY = m_truthVertexZ = nan;
  m_truthEndpointX = m_truthEndpointY = m_truthEndpointZ = nan;
  m_truthEcalStatus = m_truthEcalTrackID = m_truthEcalStep = -1;
  m_truthEcalX = m_truthEcalY = m_truthEcalZ = nan;
  m_truthEcalPx = m_truthEcalPy = m_truthEcalPz = nan;
  m_truthStatus = m_truthPDG = m_truthGeneratorStatus = m_truthSimulatorStatus = 0;
  m_truthMCIndex = -1;
  m_truthParentMCIndex.clear();
  m_truthBestHitCount = m_truthLinkedHitCount = 0;
  m_truthTrackHitCount = track.trackerHits_size();
  m_chargedPfoCount = m_chargedEcalClusterCount = 0;
  m_chargedPfoIndex.clear(); m_chargedPfoPDG.clear(); m_chargedPfoEnergy.clear();
  m_chargedPidPfoIndex.clear(); m_chargedPidPDG.clear(); m_chargedPidLikelihood.clear();
  m_chargedEcalClusterPfoIndex.clear(); m_chargedEcalClusterIndex.clear();
  m_chargedEcalClusterEnergy.clear(); m_chargedEcalClusterX.clear();
  m_chargedEcalClusterY.clear(); m_chargedEcalClusterZ.clear();

  const auto match = matchTrackTruth(track, associations);
  const auto best = match.particle;
  const int bestCount = match.count, bestMultiplicity = match.multiplicity;
  m_truthLinkedHitCount = match.linkedCount;
  m_truthBestHitCount = bestCount;
  if (m_truthTrackHitCount > 0)
    m_truthPurity = static_cast<double>(bestCount) / m_truthTrackHitCount;
  if (bestCount > 0) {
    m_truthStatus = bestMultiplicity == 1 ? 1 : 2;
    // Do not publish an arbitrary MC particle's momentum for a tied match.
    if (m_truthStatus == 1) {
      const auto momentum = best.getMomentum();
      m_truthPt = std::hypot(momentum.x, momentum.y);
      m_truthMCIndex = best.id().index;
      m_truthEnergy = best.getEnergy();
      m_truthPx = momentum.x; m_truthPy = momentum.y; m_truthPz = momentum.z;
      m_truthCharge = best.getCharge();
      const auto vertex = best.getVertex();
      const auto endpoint = best.getEndpoint();
      m_truthVertexX = vertex.x; m_truthVertexY = vertex.y; m_truthVertexZ = vertex.z;
      m_truthEndpointX = endpoint.x; m_truthEndpointY = endpoint.y; m_truthEndpointZ = endpoint.z;
      m_truthPDG = best.getPDG();
      m_truthGeneratorStatus = best.getGeneratorStatus();
      m_truthSimulatorStatus = best.getSimulatorStatus();
      for (const auto& parent : best.getParents())
        m_truthParentMCIndex.push_back(parent.id().index);
      assignEcalEntry(best, steps, links);
    }
  }

  const auto ecal = ecalObjects(ecalClusters);
  for (const auto& pfo : pfos) {
    bool ownsTrack = false;
    for (const auto& linkedTrack : pfo.getTracks())
      if (linkedTrack == track) { ownsTrack = true; break; }
    if (!ownsTrack || pfo.getCharge() == 0) continue;
    const int pfoIndex = pfo.id().index;
    ++m_chargedPfoCount;
    m_chargedPfoIndex.push_back(pfoIndex);
    m_chargedPfoPDG.push_back(particleCode(pfo));
    m_chargedPfoEnergy.push_back(pfo.getEnergy());
    for (const auto& pid : pfo.getParticleIDs()) {
      m_chargedPidPfoIndex.push_back(pfoIndex);
      m_chargedPidPDG.push_back(pid.getPDG());
      m_chargedPidLikelihood.push_back(pid.getLikelihood());
    }
    for (const auto& cluster : pfo.getClusters()) {
      if (!ecal.count(cluster)) continue;
      const auto position = cluster.getPosition();
      ++m_chargedEcalClusterCount;
      m_chargedEcalClusterPfoIndex.push_back(pfoIndex);
      m_chargedEcalClusterIndex.push_back(cluster.id().index);
      m_chargedEcalClusterEnergy.push_back(cluster.getEnergy());
      m_chargedEcalClusterX.push_back(position.x);
      m_chargedEcalClusterY.push_back(position.y);
      m_chargedEcalClusterZ.push_back(position.z);
    }
  }
}

void TrackRecoTuple::assignEcalEntry(const edm4hep::MCParticle& particle,
                                    const gsftruth::G4MaterialStepCollection* steps,
                                    const gsftruth::SimTrackerHitG4StepLinkCollection* links) {
  if (!steps || !links) { m_truthEcalStatus = -5; return; }
  std::set<int> trackIDs;
  for (const auto& link : *links) {
    const auto hit = link.getSimHit();
    if (hit.isAvailable() && hit.getMCParticle().isAvailable() &&
        hit.getMCParticle() == particle && link.getTrackID() > 0)
      trackIDs.insert(link.getTrackID());
  }
  if (trackIDs.empty()) { m_truthEcalStatus = -2; return; }
  if (trackIDs.size() != 1) { m_truthEcalStatus = -3; return; }
  m_truthEcalTrackID = *trackIDs.begin();
  gsftruth::G4MaterialStep entry{nullptr};
  for (const auto& step : *steps) {
    if (step.getTrackID() != m_truthEcalTrackID || !step.getFirstEcalEntry()) continue;
    if (entry.isAvailable() || step.getPdg() != particle.getPDG()) {
      m_truthEcalStatus = -3;
      return;
    }
    entry = step;
  }
  // Legacy files and particles without a recorded arrival are indistinguishable.
  if (!entry.isAvailable()) { m_truthEcalStatus = 0; return; }
  const auto position = entry.getPostPosition();
  const auto momentum = entry.getPostMomentum();
  if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) ||
      !std::isfinite(momentum.x) || !std::isfinite(momentum.y) || !std::isfinite(momentum.z)) {
    m_truthEcalStatus = -4;
    return;
  }
  m_truthEcalStatus = 1;
  m_truthEcalStep = entry.getStepNumber();
  m_truthEcalX = position.x; m_truthEcalY = position.y; m_truthEcalZ = position.z;
  m_truthEcalPx = momentum.x; m_truthEcalPy = momentum.y; m_truthEcalPz = momentum.z;
}

void NeutralPfoTuple::book(TTree& tree, const std::string& photonPrefix, bool includePfos) {
  if (includePfos) {
  tree.Branch("event_index", &m_eventIndex);
  tree.Branch("neutral_pfo_index", &m_pfoIndex);
  tree.Branch("neutral_pfo_pdg", &m_pfoPDG);
  tree.Branch("neutral_pfo_energy", &m_pfoEnergy);
  tree.Branch("neutral_ecal_cluster_pfo_index", &m_ecalClusterPfoIndex);
  tree.Branch("neutral_ecal_cluster_index", &m_ecalClusterIndex);
  tree.Branch("neutral_ecal_cluster_energy", &m_ecalClusterEnergy);
  tree.Branch("neutral_ecal_cluster_x", &m_ecalClusterX);
  tree.Branch("neutral_ecal_cluster_y", &m_ecalClusterY);
  tree.Branch("neutral_ecal_cluster_z", &m_ecalClusterZ);
  }
  tree.Branch((photonPrefix+"index").c_str(), &m_photonIndex);
  tree.Branch((photonPrefix+"g4_track_id").c_str(), &m_photonTrackID);
  tree.Branch((photonPrefix+"parent_g4_track_id").c_str(), &m_photonParentTrackID);
  tree.Branch((photonPrefix+"parent_step_number").c_str(), &m_photonParentStepNumber);
  tree.Branch((photonPrefix+"birth_x").c_str(), &m_photonBirthX);
  tree.Branch((photonPrefix+"birth_y").c_str(), &m_photonBirthY);
  tree.Branch((photonPrefix+"birth_z").c_str(), &m_photonBirthZ);
  tree.Branch((photonPrefix+"birth_energy").c_str(), &m_photonBirthEnergy);
  tree.Branch((photonPrefix+"birth_px").c_str(), &m_photonBirthPx);
  tree.Branch((photonPrefix+"birth_py").c_str(), &m_photonBirthPy);
  tree.Branch((photonPrefix+"birth_pz").c_str(), &m_photonBirthPz);
  tree.Branch((photonPrefix+"ecal_entry_status").c_str(), &m_photonEcalEntryStatus);
  tree.Branch((photonPrefix+"ecal_entry_step_number").c_str(), &m_photonEcalEntryStepNumber);
  tree.Branch((photonPrefix+"ecal_entry_x").c_str(), &m_photonEcalEntryX);
  tree.Branch((photonPrefix+"ecal_entry_y").c_str(), &m_photonEcalEntryY);
  tree.Branch((photonPrefix+"ecal_entry_z").c_str(), &m_photonEcalEntryZ);
  tree.Branch((photonPrefix+"ecal_entry_energy").c_str(), &m_photonEcalEntryEnergy);
  tree.Branch((photonPrefix+"ecal_entry_px").c_str(), &m_photonEcalEntryPx);
  tree.Branch((photonPrefix+"ecal_entry_py").c_str(), &m_photonEcalEntryPy);
  tree.Branch((photonPrefix+"ecal_entry_pz").c_str(), &m_photonEcalEntryPz);
  tree.Branch((photonPrefix+"last_step_status").c_str(), &m_photonLastStepStatus);
  tree.Branch((photonPrefix+"last_step_number").c_str(), &m_photonLastStepNumber);
  tree.Branch((photonPrefix+"last_step_process_subtype").c_str(), &m_photonLastStepProcessSubtype);
  tree.Branch((photonPrefix+"last_step_pre_step_status").c_str(), &m_photonLastStepPreStepStatus);
  tree.Branch((photonPrefix+"last_step_post_step_status").c_str(), &m_photonLastStepPostStepStatus);
  tree.Branch((photonPrefix+"last_step_track_status").c_str(), &m_photonLastStepTrackStatus);
  tree.Branch((photonPrefix+"last_step_pre_volume_copy_no").c_str(), &m_photonLastStepPreVolumeCopyNo);
  tree.Branch((photonPrefix+"last_step_post_volume_copy_no").c_str(), &m_photonLastStepPostVolumeCopyNo);
  tree.Branch((photonPrefix+"last_step_post_in_ecal").c_str(), &m_photonLastStepPostInEcal);
  tree.Branch((photonPrefix+"last_step_pre_x").c_str(), &m_photonLastStepPreX);
  tree.Branch((photonPrefix+"last_step_pre_y").c_str(), &m_photonLastStepPreY);
  tree.Branch((photonPrefix+"last_step_pre_z").c_str(), &m_photonLastStepPreZ);
  tree.Branch((photonPrefix+"last_step_post_x").c_str(), &m_photonLastStepPostX);
  tree.Branch((photonPrefix+"last_step_post_y").c_str(), &m_photonLastStepPostY);
  tree.Branch((photonPrefix+"last_step_post_z").c_str(), &m_photonLastStepPostZ);
  tree.Branch((photonPrefix+"last_step_pre_energy").c_str(), &m_photonLastStepPreEnergy);
  tree.Branch((photonPrefix+"last_step_post_energy").c_str(), &m_photonLastStepPostEnergy);
  tree.Branch((photonPrefix+"last_step_pre_px").c_str(), &m_photonLastStepPrePx);
  tree.Branch((photonPrefix+"last_step_pre_py").c_str(), &m_photonLastStepPrePy);
  tree.Branch((photonPrefix+"last_step_pre_pz").c_str(), &m_photonLastStepPrePz);
  tree.Branch((photonPrefix+"last_step_post_px").c_str(), &m_photonLastStepPostPx);
  tree.Branch((photonPrefix+"last_step_post_py").c_str(), &m_photonLastStepPostPy);
  tree.Branch((photonPrefix+"last_step_post_pz").c_str(), &m_photonLastStepPostPz);
  tree.Branch((photonPrefix+"last_step_pre_time").c_str(), &m_photonLastStepPreTime);
  tree.Branch((photonPrefix+"last_step_post_time").c_str(), &m_photonLastStepPostTime);
  tree.Branch((photonPrefix+"last_step_length").c_str(), &m_photonLastStepLength);
  tree.Branch((photonPrefix+"last_step_energy_deposit").c_str(), &m_photonLastStepEnergyDeposit);
  if (!includePfos) {
    tree.Branch((photonPrefix+"generator_mc_index").c_str(),&m_generatorIndex);
    tree.Branch((photonPrefix+"emitter_mc_index").c_str(),&m_emitterIndex);
    tree.Branch((photonPrefix+"final_electron_mc_index").c_str(),&m_finalElectronIndex);
    tree.Branch((photonPrefix+"origin_status").c_str(),&m_originStatus);
  }
}

void NeutralPfoTuple::assign(int eventIndex,
                             const edm4hep::ReconstructedParticleCollection& pfos,
                             const edm4hep::ClusterCollection& ecalClusters,
                             const gsftruth::G4BremsPhotonCollection& photons,
                             const gsftruth::G4BremsPhotonStepCollection& photonSteps) {
  m_eventIndex = eventIndex;
  m_photonCollectionID = photons.getID();
  m_pfoIndex.clear(); m_pfoPDG.clear(); m_pfoEnergy.clear();
  m_ecalClusterPfoIndex.clear(); m_ecalClusterIndex.clear();
  m_ecalClusterEnergy.clear(); m_ecalClusterX.clear();
  m_ecalClusterY.clear(); m_ecalClusterZ.clear();
  m_photonIndex.clear(); m_photonTrackID.clear(); m_photonParentTrackID.clear();
  m_photonParentStepNumber.clear(); m_photonEcalEntryStatus.clear();
  m_photonEcalEntryStepNumber.clear();
  m_photonBirthX.clear(); m_photonBirthY.clear(); m_photonBirthZ.clear();
  m_photonBirthEnergy.clear(); m_photonBirthPx.clear(); m_photonBirthPy.clear(); m_photonBirthPz.clear();
  m_photonEcalEntryX.clear(); m_photonEcalEntryY.clear(); m_photonEcalEntryZ.clear();
  m_photonEcalEntryEnergy.clear(); m_photonEcalEntryPx.clear();
  m_photonEcalEntryPy.clear(); m_photonEcalEntryPz.clear();
  m_photonLastStepStatus.clear(); m_photonLastStepNumber.clear();
  m_photonLastStepProcessSubtype.clear(); m_photonLastStepPreStepStatus.clear();
  m_photonLastStepPostStepStatus.clear(); m_photonLastStepTrackStatus.clear();
  m_photonLastStepPreVolumeCopyNo.clear(); m_photonLastStepPostVolumeCopyNo.clear();
  m_photonLastStepPostInEcal.clear();
  m_photonLastStepPreX.clear(); m_photonLastStepPreY.clear(); m_photonLastStepPreZ.clear();
  m_photonLastStepPostX.clear(); m_photonLastStepPostY.clear(); m_photonLastStepPostZ.clear();
  m_photonLastStepPreEnergy.clear(); m_photonLastStepPostEnergy.clear();
  m_photonLastStepPrePx.clear(); m_photonLastStepPrePy.clear(); m_photonLastStepPrePz.clear();
  m_photonLastStepPostPx.clear(); m_photonLastStepPostPy.clear(); m_photonLastStepPostPz.clear();
  m_photonLastStepPreTime.clear(); m_photonLastStepPostTime.clear();
  m_photonLastStepLength.clear(); m_photonLastStepEnergyDeposit.clear();
  const auto ecal = ecalObjects(ecalClusters);
  for (const auto& pfo : pfos) {
    if (pfo.getCharge() != 0 || !pfo.getTracks().empty()) continue;
    const int pfoIndex = pfo.id().index;
    m_pfoIndex.push_back(pfoIndex);
    m_pfoPDG.push_back(particleCode(pfo));
    m_pfoEnergy.push_back(pfo.getEnergy());
    for (const auto& cluster : pfo.getClusters()) {
      if (!ecal.count(cluster)) continue;
      const auto position = cluster.getPosition();
      m_ecalClusterPfoIndex.push_back(pfoIndex);
      m_ecalClusterIndex.push_back(cluster.id().index);
      m_ecalClusterEnergy.push_back(cluster.getEnergy());
      m_ecalClusterX.push_back(position.x);
      m_ecalClusterY.push_back(position.y);
      m_ecalClusterZ.push_back(position.z);
    }
  }

  // A step is linked to its exact photon object. Keep the highest-numbered
  // recorded step, including photons that never enter ECAL. The recorder's
  // first postInEcal step supplies the separate ECAL entrance.
  std::map<int, gsftruth::G4BremsPhotonStep> firstEcalStep;
  std::map<int, gsftruth::G4BremsPhotonStep> lastStep;
  for (const auto& step : photonSteps) {
    if (!step.getPhoton().isAvailable()) continue;
    const int photonIndex = step.getPhoton().id().index;
    const auto last = lastStep.find(photonIndex);
    if (last == lastStep.end() || step.getStepNumber() > last->second.getStepNumber())
      lastStep[photonIndex] = step;
    if (!step.getPostInEcal()) continue;
    const auto previous = firstEcalStep.find(photonIndex);
    if (previous == firstEcalStep.end() || step.getStepNumber() < previous->second.getStepNumber())
      firstEcalStep[photonIndex] = step;
  }
  const double nan = std::numeric_limits<double>::quiet_NaN();
  for (const auto& photon : photons) {
    const int photonIndex = photon.id().index;
    const auto birth = photon.getPosition();
    const auto momentum = photon.getMomentum();
    m_photonIndex.push_back(photonIndex);
    m_photonTrackID.push_back(photon.getTrackID());
    m_photonParentTrackID.push_back(photon.getParentTrackID());
    m_photonParentStepNumber.push_back(photon.getParentStepNumber());
    m_photonBirthX.push_back(birth.x); m_photonBirthY.push_back(birth.y);
    m_photonBirthZ.push_back(birth.z);
    m_photonBirthEnergy.push_back(photon.getEnergy());
    m_photonBirthPx.push_back(momentum.x); m_photonBirthPy.push_back(momentum.y);
    m_photonBirthPz.push_back(momentum.z);
    const auto last = lastStep.find(photonIndex);
    const bool hasLast = last != lastStep.end();
    m_photonLastStepStatus.push_back(hasLast ? 1 : 0);
    m_photonLastStepNumber.push_back(hasLast ? last->second.getStepNumber() : -1);
    m_photonLastStepProcessSubtype.push_back(hasLast ? last->second.getProcessSubtype() : -1);
    m_photonLastStepPreStepStatus.push_back(hasLast ? last->second.getPreStepStatus() : -1);
    m_photonLastStepPostStepStatus.push_back(hasLast ? last->second.getPostStepStatus() : -1);
    m_photonLastStepTrackStatus.push_back(hasLast ? last->second.getTrackStatus() : -1);
    m_photonLastStepPreVolumeCopyNo.push_back(hasLast ? last->second.getPreVolumeCopyNo() : -1);
    m_photonLastStepPostVolumeCopyNo.push_back(hasLast ? last->second.getPostVolumeCopyNo() : -1);
    m_photonLastStepPostInEcal.push_back(hasLast ? last->second.getPostInEcal() : -1);
    if (hasLast) {
      const auto pre = last->second.getPrePosition();
      const auto post = last->second.getPostPosition();
      const auto preMomentum = last->second.getPreMomentum();
      const auto postMomentum = last->second.getPostMomentum();
      m_photonLastStepPreX.push_back(pre.x); m_photonLastStepPreY.push_back(pre.y);
      m_photonLastStepPreZ.push_back(pre.z);
      m_photonLastStepPostX.push_back(post.x); m_photonLastStepPostY.push_back(post.y);
      m_photonLastStepPostZ.push_back(post.z);
      m_photonLastStepPreEnergy.push_back(last->second.getPreEnergy());
      m_photonLastStepPostEnergy.push_back(last->second.getPostEnergy());
      m_photonLastStepPrePx.push_back(preMomentum.x); m_photonLastStepPrePy.push_back(preMomentum.y);
      m_photonLastStepPrePz.push_back(preMomentum.z);
      m_photonLastStepPostPx.push_back(postMomentum.x); m_photonLastStepPostPy.push_back(postMomentum.y);
      m_photonLastStepPostPz.push_back(postMomentum.z);
      m_photonLastStepPreTime.push_back(last->second.getPreGlobalTime());
      m_photonLastStepPostTime.push_back(last->second.getPostGlobalTime());
      m_photonLastStepLength.push_back(last->second.getStepLength());
      m_photonLastStepEnergyDeposit.push_back(last->second.getEnergyDeposit());
    } else {
      m_photonLastStepPreX.push_back(nan); m_photonLastStepPreY.push_back(nan);
      m_photonLastStepPreZ.push_back(nan);
      m_photonLastStepPostX.push_back(nan); m_photonLastStepPostY.push_back(nan);
      m_photonLastStepPostZ.push_back(nan);
      m_photonLastStepPreEnergy.push_back(nan); m_photonLastStepPostEnergy.push_back(nan);
      m_photonLastStepPrePx.push_back(nan); m_photonLastStepPrePy.push_back(nan);
      m_photonLastStepPrePz.push_back(nan);
      m_photonLastStepPostPx.push_back(nan); m_photonLastStepPostPy.push_back(nan);
      m_photonLastStepPostPz.push_back(nan);
      m_photonLastStepPreTime.push_back(nan); m_photonLastStepPostTime.push_back(nan);
      m_photonLastStepLength.push_back(nan); m_photonLastStepEnergyDeposit.push_back(nan);
    }
    const auto entry = firstEcalStep.find(photonIndex);
    m_photonEcalEntryStatus.push_back(entry == firstEcalStep.end() ? 0 : 1);
    m_photonEcalEntryStepNumber.push_back(entry == firstEcalStep.end() ? -1 : entry->second.getStepNumber());
    if (entry == firstEcalStep.end()) {
      m_photonEcalEntryX.push_back(nan); m_photonEcalEntryY.push_back(nan);
      m_photonEcalEntryZ.push_back(nan); m_photonEcalEntryEnergy.push_back(nan);
      m_photonEcalEntryPx.push_back(nan); m_photonEcalEntryPy.push_back(nan);
      m_photonEcalEntryPz.push_back(nan);
    } else {
      const auto position = entry->second.getPostPosition();
      const auto p = entry->second.getPostMomentum();
      m_photonEcalEntryX.push_back(position.x); m_photonEcalEntryY.push_back(position.y);
      m_photonEcalEntryZ.push_back(position.z);
      m_photonEcalEntryEnergy.push_back(entry->second.getPostEnergy());
      m_photonEcalEntryPx.push_back(p.x); m_photonEcalEntryPy.push_back(p.y);
      m_photonEcalEntryPz.push_back(p.z);
    }
  }
}
void NeutralPfoTuple::assignOrigins(const gsftruth::GeneratorPhotonLinkCollection* origins) {
  m_generatorIndex.assign(m_photonIndex.size(),-1); m_emitterIndex=m_finalElectronIndex=m_generatorIndex;
  m_originStatus.assign(m_photonIndex.size(),0);
  if (!origins) return;
  std::map<int,gsftruth::GeneratorPhotonLink> byIndex;
  for (const auto& link : *origins) {
    if (!link.getPhoton().isAvailable()) continue;
    if (link.getPhoton().id().collectionID!=m_photonCollectionID)
      throw std::runtime_error("Generator origin refers to a different photon collection");
    if (!byIndex.emplace(link.getPhoton().id().index,link).second)
      throw std::runtime_error("Duplicate generator photon provenance");
  }
  for (std::size_t i=0;i<m_photonIndex.size();++i) {
    const auto found=byIndex.find(m_photonIndex[i]);
    if (found==byIndex.end()) continue;
    m_generatorIndex[i]=found->second.getPhotonMCIndex();
    m_emitterIndex[i]=found->second.getEmitterMCIndex();
    m_finalElectronIndex[i]=found->second.getFinalElectronMCIndex();
    m_originStatus[i]=found->second.getStatus();
  }
}

void FsrFamilyTuple::book(TTree& tree,const std::string& prefix, FsrTupleLayout layout) {
  const bool bp110 = layout != FsrTupleLayout::Diagnostic;
  auto branch=[&](const char* suffix,auto* value){tree.Branch((prefix+suffix).c_str(),value);};
  branch("status",&status);branch("constraint_mask",&mask);branch("active_boundary_mask",&active);
  branch("direction_mode",&direction);
  if (layout != FsrTupleLayout::FsrOnly110) {
    branch(bp110 ? "ebrem_path_length_mm" : "kick_s_mm",&kickSMm);
    branch(bp110 ? "ebrem_log_loss" : "material_b",&materialB);
    branch("breakpoint_interval",&materialIntervals);
    branch("breakpoint_path_length_mm",&materialPathLengths);
    branch("fitted_log_loss",&materialLosses);
  }
  branch(bp110 ? "fsr_photon_energy_gev" : "energy",&energy);
  branch(bp110 ? "fsr_photon_energy_variance_gev2" : "energy_variance",&variance);
  branch(bp110 ? "fsr_photon_px_gev" : "px",&px);
  branch(bp110 ? "fsr_photon_py_gev" : "py",&py);
  branch(bp110 ? "fsr_photon_pz_gev" : "pz",&pz);
  branch("primary_ecal_energy",&primary);branch("neutral_ecal_energy",&neutral);
  branch("nonlinear_closure",&closure);branch("material_closure",&materialClosure);branch(bp110 ? "minus2_log_likelihood" : "nll2",&nll2);
  branch("electron_ip_parameters",&electronIp);branch("electron_p4",&electronP4);
  branch("joint_ip_energy_covariance",&jointIpEnergy);branch("joint_p4_covariance",&jointP4);
  branch("error",&error);
}

void FsrFamilyTuple::assignElectron(const edm4hep::TrackState& ip,int state) {
  auto& f=*this;f.status=state;
  f.electronIp={ip.D0,ip.phi,ip.omega,ip.Z0,ip.tanLambda};
}

void FsrFamilyTuple::assign(const BeamSpotFsrResult& result,int actualMask,int state) {
  assignElectron(result.post,state);auto& f=*this;
  f.mask=actualMask;f.active=result.activeMask;f.direction=1;
  f.energy=result.energy;f.variance=result.variance;
  f.px=result.p4.photon[1];f.py=result.p4.photon[2];f.pz=result.p4.photon[3];
  f.primary=result.firstEcalPart;f.neutral=result.neutralPart;
  f.closure=result.nonlinearClosure;f.materialClosure=result.materialClosure;f.nll2=result.likelihood.nll2;
  f.electronP4.assign(result.p4.electron.begin(),result.p4.electron.end());
  f.jointIpEnergy=result.jointIpEnergyCovariance;
  f.jointP4.assign(result.p4.covariance.begin(),result.p4.covariance.end());
}

void BeamSpotFsrTuple::book(TTree& tree) {
  const char* prefixes[]={"free_loss_fsr_","beam_spot_free_loss_fsr_",
    ebremAndFsr110Prefix,"neutral_ecal_free_loss_fsr_"};
  for (int i=0; i<4; ++i)
    families[i].book(tree,prefixes[i],
        i==2 ? FsrTupleLayout::EbremAndFsr110 : FsrTupleLayout::Diagnostic);
}

void BeamSpotFsrTuple::reset() {
  for (auto& family : families) family = FsrFamilyTuple{};
}

void BeamSpotFsrTuple::assignElectron(int i,const edm4hep::TrackState& ip,int state) {
  families.at(i).assignElectron(ip,state);
}

void BeamSpotFsrTuple::assign(int i,const BeamSpotFsrResult& result,int actualMask,int state) {
  families.at(i).assign(result,actualMask,state);
}

void CalorimeterFitTuple::prepareScores() {
  const auto valid = [](double score, int actualMask, bool fitted) {
    return fitted && actualMask == 3 && std::isfinite(score);
  };
  nullScore = null110.nll2.size()==1 ? null110.nll2.front() : FsrFamilyTuple::missing;
  nullMask = null110.actualMask.size()==1 ? null110.actualMask.front() : 0;
  nullScoreValid = valid(nullScore,nullMask,
      null110.fitStatus.size()==1 && null110.fitStatus.front()==2);
  fsrScoreValid = valid(fsrOnly110.nll2,fsrOnly110.mask,fsrOnly110.status==2);
  materialScoreValid = valid(optimization[1].minus2LogLikelihood(),mask[3],
      optimization[1].applied() && tracks[3].status()==2 && status[3]==2);
  const auto& both = fsr.families[2];
  materialFsrScoreValid = valid(both.nll2,both.mask,both.status==2 && materialFsrOptimized);
}

void CalorimeterFitTuple::book(TTree& tree, bool fsrEnabled) {
  {
    const std::string name = "bp110_no_ebrem_no_fsr_";
    null110.book(tree,name);
    tree.Branch((name+"minus2_log_likelihood").c_str(),&nullScore);
    tree.Branch((name+"constraint_mask").c_str(),&nullMask);
    tree.Branch((name+"score_valid").c_str(),&nullScoreValid);
  }
  if (fsrEnabled) {
    fsr.book(tree);
    tree.Branch((std::string(ebremAndFsr110Prefix)+"score_valid").c_str(),&materialFsrScoreValid);
    tree.Branch((std::string(ebremAndFsr110Prefix)+"rts_index").c_str(),&fsr.families[2].rtsIndex);
    tree.Branch("neutral_ecal_free_loss_fsr_rts_index",&fsr.families[3].rtsIndex);
  }
  if (fsrEnabled) {
    const std::string name = "bp110_fsr_only_";
    fsrOnly110.book(tree,name,FsrTupleLayout::FsrOnly110);
    tree.Branch((name+"rts_index").c_str(),&fsrOnly110.rtsIndex);
    tree.Branch((name+"score_valid").c_str(),&fsrScoreValid);
    tree.Branch((name+"ecal_observed_energy").c_str(),&fsrOnlyEnergy);
    tree.Branch((name+"ecal_observed_error").c_str(),&fsrOnlyError);
    tree.Branch((name+"resolved_ecal_sum_applied").c_str(),&fsrOnlyResolvedSum);
    tree.Branch((name+"measurement_dimensions").c_str(),&fsrOnlyDimensions);
  }
  for (std::size_t i=0;i<tracks.size();++i) {
    const bool material110 = i==3;
    const std::string name=material110 ? "bp110_ebrem_only_" : prefixes[i];
    tracks[i].book(tree,name,material110);
    calo[i].book(tree,name+"rts_");
    if (i%2==0) likelihood[i/2].book(tree,name+"likelihood_");
    tree.Branch((name+"constraint_status").c_str(),&status[i]);
    tree.Branch((name+"constraint_mask").c_str(),&mask[i]);
    tree.Branch((name+"constraint_requested_mask").c_str(),&requestedMask[i]);
    tree.Branch((name+"constraint_error").c_str(),&error[i]);
    if (i%2) optimization[i/2].book(tree,material110 ? name : name+"optimizer_",material110);
    if (material110) tree.Branch((name+"score_valid").c_str(),&materialScoreValid);
  }
}

void CalorimeterFitTuple::reset(int finalMaterialStage, const FreeLossSettings& controls) {
  null110.reset();fsr.reset();fsrOnly110=FsrFamilyTuple{};
  materialFsrOptimized=false;
  fsrOnlyEnergy=fsrOnlyError=FsrFamilyTuple::missing;
  fsrOnlyResolvedSum=fsrOnlyDimensions=0;
  for (std::size_t i=0;i<tracks.size();++i) {
    tracks[i].reset();calo[i].reset();
    if (i%2==0) likelihood[i/2].reset();
    if (i%2) optimization[i/2].reset(int(i/2)==finalMaterialStage,controls);
    status[i]=mask[i]=requestedMask[i]=0;error[i].clear();
  }
}

} // namespace breakpoint
