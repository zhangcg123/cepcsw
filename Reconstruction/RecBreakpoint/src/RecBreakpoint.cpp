#include "RecBreakpoint.h"
#include "BreakpointFitter.h"
#include "SevenDimensionalFit.h"
#include "BreakpointTrackSystem.h"
#include "TruthBHLossEventData.h"
#include "DD4hep/Detector.h"
#include "TGeoNavigator.h"
#include "GearSvc/IGearSvc.h"
#include "TrackSystemSvc/ITrackSystemSvc.h"
#include "DetInterface/IGeomSvc.h"
#include "DD4hep/Detector.h"
#include "DD4hep/DD4hepUnits.h"
#include "TDirectory.h"
#include "TFile.h"
#include "TTree.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <limits>
#include <map>
#include <set>
#include <iomanip>
#include <sstream>
#include <numeric>
#include <optional>
#include <string>
#include <utility>

namespace {
std::string formatMatrix(const TMatrixD& matrix) {
  std::ostringstream output;
  output << std::setprecision(17) << '[';
  for (int row = 0; row < matrix.GetNrows(); ++row)
    for (int col = 0; col < matrix.GetNcols(); ++col)
      output << matrix(row, col) << ' ';
  output << ']';
  return output.str();
}

template<class State>
std::string formatState(const State& state, const char* covarianceLabel = "covariance") {
  return " mean=" + formatMatrix(state.mean) + " " + covarianceLabel + "=" + formatMatrix(state.covariance);
}

enum ConstraintStage { BeamStage, ChargedStage, NeutralStage };
enum ConstraintFit { OrdinaryFit, MaterialFit };

enum CaloFamily {
  InputKF, OrdinaryRTS, FreeRTS, TruthRTS
};
constexpr const char* caloPrefixes[] = {
  "kf_", "rts_", "free_loss_rts_", "truth_override_rts_"
};
constexpr const auto& constraintPrefixes=breakpoint::CalorimeterFitTuple::prefixes;
constexpr const char* constraintOutputProperties[] = {
  "OutputTracksBeamSpotRTS", "OutputTracksBeamSpotFreeLossRTS",
  "OutputTracksChargedEcalRTS", "OutputTracksChargedEcalFreeLossRTS",
  "OutputTracksNeutralEcalRTS", "OutputTracksNeutralEcalFreeLossRTS"
};
void assignFsrMaterial(breakpoint::FsrFamilyTuple& family, const breakpoint::FitResult& fit) {
  family.kickSMm = fit.kickSMm;
  family.materialB = 0.;
  family.materialIntervals.clear();
  family.materialLosses.clear();
  family.materialPathLengths.clear();
  if (fit.breakpoint) {
    const auto& kick = *fit.breakpoint;
    family.materialIntervals.push_back(kick.index);
    family.materialLosses.push_back(kick.b);
    family.materialPathLengths.push_back(kick.sMm);
    family.materialB = kick.b;
  }
}
std::optional<edm4hep::TrackState> recordCalorimeterState(const breakpoint::FitResult& fit,
    const std::vector<edm4hep::TrackerHit>& hits,double bz,
    const breakpoint::KalmanAdapter& adapter,breakpoint::CaloStateTuple& caloTuple) {
  // Publish the fitted ECAL node when present; other endpoints use passive
  // extrapolation, whose failure must not alter the fitted IP and hit states.
  try {
    const auto calo = fit.chargedEcalStep
        ? breakpoint::toEDM(fit.chargedEcalStep->filtered, bz, edm4hep::TrackState::AtCalorimeter)
        : adapter.propagateToCalorimeter(fit.smoothed.back(), hits.back());
    caloTuple.assign(calo, bz, 1);
    return calo;
  } catch (const std::exception& error) {
    caloTuple.fail(error.what());
  }
  return std::nullopt;
}
// Every endpoint family uses identical EDM representation and hit references.
int publishTrack(edm4hep::TrackCollection& output, const breakpoint::FitResult& fit,
                 const std::vector<edm4hep::TrackerHit>& hits, double bz,
                 const breakpoint::KalmanAdapter& adapter,
                 breakpoint::CaloStateTuple& caloTuple) {
  const int index = output.size();
  auto track = output.create();
  track.addToTrackStates(fit.ip);
  track.addToTrackStates(breakpoint::toEDM(fit.smoothed.front(), bz, 2));
  track.addToTrackStates(breakpoint::toEDM(fit.smoothed.back(), bz, 3));
  if (auto calo=recordCalorimeterState(fit,hits,bz,adapter,caloTuple)) track.addToTrackStates(*calo);
  track.setChi2(fit.smoothedTotalChi2);
  const int dimensions = fit.beamFsr ? fit.beamFsr->likelihood.measurementDimensions : fit.measurementDimensions;
  track.setNdf(dimensions - 5); // conditional helix fit
  for (auto hit : hits) track.addToTrackerHits(hit);
  return index;
}

void publishKFFallback(edm4hep::TrackCollection& output, const edm4hep::Track& track,
                       double bz, breakpoint::RtsTrackTuple& trackTuple,
                       breakpoint::CaloStateTuple& caloTuple) {
  trackTuple.assignKF(track, bz, output.size());
  // A track read from PODIO shares event-wide buffers. Copy only its own ranges.
  edm4hep::MutableTrack copy(track.getType(), track.getChi2(), track.getNdf(),
                             track.getDEdx(), track.getDEdxError(), track.getRadiusOfInnermostHit());
  for (const auto& state : track.getTrackStates()) copy.addToTrackStates(state);
  for (const auto& hit : track.getTrackerHits()) copy.addToTrackerHits(hit);
  for (const auto& related : track.getTracks()) copy.addToTracks(related);
  for (const auto count : track.getSubdetectorHitNumbers()) copy.addToSubdetectorHitNumbers(count);
  for (const auto& quantity : track.getDxQuantities()) copy.addToDxQuantities(quantity);
  output.push_back(copy);
  caloTuple.assignFromTrack(track, bz, 2);
}
}

DECLARE_COMPONENT(RecBreakpoint)

RecBreakpoint::RecBreakpoint(const std::string& name, ISvcLocator* locator)
    : Algorithm(name, locator) {
  declareProperty("InputTracks", m_input, "Tracks whose reconstructed hits are refitted");
  for (std::size_t i=0; i<m_constraintOutputs.size(); ++i)
    declareProperty(constraintOutputProperties[i], m_constraintOutputs[i],
                    "Cumulative constraint-stage RTS output; empty when disabled");
  declareProperty("OutputTracks", m_output, "Successful refitted tracks");
  declareProperty("OutputTracksFreeLossRTS", m_freeRTSOutput, "Free-loss RTS when tracker-only is final");
  declareProperty("OutputTracksFsrOnlyRTS", m_fsrOnlyOutput, "Shared BP110 electron with floating FSR");
  declareProperty("OutputTracksChargedEcalFreeLossFsrRTS", m_chargedEcalFsrOutput, "BP110 material plus floating FSR electron");
  declareProperty("OutputTracksNeutralEcalFreeLossFsrRTS", m_neutralEcalFsrOutput, "BP111 material plus floating FSR electron");
  declareProperty("OutputTracksTruthOverrideRTS", m_truthRTSOutput, "Truth-override RTS tracks; empty when disabled");
  declareProperty("OutputStatus", m_status, "Per-input fit status");
  declareProperty("OutputIndex", m_outputIndex, "Per-input RTS index");
  declareProperty("OutputFreeLossStatus", m_freeResultStatus, "Per-input free-loss status");
  declareProperty("OutputFreeLossRTSIndex", m_freeRTSIndex, "Per-input free-loss RTS index");
  declareProperty("OutputTruthOverrideStatus", m_truthResultStatus, "Per-input truth override status");
  declareProperty("OutputTruthOverrideRTSIndex", m_truthRTSIndex, "Per-input truth override RTS index");
}
RecBreakpoint::~RecBreakpoint() = default;

StatusCode RecBreakpoint::initialize() {
  if (Algorithm::initialize().isFailure()) return StatusCode::FAILURE;
  try {
    breakpoint::parseKickSolver(m_kickSolver.value());
    breakpoint::parseSeedHitSelection(m_seedHitSelection.value());
    breakpoint::parseChargedEnergyMode(m_caloEnergyMode.value());
  } catch (const std::exception& exception) {
    error() << exception.what() << endmsg;
    return StatusCode::FAILURE;
  }
  m_seedSelectionName = m_seedHitSelection.value();
  m_lossStateModeName = m_lossStateMode.value();
  m_kickSolverName = m_kickSolver.value();
  m_intervalSelectionName = m_intervalSelection.value();
  if (m_kickSolverName == "FixedSite") {
    if (m_intervalSelectionName.empty()) m_intervalSelectionName = "Truth";
    if (m_intervalSelectionName != "Truth" && m_intervalSelectionName != "Manual") {
      error() << "FixedSite IntervalSelectionMode must be Truth or Manual" << endmsg;
      return StatusCode::FAILURE;
    }
    if (m_intervalSelectionName == "Manual" && m_intervals.value().empty()) {
      error() << "IntervalSelectionMode=Manual requires one nonnegative hit index in BreakpointIntervals" << endmsg;
      return StatusCode::FAILURE;
    }
  } else if (!m_intervalSelectionName.empty() || !m_intervals.value().empty()) {
    error() << "IntervalSelectionMode and BreakpointIntervals require KickSolver=FixedSite" << endmsg;
    return StatusCode::FAILURE;
  }
  m_recordEcalConstraintInput = m_caloConstraintInput.value();
  if (m_recordEcalConstraintInput != "PreReclustering" && m_recordEcalConstraintInput != "FinalPFO") {
    error() << "CaloConstraintInput must be PreReclustering or FinalPFO" << endmsg;
    return StatusCode::FAILURE;
  }
  const bool preReclustering = m_recordEcalConstraintInput == "PreReclustering";
  if (m_includeHcal && !preReclustering) {
    error() << "IncludeHcalEnergy requires CaloConstraintInput=PreReclustering" << endmsg;
    return StatusCode::FAILURE;
  }
  try {
    const edm4hep::ReconstructedParticleCollection emptyPfos;
    const edm4hep::ClusterCollection emptyHcal;
    breakpoint::collectHcalEnergy(emptyPfos, {}, emptyHcal,
        m_hcalScale, m_hcalStochastic, m_hcalConstant);
  } catch (const std::exception& e) {
    error() << e.what() << endmsg;
    return StatusCode::FAILURE;
  }
  m_recordEcalConstraintPfos = preReclustering ? m_prePfos.objKey() : m_pidPfos.objKey();
  m_recordEcalConstraintClusters = preReclustering ? m_preEcalClusters.objKey() : m_ecalClusters.objKey();
  m_recordChargedEcalEnergyMode = m_caloEnergyMode.value();
  if (m_chargedEcalMeasurement && m_recordChargedEcalEnergyMode == "ElectronPhoton" && m_eloss) {
    error() << "ElectronPhoton requires ElossOn=False" << endmsg;
    return StatusCode::FAILURE;
  }
  if (m_intervalSelectionName != "Manual" && !m_intervals.value().empty()) {
    error() << "BreakpointIntervals is a Manual-only list; clear it for Truth selection" << endmsg;
    return StatusCode::FAILURE;
  }
  if (m_lossStateModeName != "SingleKick7D" || m_intervals.value().size() > 1) {
    error() << "LossStateMode only accepts SingleKick7D (one material kick)."
            << " TruthOverride is a separate switch." << endmsg;
    return StatusCode::FAILURE;
  }
  std::set<DataObjID> outputNames{m_output.fullKey(),
      m_truthRTSOutput.fullKey(),
      m_freeRTSOutput.fullKey(), m_fsrOnlyOutput.fullKey(),
      m_chargedEcalFsrOutput.fullKey(), m_neutralEcalFsrOutput.fullKey()};
  for (const auto& output : m_constraintOutputs) outputNames.insert(output.fullKey());
  if (outputNames.size() != 6 + m_constraintOutputs.size() || outputNames.count(m_input.fullKey())) {
    error() << "Output track collections must differ from each other and the input" << endmsg;
    return StatusCode::FAILURE;
  }
  std::set<int> unique;
  for (int interval : m_intervals.value()) {
    if (interval < 0 || !unique.insert(interval).second) {
      error() << "BreakpointIntervals requires distinct nonnegative indices" << endmsg;
      return StatusCode::FAILURE;
    }
  }
  for (double value : {m_seedScale.value(),
                       m_maxChi2.value(), m_truthEndpointDistance.value()})
    if (!std::isfinite(value) || value <= 0) {
      error() << "SeedScale, MaxChi2PerHit, TruthMaxEndpointDistance"
              << " must be finite and positive" << endmsg;
      return StatusCode::FAILURE;
    }
  if (!std::isfinite(m_chargedEcalStochasticError.value()) ||
      m_chargedEcalStochasticError < 0 ||
      !std::isfinite(m_chargedEcalConstantError.value()) ||
      m_chargedEcalConstantError < 0 ||
      m_chargedEcalStochasticError.value() + m_chargedEcalConstantError.value() <= 0) {
    error() << "Invalid charged ECAL energy-error coefficients" << endmsg;
    return StatusCode::FAILURE;
  }
  if (!std::isfinite(m_neutralThetaWindow.value()) || m_neutralThetaWindow <= 0 ||
      m_neutralThetaWindow >= 3141 ||
      !std::isfinite(m_neutralPhiWindow.value()) || m_neutralPhiWindow <= 0 ||
      m_neutralPhiWindow >= 3141 ||
      !std::isfinite(m_neutralStochasticError.value()) || m_neutralStochasticError < 0 ||
      !std::isfinite(m_neutralConstantError.value()) || m_neutralConstantError < 0 ||
      m_neutralStochasticError.value() + m_neutralConstantError.value() <= 0) {
    error() << "Invalid neutral-loss windows or energy-error coefficients" << endmsg;
    return StatusCode::FAILURE;
  }
  if (!std::isfinite(m_freeLossMax.value()) || m_freeLossMax <= 0 || m_freeLossMax > 5 ||
      m_freeLossMaxCalls < 1 || !std::isfinite(m_freeLossTolerance.value()) || m_freeLossTolerance <= 0) {
    error() << "FreeLossMaxLogLoss must be in (0,5]; FreeLossMaxCallsPerStart and FreeLossTolerance must be positive" << endmsg;
    return StatusCode::FAILURE;
  }
  if (!std::isfinite(m_beamSpotX.value()) || !std::isfinite(m_beamSpotY.value()) ||
      !std::isfinite(m_beamSpotSigmaX.value()) || m_beamSpotSigmaX <= 0 ||
      !std::isfinite(m_beamSpotSigmaY.value()) || m_beamSpotSigmaY <= 0) {
    error() << "BeamSpotX/Y must be finite and BeamSpotSigmaX/Y finite/positive" << endmsg;
    return StatusCode::FAILURE;
  }
  const auto geometry = service<IGeomSvc>("GeomSvc");
  const auto gear = service<IGearSvc>("GearSvc");
  if (!geometry || !gear || !gear->getGearMgr()) return StatusCode::FAILURE;
  const auto field = geometry->lcdd()->field().magneticField(dd4hep::Position(0, 0, 0));
  m_bz = field.z() / dd4hep::tesla;
  if (!std::isfinite(m_bz) || m_bz == 0) return StatusCode::FAILURE;
  // Match the ready CompleteTracks/GSF measurement backend. The separate
  // DDKalTest backend has different layer lookup behavior in this geometry.
  m_system = std::make_unique<breakpoint::BreakpointTrackSystem>(*gear->getGearMgr());
  if (!m_system) return StatusCode::FAILURE;
  m_system->setOption(MarlinTrk::IMarlinTrkSystem::CFG::useQMS, m_ms);
  m_system->setOption(MarlinTrk::IMarlinTrkSystem::CFG::usedEdx, m_eloss);
  m_system->setOption(MarlinTrk::IMarlinTrkSystem::CFG::useSmoothing, false);
  m_system->init();

  m_recordBeamSpotConstraint = m_beamSpotConstraint;
  m_recordBeamSpotSettings = {m_beamSpotX.value(), m_beamSpotY.value(),
                             m_beamSpotSigmaX.value(), m_beamSpotSigmaY.value()};
  m_recordIncludeHcal = m_includeHcal;
  m_recordHcalScale = m_hcalScale;
  m_recordHcalStochastic = m_hcalStochastic;
  m_recordHcalConstant = m_hcalConstant;

  const auto path = std::filesystem::weakly_canonical(std::filesystem::absolute(m_tupleName.value()));
  TDirectory::TContext restoreDirectory;
  std::filesystem::create_directories(path.parent_path());
  // CREATE refuses overwrites, including an already open primary writer.
  m_file.reset(TFile::Open(path.c_str(), "CREATE"));
  if (!m_file || m_file->IsZombie()) return StatusCode::FAILURE;
  m_file->cd();
  m_tree = new TTree("breakpoint", "Selected-interval breakpoint KF diagnostics");
  m_neutralTree = new TTree("neutral_pfos", "Neutral CyberPFOPID and ECAL clusters, once per selected event");
  m_neutralPfoTuple.book(*m_neutralTree);
  m_preEcalTuple.book(*m_neutralTree);
  m_fsrPfoTuple.book(*m_neutralTree,"fsr_photon_",false);
  m_neutralTree->Branch("brems_truth_available",&m_bremsTruthAvailable);
  m_neutralTree->Branch("fsr_truth_available",&m_fsrTruthAvailable);
  for (auto* tree : {m_tree, m_neutralTree}) {
    tree->Branch("production_electron_selection_status", &m_electronSelection.status);
    tree->Branch("production_electron_selection_error", &m_electronSelection.error);
    tree->Branch("production_electron_mc_indices", &m_electronSelection.mcIndices);
    tree->Branch("production_electron_track_indices", &m_electronSelection.trackIndices);
    tree->Branch("production_electron_candidate_counts", &m_electronSelection.candidateCounts);
  }
  m_tree->Branch("production_electron_track_selected", &m_electronTrackSelected);
  for (std::size_t i = 0; i < m_caloStates.size(); ++i)
    m_caloStates[i].book(*m_tree, caloPrefixes[i]);
  m_freeLossPhotonCalo.book(*m_tree,"free_loss_rts_photon_calo_");
  m_ebremOnlyEntrance.book(*m_tree,"bp110_ebrem_only_ebrem_ecal_entry_",true);
  m_ebremAndFsrEntrance.book(*m_tree,"bp110_ebrem_and_fsr_ebrem_ecal_entry_",true);
  m_freeLossTuple.book(*m_tree);
  m_calo.book(*m_tree,m_beamFsrLoss);
  m_ordinaryLikelihood.book(*m_tree, "ordinary_likelihood_");
  m_freeLikelihood.book(*m_tree, "free_loss_likelihood_");
  m_truthLikelihood.book(*m_tree, "truth_override_likelihood_");
  m_freeLossTracks.book(*m_tree, "free_loss_");
  m_tree->Branch("free_loss_neutral_ecal_measurement_status", &m_neutralMeasurementStatus);
  m_tree->Branch("ordinary_charged_ecal_measurement_status", &m_ordinaryChargedStatus);
  m_tree->Branch("ordinary_neutral_ecal_measurement_status", &m_ordinaryNeutralStatus);
  m_tree->Branch("ordinary_ecal_measurement_error", &m_ordinaryEcalError);
  m_tree->Branch("beam_spot_constraint_enabled", &m_recordBeamSpotConstraint);
  m_tree->Branch("beam_spot_x_mm", &m_recordBeamSpotSettings.x);
  m_tree->Branch("beam_spot_y_mm", &m_recordBeamSpotSettings.y);
  m_tree->Branch("beam_spot_sigma_x_mm", &m_recordBeamSpotSettings.sigmaX);
  m_tree->Branch("beam_spot_sigma_y_mm", &m_recordBeamSpotSettings.sigmaY);
  for (int i=0;i<2;++i) {
    const std::string prefix = i == 0 ? "ordinary_beam_spot_" : "free_loss_beam_spot_";
    auto& beam = m_beamMeasurements[i];
    auto branch = [&](const char* name, auto* value) { m_tree->Branch((prefix + name).c_str(), value); };
    branch("applied", &m_beamApplied[i]);
    branch("predicted_drho_mm", &beam.predictedDrho);
    branch("filtered_drho_mm", &beam.filteredDrho);
    branch("smoothed_drho_mm", &beam.smoothedDrho);
    branch("smoothed_affine_drho_mm", &beam.smoothedAffineDrho);
    branch("measurement_variance_mm2", &beam.beamVariance);
    branch("innovation_variance_mm2", &beam.innovationVariance);
    branch("innovation_chi2", &beam.chi2);
    branch("smoothed_chi2", &beam.smoothedChi2);
    branch("boundary_process_chi2", &beam.processChi2);
    branch("boundary_covariance_closure", &beam.covarianceClosure);
  }
  m_tree->Branch("collected_neutral_ecal_status", &m_collectedNeutralStatus);
  m_tree->Branch("collected_neutral_ecal_error", &m_collectedNeutralError);
  m_tree->Branch("collected_neutral_ecal_cluster_count", &m_collectedNeutralCount);
  m_tree->Branch("collected_neutral_ecal_cluster_indices", &m_collectedNeutral.clusterIndices);
  m_tree->Branch("collected_neutral_ecal_cluster_energy", &m_collectedNeutral.clusterEnergies);
  m_tree->Branch("collected_neutral_ecal_cluster_energy_error", &m_collectedNeutral.clusterEnergyErrors);
  m_tree->Branch("collected_neutral_ecal_energy", &m_collectedNeutral.energy);
  m_tree->Branch("collected_neutral_ecal_energy_error", &m_collectedNeutral.sigmaEnergy);
  m_tree->Branch("free_loss_charged_ecal_measurement_status", &m_chargedEcalMeasurementStatus);
  m_tree->Branch("free_loss_charged_ecal_cluster_count", &m_chargedEcalMeasurementClusterCount);
  m_tree->Branch("free_loss_charged_ecal_energy", &m_chargedEcalMeasurementEnergy);
  m_tree->Branch("free_loss_charged_ecal_energy_error", &m_chargedEcalMeasurementError);
  m_tree->Branch("charged_ecal_input_energy", &m_chargedEcalMeasurementEnergy);
  m_tree->Branch("ecal_c0_status", &m_c0.status);
  m_tree->Branch("ecal_c0_group", &m_c0.group);
  m_tree->Branch("ecal_c0_assigned_energy", &m_c0.assigned);
  m_tree->Branch("ecal_c0_local_energy", &m_c0.local);
  m_tree->Branch("ecal_c0_early_hcal_energy", &m_c0.earlyHcal);
  m_tree->Branch("ecal_c0_mixed_weight", &m_c0.mixedWeight);
  const auto inputLeaf = "ecal_c0_inputs[" + std::to_string(m_c0.inputs.size()) + "]/D";
  m_tree->Branch("ecal_c0_inputs", m_c0.inputs.data(), inputLeaf.c_str());
  m_tree->Branch("ecal_c0_energy", &m_c0.energy);
  m_tree->Branch("ecal_c0_nominal_energy_error", &m_c0.nominalSigma);
  m_tree->Branch("ecal_c0_energy_error", &m_c0.sigma);
  m_tree->Branch("include_hcal_energy", &m_recordIncludeHcal);
  m_tree->Branch("hcal_energy_scale", &m_recordHcalScale);
  m_tree->Branch("hcal_stochastic_error", &m_recordHcalStochastic);
  m_tree->Branch("hcal_constant_error", &m_recordHcalConstant);
  m_tree->Branch("charged_calo_pfo_indices", &m_chargedPfoIndices);
  m_tree->Branch("collected_neutral_calo_pfo_indices", &m_collectedNeutral.pfoIndices);
  m_tree->Branch("charged_calo_energy", &m_chargedCaloEnergy);
  m_tree->Branch("charged_calo_energy_error", &m_chargedCaloError);
  m_tree->Branch("collected_neutral_calo_energy", &m_neutralCaloEnergy);
  m_tree->Branch("collected_neutral_calo_energy_error", &m_neutralCaloError);
  auto bookHcal = [&](const std::string& prefix, breakpoint::HcalEnergyCandidate& h) {
    m_tree->Branch((prefix+"energy").c_str(), &h.energy);
    m_tree->Branch((prefix+"energy_error").c_str(), &h.sigma);
    m_tree->Branch((prefix+"cluster_indices").c_str(), &h.clusterIndices);
    m_tree->Branch((prefix+"cluster_raw_energy").c_str(), &h.rawEnergies);
    m_tree->Branch((prefix+"cluster_energy").c_str(), &h.energies);
    m_tree->Branch((prefix+"cluster_energy_error").c_str(), &h.errors);
  };
  bookHcal("charged_hcal_", m_chargedHcal);
  bookHcal("collected_neutral_hcal_", m_neutralHcal);
  m_tree->Branch("ecal_constraint_input", &m_recordEcalConstraintInput);
  m_tree->Branch("charged_ecal_effective_energy_mode", &m_recordChargedEcalEffectiveMode);
  m_tree->Branch("ecal_constraint_input_pfos", &m_recordEcalConstraintPfos);
  m_tree->Branch("ecal_constraint_input_clusters", &m_recordEcalConstraintClusters);
  m_tree->Branch("charged_ecal_energy_mode", &m_recordChargedEcalEnergyMode);
  m_tree->Branch("charged_ecal_source_cluster_indices", &m_chargedEcalClusterIndices);
  m_tree->Branch("charged_ecal_selection_error", &m_chargedEcalSelectionError);
  m_tree->Branch("event_index", &m_event);
  m_tree->Branch("input_track_index", &m_trackIndex);
  m_tree->Branch("status", &m_fitStatus);
  m_tree->Branch("hit_count", &m_hitCount);
  m_trackRecoTuple.book(*m_tree);
  m_tree->Branch("kf_pt", &m_kfPt);
  m_tree->Branch("kf_pt_error", &m_kfPtError);
  m_tree->Branch("breakpoint_pt", &m_fitPt);
  m_tree->Branch("breakpoint_pt_error", &m_fitPtError);
  m_tree->Branch("filter_chi2", &m_fitChi2);
  m_tree->Branch("reference_kf_pt", &m_referencePt);
  m_tree->Branch("reference_kf_pt_error", &m_referencePtError);
  m_tree->Branch("seed_hit_selection", &m_seedSelectionName);
  m_tree->Branch("seed_hit_indices", &m_seedHitIndices);
  m_tree->Branch("rts_pt", &m_fitPt);
  m_tree->Branch("rts_pt_error", &m_fitPtError);
  m_tree->Branch("rts_ip_parameters", &m_rtsIPParameters);
  m_tree->Branch("rts_ip_covariance", &m_rtsIPCovariance);
  m_tree->Branch("forward_chi2", &m_fitChi2);
  m_tree->Branch("smoothed_chi2", &m_smoothedTotalChi2);
  m_tree->Branch("smoothed_chi2_status", &m_smoothedChi2Status);
  m_tree->Branch("smoothed_chi2_error", &m_smoothedChi2Error);
  m_tree->Branch("forward_local_chi2", &m_localChi2);
  m_tree->Branch("smoothed_local_chi2", &m_smoothedChi2);
  m_tree->Branch("smoothed_measurement_chi2", &m_smoothedMeasurementChi2);
  m_tree->Branch("smoothed_process_chi2", &m_smoothedProcessChi2);
  m_tree->Branch("smoothed_native_measurement_chi2", &m_smoothedNativeChi2);
  m_tree->Branch("smoothed_seed_chi2", &m_smoothedSeedChi2);
  m_tree->Branch("kick_solver", &m_kickSolverName);
  m_tree->Branch("truth_override_rts_kick_s_mm", &m_truthKickSMm);
  m_tree->Branch("loss_state_mode", &m_lossStateModeName);
  m_tree->Branch("interval_selection_mode", &m_intervalSelectionName);
  m_truthOwnership.book(*m_tree);
  m_tree->Branch("interval_selection_status", &m_intervalSelectionStatus);
  m_tree->Branch("interval_selection_error", &m_intervalSelectionError);
  m_tree->Branch("selected_breakpoint_interval", &m_selectedIntervals);
  m_tree->Branch("interval_selection_truth_ebrem_loss", &m_intervalTruthLoss);
  m_tree->Branch("interval_selection_truth_retained_fraction", &m_intervalTruthZ);
  m_tree->Branch("interval_selection_truth_g4_track_id", &m_intervalTruthTrack);
  m_tree->Branch("interval_selection_truth_max_endpoint_distance", &m_intervalTruthDistance);
  m_tree->Branch("truth_override_status", &m_truthOverrideStatus);
  m_tree->Branch("truth_override_result_status", &m_truthResultCode);
  m_tree->Branch("truth_override_loss_treatment", &m_truthLossTreatment);
  m_tree->Branch("truth_override_rts_fitted_log_loss", &m_truthRTSLoss);
  m_tree->Branch("truth_override_rts_fitted_log_loss_variance", &m_truthRTSLossVariance);
  m_tree->Branch("truth_override_rts_pt", &m_truthRTSPt);
  m_tree->Branch("truth_override_rts_pt_error", &m_truthRTSPtError);
  m_tree->Branch("truth_override_forward_chi2", &m_truthForwardChi2);
  m_tree->Branch("truth_override_smoothed_chi2", &m_truthSmoothedChi2);
  m_tree->Branch("truth_override_smoothed_chi2_status", &m_truthSmoothedStatus);
  m_tree->Branch("truth_override_smoothed_chi2_error", &m_truthSmoothedError);
  m_tree->Branch("truth_override_forward_local_chi2", &m_truthForwardLocal);
  m_tree->Branch("truth_override_smoothed_local_chi2", &m_truthSmoothedLocal);
  m_tree->Branch("truth_override_smoothed_measurement_chi2", &m_truthSmoothedMeasurement);
  m_tree->Branch("truth_override_smoothed_process_chi2", &m_truthSmoothedProcess);
  m_tree->Branch("truth_override_smoothed_native_measurement_chi2", &m_truthSmoothedNative);
  m_tree->Branch("truth_override_smoothed_seed_chi2", &m_truthSmoothedSeed);
  m_tree->Branch("truth_override_rts_ip_parameters", &m_truthRTSParameters);
  m_tree->Branch("truth_override_rts_ip_covariance", &m_truthRTSCovariance);
  m_tree->Branch("truth_override_error", &m_truthOverrideError);
  m_tree->Branch("truth_override_g4_track_id", &m_truthG4Track);
  m_tree->Branch("truth_override_max_endpoint_distance", &m_truthMaxDistance);
  m_tree->Branch("truth_override_interval", &m_truthIntervals);
  m_tree->Branch("truth_override_retained_fraction", &m_truthZ);
  m_tree->Branch("truth_override_log_loss", &m_truthB);
  m_tree->Branch("truth_override_momentum_before", &m_truthMomentumBefore);
  m_tree->Branch("truth_override_ebrem_loss", &m_truthEbremLoss);
  m_tree->Branch("truth_override_tx0", &m_truthTX0);
  m_tree->Branch("truth_override_first_step", &m_truthFirstStep);
  m_tree->Branch("truth_override_last_step", &m_truthLastStep);
  m_tree->Branch("truth_override_start_fraction", &m_truthStartFraction);
  m_tree->Branch("truth_override_end_fraction", &m_truthEndFraction);
  m_tree->Branch("hit_cell_id", &m_hitCell);
  m_tree->Branch("hit_r_mm", &m_hitR);
  m_tree->Branch("hit_z_mm", &m_hitZ);
  m_tree->Branch("local_chi2", &m_localChi2);
  m_tree->Branch("filtered_kappa", &m_filteredKappa);
  m_tree->Branch("smoothed_kappa", &m_smoothedKappa);
  m_tree->Branch("filtered_kappa_variance", &m_filteredVariance);
  m_tree->Branch("smoothed_kappa_variance", &m_smoothedVariance);
  info() << "Outward KF + RTS"
         << "; interval selection=" << m_intervalSelectionName
         << "; seed=" << m_seedSelectionName
         << "; Bz=" << m_bz << endmsg;
  return StatusCode::SUCCESS;
}

StatusCode RecBreakpoint::execute() {
  ++m_event;
  auto* output = m_output.createAndPut();
  auto* freeRTSOutput = m_freeRTSOutput.createAndPut();
  auto* fsrOnlyOutput = m_fsrOnlyOutput.createAndPut();
  auto* chargedEcalFsrOutput = m_chargedEcalFsrOutput.createAndPut();
  auto* neutralEcalFsrOutput = m_neutralEcalFsrOutput.createAndPut();
  std::array<edm4hep::TrackCollection*, 6> constraintOutputs{};
  for (std::size_t i=0; i<constraintOutputs.size(); ++i)
    constraintOutputs[i] = m_constraintOutputs[i].createAndPut();
  auto* freeResultStatuses = m_freeResultStatus.createAndPut();
  auto* freeRTSIndices = m_freeRTSIndex.createAndPut();
  auto* truthRTSOutput = m_truthRTSOutput.createAndPut();
  auto* truthResultStatuses = m_truthResultStatus.createAndPut();
  auto* truthRTSIndices = m_truthRTSIndex.createAndPut();
  auto* statuses = m_status.createAndPut();
  auto* outputIndices = m_outputIndex.createAndPut();
  const auto* tracks = m_input.get();
  const bool selected = m_selected.value().empty() ||
      std::find(m_selected.value().begin(), m_selected.value().end(), m_event) != m_selected.value().end();
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const edm4hep::MCRecoTrackParticleAssociationCollection emptyAssociations;
  const edm4hep::MCRecoTrackParticleAssociationCollection* trackTruthAssociations=nullptr;
  if (selected) {
    try { trackTruthAssociations=m_trackTruthAssociations.get(); } catch (const std::exception&) {}
  }
  m_electronSelection = {};
  if (selected && m_selectTruthElectrons) {
    try {
      const auto* particles = m_mcParticles.get();
      if (!particles || !trackTruthAssociations) throw std::runtime_error("Production-electron selection requires MCParticle and track associations");
      m_electronSelection = breakpoint::TruthElectronSelector{}.select(
          *particles, *tracks, *trackTruthAssociations);
    } catch (const std::exception& failure) {
      m_electronSelection.status = -4;
      m_electronSelection.error = failure.what();
    }
    if (m_electronSelection.status != 1)
      warning() << "Production electron selection event=" << m_event
                << " status=" << m_electronSelection.status << ": "
                << m_electronSelection.error << endmsg;
    if (m_verbose) info() << "Production electron selection event=" << m_event
        << " input tracks(e-,e+)=" << m_electronSelection.trackIndices[0] << ','
        << m_electronSelection.trackIndices[1] << endmsg;
  }
  const auto* pidPfos = selected ? m_pidPfos.get() : nullptr;
  const auto* ecalClusters = selected ? m_ecalClusters.get() : nullptr;
  const auto* constraintPfos = pidPfos;
  const auto* constraintClusters = ecalClusters;
  const bool useC0 = selected && m_c0Calibration && m_chargedEcalMeasurement && !m_includeHcal &&
      !m_neutralEcalMeasurement && m_recordEcalConstraintInput == "PreReclustering" &&
      m_recordChargedEcalEnergyMode == "ElectronPhoton";
  const edm4hep::CalorimeterHitCollection *barrelDigi = nullptr, *endcapDigi = nullptr;
  if (useC0) {
    // Older REC files can lack one or both digitized collections.
    try { barrelDigi = m_barrelDigi.get(); } catch (const std::exception&) {}
    try { endcapDigi = m_endcapDigi.get(); } catch (const std::exception&) {}
  }
  const edm4hep::ReconstructedParticleCollection* prePfos = nullptr;
  const edm4hep::ClusterCollection* preClusters = nullptr;
  const edm4hep::ClusterCollection* preHcal = nullptr;
  if (useC0 || (selected && m_includeHcal)) {
    try { preHcal = m_preHcalClusters.get(); } catch (const std::exception&) {}
    if (m_includeHcal && !preHcal) {
      error() << "IncludeHcalEnergy requires HcalClusterPreReclustering" << endmsg;
      return StatusCode::FAILURE;
    }
  }
  if (selected) {
    try { prePfos = m_prePfos.get(); } catch (const std::exception&) {}
    try { preClusters = m_preEcalClusters.get(); } catch (const std::exception&) {}
    try {
      m_preEcalTuple.assign(*tracks, prePfos, preClusters);
    } catch (const std::exception& exception) {
      error() << exception.what() << endmsg;
      return StatusCode::FAILURE;
    }
  }
  if (selected && m_recordEcalConstraintInput == "PreReclustering") {
    constraintPfos = prePfos;
    constraintClusters = preClusters;
    if (!constraintPfos || !constraintClusters) {
      error() << "PreReclustering input unavailable: regenerate rec files with the PFA snapshot exporter"
              << " or explicitly select CaloConstraintInput=FinalPFO." << endmsg;
      return StatusCode::FAILURE;
    }
  }
  if (selected) {
    const gsftruth::G4BremsPhotonCollection* brems=nullptr;
    const gsftruth::G4BremsPhotonStepCollection* bremsSteps=nullptr;
    try { brems=m_bremsPhotons.get(); bremsSteps=m_bremsPhotonSteps.get(); } catch (const std::exception&) {}
    const gsftruth::G4BremsPhotonCollection* fsr=nullptr;
    const gsftruth::G4BremsPhotonStepCollection* fsrSteps=nullptr;
    const gsftruth::GeneratorPhotonLinkCollection* origins=nullptr;
    try { fsr=m_fsrPhotons.get(); fsrSteps=m_fsrSteps.get(); origins=m_fsrOrigins.get(); } catch (...) {}
    m_fsrTruthAvailable=fsr && fsrSteps && origins;
    const gsftruth::G4BremsPhotonCollection emptyPhotons;
    const gsftruth::G4BremsPhotonStepCollection emptySteps;
    m_bremsTruthAvailable=brems && bremsSteps;
    m_neutralPfoTuple.assign(m_event,*pidPfos,*ecalClusters,
        m_bremsTruthAvailable ? *brems : emptyPhotons,
        m_bremsTruthAvailable ? *bremsSteps : emptySteps);
    m_fsrPfoTuple.assign(m_event,*pidPfos,*ecalClusters,
        fsr ? *fsr : emptyPhotons,fsrSteps ? *fsrSteps : emptySteps);
    m_fsrPfoTuple.assignOrigins(origins);
    if (m_neutralTree->Fill() < 0) return StatusCode::FAILURE;
  }
  breakpoint::KalmanAdapter adapter(m_system.get(), m_bz, m_maxChi2,
      breakpoint::parseSeedHitSelection(m_seedHitSelection.value()));
  breakpoint::FitSettings settings;
  settings.intervals = m_intervals.value();
  settings.seedScale = m_seedScale;
  settings.captureGaussianModel = true; // passive score for ordinary and truth RTS
  settings.chargedEcalEnergyMode = breakpoint::parseChargedEnergyMode(m_recordChargedEcalEnergyMode);
  const breakpoint::FreeLossSettings freeLossControls{m_freeLossMax.value(),
      static_cast<unsigned>(m_freeLossMaxCalls.value()), m_freeLossTolerance.value(),
      m_kickSolverName};
  const bool searchLocation = m_kickSolverName != "FixedSite";
  const std::array<bool,3> constraintEnabled{{m_beamSpotConstraint.value(),
      m_chargedEcalMeasurement.value(), m_neutralEcalMeasurement.value()}};
  const int finalMaterialStage = m_neutralEcalMeasurement ? NeutralStage :
      m_chargedEcalMeasurement ? ChargedStage : m_beamSpotConstraint ? BeamStage : -1;
  const bool solveTrackerOnly = m_freeLossFit && finalMaterialStage == -1;
  const bool needTruthData = selected && (m_intervalSelectionName == "Truth" ||
      (m_enableTruthOverride && (searchLocation || !settings.intervals.empty())));
  TruthBHLossEventData truthReader; // event-local maps, released after this event
  bool truthPrepared = false;
  std::string truthEventError;
  const gsftruth::G4MaterialStepCollection* truthSteps = nullptr;
  const gsftruth::SimTrackerHitG4StepLinkCollection* truthLinks = nullptr;
  if (selected) {
    try { truthSteps = m_truthSteps.get(); truthLinks = m_truthLinks.get(); }
    catch (const std::exception& error) { truthEventError = error.what(); }
  }
  if (needTruthData) {
    try {
      std::vector<const edm4hep::MCRecoTrackerAssociationCollection*> associations;
      auto addAvailable = [&associations](auto& handle) {
        try { if (const auto* collection = handle.get()) associations.push_back(collection); }
        catch (...) {} // An unused detector may be absent; actual track matches stay strict.
      };
      addAvailable(m_vxdAssociations); addAvailable(m_itkbAssociations);
      addAvailable(m_itkeAssociations); addAvailable(m_tpcAssociations);
      addAvailable(m_otkbAssociations); addAvailable(m_otkeAssociations);
      const gsftruth::G4MaterialStepSpanCollection* spans=nullptr;
      try { spans=m_truthSpans.get(); } catch (...) {} // Legacy full-step files have no spans.
      truthPrepared = truthReader.prepare(truthSteps, truthLinks,
                                         associations, truthEventError,spans);
    } catch (const std::exception& error) { truthEventError = error.what(); }
    catch (...) { truthEventError = "Cannot retrieve embedded truth collections"; }
  }
  // The local crystal window is shared by the selected tracks. Obtain their
  // centroids first, so ownership cannot depend on the order of the refits.
  struct CaloInput {
    breakpoint::ChargedEnergyCandidate charged;
    breakpoint::NeutralLossCandidate neutral;
    std::string chargedError, neutralError;
    breakpoint::EcalC0 c0;
  };
  std::vector<CaloInput> inputs(selected ? tracks->size() : 0);
  std::vector<breakpoint::C0Shower> showers;
  for (std::size_t i = 0; i < inputs.size(); ++i) {
    auto& input = inputs[i];
    const auto track = (*tracks)[i];
    if (m_chargedEcalMeasurement) {
      try {
        input.charged = breakpoint::collectChargedEnergy(track, *constraintPfos, *constraintClusters,
                                                         m_chargedEcalStochasticError.value(),
                                                         m_chargedEcalConstantError.value());
      } catch (const std::exception& e) {
        input.charged.status = -1;
        input.chargedError = e.what();
      }
    } else
      input.charged.status = 0;
    try {
      input.neutral = breakpoint::collectNeutralLoss(
          track, *constraintPfos, *constraintClusters, m_neutralThetaWindow.value() * 1.e-3,
          m_neutralPhiWindow.value() * 1.e-3, m_neutralStochasticError.value(),
          m_neutralConstantError.value());
    } catch (const std::exception& e) {
      input.neutralError = e.what();
      input.neutral.energy = input.neutral.sigmaEnergy = nan;
    }
    if (useC0 && (!m_selectTruthElectrons || m_electronSelection.accepts(i)))
      showers.push_back({track, input.charged, input.neutral, input.c0});
  }
  if (!showers.empty())
    breakpoint::calibrateEcalC0(showers, barrelDigi, endcapDigi, *constraintPfos, *constraintClusters,
                                preHcal);
  m_trackIndex = -1;
  for (const auto& track : *tracks) {
    ++m_trackIndex;
    if (!selected) {
      statuses->push_back(0);
      outputIndices->push_back(-1);
      truthResultStatuses->push_back(0); truthRTSIndices->push_back(-1);
      freeResultStatuses->push_back(0); freeRTSIndices->push_back(-1);
      continue;
    }
    m_trackRecoTuple.assign(track, trackTruthAssociations ? *trackTruthAssociations : emptyAssociations, *pidPfos, *ecalClusters,
                            truthSteps, truthLinks);
    m_electronTrackSelected = !m_selectTruthElectrons ? 0 :
        (m_electronSelection.accepts(m_trackIndex) ? 1 : -1);
    auto& input = inputs[m_trackIndex];
    m_c0 = input.c0;
    m_chargedEcalMeasurementStatus = input.charged.status;
    m_chargedEcalMeasurementEnergy = input.charged.status == 2 ? input.charged.energy : nan;
    m_chargedEcalMeasurementError = input.charged.status == 2 ? input.charged.sigma : nan;
    // A PFO without a usable charged ECAL cluster is not an observation.
    m_chargedPfoIndices.clear();
    if (input.charged.status == 2) m_chargedPfoIndices = std::move(input.charged.pfoIndices);
    m_chargedEcalClusterIndices = std::move(input.charged.clusterIndices);
    m_chargedEcalMeasurementClusterCount = m_chargedEcalClusterIndices.size();
    m_chargedEcalSelectionError = std::move(input.chargedError);
    m_chargedHcal = {};
    m_neutralHcal = {};
    m_recordChargedEcalEffectiveMode.clear();
    m_collectedNeutral = std::move(input.neutral);
    m_collectedNeutralError = std::move(input.neutralError);
    m_collectedNeutralCount = m_collectedNeutral.clusterIndices.size();
    m_collectedNeutralStatus =
        !m_collectedNeutralError.empty()
            ? -1
            : (!m_collectedNeutral.hasReference ? 0 : (m_collectedNeutralCount ? 2 : 1));
    m_chargedCaloEnergy = m_chargedEcalMeasurementEnergy;
    m_chargedCaloError = m_chargedEcalMeasurementError;
    m_neutralCaloEnergy = m_collectedNeutral.energy;
    m_neutralCaloError = m_collectedNeutral.sigmaEnergy;
    if (m_includeHcal) {
      try {
        m_chargedHcal = breakpoint::collectHcalEnergy(*constraintPfos,
            m_chargedPfoIndices, *preHcal, m_hcalScale, m_hcalStochastic, m_hcalConstant);
        m_neutralHcal = breakpoint::collectHcalEnergy(*constraintPfos,
            m_collectedNeutral.pfoIndices, *preHcal, m_hcalScale, m_hcalStochastic,
            m_hcalConstant, m_chargedHcal.clusterIndices);
        m_chargedCaloEnergy += m_chargedHcal.energy;
        m_neutralCaloEnergy += m_neutralHcal.energy;
        // Preserve exact ECAL-only arithmetic when the associated HCAL is empty.
        if (m_chargedHcal.energy > 0) m_chargedCaloError = std::hypot(m_chargedCaloError, m_chargedHcal.sigma);
        if (m_neutralHcal.energy > 0) m_neutralCaloError = std::hypot(m_neutralCaloError, m_neutralHcal.sigma);
      } catch (const std::exception& e) {
        error() << "HCAL observation: " << e.what() << endmsg;
        return StatusCode::FAILURE;
      }
    }
    // A successful C0 replaces the whole 110 observation for all four hypotheses.
    // Keep the native component energies for the tuple and for separate 111 fits.
    const bool calibrated = m_c0.status == breakpoint::EcalC0::Applied;
    const auto energyMeasurement = calibrated ? std::make_pair(m_c0.energy, m_c0.sigma)
                                              : std::make_pair(m_chargedCaloEnergy, m_chargedCaloError);
    const bool useNeutral = !calibrated && m_collectedNeutralStatus == 2;
    if (m_verbose) info() << std::setprecision(17) << "Calorimeter observation track=" << m_trackIndex
        << " c0Status=" << m_c0.status << " group=" << m_c0.group << " local=" << m_c0.local
        << " earlyHCAL=" << m_c0.earlyHcal << " C0=" << m_c0.energy << " sigma=" << m_c0.sigma
        << " HCALenabled=" << m_includeHcal << " chargedECAL=" << m_chargedEcalMeasurementEnergy
        << " chargedHCAL=" << m_chargedHcal.energy << " chargedTotal=" << m_chargedCaloEnergy
        << " chargedSigma=" << m_chargedCaloError << " neutralECAL=" << m_collectedNeutral.energy
        << " neutralHCAL=" << m_neutralHcal.energy << " neutralTotal=" << m_neutralCaloEnergy
        << " neutralSigma=" << m_neutralCaloError << endmsg;
    int truthRTSIndex = -1;
    m_freeLossTuple.reset(solveTrackerOnly, freeLossControls);
    m_calo.reset(m_freeLossFit ? finalMaterialStage : -1,freeLossControls);
    m_ordinaryLikelihood.reset();
    m_freeLikelihood.reset();
    m_truthLikelihood.reset();
    m_freeLossTracks.reset();
    m_neutralMeasurementStatus = 0;
    m_ordinaryChargedStatus = m_ordinaryNeutralStatus = 0;
    m_ordinaryEcalError.clear();
    m_beamApplied.fill(false);
    for (auto& measurement : m_beamMeasurements) measurement = breakpoint::BeamSpotMeasurement{};
    for (auto& calo : m_caloStates) calo.reset();
    m_freeLossPhotonCalo.reset();
    m_ebremOnlyEntrance.reset();
    m_ebremAndFsrEntrance.reset();
    m_caloStates[InputKF].assignFromTrack(track, m_bz, 2);
    m_rtsIPParameters.clear(); m_rtsIPCovariance.clear();
    m_truthLossTreatment = m_enableTruthOverride ? "FixedPhysicalLoss" : "";
    m_truthResultCode = 0;
    m_truthRTSPt = m_truthRTSPtError = nan;
    m_truthForwardChi2 = m_truthSmoothedChi2 = nan;
    m_truthSmoothedStatus = 0; m_truthSmoothedError.clear();
    m_truthForwardLocal.clear(); m_truthSmoothedLocal.clear();
    m_truthSmoothedMeasurement.clear(); m_truthSmoothedProcess.clear(); m_truthSmoothedNative.clear();
    m_truthSmoothedSeed = nan;
    m_truthRTSParameters.clear(); m_truthRTSCovariance.clear();
    m_truthKickSMm = nan;
    m_truthRTSLoss.clear(); m_truthRTSLossVariance.clear();
    m_fitStatus = -1;
    m_ordinaryIndex = -1;
    settings.intervals = m_intervals.value(); // never reuse the previous track's truth-selected list
    m_intervalSelectionStatus = 0; m_intervalSelectionError.clear();
    m_selectedIntervals.clear(); m_intervalTruthLoss.clear(); m_intervalTruthZ.clear();
    m_intervalTruthTrack = -1; m_intervalTruthDistance = nan;
    m_truthOwnership.reset();
    m_truthOverrideStatus = 0; m_truthG4Track = -1; m_truthMaxDistance = nan;
    m_truthOverrideError.clear(); m_truthIntervals.clear(); m_truthZ.clear(); m_truthB.clear();
    m_truthMomentumBefore.clear(); m_truthEbremLoss.clear(); m_truthTX0.clear();
    m_truthFirstStep.clear(); m_truthLastStep.clear();
    m_truthStartFraction.clear(); m_truthEndFraction.clear();
    m_seedHitIndices.clear();
    m_kfPt = m_kfPtError = m_fitPt = m_fitPtError = m_fitChi2 = nan;
    m_referencePt = m_referencePtError = nan;
    m_smoothedTotalChi2 = m_smoothedSeedChi2 = nan;
    m_smoothedChi2Status=0;
    m_smoothedChi2Error.clear();
    m_smoothedChi2.clear();m_smoothedMeasurementChi2.clear();m_smoothedProcessChi2.clear();m_smoothedNativeChi2.clear();
    m_hitCount = 0;
    m_hitCell.clear(); m_hitR.clear(); m_hitZ.clear(); m_localChi2.clear();
    m_filteredKappa.clear(); m_smoothedKappa.clear();
    m_filteredVariance.clear(); m_smoothedVariance.clear();
    for (const auto& state : track.getTrackStates())
      if (state.location == 1 && state.omega != 0) {
        m_kfPt = std::abs(m_bz * 2.99792458e-4 / state.omega);
        m_kfPtError = breakpoint::transverseMomentumError(state, m_bz);
      }
    auto finishRow = [&]() {
      statuses->push_back(m_fitStatus);
      outputIndices->push_back(m_ordinaryIndex);
      truthResultStatuses->push_back(m_truthResultCode);
      truthRTSIndices->push_back(truthRTSIndex);
      freeResultStatuses->push_back(m_freeLossTracks.status());
      freeRTSIndices->push_back(m_freeLossTracks.rtsIndex());
      m_calo.prepareScores();
      return m_tree->Fill() >= 0;
    };
    if (m_electronTrackSelected == -1) {
      m_fitStatus = 0;
      if (!finishRow()) return StatusCode::FAILURE;
      continue;
    }
    try {
      std::vector<edm4hep::TrackerHit> hits;
      for (auto hit : track.getTrackerHits()) hits.push_back(hit);
      // First working version: outward barrel ordering, with explicit indices
      // and positions saved so an interval cannot be confused with a layer ID.
      std::stable_sort(hits.begin(), hits.end(), [](auto a, auto b) {
        auto pa = a.getPosition(), pb = b.getPosition();
        return pa.x * pa.x + pa.y * pa.y < pb.x * pb.x + pb.y * pb.y;
      });
      breakpoint::BreakpointFitter fitter(adapter, hits);
      m_hitCount = hits.size();
      for (auto hit : hits) {
        auto p = hit.getPosition();
        m_hitCell.push_back(hit.getCellID());
        m_hitR.push_back(std::hypot(p.x, p.y));
        m_hitZ.push_back(p.z);
      }
      // One association-driven truth match can serve interval selection and the
      // optional truth-centered fit. Ordinary fitting is independent of both.
      TruthBreakpointMatch ownedMatch;
      auto& match = ownedMatch.hooks;
      bool matchedTruth = false;
      std::string matchError;
      auto matchTruth = [&]() {
        if (!matchedTruth) {
          try {
            if (!m_truthNavigator) {
              m_truthNavigator = std::make_unique<TGeoNavigator>(&dd4hep::Detector::getInstance().manager());
              m_truthNavigator->BuildCache();
              m_truthNavigator->GetCache()->BuildInfoBranch();
            }
            matchedTruth = truthReader.matchBreakpoints(hits, m_truthEndpointDistance,
                *m_truthNavigator, ownedMatch, matchError);
          } catch (const std::exception& error) {
            matchError = error.what();
          }
          if (matchedTruth) m_truthOwnership.assign(ownedMatch);
          else m_truthOwnership.status = -1;
        }
        return matchedTruth;
      };
      auto largestOwnedBreakpoint = [&]() {
        const TruthBreakpointLoss* largest = nullptr;
        for (const auto& loss : ownedMatch.breakpoints)
          if (loss.ebremLoss>0 && (!largest || loss.ebremLoss>largest->ebremLoss)) largest=&loss;
        return largest;
      };
      auto referenceObservations = [&]() {
        auto observations=settings;
        if (m_beamSpotConstraint) observations.beamSpot=m_recordBeamSpotSettings;
        if (m_chargedEcalMeasurement && m_chargedEcalMeasurementStatus==2)
          observations.chargedEcalEnergy = energyMeasurement;
        if (useNeutral)
          observations.neutralEcalEnergy=std::make_pair(m_neutralCaloEnergy,m_neutralCaloError);
        observations.delayedNeutral=m_delayedNeutralExperiment;
        return observations;
      };
      using OptionalFit = std::optional<breakpoint::FitResult>;
      auto& calo=m_calo;
      auto runCaloReferences = [&]() {
      OptionalFit ordinary110;
      // This reference must survive truth-location and breakpoint-fit failures.
      try {
        ordinary110=calo.null110.run(fitter,referenceObservations(),m_bz);
        if (m_verbose) {
          std::ostringstream dump;
          dump << std::setprecision(17) << "Null110 mode=primary event=" << m_event << " track=" << m_trackIndex;
          for (std::size_t i=0;i<calo.null110.fitStatus.size();++i)
            dump << " mask=" << calo.null110.actualMask[i]
                 << " status=" << calo.null110.fitStatus[i]
                 << " dimensions=" << calo.null110.measurementDimensions[i]
                 << " nll2=" << calo.null110.nll2[i]
                 << " pt=" << calo.null110.pt[i]
                 << " error=" << calo.null110.error[i];
          dump << " ip=[";
          for (double value : calo.null110.ipParameters) dump << value << ' ';
          dump << "] covariance=[";
          for (double value : calo.null110.ipCovariance) dump << value << ' ';
          dump << ']';
          info() << dump.str() << endmsg;
        }
      } catch (const std::exception& failure) {
        calo.null110.status=-1;
        calo.null110.error={failure.what()};
        warning() << "Null110 reference failed; ordinary endpoints unchanged: " << failure.what() << endmsg;
      }
      // H_F must not inherit a material candidate or depend on truth-hook success.
      if (m_beamFsrLoss) {
        try {
          auto variant=referenceObservations();
          if (!variant.beamSpot || !variant.chargedEcalEnergy)
            throw std::runtime_error("FSR-only110 requires beam and charged ECAL observations");
          variant.intervals.clear();
          variant.beamSpotFsrLoss=true;variant.delayedNeutral=false;
          variant.resolvedEcalSum=variant.chargedEcalEnergyMode==breakpoint::ChargedEnergyMode::ElectronPhoton
              && variant.neutralEcalEnergy.has_value();
          calo.fsrOnlyResolvedSum=breakpoint::combineResolvedEcalMeasurements(variant,true);
          variant.resolvedEcalSum=false;variant.neutralEcalEnergy.reset();
          variant.chargedEcalEnergyMode=breakpoint::ChargedEnergyMode::ElectronOnly;
          calo.fsrOnlyEnergy=variant.chargedEcalEnergy->first;
          calo.fsrOnlyError=variant.chargedEcalEnergy->second;
          auto fit=fitter.fit(variant);
          if (!fit.beamFsr || fit.breakpoint)
            throw std::runtime_error("FSR-only110 requires a 5D fit without material breakpoints");
          calo.fsrOnly110.assign(*fit.beamFsr,3);
          assignFsrMaterial(calo.fsrOnly110, fit);
          calo.fsrOnlyDimensions=fit.beamFsr->likelihood.measurementDimensions;
          breakpoint::CaloStateTuple caloState;
          calo.fsrOnly110.rtsIndex=publishTrack(*fsrOnlyOutput,fit,hits,m_bz,adapter,caloState);
          if (m_verbose) {
            info()<<std::setprecision(17)<<"FsrOnly110 mode=primary event="<<m_event<<" track="<<m_trackIndex
                  <<" energy="<<calo.fsrOnly110.energy<<" variance="<<calo.fsrOnly110.variance
                  <<" observed="<<calo.fsrOnlyEnergy<<" error="<<calo.fsrOnlyError
                  <<" resolvedSum="<<calo.fsrOnlyResolvedSum<<" boundary="<<calo.fsrOnly110.active
                  <<" closure="<<calo.fsrOnly110.closure<<" nll2="<<calo.fsrOnly110.nll2<<endmsg;
            for (std::size_t node=0;node<fit.smoothed.size();++node) {
              info() << "FsrOnly110State hit=" << node << formatState(fit.smoothed[node]) << endmsg;
            }
          }
        } catch (const std::exception& failure) {
          calo.fsrOnly110.status=-2;calo.fsrOnly110.error=failure.what();
          warning()<<"FSR-only110 failed; ordinary endpoints unchanged: "<<failure.what()<<endmsg;
        }
      }
      return ordinary110;
      };
      auto ordinary110 = runCaloReferences();
      if (searchLocation) {
        m_intervalSelectionStatus = 7; // material location reconstructed by the selected solver
      } else if (m_intervalSelectionName == "Truth") {
        if (!truthPrepared) {
          m_intervalSelectionStatus = -1;
          m_intervalSelectionError = truthEventError;
        } else if (!matchTruth()) {
          m_intervalSelectionStatus = -2;
          m_intervalSelectionError = matchError;
        } else {
          m_intervalTruthTrack = match.g4TrackID;
          m_intervalTruthDistance = match.maxEndpointDistance;
          if (const auto* largest = largestOwnedBreakpoint()) {
            settings.intervals = {largest->hitIndex};
            m_intervalTruthLoss.push_back(largest->ebremLoss);
            m_intervalTruthZ.push_back(largest->retainedFraction);
          }
          m_intervalSelectionStatus = !settings.intervals.empty() ? 2 : ownedMatch.emissions.empty() ? 3 : 4;
        }
      } else {
        m_intervalSelectionStatus = 1;
      }
      m_selectedIntervals = settings.intervals;
      if (m_verbose) {
        std::ostringstream selection;
        selection << "event=" << m_event << " track=" << m_trackIndex
                  << " intervalSelection=" << m_intervalSelectionName << " intervals=[";
        for (int i : settings.intervals) selection << i << ' ';
        selection << "] materialSolver=" << m_kickSolverName;
        info() << selection.str() << endmsg;
      }
      const auto seedIndices = adapter.seedHitIndices(hits);
      m_seedHitIndices.assign(seedIndices.begin(), seedIndices.end());
      if (m_verbose) info() << "event=" << m_event << " track=" << m_trackIndex
          << " seed=" << m_seedSelectionName << " ordered-hit indices="
          << seedIndices[0] << ',' << seedIndices[1] << ',' << seedIndices[2] << endmsg;
      auto optimize = [&](const breakpoint::FitSettings& variant) {
        return breakpoint::FreeLossFitter(fitter).fit(variant, freeLossControls);
      };
      auto noKick = settings;
      noKick.intervals.clear();
      OptionalFit ordinary;
      try {
        ordinary = fitter.fit(noKick);
      } catch (const std::exception& error) {
        m_ordinaryLikelihood.invalidate(error.what());
        warning() << "Ordinary tracker-only fit failed: " << error.what() << endmsg;
      }
      const bool material = searchLocation || !settings.intervals.empty();
      std::optional<breakpoint::FitResult> materialFit;
      std::optional<breakpoint::TrackLikelihoodResult> optimizedLikelihood;
      bool freeKFFallback = false;
      if (solveTrackerOnly) {
        breakpoint::FreeLossFitResult freeFit;
        if (m_intervalSelectionStatus < 0) {
          freeFit.diagnostics.status = breakpoint::FreeLossStatus::Failed;
          freeFit.diagnostics.solver = m_kickSolverName;
          freeFit.diagnostics.error = m_intervalSelectionError;
        } else {
          freeFit = optimize(settings);
        }
        m_freeLossTuple.assign(freeFit.diagnostics);
        if (freeFit.diagnostics.status == breakpoint::FreeLossStatus::Applied)
          optimizedLikelihood = freeFit.diagnostics.likelihood;
        materialFit = std::move(freeFit.fitted);
        freeKFFallback = freeFit.diagnostics.status == breakpoint::FreeLossStatus::Failed ||
                         freeFit.diagnostics.status == breakpoint::FreeLossStatus::Unsupported;
        if (!freeFit.diagnostics.error.empty())
          warning() << "FreeLossFit: " << freeFit.diagnostics.error << "; free outputs use input KF" << endmsg;
        if (m_verbose) info() << std::setprecision(17) << "FreeLossFit event=" << m_event
            << " track=" << m_trackIndex << " status=" << int(freeFit.diagnostics.status)
            << " fitted_b=" << freeFit.diagnostics.b << " s_mm=" << freeFit.diagnostics.sMm
            << " nll2=" << freeFit.diagnostics.likelihood.nll2
            << " minuit_status=" << freeFit.diagnostics.minuitStatus << endmsg;
      }
      auto recordSearchedSites=[&](const auto& fit) {
        if (searchLocation && fit.breakpoint) m_selectedIntervals = {fit.breakpoint->index};
      };
      if (materialFit) recordSearchedSites(*materialFit);
      if (ordinary) {
        const auto& fit = *ordinary;
        m_ordinaryLikelihood.assign(fit);
        if (!std::isfinite(fit.ip.omega) || fit.ip.omega == 0)
          throw std::runtime_error("Invalid IP curvature");
        m_fitPt = std::abs(m_bz * 2.99792458e-4 / fit.ip.omega);
        m_fitPtError = breakpoint::transverseMomentumError(fit.ip, m_bz);
        m_smoothedTotalChi2=fit.smoothedTotalChi2;m_smoothedSeedChi2=fit.smoothedSeedChi2;
        m_smoothedChi2=fit.smoothedChi2;m_smoothedMeasurementChi2=fit.smoothedMeasurementChi2;
        m_smoothedProcessChi2=fit.smoothedProcessChi2;m_smoothedNativeChi2=fit.smoothedNativeMeasurementChi2;
        m_smoothedChi2Status=fit.smoothedChi2Status;m_smoothedChi2Error=fit.smoothedChi2Error;
        if(m_smoothedChi2Status!=1) warning()<<"Smoothed chi2 unavailable: "<<m_smoothedChi2Error<<endmsg;
        m_fitChi2 = fit.chi2;
        if (m_verifyReference) {
          const auto reference = adapter.referenceKF(hits, m_seedScale);
          m_referencePt = std::abs(m_bz * 2.99792458e-4 / reference.omega);
          m_referencePtError = breakpoint::transverseMomentumError(reference, m_bz);
          if (std::abs(m_fitPt / m_referencePt - 1) > 1.e-4)
            throw std::runtime_error("Empty-breakpoint/native-KF pT regression failed");
          info() << "event=" << m_event << " track=" << m_trackIndex
                 << " breakpointPt=" << m_fitPt << " referenceKFPt=" << m_referencePt << endmsg;
        }
        m_localChi2 = fit.localChi2;
        for (std::size_t i = 0; i < hits.size(); ++i) {
          m_filteredKappa.push_back(fit.filtered[i].mean(2, 0));
          m_filteredVariance.push_back(fit.filtered[i].covariance(2, 2));
          if (!fit.smoothed.empty()) {
            m_smoothedKappa.push_back(fit.smoothed[i].mean(2, 0));
            m_smoothedVariance.push_back(fit.smoothed[i].covariance(2, 2));
          }
          if (m_verbose) info() << "event=" << m_event << " track=" << m_trackIndex
              << " hit=" << i << " r=" << m_hitR[i] << " localChi2=" << m_localChi2[i]
              << " filtered=" << m_filteredKappa.back() << " endpoint=" << fit.smoothed[i].mean(2, 0)
              << " varFiltered=" << m_filteredVariance.back()
              << " varEndpoint=" << fit.smoothed[i].covariance(2, 2) << endmsg;
          if (m_verbose) {
            // Complete state/covariance dumps make selected-interval mechanics
            // auditable without reducing them to only a curvature error bar.
            info() << "predicted hit=" << i << formatState(fit.predicted[i], "covariance(row-major)") << endmsg;
            info() << "filtered hit=" << i << formatState(fit.filtered[i], "covariance(row-major)") << endmsg;
            if (!fit.smoothed.empty())
              info() << "smoothed hit=" << i << formatState(fit.smoothed[i], "covariance(row-major)") << endmsg;
          }
        }
        m_ordinaryIndex = publishTrack(*output, fit, hits, m_bz,
                                       adapter, m_caloStates[OrdinaryRTS]);
        m_fitStatus = 1;

        m_rtsIPParameters = {fit.ip.D0, fit.ip.phi, fit.ip.omega, fit.ip.Z0, fit.ip.tanLambda};
        m_rtsIPCovariance.assign(fit.ip.covMatrix.begin(), fit.ip.covMatrix.end());
      }

      // Never replace ordinary results. A failed/unsupported optimization
      // copies CompleteTracks itself, not a breakpoint or fresh KF refit.
      const auto* freeResult = materialFit ? &*materialFit :
          (solveTrackerOnly && ordinary && !freeKFFallback ? &*ordinary : nullptr);
      if (freeKFFallback) {
        m_freeLikelihood.invalidate("Free-loss output is input KF fallback; no breakpoint likelihood");
        try {
          publishKFFallback(*freeRTSOutput, track, m_bz, m_freeLossTracks, m_caloStates[FreeRTS]);
          if (m_verbose) info() << "FreeLoss KF fallback event=" << m_event
              << " track=" << m_trackIndex << " inputPt=" << m_kfPt << endmsg;
        } catch (const std::exception& error) {
          m_freeLossTracks.reset();
          warning() << "Ordinary fit retained; input KF fallback unavailable: "
                    << error.what() << endmsg;
        }
      } else if (freeResult) {
        if (materialFit) {
          // The accepted solver trial already used this exact normalized
          // objective. Do not silently replace it with a different score.
          if (!optimizedLikelihood) m_freeLikelihood.invalidate("Accepted free fit has no likelihood");
          else {
            try { m_freeLikelihood.assign(*optimizedLikelihood); }
            catch (const std::exception& error) { m_freeLikelihood.invalidate(error.what()); }
          }
        } else {
          m_freeLikelihood = m_ordinaryLikelihood; // No selected material site.
        }
        const int freeRTSIndex = publishTrack(*freeRTSOutput, *freeResult, hits, m_bz, adapter,
                                              m_caloStates[FreeRTS]);
        m_freeLossTracks.assign(*freeResult, m_bz, materialFit ? 2 : 1, freeRTSIndex);
        m_freeLossPhotonCalo.assign(*freeResult,adapter);
      }
      std::array<OptionalFit,6> constrained;
      const double neutralEnergy=m_neutralCaloEnergy;
      const double neutralError=m_neutralCaloError;
      const auto chargedMode = settings.chargedEcalEnergyMode;
      const bool resolvedSum = chargedMode == breakpoint::ChargedEnergyMode::ElectronPhoton
          && useNeutral;
      m_recordChargedEcalEffectiveMode = chargedMode == breakpoint::ChargedEnergyMode::ElectronPhoton
          ? "ElectronPhoton" : "ElectronOnly";
      const auto* previousOrdinary = ordinary ? &*ordinary : nullptr;
      const auto* materialFallback = previousOrdinary;
      int requestedMask = 0;

      auto setChargedObservation = [&](breakpoint::FitSettings& variant) {
        variant.chargedEcalEnergy = energyMeasurement;
        if (resolvedSum) {
          variant.resolvedEcalSum = true;
          variant.neutralEcalEnergy = std::make_pair(neutralEnergy, neutralError);
        }
      };
      auto runStage = [&](int stage, ConstraintFit fit, bool available,
                          const breakpoint::FitResult* fallback, auto fitEndpoint) {
        const int i = 2 * stage + fit;
        auto& result = constrained[i];
        const auto* endpoint = fallback;
        calo.requestedMask[i] = requestedMask;
        calo.status[i] = available ? 2 : 1;
        if (available) {
          try {
            fitEndpoint(result);
            endpoint = &*result;
          } catch (const std::exception& error) {
            calo.status[i] = -1;
            calo.error[i] = error.what();
            warning() << constraintPrefixes[i] << error.what() << "; retain previous constraint stage" << endmsg;
          }
        }
        if (!endpoint) {
          publishKFFallback(*constraintOutputs[i], track, m_bz, calo.tracks[i], calo.calo[i]);
          return endpoint;
        }
        calo.mask[i] = (endpoint->beamSpot ? 1 : 0)
            | (endpoint->chargedEcalStep ? 2 : 0) | (endpoint->neutralEcal ? 4 : 0);
        const int index = publishTrack(*constraintOutputs[i], *endpoint, hits, m_bz, adapter, calo.calo[i]);
        calo.tracks[i].assign(*endpoint, m_bz, result && (fit == OrdinaryFit || material) ? 2 : 1, index);
        if (fit == OrdinaryFit) calo.likelihood[stage].assign(*endpoint);
        if (stage == BeamStage && endpoint->beamSpot) {
          m_beamMeasurements[fit] = *endpoint->beamSpot;
          m_beamApplied[fit] = true;
        }
        return endpoint;
      };

      for (int stage = BeamStage; stage <= NeutralStage; ++stage) {
        if (!constraintEnabled[stage]) continue;
        requestedMask |= 1 << stage;
        // A failed material solve falls back to the ordinary endpoint preceding its stage.
        if (stage == finalMaterialStage) materialFallback = previousOrdinary;
        const bool available = stage == BeamStage || (stage == ChargedStage && m_chargedEcalMeasurementStatus == 2);
        previousOrdinary = runStage(stage, OrdinaryFit, available, previousOrdinary, [&](OptionalFit& result) {
          if (stage == ChargedStage && m_beamSpotConstraint) {
            if (!ordinary110) throw std::runtime_error(calo.null110.error.empty() ?
                "No BP110 no-kick result" : calo.null110.error.front());
            result = std::move(ordinary110);
            return;
          }
          auto variant = noKick;
          bool sum = false;
          if (stage == BeamStage) {
            variant.beamSpot = m_recordBeamSpotSettings;
          } else {
            setChargedObservation(variant);
            sum = breakpoint::combineResolvedEcalMeasurements(variant, true);
            variant.resolvedEcalSum = false;
            variant.chargedEcalEnergyMode = breakpoint::ChargedEnergyMode::ElectronOnly;
          }
          result = fitter.fit(variant);
          result->resolvedEcalSum = sum;
        });
      }

      if (m_freeLossFit && finalMaterialStage >= BeamStage) {
        const int stage = finalMaterialStage;
        const bool chargedAvailable = m_chargedEcalMeasurementStatus == 2;
        const bool available = stage == BeamStage || (stage == ChargedStage && chargedAvailable)
            || (stage == NeutralStage && material && m_collectedNeutralStatus == 2
                && (!m_chargedEcalMeasurement || chargedAvailable));
        runStage(stage, MaterialFit, available, materialFallback, [&](OptionalFit& result) {
          if (!material) {
            if (m_intervalSelectionStatus < 0) throw std::runtime_error(m_intervalSelectionError);
            if (!constrained[2 * stage]) throw std::runtime_error("No ordinary fit for this setup");
            result = constrained[2 * stage];
            return;
          }
          auto variant = settings;
          if (m_beamSpotConstraint) variant.beamSpot = m_recordBeamSpotSettings;
          if (stage == ChargedStage) {
            setChargedObservation(variant);
          } else if (stage == NeutralStage) {
            // The neutral stage uses separate observations, including after a summed ordinary fit.
            variant.resolvedEcalSum = false;
            variant.chargedEcalEnergyMode = breakpoint::ChargedEnergyMode::ElectronOnly;
            if (m_chargedEcalMeasurement) variant.chargedEcalEnergy = energyMeasurement;
            variant.neutralEcalEnergy = std::make_pair(neutralEnergy, neutralError);
            variant.delayedNeutral = m_delayedNeutralExperiment;
          }
          auto optimized = optimize(variant);
          calo.optimization[stage].assign(optimized.diagnostics);
          if (!optimized.fitted) throw std::runtime_error(optimized.diagnostics.error);
          result = std::move(optimized.fitted);
          recordSearchedSites(*result);
          if (stage == ChargedStage && m_beamSpotConstraint)
            m_ebremOnlyEntrance.assign(*result, adapter);
        });
      }
      if (m_beamFsrLoss && m_freeLossFit) {
        if (freeResult) {
          calo.fsr.assignElectron(0,freeResult->ip);
          assignFsrMaterial(calo.fsr.families[0], *freeResult);
        }
        if (constrained[1]) {calo.fsr.assignElectron(1,constrained[1]->ip);assignFsrMaterial(calo.fsr.families[1], *constrained[1]);calo.fsr.families[1].mask=1;}
        calo.fsr.families[0].error=calo.fsr.families[1].error="FSR undetermined without ECAL; tracker-only endpoint retained";
        if (m_chargedEcalMeasurement || m_neutralEcalMeasurement) {
          const bool separateNeutral = m_neutralEcalMeasurement;
          const int setup = separateNeutral ? 111 : 110;
          const int familyIndex = finalMaterialStage + 1;
          auto& family = calo.fsr.families[familyIndex];
          auto* fsrOutput = separateNeutral ? neutralEcalFsrOutput : chargedEcalFsrOutput;
          try {
            if(!m_chargedEcalMeasurement || m_chargedEcalMeasurementStatus!=2 || !m_beamSpotConstraint)
              throw std::runtime_error("Beam/charged ECAL observation unavailable");
            if(separateNeutral && m_collectedNeutralStatus!=2)
              throw std::runtime_error("Separate neutral ECAL observation unavailable");
            auto variant=settings;variant.beamSpot=m_recordBeamSpotSettings;
            variant.beamSpotFsrLoss=true;variant.resolvedEcalSum=false;variant.delayedNeutral=false;
            variant.chargedEcalEnergy = energyMeasurement;
            variant.neutralEcalEnergy.reset();
            variant.chargedEcalEnergyMode=!separateNeutral && material
                ? breakpoint::ChargedEnergyMode::ElectronPhoton : breakpoint::ChargedEnergyMode::ElectronOnly;
            if(useNeutral) {
              if (!separateNeutral) {
                variant.chargedEcalEnergy = breakpoint::sumEcalMeasurements(
                    *variant.chargedEcalEnergy, {neutralEnergy, neutralError});
              } else variant.neutralEcalEnergy=std::make_pair(neutralEnergy,neutralError);
            }
            if (!material) {
              if (m_intervalSelectionStatus<0) throw std::runtime_error(m_intervalSelectionError);
              if (separateNeutral) throw std::runtime_error("Separate neutral stage requires a material site");
              // With no site the joint view repeats the shared FSR-only endpoint.
              family = calo.fsrOnly110;
              family.rtsIndex = -1;
            } else {
              auto fitted=optimize(variant);
              if(!fitted.fitted) {
                std::map<std::string,int> failures;
                for(const auto& trial:fitted.diagnostics.trials)if(!trial.valid)++failures[trial.error];
                std::ostringstream detail;detail<<fitted.diagnostics.error;
                for(const auto& failure:failures)detail<<"; "<<failure.second<<" trials: "<<failure.first;
                throw std::runtime_error(detail.str());
              }
              const auto& experiment=*fitted.fitted;
              const auto& fittedFsr=experiment.beamFsr;
              if(!fittedFsr)throw std::runtime_error("Missing FSR diagnostics");
              calo.fsr.assign(familyIndex, *fittedFsr, separateNeutral ? 7 : 3);
              assignFsrMaterial(family, experiment);
              breakpoint::CaloStateTuple caloState;
              family.rtsIndex=publishTrack(*fsrOutput,experiment,hits,m_bz,adapter,caloState);
              if (!separateNeutral) m_ebremAndFsrEntrance.assign(experiment, adapter);
              if(m_verbose) {
                info()<<std::setprecision(17)<<"BeamSpotFSR mode=primary event="<<m_event<<" track="<<m_trackIndex
                      <<" setup="<<setup<<" energy="<<fittedFsr->energy
                      <<" variance="<<fittedFsr->variance<<" primaryEcal="<<fittedFsr->firstEcalPart
                      <<" neutral="<<fittedFsr->neutralPart<<" boundary="<<fittedFsr->activeMask
                      <<" materialClosure="<<fittedFsr->materialClosure<<" closure="<<fittedFsr->nonlinearClosure<<" nll2="<<fittedFsr->likelihood.nll2<<endmsg;
                for(std::size_t node=0;node<experiment.smoothed.size();++node) {
                  info() << "BeamSpotFSRState hit=" << node << formatState(experiment.smoothed[node]) << endmsg;
                }
              }
              if (!separateNeutral) calo.materialFsrOptimized=true;
            }
          } catch(const std::exception& failure) {
            family.status=-2;family.error=failure.what();
            warning()<<"BeamSpotFSR setup="<<setup<<" failed: "<<failure.what()<<endmsg;
          }
        }
      }
      if (m_verbose) {
        std::vector<std::pair<std::string, const breakpoint::FitResult*>> diagnosticFits{
            {"ordinary", ordinary ? &*ordinary : nullptr}, {"free_loss", freeResult}};
        for (std::size_t i=0; i<constrained.size(); ++i)
          if (constrained[i]) diagnosticFits.emplace_back(constraintPrefixes[i], &*constrained[i]);
        for (const auto& named : diagnosticFits) {
          if (!named.second) continue;
          const auto& neutral = *named.second;
          if (neutral.beamSpot) {
            const auto& beam = *neutral.beamSpot;
            info() << std::setprecision(17) << "BeamSpotKF event=" << m_event << " track=" << m_trackIndex
                   << " family=" << named.first << " predicted=" << beam.predictedDrho
                   << " filtered=" << beam.filteredDrho << " smoothed=" << beam.smoothedDrho
                   << " affine=" << beam.smoothedAffineDrho << " variance=" << beam.beamVariance
                   << " innovationVariance=" << beam.innovationVariance << " chi2=" << beam.chi2
                   << " boundaryProcessChi2=" << beam.processChi2
                   << " boundaryCovarianceClosure=" << beam.covarianceClosure << endmsg;
            for (const auto* state : {&beam.predicted, &beam.filtered, &beam.smoothed}) {
              info() << "BeamSpotKF" << formatState(*state) << endmsg;
            }
            for (const auto& item : std::vector<std::pair<const char*, const TMatrixD*>>{
                {"source_mean", &beam.filtered.mean}, {"source_covariance", &beam.filtered.covariance},
                {"predicted_mean", &beam.firstHitPredicted.mean},
                {"predicted_covariance", &beam.firstHitPredicted.covariance},
                {"filtered_mean", &neutral.filtered.front().mean},
                {"filtered_covariance", &neutral.filtered.front().covariance},
                {"transport", &beam.transport}, {"noise", &beam.noise}}) {
              info() << "BeamBoundaryKF " << item.first << "=" << formatMatrix(*item.second) << endmsg;
            }
          }
          if (neutral.chargedEcalStep) {
            const auto& step = *neutral.chargedEcalStep;
            info() << std::setprecision(17) << "ChargedEnergyKF event=" << m_event
                   << " track=" << m_trackIndex << " family=" << named.first << " pivot=[" << step.predicted.pivot.x << ' '
                   << step.predicted.pivot.y << ' ' << step.predicted.pivot.z << ']' << endmsg;
            for (const auto& item : std::vector<std::pair<const char*, const TMatrixD*>>{
                {"source_mean", &neutral.filtered.back().mean},
                {"source_covariance", &neutral.filtered.back().covariance},
                {"predicted_mean", &step.predicted.mean}, {"predicted_covariance", &step.predicted.covariance},
                {"filtered_mean", &step.filtered.mean}, {"filtered_covariance", &step.filtered.covariance},
                {"transport", &step.transport}, {"noise", &step.noise}}) {
              info() << "ChargedEnergyKF " << item.first << "=" << formatMatrix(*item.second) << endmsg;
            }
          }
          if (neutral.neutralEcal) {
            const auto& observation = *neutral.neutralEcal;
            info() << std::setprecision(17) << "NeutralEnergyKF event=" << m_event
                   << " track=" << m_trackIndex << " family=" << named.first << " measured=" << observation.energy
                   << " sigma=" << observation.sigma << " predicted=" << observation.predictedEnergy
                   << " filtered=" << observation.filteredEnergy << " smoothed=" << observation.smoothedEnergy
                   << " chi2=" << observation.chi2 << " IPpt="
                   << std::abs(m_bz * 2.99792458e-4 / neutral.ip.omega) << endmsg;
            for (const auto* state : {&observation.predicted, &observation.filtered, &observation.smoothed}) {
              info() << "NeutralEnergyKF" << formatState(*state) << endmsg;
            }
          }
        }
      }
      if (m_verbose && freeResult) {
        for (std::size_t i = 0; i < hits.size(); ++i) {
          info() << "free_predicted hit=" << i << formatState(freeResult->predicted[i], "covariance(row-major)") << endmsg;
          info() << "free_filtered hit=" << i << formatState(freeResult->filtered[i], "covariance(row-major)") << endmsg;
          info() << "free_smoothed hit=" << i << formatState(freeResult->smoothed[i], "covariance(row-major)") << endmsg;
        }
      }

      if (m_enableTruthOverride) {
        // A truth-oracle failure leaves the reconstructed material solution intact.
        try {
          auto oracleSettings = settings;
          if (m_intervalSelectionStatus<0) {
            m_truthOverrideStatus=m_intervalSelectionStatus;
            throw std::runtime_error(m_intervalSelectionError);
          }
          if (material) {
            if (!truthPrepared) {
              m_truthOverrideStatus = -1;
              m_truthOverrideError = truthEventError;
              throw std::runtime_error("TruthOverride event data: " + truthEventError);
            }
            const bool matched = matchTruth();
            m_truthOverrideError = matchError;
            m_truthG4Track = match.g4TrackID;
            m_truthMaxDistance = match.maxEndpointDistance;
            if (!matched) {
              m_truthOverrideStatus = -2;
              throw std::runtime_error("TruthOverride track association: " + m_truthOverrideError);
            }
            if (searchLocation) {
              oracleSettings.intervals.clear();
              if (const auto* owner = largestOwnedBreakpoint()) oracleSettings.intervals = {owner->hitIndex};
            }
            for (int interval : oracleSettings.intervals) {
              if (interval < 0 || interval >= static_cast<int>(match.materialIntervals.size())) {
                m_truthOverrideStatus = -3;
                m_truthOverrideError = "Configured interval is outside the matched track";
                throw std::runtime_error(m_truthOverrideError);
              }
            }
            for (int interval : oracleSettings.intervals) {
              const auto& truth = match.materialIntervals[interval]; // physical hook metadata only
              const auto found = std::find_if(ownedMatch.breakpoints.begin(), ownedMatch.breakpoints.end(),
                  [interval](const auto& loss) { return loss.hitIndex == interval; });
              const double retained = found == ownedMatch.breakpoints.end() ? 1. : found->retainedFraction;
              const double loss = found == ownedMatch.breakpoints.end() ? 0. : found->ebremLoss;
              const double before = found == ownedMatch.breakpoints.end() ?
                  std::numeric_limits<double>::quiet_NaN() : found->momentumBefore;
              const double b = -std::log(retained);
              oracleSettings.meanLogLoss = b;
              m_truthIntervals.push_back(interval); m_truthZ.push_back(retained);
              m_truthB.push_back(b); m_truthMomentumBefore.push_back(before);
              m_truthEbremLoss.push_back(loss); m_truthTX0.push_back(truth.truthTX0);
              m_truthFirstStep.push_back(truth.firstStepNumber); m_truthLastStep.push_back(truth.lastStepNumber);
              m_truthStartFraction.push_back(truth.startHookFraction); m_truthEndFraction.push_back(truth.endHookFraction);
              if (m_verbose) info() << std::setprecision(17) << "TruthOverride event=" << m_event
                  << " track=" << m_trackIndex << " interval=" << interval << " g4Track=" << match.g4TrackID
                  << " z=" << retained << " fixed_b=" << b
                  << " steps=" << truth.firstStepNumber << ':' << truth.startHookFraction
                  << "->" << truth.lastStepNumber << ':' << truth.endHookFraction << endmsg;
            }
            m_truthOverrideStatus = 1;
          }

          std::unique_ptr<breakpoint::FitResult> oracle;
          if (material)
            oracle = std::make_unique<breakpoint::FitResult>(
                fitter.fit(oracleSettings));
          if (!oracle && !ordinary) throw std::runtime_error("Ordinary fallback unavailable");
          const auto& truthRTS = oracle ? *oracle : *ordinary;
          if (oracle) m_truthLikelihood.assign(truthRTS);
          else m_truthLikelihood = m_ordinaryLikelihood;
          if (!std::isfinite(truthRTS.ip.omega) || truthRTS.ip.omega == 0)
            throw std::runtime_error("Invalid truth-override endpoint curvature");

          // Use exactly the same endpoint representation and chi2 conventions.
          m_truthRTSPt = std::abs(m_bz * 2.99792458e-4 / truthRTS.ip.omega);
          m_truthRTSPtError = breakpoint::transverseMomentumError(truthRTS.ip, m_bz);
          m_truthForwardChi2 = truthRTS.chi2;
          m_truthSmoothedChi2 = truthRTS.smoothedTotalChi2;
          m_truthSmoothedStatus = truthRTS.smoothedChi2Status;
          m_truthSmoothedError = truthRTS.smoothedChi2Error;
          m_truthForwardLocal = truthRTS.localChi2;
          m_truthSmoothedLocal = truthRTS.smoothedChi2;
          m_truthSmoothedMeasurement = truthRTS.smoothedMeasurementChi2;
          m_truthSmoothedProcess = truthRTS.smoothedProcessChi2;
          m_truthSmoothedNative = truthRTS.smoothedNativeMeasurementChi2;
          m_truthSmoothedSeed = truthRTS.smoothedSeedChi2;
          if (truthRTS.breakpoint) {
            const auto& loss = *truthRTS.breakpoint;
            m_truthRTSLoss.push_back(loss.b);
            m_truthRTSLossVariance.push_back(0.); // Truth loss is fixed.
          }
          auto saveIP = [](const edm4hep::TrackState& ip, std::vector<double>& parameters,
                           std::vector<double>& covariance) {
            parameters = {ip.D0, ip.phi, ip.omega, ip.Z0, ip.tanLambda};
            covariance.assign(ip.covMatrix.begin(), ip.covMatrix.end());
          };
          m_truthKickSMm = truthRTS.kickSMm;
          saveIP(truthRTS.ip, m_truthRTSParameters, m_truthRTSCovariance);
          truthRTSIndex = publishTrack(*truthRTSOutput, truthRTS, hits, m_bz, adapter, m_caloStates[TruthRTS]);
          m_truthResultCode = material ? 2 : 1;
          if (m_verbose) {
            for (std::size_t i = 0; i < hits.size(); ++i) {
              info() << "truth_rts hit=" << i << formatState(truthRTS.smoothed[i], "covariance(row-major)") << endmsg;
            }
          }
        } catch (const std::exception& exception) {
          m_truthLikelihood.invalidate(exception.what());
          m_truthResultCode = m_truthOverrideStatus < 0 ? m_truthOverrideStatus : -4;
          truthRTSIndex = -1;
          m_truthRTSPt = m_truthRTSPtError = nan;
          m_truthForwardChi2 = m_truthSmoothedChi2 = nan;
          m_truthSmoothedStatus = 0; m_truthSmoothedError.clear();
          m_truthForwardLocal.clear(); m_truthSmoothedLocal.clear();
          m_truthSmoothedMeasurement.clear(); m_truthSmoothedProcess.clear(); m_truthSmoothedNative.clear();
          m_truthSmoothedSeed = nan;
          m_truthRTSParameters.clear(); m_truthRTSCovariance.clear();
          m_truthRTSLoss.clear(); m_truthRTSLossVariance.clear();
          m_truthOverrideError = exception.what();
          warning() << "Ordinary fit retained; truth-override fit failed: " << exception.what() << endmsg;
        }
      }
    } catch (const std::exception& exception) {
      warning() << "event=" << m_event << " track=" << m_trackIndex << ": " << exception.what() << endmsg;
      if (m_fitStatus != 1) {
        m_ordinaryLikelihood.reset();
        m_freeLikelihood.reset();
        m_truthLikelihood.reset();
      }
    }
    if (!finishRow()) return StatusCode::FAILURE;
  }
  return StatusCode::SUCCESS;
}

StatusCode RecBreakpoint::finalize() {
  bool written = true;
  if (m_file && !m_file->IsZombie()) {
    TDirectory::TContext restoreDirectory;
    m_file->cd();
    for (auto* tree : {m_tree, m_neutralTree}) {
      if (!tree) continue;
      if (tree->Write("", TObject::kOverwrite) <= 0) written = false;
      delete tree; // Unregister from TFile while the branch addresses are alive.
    }
    m_tree = m_neutralTree = nullptr;
    m_file->Close();
    if (m_file->TestBit(TFile::kWriteError)) written = false;
    m_file.reset();
  }
  const auto status = Algorithm::finalize();
  if (!written) {
    error() << "Failed to write breakpoint tuple " << m_tupleName.value() << endmsg;
    return StatusCode::FAILURE;
  }
  return status;
}
