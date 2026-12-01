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
#include <utility>
#include <type_traits>

namespace {
enum CaloFamily {
  InputKF, OrdinaryRTS, OrdinaryBackward, FreeRTS, FreeBackward,
  TruthRTS, TruthBackward, DiffuseRTS
};
constexpr const char* caloPrefixes[] = {
  "kf_", "rts_", "backward_", "free_loss_rts_", "free_loss_backward_",
  "truth_override_rts_", "truth_override_backward_", "diffuse_augmented_rts_"
};
constexpr const auto& constraintPrefixes=breakpoint::CalorimeterFitTuple::prefixes;
constexpr const char* constraintOutputProperties[] = {
  "OutputTracksBeamSpotRTS", "OutputTracksBeamSpotFreeLossRTS",
  "OutputTracksChargedEcalRTS", "OutputTracksChargedEcalFreeLossRTS",
  "OutputTracksNeutralEcalRTS", "OutputTracksNeutralEcalFreeLossRTS"
};
void assignFsrMaterial(breakpoint::FsrFamilyTuple& family, const breakpoint::FitResult& fit) {
  family.kickSMm = fit.kickSMm;
  family.materialB = fit.breakpoints.empty() ? 0. : fit.breakpoints.front().fittedLogLoss;
}
std::optional<edm4hep::TrackState> recordCalorimeterState(const breakpoint::FitResult& fit,
    const std::vector<edm4hep::TrackerHit>& hits,double bz,
    const breakpoint::KalmanAdapter& adapter,breakpoint::CaloStateTuple& caloTuple) {
  // Publish the fitted ECAL node when present; other endpoints use passive
  // extrapolation, whose failure must not alter the fitted IP and hit states.
  try {
    const auto calo = fit.chargedEcalStep
        ? std::visit([bz](const auto& step) {
            if constexpr (std::is_same_v<std::decay_t<decltype(step)>, breakpoint::MeasurementStep>)
              return breakpoint::toEDM(step.filtered, bz, edm4hep::TrackState::AtCalorimeter);
            else return breakpoint::toEDM(step.filtered.track(), bz, edm4hep::TrackState::AtCalorimeter);
          }, *fit.chargedEcalStep)
        : adapter.propagateToCalorimeter(fit.endpoint.back(), hits.back());
    caloTuple.assign(calo, bz, 1);
    return calo;
  } catch (const std::exception& error) {
    caloTuple.fail(error.what());
  }
  return std::nullopt;
}
// Every endpoint family uses identical EDM representation and hit references.
int publishTrack(edm4hep::TrackCollection& output, const breakpoint::FitResult& fit,
                 const std::vector<edm4hep::TrackerHit>& hits, double bz, double chi2,
                 const breakpoint::KalmanAdapter& adapter,
                 breakpoint::CaloStateTuple& caloTuple) {
  const int index = output.size();
  auto track = output.create();
  track.addToTrackStates(fit.ip);
  track.addToTrackStates(breakpoint::toEDM(fit.endpoint.front(), bz, 2));
  track.addToTrackStates(breakpoint::toEDM(fit.endpoint.back(), bz, 3));
  if (auto calo=recordCalorimeterState(fit,hits,bz,adapter,caloTuple)) track.addToTrackStates(*calo);
  track.setChi2(chi2);
  track.setNdf(fit.measurementDimensions - 5 - fit.freeLossParameterCount); // bookkeeping, not calibrated
  for (auto hit : hits) track.addToTrackerHits(hit);
  return index;
}
}

DECLARE_COMPONENT(RecBreakpoint)

RecBreakpoint::RecBreakpoint(const std::string& name, ISvcLocator* locator)
    : Algorithm(name, locator) {
  declareProperty("InputTracks", m_input, "Tracks whose reconstructed hits are refitted");
  declareProperty("ChargedEcalInputClusters", m_chargedEcalClusters,
                  "Empty uses the selected PFO's ECAL collection; explicit alternate sources use constituent-hit provenance");
  for (std::size_t i=0; i<m_constraintOutputs.size(); ++i)
    declareProperty(constraintOutputProperties[i], m_constraintOutputs[i],
                    "Cumulative constraint-stage RTS output; empty when disabled");
  declareProperty("OutputTracks", m_output, "Successful refitted tracks");
  declareProperty("OutputTracksBackwardFilter", m_backwardOutput, "Parallel backward-filter tracks");
  declareProperty("OutputTracksFreeLossRTS", m_freeRTSOutput, "Free-loss RTS; ordinary copy when off, input KF copy on failure");
  declareProperty("OutputTracksFreeLossBackwardFilter", m_freeBackwardOutput, "Free-loss backward; ordinary copy when off, input KF copy on failure");
  declareProperty("OutputTracksTruthOverrideRTS", m_truthRTSOutput, "Oracle RTS, or ordinary RTS copy when disabled");
  declareProperty("OutputTracksDiffuseAugmentedRTS", m_diffuseRTSOutput,
                  "Ordinary RTS compatibility copy for the retired rank-one diffuse fit");
  declareProperty("OutputTracksTruthOverrideBackwardFilter", m_truthBackwardOutput, "Oracle backward filter, or ordinary copy when disabled");
  declareProperty("OutputStatus", m_status, "Per-input fit status");
  declareProperty("OutputIndex", m_outputIndex, "Per-input RTS index");
  declareProperty("OutputBackwardIndex", m_backwardOutputIndex, "Per-input backward index");
  declareProperty("OutputFreeLossStatus", m_freeResultStatus, "Per-input free-loss status");
  declareProperty("OutputFreeLossRTSIndex", m_freeRTSIndex, "Per-input free-loss RTS index");
  declareProperty("OutputFreeLossBackwardIndex", m_freeBackwardIndex, "Per-input free-loss backward index");
  declareProperty("OutputTruthOverrideStatus", m_truthResultStatus, "Per-input truth override status");
  declareProperty("OutputTruthOverrideRTSIndex", m_truthRTSIndex, "Per-input truth override RTS index");
  declareProperty("OutputTruthOverrideBackwardIndex", m_truthBackwardIndex, "Per-input truth override backward index");
  declareProperty("OutputDiffuseAugmentedStatus", m_diffuseStatusOutput, "Per-input diffuse status");
  declareProperty("OutputDiffuseAugmentedIndex", m_diffuseIndexOutput, "Per-input diffuse RTS index");
}
RecBreakpoint::~RecBreakpoint() = default;

StatusCode RecBreakpoint::initialize() {
  if (Algorithm::initialize().isFailure()) return StatusCode::FAILURE;
  try {
    breakpoint::parseKickSolver(m_kickSolver.value());
    breakpoint::parseSeedHitSelection(m_seedHitSelection.value());
    breakpoint::parseChargedEnergyMode(m_chargedEcalEnergyMode.value());
  } catch (const std::exception& exception) {
    error() << exception.what() << endmsg;
    return StatusCode::FAILURE;
  }
  m_seedSelectionName = m_seedHitSelection.value();
  m_lossStateModeName = m_lossStateMode.value();
  m_kickSolverName = m_kickSolver.value();
  if (m_diffuseAugmentedRTS) {
    error() << "DiffuseAugmentedRTS is retired in SingleKick7D; set it to false" << endmsg;
    return StatusCode::FAILURE;
  }
  if (m_kickSolverName != "FixedSite" && (m_intervalSelection.value()=="HitScanAll" || !m_intervals.value().empty())) {
    error() << "BreakpointIntervals and HitScanAll require KickSolver=FixedSite" << endmsg;
    return StatusCode::FAILURE;
  }
  m_intervalSelectionName = m_intervalSelection.value();
  m_recordEcalConstraintInput = m_ecalConstraintInput.value();
  if (m_recordEcalConstraintInput != "PreReclustering" && m_recordEcalConstraintInput != "FinalPFO") {
    error() << "EcalConstraintInput must be PreReclustering or FinalPFO" << endmsg;
    return StatusCode::FAILURE;
  }
  const bool preReclustering = m_recordEcalConstraintInput == "PreReclustering";
  if (m_includeHcal && !preReclustering) {
    error() << "IncludeHcalEnergy requires EcalConstraintInput=PreReclustering" << endmsg;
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
  m_recordChargedEcalInput = m_chargedEcalClusters.objKey().empty()
      ? m_recordEcalConstraintClusters : m_chargedEcalClusters.objKey();
  if (m_includeHcal && m_recordChargedEcalInput != m_preEcalClusters.objKey()) {
    error() << "IncludeHcalEnergy requires charged pre-ECAL clusters from the same snapshot" << endmsg;
    return StatusCode::FAILURE;
  }
  m_recordChargedEcalEnergyMode = m_chargedEcalEnergyMode.value();
  if (m_chargedEcalMeasurement && (m_recordChargedEcalInput.empty() ||
      (m_recordChargedEcalEnergyMode == "ElectronPhoton" && m_eloss))) {
    error() << "ChargedEcalInputClusters must be nonempty; ElectronPhoton requires"
            << " ElossOn=False" << endmsg;
    return StatusCode::FAILURE;
  }
  if (m_intervalSelectionName == "Auto") {
    error() << "IntervalSelectionMode=Auto is reserved: the reconstruction-based interval finder is not implemented."
            << " Use Truth for this diagnostic or Manual for a fixed list." << endmsg;
    return StatusCode::FAILURE;
  }
  if (m_intervalSelectionName != "Truth" && m_intervalSelectionName != "Manual" &&
      m_intervalSelectionName != "HitScanAll") {
    error() << "IntervalSelectionMode must be Truth, Manual, HitScanAll, or reserved Auto" << endmsg;
    return StatusCode::FAILURE;
  }
  if (m_intervalSelectionName=="HitScanAll" && (!m_freeLossFit || !m_beamSpotConstraint ||
      !m_chargedEcalMeasurement || m_enableTruthOverride)) {
    error() << "HitScanAll requires FreeLossFit and beam/charged switches ON, TruthOverride OFF; neutral is optional" << endmsg;
    return StatusCode::FAILURE;
  }
  if (m_beamFsrLoss && m_intervalSelectionName=="HitScanAll") {
    error()<<"ExperimentalBeamSpotFsrLoss supports Truth or Manual locations only"<<endmsg;
    return StatusCode::FAILURE;
  }
  if (m_runBothCalo && (!m_includeHcal || m_intervalSelectionName=="HitScanAll" ||
      !m_locationScanSetups.value().empty())) {
    error()<<"RunBothCalo requires IncludeHcalEnergy=True and location scans disabled"<<endmsg;
    return StatusCode::FAILURE;
  }
  try {
    m_locationScanSetups = breakpoint::checkedLocationScanSetups(m_locationScanSetups.value());
    if (!m_locationScanSetups.value().empty()) {
      if (m_intervalSelectionName!="Truth" || !m_freeLossFit)
        throw std::invalid_argument("LocationScanSetups requires IntervalSelectionMode=Truth and FreeLossFit=True");
      for (int setup : m_locationScanSetups.value()) {
        if ((setup>=100 && !m_beamSpotConstraint) ||
            (setup>=110 && !m_chargedEcalMeasurement) ||
            (setup==111 && !m_neutralEcalMeasurement))
          throw std::invalid_argument("LocationScanSetups must select enabled free-loss approaches: 100 needs beam, 110 beam+charged, 111 all three");
      }
    }
  } catch (const std::exception& failure) {
    error() << failure.what() << endmsg;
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
  std::set<DataObjID> outputNames{m_output.fullKey(), m_backwardOutput.fullKey(),
      m_truthRTSOutput.fullKey(), m_truthBackwardOutput.fullKey(),
      m_freeRTSOutput.fullKey(), m_freeBackwardOutput.fullKey(),
      m_diffuseRTSOutput.fullKey()};
  for (const auto& output : m_constraintOutputs) outputNames.insert(output.fullKey());
  if (outputNames.size() != 7 + m_constraintOutputs.size() || outputNames.count(m_input.fullKey())) {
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
  for (double value : {m_seedScale.value(), m_backwardSeedScale.value(),
                       m_maxChi2.value(), m_truthEndpointDistance.value()})
    if (!std::isfinite(value) || value <= 0) {
      error() << "SeedScale, BackwardSeedScale, MaxChi2PerHit, TruthMaxEndpointDistance"
              << " must be finite and positive" << endmsg;
      return StatusCode::FAILURE;
    }
  if (!std::isfinite(m_meanLoss.value()) || m_meanLoss < 0 || m_meanLoss > 5 ||
      !std::isfinite(m_sigmaLoss.value()) || m_sigmaLoss <= 0) {
    error() << "MeanLogLoss must be finite in [0,5] and SigmaLogLoss finite/positive" << endmsg;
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

  m_recordRunBothCalo=m_runBothCalo;
  m_recordBeamSpotConstraint = m_beamSpotConstraint;
  m_recordBeamSpotSettings = {m_beamSpotX.value(), m_beamSpotY.value(),
                             m_beamSpotSigmaX.value(), m_beamSpotSigmaY.value()};
  m_recordIncludeHcal = m_includeHcal;
  m_recordHcalScale = m_hcalScale;
  m_recordHcalStochastic = m_hcalStochastic;
  m_recordHcalConstant = m_hcalConstant;
  m_recordBackwardSeedScale = m_backwardSeedScale.value();
  m_backwardRunFlags = {int(m_ordinaryBackwardFilter.value()), int(m_freeLossBackwardFilter.value()),
                        int(m_truthBackwardFilter.value())};

  // Gaudi initializes the main writer before its companions. All instances
  // share the open file; each writes its tree, independent of finalize order.
  static std::map<std::filesystem::path,std::weak_ptr<TFile>> flatFiles;
  const auto path = std::filesystem::weakly_canonical(std::filesystem::absolute(m_tupleName.value()));
  TDirectory::TContext restoreDirectory;
  const auto& treeName = m_solverResultTree.value();
  if (!treeName.empty()) {
    if (m_kickSolverName == "FixedSite" || treeName != "breakpoint_" + m_kickSolverName ||
        m_enableTruthOverride || !m_locationScanSetups.value().empty()) {
      error() << "SolverResultTree requires breakpoint_<KickSolver>, a location solver,"
              << " TruthOverride=False and empty LocationScanSetups" << endmsg;
      return StatusCode::FAILURE;
    }
    const auto owner = flatFiles.find(path);
    if (owner == flatFiles.end() || !(m_file = owner->second.lock())) {
      error() << "Initialize the primary RecBreakpoint writer for " << path
              << " before its solver companions" << endmsg;
      return StatusCode::FAILURE;
    }
    if (m_file->GetList()->FindObject(treeName.c_str())) {
      error() << "Duplicate solver result tree " << treeName << " in " << path << endmsg;
      return StatusCode::FAILURE;
    }
    m_file->cd();
    m_tree = new TTree(treeName.c_str(), "Single-kick solver endpoints per input track");
    bookSolverTree();
    info() << "Writing " << treeName << " to primary flat file " << path << endmsg;
    return StatusCode::SUCCESS;
  }
  std::filesystem::create_directories(path.parent_path());
  // CREATE refuses overwrites, including an already open primary writer.
  m_file.reset(TFile::Open(path.c_str(), "CREATE"));
  if (!m_file || m_file->IsZombie()) return StatusCode::FAILURE;
  flatFiles[path] = m_file;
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
  m_photonCalo[0].book(*m_tree,"rts_photon_calo_");
  m_photonCalo[1].book(*m_tree,"free_loss_rts_photon_calo_");
  m_freeLossTuple.book(*m_tree);
  m_calo.book(*m_tree,"",m_beamFsrLoss,true);
  if (m_runBothCalo) m_ecalOnly.book(*m_tree,"ecal_only_",m_beamFsrLoss,false);
  m_tree->Branch("run_both_calo",&m_recordRunBothCalo);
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
  m_tree->Branch("diffuse_augmented_status", &m_diffuseStatus);
  m_tree->Branch("diffuse_augmented_index", &m_diffuseIndex);
  m_tree->Branch("diffuse_augmented_error", &m_diffuseError);
  m_tree->Branch("diffuse_augmented_pt", &m_diffusePt);
  m_tree->Branch("diffuse_augmented_pt_error", &m_diffusePtError);
  m_tree->Branch("diffuse_augmented_fitted_log_loss", &m_diffuseB);
  m_tree->Branch("diffuse_augmented_fitted_log_loss_variance", &m_diffuseBVariance);
  m_tree->Branch("diffuse_augmented_eloss", &m_diffuseEloss);
  m_tree->Branch("diffuse_augmented_eloss_error", &m_diffuseElossError);
  m_tree->Branch("diffuse_augmented_ip_parameters", &m_diffuseIPParameters);
  m_tree->Branch("diffuse_augmented_ip_covariance", &m_diffuseIPCovariance);
  m_tree->Branch("diffuse_augmented_local_chi2", &m_diffuseLocalChi2);
  m_tree->Branch("diffuse_augmented_filtered_log_loss", &m_diffuseFilteredB);
  m_tree->Branch("diffuse_augmented_smoothed_log_loss", &m_diffuseSmoothedB);
  m_tree->Branch("diffuse_augmented_hit_index", &m_diffuseHitIndex);
  m_tree->Branch("diffuse_augmented_predicted_unresolved", &m_diffusePredictedUnresolved);
  m_tree->Branch("diffuse_augmented_filtered_unresolved", &m_diffuseFilteredUnresolved);
  m_tree->Branch("diffuse_augmented_predicted_mean", &m_diffusePredictedMean);
  m_tree->Branch("diffuse_augmented_predicted_covariance", &m_diffusePredictedCovariance);
  m_tree->Branch("diffuse_augmented_filtered_mean", &m_diffuseFilteredMean);
  m_tree->Branch("diffuse_augmented_filtered_covariance", &m_diffuseFilteredCovariance);
  m_tree->Branch("diffuse_augmented_smoothed_mean", &m_diffuseSmoothedMean);
  m_tree->Branch("diffuse_augmented_smoothed_covariance", &m_diffuseSmoothedCovariance);
  m_tree->Branch("diffuse_augmented_transport", &m_diffuseTransport);
  m_tree->Branch("diffuse_augmented_process_noise", &m_diffuseNoise);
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
  m_tree->Branch("charged_ecal_input_clusters", &m_recordChargedEcalInput);
  m_tree->Branch("ecal_constraint_input", &m_recordEcalConstraintInput);
  m_tree->Branch("charged_ecal_effective_energy_mode", &m_recordChargedEcalEffectiveMode);
  m_tree->Branch("ecal_constraint_input_pfos", &m_recordEcalConstraintPfos);
  m_tree->Branch("ecal_constraint_input_clusters", &m_recordEcalConstraintClusters);
  m_tree->Branch("charged_ecal_energy_mode", &m_recordChargedEcalEnergyMode);
  m_tree->Branch("charged_ecal_source_cluster_indices", &m_chargedEcalClusterIndices);
  m_tree->Branch("charged_ecal_selection_error", &m_chargedEcalSelectionError);
  m_tree->Branch("backward_seed_scale", &m_recordBackwardSeedScale);
  m_tree->Branch("ordinary_backward_filter_enabled", &m_backwardRunFlags[0]);
  m_tree->Branch("free_loss_backward_filter_enabled", &m_backwardRunFlags[1]);
  m_tree->Branch("truth_override_backward_filter_enabled", &m_backwardRunFlags[2]);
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
  m_tree->Branch("backward_pt", &m_backwardPt);
  m_tree->Branch("backward_pt_error", &m_backwardPtError);
  m_tree->Branch("forward_chi2", &m_fitChi2);
  m_tree->Branch("backward_chi2", &m_backwardTotalChi2);
  m_tree->Branch("smoothed_chi2", &m_smoothedTotalChi2);
  m_tree->Branch("smoothed_chi2_status", &m_smoothedChi2Status);
  m_tree->Branch("smoothed_chi2_error", &m_smoothedChi2Error);
  m_tree->Branch("forward_local_chi2", &m_localChi2);
  m_tree->Branch("smoothed_local_chi2", &m_smoothedChi2);
  m_tree->Branch("smoothed_measurement_chi2", &m_smoothedMeasurementChi2);
  m_tree->Branch("smoothed_process_chi2", &m_smoothedProcessChi2);
  m_tree->Branch("smoothed_native_measurement_chi2", &m_smoothedNativeChi2);
  m_tree->Branch("smoothed_seed_chi2", &m_smoothedSeedChi2);
  m_tree->Branch("backward_seed_forward_chi2", &m_backwardSeedForwardChi2);
  m_tree->Branch("backward_fitted_log_loss", &m_backwardLoss);
  m_tree->Branch("backward_fitted_log_loss_variance", &m_backwardLossVariance);
  m_tree->Branch("reference_backward_kf_pt", &m_backwardReferencePt);
  m_tree->Branch("reference_backward_kf_pt_error", &m_backwardReferencePtError);
  m_tree->Branch("kick_solver", &m_kickSolverName);
  m_tree->Branch("rts_kick_s_mm", &m_kickSMm);
  m_tree->Branch("truth_override_rts_kick_s_mm", &m_truthKickSMm);
  m_tree->Branch("loss_state_mode", &m_lossStateModeName);
  m_tree->Branch("interval_selection_mode", &m_intervalSelectionName);
  m_truthOwnership.book(*m_tree);
  m_locationScan.book(*m_tree);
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
  m_tree->Branch("truth_override_prior_sigma_log_loss", &m_truthPriorSigma);
  m_tree->Branch("truth_override_rts_fitted_log_loss", &m_truthRTSLoss);
  m_tree->Branch("truth_override_rts_fitted_log_loss_variance", &m_truthRTSLossVariance);
  m_tree->Branch("truth_override_backward_fitted_log_loss", &m_truthBackwardLoss);
  m_tree->Branch("truth_override_backward_fitted_log_loss_variance", &m_truthBackwardLossVariance);
  m_tree->Branch("truth_override_rts_pt", &m_truthRTSPt);
  m_tree->Branch("truth_override_rts_pt_error", &m_truthRTSPtError);
  m_tree->Branch("truth_override_backward_pt", &m_truthBackwardPt);
  m_tree->Branch("truth_override_backward_pt_error", &m_truthBackwardPtError);
  m_tree->Branch("truth_override_forward_chi2", &m_truthForwardChi2);
  m_tree->Branch("truth_override_backward_chi2", &m_truthBackwardChi2);
  m_tree->Branch("truth_override_smoothed_chi2", &m_truthSmoothedChi2);
  m_tree->Branch("truth_override_smoothed_chi2_status", &m_truthSmoothedStatus);
  m_tree->Branch("truth_override_smoothed_chi2_error", &m_truthSmoothedError);
  m_tree->Branch("truth_override_forward_local_chi2", &m_truthForwardLocal);
  m_tree->Branch("truth_override_backward_local_chi2", &m_truthBackwardLocal);
  m_tree->Branch("truth_override_smoothed_local_chi2", &m_truthSmoothedLocal);
  m_tree->Branch("truth_override_smoothed_measurement_chi2", &m_truthSmoothedMeasurement);
  m_tree->Branch("truth_override_smoothed_process_chi2", &m_truthSmoothedProcess);
  m_tree->Branch("truth_override_smoothed_native_measurement_chi2", &m_truthSmoothedNative);
  m_tree->Branch("truth_override_smoothed_seed_chi2", &m_truthSmoothedSeed);
  m_tree->Branch("truth_override_rts_ip_parameters", &m_truthRTSParameters);
  m_tree->Branch("truth_override_rts_ip_covariance", &m_truthRTSCovariance);
  m_tree->Branch("truth_override_backward_ip_parameters", &m_truthBackwardParameters);
  m_tree->Branch("truth_override_backward_ip_covariance", &m_truthBackwardCovariance);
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
  m_tree->Branch("persistent_hit_index", &m_persistentHits);
  m_tree->Branch("persistent_predicted_mean", &m_sixPredictedMean);
  m_tree->Branch("persistent_predicted_covariance", &m_sixPredictedCov);
  m_tree->Branch("persistent_filtered_mean", &m_sixFilteredMean);
  m_tree->Branch("persistent_filtered_covariance", &m_sixFilteredCov);
  m_tree->Branch("persistent_smoothed_mean", &m_sixSmoothedMean);
  m_tree->Branch("persistent_smoothed_covariance", &m_sixSmoothedCov);
  m_tree->Branch("persistent_transport", &m_sixTransport);
  m_tree->Branch("persistent_process_noise", &m_sixNoise);
  m_tree->Branch("hit_cell_id", &m_hitCell);
  m_tree->Branch("hit_r_mm", &m_hitR);
  m_tree->Branch("hit_z_mm", &m_hitZ);
  m_tree->Branch("local_chi2", &m_localChi2);
  m_tree->Branch("filtered_kappa", &m_filteredKappa);
  m_tree->Branch("smoothed_kappa", &m_smoothedKappa);
  m_tree->Branch("filtered_kappa_variance", &m_filteredVariance);
  m_tree->Branch("smoothed_kappa_variance", &m_smoothedVariance);
  m_tree->Branch("backward_predicted_kappa", &m_backwardPredictedKappa);
  m_tree->Branch("backward_predicted_kappa_variance", &m_backwardPredictedVariance);
  m_tree->Branch("backward_filtered_kappa", &m_backwardKappa);
  m_tree->Branch("backward_filtered_kappa_variance", &m_backwardVariance);
  m_tree->Branch("backward_local_chi2", &m_backwardChi2);
  m_tree->Branch("breakpoint_interval", &m_breakpointIndex);
  m_tree->Branch("prior_log_loss", &m_priorLoss);
  m_tree->Branch("local_log_loss", &m_localLoss);
  m_tree->Branch("local_log_loss_variance", &m_localVariance);
  m_tree->Branch("fitted_log_loss", &m_fittedLoss);
  m_tree->Branch("fitted_log_loss_variance", &m_lossVariance);
  m_tree->Branch("smoothed_log_loss", &m_rtsLoss);
  m_tree->Branch("smoothed_log_loss_variance", &m_rtsLossVariance);
  m_tree->Branch("covariance_transport_closure", &m_closure);
  info() << "Outward KF + RTS; backward filters (ordinary/free/truth)="
         << m_backwardRunFlags[0] << '/' << m_backwardRunFlags[1] << '/'
         << m_backwardRunFlags[2]
         << "; interval selection=" << m_intervalSelectionName
         << "; seed=" << m_seedSelectionName
         << "; Bz=" << m_bz << endmsg;
  return StatusCode::SUCCESS;
}

void RecBreakpoint::bookSolverTree() {
  m_tree->Branch("event_index", &m_event);
  m_tree->Branch("input_track_index", &m_trackIndex);
  m_tree->Branch("production_electron_selection_status", &m_electronSelection.status);
  m_tree->Branch("production_electron_track_selected", &m_electronTrackSelected);
  m_tree->Branch("status", &m_fitStatus);
  m_tree->Branch("kf_pt", &m_kfPt);
  m_trackRecoTuple.book(*m_tree, true);
  m_tree->Branch("kick_solver", &m_kickSolverName);
  m_tree->Branch("loss_state_mode", &m_lossStateModeName);
  m_tree->Branch("interval_selection_status", &m_intervalSelectionStatus);
  m_tree->Branch("interval_selection_error", &m_intervalSelectionError);
  m_tree->Branch("run_both_calo", &m_recordRunBothCalo);
  m_tree->Branch("rts_index", &m_ordinaryIndex);
  m_tree->Branch("rts_pt", &m_fitPt);
  m_tree->Branch("rts_pt_error", &m_fitPtError);
  m_tree->Branch("rts_kick_s_mm", &m_kickSMm);
  // The historical diffuse copy stores the ordinary fit's exact IP state.
  m_tree->Branch("rts_ip_parameters", &m_diffuseIPParameters);
  m_tree->Branch("rts_ip_covariance", &m_diffuseIPCovariance);
  m_tree->Branch("fitted_log_loss", &m_fittedLoss);
  m_ordinaryLikelihood.book(*m_tree, "ordinary_likelihood_");
  m_freeLikelihood.book(*m_tree, "free_loss_likelihood_");
  m_freeLossTuple.book(*m_tree, "free_loss_", false);
  m_freeLossTracks.book(*m_tree, "free_loss_", true, true, false);
  m_calo.book(*m_tree, "", m_beamFsrLoss, true, false);
  if (m_runBothCalo) m_ecalOnly.book(*m_tree, "ecal_only_", m_beamFsrLoss, false, false);
}

StatusCode RecBreakpoint::execute() {
  const bool primary = m_solverResultTree.value().empty();
  ++m_event;
  auto* output = m_output.createAndPut();
  auto* backwardOutput = m_backwardOutput.createAndPut();
  auto* freeRTSOutput = m_freeRTSOutput.createAndPut();
  auto* freeBackwardOutput = m_freeBackwardOutput.createAndPut();
  std::array<edm4hep::TrackCollection*, 6> constraintOutputs;
  for (std::size_t i=0; i<constraintOutputs.size(); ++i)
    constraintOutputs[i] = m_constraintOutputs[i].createAndPut();
  auto* freeResultStatuses = m_freeResultStatus.createAndPut();
  auto* freeRTSIndices = m_freeRTSIndex.createAndPut();
  auto* freeBackwardIndices = m_freeBackwardIndex.createAndPut();
  auto* truthRTSOutput = m_truthRTSOutput.createAndPut();
  auto* diffuseRTSOutput = m_diffuseRTSOutput.createAndPut();
  auto* diffuseStatuses = m_diffuseStatusOutput.createAndPut();
  auto* diffuseIndices = m_diffuseIndexOutput.createAndPut();
  auto* truthBackwardOutput = m_truthBackwardOutput.createAndPut();
  auto* truthResultStatuses = m_truthResultStatus.createAndPut();
  auto* truthRTSIndices = m_truthRTSIndex.createAndPut();
  auto* truthBackwardIndices = m_truthBackwardIndex.createAndPut();
  auto* statuses = m_status.createAndPut();
  auto* outputIndices = m_outputIndex.createAndPut();
  auto* backwardOutputIndices = m_backwardOutputIndex.createAndPut();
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
  const edm4hep::ReconstructedParticleCollection* prePfos = nullptr;
  const edm4hep::ClusterCollection* preClusters = nullptr;
  const edm4hep::ClusterCollection* preHcal = nullptr;
  if (selected && m_includeHcal) {
    try { preHcal = m_preHcalClusters.get(); } catch (const std::exception&) {}
    if (!preHcal) {
      error() << "IncludeHcalEnergy requires HcalClusterPreReclustering" << endmsg;
      return StatusCode::FAILURE;
    }
  }
  if (selected) {
    try { prePfos = m_prePfos.get(); } catch (const std::exception&) {}
    try { preClusters = m_preEcalClusters.get(); } catch (const std::exception&) {}
    try {
      if (primary) m_preEcalTuple.assign(*tracks, prePfos, preClusters);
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
              << " or explicitly select EcalConstraintInput=FinalPFO." << endmsg;
      return StatusCode::FAILURE;
    }
  }
  const auto* chargedClusters = selected && m_chargedEcalMeasurement
      ? (m_recordChargedEcalInput == m_recordEcalConstraintClusters
          ? constraintClusters : m_chargedEcalClusters.get()) : nullptr;
  if (selected && primary) {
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
  breakpoint::BreakpointFitter fitter(adapter);
  breakpoint::FitSettings settings;
  settings.intervals = m_intervals.value();
  settings.meanLogLoss = m_meanLoss;
  settings.sigmaLogLoss = m_sigmaLoss;
  settings.seedScale = m_seedScale;
  settings.backwardSeedScale = m_backwardSeedScale;
  settings.captureGaussianModel = true; // passive score for ordinary and truth RTS
  settings.chargedEcalEnergyMode = breakpoint::parseChargedEnergyMode(m_recordChargedEcalEnergyMode);
  breakpoint::FreeLossSettings freeLossControls{m_freeLossMax.value(),
      static_cast<unsigned>(m_freeLossMaxCalls.value()), m_freeLossTolerance.value(),
      std::nullopt, std::nullopt, std::nullopt};
  freeLossControls.chargedEcalEnergyMode = settings.chargedEcalEnergyMode;
  freeLossControls.kickSolver = m_kickSolverName;
  const bool searchLocation = m_kickSolverName != "FixedSite";
  const std::array<bool,3> constraintEnabled{{m_beamSpotConstraint.value(),
      m_chargedEcalMeasurement.value(), m_neutralEcalMeasurement.value()}};
  const bool needTruthData = selected && primary && (m_intervalSelectionName == "Truth" ||
      m_intervalSelectionName == "HitScanAll" ||
      (m_enableTruthOverride && (searchLocation || !settings.intervals.empty())));
  TruthBHLossEventData truthReader; // event-local maps, released after this event
  bool truthPrepared = false;
  std::string truthEventError;
  const gsftruth::G4MaterialStepCollection* truthSteps = nullptr;
  const gsftruth::SimTrackerHitG4StepLinkCollection* truthLinks = nullptr;
  if (selected && primary) {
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
  m_trackIndex = -1;
  for (const auto& track : *tracks) {
    ++m_trackIndex;
    if (!selected) {
      statuses->push_back(0); outputIndices->push_back(-1); backwardOutputIndices->push_back(-1);
      truthResultStatuses->push_back(0); truthRTSIndices->push_back(-1); truthBackwardIndices->push_back(-1);
      freeResultStatuses->push_back(0); freeRTSIndices->push_back(-1); freeBackwardIndices->push_back(-1);
      diffuseStatuses->push_back(0); diffuseIndices->push_back(-1);
      continue;
    }
    m_trackRecoTuple.assign(track, trackTruthAssociations ? *trackTruthAssociations : emptyAssociations, *pidPfos, *ecalClusters,
                            truthSteps, truthLinks);
    m_chargedEcalMeasurementStatus = 0;
    m_chargedEcalMeasurementClusterCount = 0;
    m_chargedEcalMeasurementEnergy = m_chargedEcalMeasurementError = nan;
    m_chargedPfoIndices.clear();
    m_chargedHcal = {};
    m_neutralHcal = {};
    m_chargedEcalClusterIndices.clear();
    m_chargedEcalSelectionError.clear();
    m_recordChargedEcalEffectiveMode.clear();
    if (m_chargedEcalMeasurement) {
      try {
        const auto measurement = breakpoint::collectChargedEnergy(track, *constraintPfos,
            *constraintClusters, *chargedClusters, m_chargedEcalStochasticError.value(),
            m_chargedEcalConstantError.value());
        m_chargedEcalMeasurementStatus = measurement.status;
        if (measurement.status == 2) {
          m_chargedEcalClusterIndices = measurement.clusterIndices;
          m_chargedEcalMeasurementClusterCount = measurement.clusterIndices.size();
          m_chargedEcalMeasurementEnergy = measurement.energy;
          m_chargedEcalMeasurementError = measurement.sigma;
          m_chargedPfoIndices = measurement.pfoIndices;
        }
      } catch (const std::exception& error) {
        m_chargedEcalMeasurementStatus = -1;
        m_chargedEcalSelectionError = error.what();
      }
    }
    // Preserve neutral-cluster observations for diagnostics independently of fit success.
    m_collectedNeutral = {};
    m_collectedNeutralStatus = m_collectedNeutralCount = 0;
    m_collectedNeutralError.clear();
    try {
      m_collectedNeutral = breakpoint::collectNeutralLoss(
          track, *constraintPfos, *constraintClusters,
          m_neutralThetaWindow.value() * 1.e-3,
          m_neutralPhiWindow.value() * 1.e-3,
          m_neutralStochasticError.value(), m_neutralConstantError.value());
      m_collectedNeutralCount = static_cast<int>(m_collectedNeutral.clusterIndices.size());
      m_collectedNeutralStatus = !m_collectedNeutral.hasReference ? 0 :
          (m_collectedNeutralCount == 0 ? 1 : 2);
    } catch (const std::exception& error) {
      m_collectedNeutralStatus = -1;
      m_collectedNeutralError = error.what();
      m_collectedNeutral.energy = m_collectedNeutral.sigmaEnergy = nan;
    }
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
    if (m_verbose) info() << "Calorimeter observation track=" << m_trackIndex
        << " HCALenabled=" << m_includeHcal << " chargedECAL=" << m_chargedEcalMeasurementEnergy
        << " chargedHCAL=" << m_chargedHcal.energy << " chargedTotal=" << m_chargedCaloEnergy
        << " chargedSigma=" << m_chargedCaloError << " neutralECAL=" << m_collectedNeutral.energy
        << " neutralHCAL=" << m_neutralHcal.energy << " neutralTotal=" << m_neutralCaloEnergy
        << " neutralSigma=" << m_neutralCaloError << endmsg;
    int truthRTSIndex = -1, truthBackwardIndex = -1;
    m_freeLossTuple.reset(m_freeLossFit, freeLossControls, settings.sigmaLogLoss);
    m_calo.reset(constraintEnabled,m_freeLossFit,freeLossControls,settings.sigmaLogLoss);
    if (m_runBothCalo) m_ecalOnly.reset(constraintEnabled,m_freeLossFit,freeLossControls,settings.sigmaLogLoss);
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
    for (auto& photon : m_photonCalo) photon.reset();
    m_caloStates[InputKF].assignFromTrack(track, m_bz, 2);
    m_diffuseStatus = 0; m_diffuseIndex = -1; m_diffuseError.clear();
    m_diffusePt = m_diffusePtError = m_diffuseB = m_diffuseBVariance = nan;
    m_diffuseEloss = m_diffuseElossError = nan;
    m_diffuseIPParameters.clear(); m_diffuseIPCovariance.clear();
    m_diffuseLocalChi2.clear(); m_diffuseFilteredB.clear(); m_diffuseSmoothedB.clear();
    m_diffuseHitIndex.clear();
    m_diffusePredictedUnresolved.clear(); m_diffuseFilteredUnresolved.clear();
    m_diffusePredictedMean.clear(); m_diffusePredictedCovariance.clear();
    m_diffuseFilteredMean.clear(); m_diffuseFilteredCovariance.clear();
    m_diffuseSmoothedMean.clear(); m_diffuseSmoothedCovariance.clear();
    m_diffuseTransport.clear(); m_diffuseNoise.clear();
    m_truthLossTreatment = "FixedPhysicalLoss";
    m_truthResultCode = 0;
    m_truthRTSPt = m_truthRTSPtError = m_truthBackwardPt = m_truthBackwardPtError = nan;
    m_truthForwardChi2 = m_truthBackwardChi2 = m_truthSmoothedChi2 = nan;
    m_truthSmoothedStatus = 0; m_truthSmoothedError.clear();
    m_truthForwardLocal.clear(); m_truthBackwardLocal.clear(); m_truthSmoothedLocal.clear();
    m_truthSmoothedMeasurement.clear(); m_truthSmoothedProcess.clear(); m_truthSmoothedNative.clear();
    m_truthSmoothedSeed = nan;
    m_truthRTSParameters.clear(); m_truthRTSCovariance.clear();
    m_truthBackwardParameters.clear(); m_truthBackwardCovariance.clear();
    m_truthPriorSigma = m_kickSMm = m_truthKickSMm = nan;
    m_truthRTSLoss.clear(); m_truthRTSLossVariance.clear();
    m_truthBackwardLoss.clear(); m_truthBackwardLossVariance.clear();
    m_fitStatus = -1;
    m_ordinaryIndex = -1;
    int ordinaryBackwardIndex = -1;
    settings.intervals = m_intervals.value(); // never reuse the previous track's truth-selected list
    bool needTruthLoss = false;
    m_intervalSelectionStatus = 0; m_intervalSelectionError.clear();
    m_selectedIntervals.clear(); m_intervalTruthLoss.clear(); m_intervalTruthZ.clear();
    m_intervalTruthTrack = -1; m_intervalTruthDistance = nan;
    settings.intervalMeanLogLoss.clear();
    m_truthOwnership.reset();
    m_locationScan.reset();
    m_truthOverrideStatus = 0; m_truthG4Track = -1; m_truthMaxDistance = nan;
    m_truthOverrideError.clear(); m_truthIntervals.clear(); m_truthZ.clear(); m_truthB.clear();
    m_truthMomentumBefore.clear(); m_truthEbremLoss.clear(); m_truthTX0.clear();
    m_truthFirstStep.clear(); m_truthLastStep.clear();
    m_truthStartFraction.clear(); m_truthEndFraction.clear();
    m_seedHitIndices.clear();
    m_persistentHits.clear();
    m_sixPredictedMean.clear(); m_sixPredictedCov.clear();
    m_sixFilteredMean.clear(); m_sixFilteredCov.clear();
    m_sixSmoothedMean.clear(); m_sixSmoothedCov.clear();
    m_sixTransport.clear(); m_sixNoise.clear();
    m_kfPt = m_kfPtError = m_fitPt = m_fitPtError = m_fitChi2 = nan;
    m_referencePt = m_referencePtError = nan;
    m_backwardPt = m_backwardPtError = m_backwardTotalChi2 = m_smoothedTotalChi2 = m_smoothedSeedChi2 = nan;
    m_backwardSeedForwardChi2 = m_backwardReferencePt = m_backwardReferencePtError = nan;
    m_smoothedChi2Status=0;
    m_smoothedChi2Error.clear();
    m_smoothedChi2.clear();m_smoothedMeasurementChi2.clear();m_smoothedProcessChi2.clear();m_smoothedNativeChi2.clear();
    m_backwardLoss.clear();m_backwardLossVariance.clear();
    m_hitCount = 0;
    m_hitCell.clear(); m_hitR.clear(); m_hitZ.clear(); m_localChi2.clear();
    m_filteredKappa.clear(); m_smoothedKappa.clear();
    m_filteredVariance.clear(); m_smoothedVariance.clear();
    m_backwardKappa.clear(); m_backwardVariance.clear(); m_backwardChi2.clear();
    m_backwardPredictedKappa.clear(); m_backwardPredictedVariance.clear();
    m_rtsLoss.clear(); m_rtsLossVariance.clear();
    m_breakpointIndex.clear(); m_priorLoss.clear(); m_localLoss.clear();
    m_localVariance.clear(); m_fittedLoss.clear(); m_lossVariance.clear(); m_closure.clear();
    for (const auto& state : track.getTrackStates())
      if (state.location == 1 && state.omega != 0) {
        m_kfPt = std::abs(m_bz * 2.99792458e-4 / state.omega);
        m_kfPtError = breakpoint::transverseMomentumError(state, m_bz);
      }
    auto finishRow = [&]() {
      statuses->push_back(m_fitStatus);
      outputIndices->push_back(m_ordinaryIndex);
      backwardOutputIndices->push_back(ordinaryBackwardIndex);
      truthResultStatuses->push_back(m_truthResultCode);
      truthRTSIndices->push_back(truthRTSIndex);
      truthBackwardIndices->push_back(truthBackwardIndex);
      freeResultStatuses->push_back(m_freeLossTracks.status());
      freeRTSIndices->push_back(m_freeLossTracks.rtsIndex());
      freeBackwardIndices->push_back(m_freeLossTracks.backwardIndex());
      diffuseStatuses->push_back(m_diffuseStatus);
      diffuseIndices->push_back(m_diffuseIndex);
      m_calo.prepareScores();
      if (m_runBothCalo) m_ecalOnly.prepareScores();
      return m_tree->Fill() >= 0;
    };
    m_electronTrackSelected = !m_selectTruthElectrons ? 0 :
        (m_electronSelection.accepts(m_trackIndex) ? 1 : -1);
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
      m_hitCount = hits.size();
      for (auto hit : hits) {
        auto p = hit.getPosition();
        m_hitCell.push_back(hit.getCellID());
        m_hitR.push_back(std::hypot(p.x, p.y));
        m_hitZ.push_back(p.z);
      }
      // One association-driven truth match can serve interval selection and the
      // optional truth-centered fit. Ordinary fitting receives ONLY the indices,
      // never the truth loss center/variance, from Truth interval selection.
      TruthBreakpointMatch ownedMatch;
      auto& match = ownedMatch.hooks;
      bool matchedTruth = false;
      std::string matchError;
      auto matchTruth = [&]() {
        if (!matchedTruth) {
          if (!m_truthNavigator) {
            m_truthNavigator = std::make_unique<TGeoNavigator>(&dd4hep::Detector::getInstance().manager());
            m_truthNavigator->BuildCache();
            m_truthNavigator->GetCache()->BuildInfoBranch();
          }
          matchedTruth = truthReader.matchBreakpoints(hits, m_truthEndpointDistance,
              *m_truthNavigator, ownedMatch, matchError);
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
      auto locationObservations = [&](bool ecalOnly=false) {
        auto observations=settings;
        if (m_beamSpotConstraint) observations.beamSpot=m_recordBeamSpotSettings;
        if (m_chargedEcalMeasurement && m_chargedEcalMeasurementStatus==2)
          observations.chargedEcalEnergy=ecalOnly
              ? std::make_pair(m_chargedEcalMeasurementEnergy,m_chargedEcalMeasurementError)
              : std::make_pair(m_chargedCaloEnergy,m_chargedCaloError);
        if (m_collectedNeutralStatus==2)
          observations.neutralEcalEnergy=ecalOnly
              ? std::make_pair(m_collectedNeutral.energy,m_collectedNeutral.sigmaEnergy)
              : std::make_pair(m_neutralCaloEnergy,m_neutralCaloError);
        observations.delayedNeutral=m_delayedNeutralExperiment;
        return observations;
      };
      auto runCaloReferences = [&](breakpoint::CalorimeterFitTuple& calo,bool ecalOnly) {
      // This reference must survive truth-location and breakpoint-fit failures.
      try {
        calo.null110.run(fitter,hits,locationObservations(ecalOnly),freeLossControls,
                              m_bz,std::nullopt,false,{},true);
        if (m_verbose) {
          std::ostringstream dump;
          dump << std::setprecision(17) << "Null110 mode="<<(ecalOnly ? "ECAL" : "primary")<<" event=" << m_event << " track=" << m_trackIndex;
          for (std::size_t i=0;i<calo.null110.setup.size();++i)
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
        calo.null110.truthError=failure.what();
        warning() << "Null110 reference failed; ordinary endpoints unchanged: " << failure.what() << endmsg;
      }
      // H_F must not inherit a material candidate or depend on truth-hook success.
      if (m_beamFsrLoss) {
        try {
          auto variant=locationObservations(ecalOnly);
          if (!variant.beamSpot || !variant.chargedEcalEnergy)
            throw std::runtime_error("FSR-only110 requires beam and charged ECAL observations");
          variant.intervals.clear();variant.intervalMeanLogLoss.clear();
          variant.beamSpotFsrLoss=true;variant.delayedNeutral=false;
          variant.resolvedEcalSum=variant.chargedEcalEnergyMode==breakpoint::ChargedEnergyMode::ElectronPhoton
              && variant.neutralEcalEnergy.has_value();
          calo.fsrOnlyResolvedSum=breakpoint::combineResolvedEcalMeasurements(variant,true);
          variant.resolvedEcalSum=false;variant.neutralEcalEnergy.reset();
          variant.chargedEcalEnergyMode=breakpoint::ChargedEnergyMode::ElectronOnly;
          calo.fsrOnlyEnergy=variant.chargedEcalEnergy->first;
          calo.fsrOnlyError=variant.chargedEcalEnergy->second;
          auto experiment=fitter.fit(hits,variant,false);
          const auto& fit=experiment.rts;
          if (!fit.beamFsr || !fit.breakpoints.empty() || !fit.persistentHits.empty())
            throw std::runtime_error("FSR-only110 requires a 5D fit without material breakpoints");
          calo.fsrOnly110.assign(*fit.beamFsr,3);
          assignFsrMaterial(calo.fsrOnly110, fit);
          calo.fsrOnlyDimensions=fit.beamFsr->likelihood.measurementDimensions;
          if (m_verbose) {
            info()<<std::setprecision(17)<<"FsrOnly110 mode="<<(ecalOnly ? "ECAL" : "primary")<<" event="<<m_event<<" track="<<m_trackIndex
                  <<" energy="<<calo.fsrOnly110.energy<<" variance="<<calo.fsrOnly110.variance
                  <<" observed="<<calo.fsrOnlyEnergy<<" error="<<calo.fsrOnlyError
                  <<" resolvedSum="<<calo.fsrOnlyResolvedSum<<" boundary="<<calo.fsrOnly110.active
                  <<" closure="<<calo.fsrOnly110.closure<<" nll2="<<calo.fsrOnly110.nll2<<endmsg;
            for (std::size_t node=0;node<fit.smoothed.size();++node) {
              const auto& state=fit.smoothed[node];std::ostringstream dump;
              dump<<std::setprecision(17)<<"FsrOnly110State hit="<<node<<" mean=[";
              for (int j=0;j<5;++j) dump<<state.mean(j,0)<<' ';
              dump<<"] covariance=[";
              for (int i=0;i<5;++i) for (int j=0;j<5;++j) dump<<state.covariance(i,j)<<' ';
              dump<<']';info()<<dump.str()<<endmsg;
            }
          }
        } catch (const std::exception& failure) {
          calo.fsrOnly110.status=-2;calo.fsrOnly110.error=failure.what();
          warning()<<"FSR-only110 failed; ordinary endpoints unchanged: "<<failure.what()<<endmsg;
        }
      }
      };
      if (primary) {
        if (m_runBothCalo) runCaloReferences(m_ecalOnly,true);
        runCaloReferences(m_calo,false);
      }
      if (searchLocation) {
        m_intervalSelectionStatus = 7; // material location reconstructed by the selected solver
      } else if (m_intervalSelectionName == "Truth") {
        if (!truthPrepared) {
          m_intervalSelectionStatus = -1;
          m_intervalSelectionError = truthEventError;
          throw std::runtime_error("Truth interval input: " + truthEventError);
        }
        if (!matchTruth()) {
          m_intervalSelectionStatus = -2;
          m_intervalSelectionError = matchError;
          throw std::runtime_error("Truth interval association: " + matchError);
        }
        m_intervalTruthTrack = match.g4TrackID;
        m_intervalTruthDistance = match.maxEndpointDistance;
        // One shared physical breakpoint: largest eligible layer-owned loss;
        // ties keep the innermost hit. Unowned emissions remain in the tuple.
        const auto* largest = largestOwnedBreakpoint();
        if (largest) {
          settings.intervals.push_back(largest->hitIndex);
          m_intervalTruthLoss.push_back(largest->ebremLoss);
          m_intervalTruthZ.push_back(largest->retainedFraction);
        }
        m_intervalSelectionStatus = largest ? 2 : ownedMatch.emissions.empty() ? 3 : 4;
      } else if (m_intervalSelectionName=="HitScanAll") {
        auto observations=locationObservations();
        std::optional<int> owner;
        std::string referenceError;
        try {
          if (!truthPrepared) throw std::runtime_error(truthEventError);
          if (!matchTruth()) throw std::runtime_error(matchError);
          const auto* largest=largestOwnedBreakpoint();
          owner=largest ? largest->hitIndex : -1;
        } catch (const std::exception& failure) { referenceError=failure.what(); }
        m_locationScan.run(fitter,hits,observations,freeLossControls,m_bz,owner,m_neutralEcalMeasurement.value());
        if (!referenceError.empty()) m_locationScan.truthError=referenceError;
        m_intervalSelectionStatus=6; // Diagnostic only: no selected interval or published refit.
        m_fitStatus=2;
        if (m_verbose) info() << "LocationScan event=" << m_event << " track=" << m_trackIndex
            << " points=" << m_locationScan.pointCount << " entries=" << m_locationScan.setup.size()
            << " truth_point=" << m_locationScan.truthPoint << "; no location selected" << endmsg;
        if (!finishRow()) return StatusCode::FAILURE;
        continue;
      } else {
        m_intervalSelectionStatus = 1;
      }
      m_selectedIntervals = settings.intervals;
      needTruthLoss = m_enableTruthOverride && (searchLocation || !settings.intervals.empty());
      if (m_verbose) {
        std::ostringstream selection;
        selection << "event=" << m_event << " track=" << m_trackIndex
                  << " intervalSelection=" << m_intervalSelectionName << " intervals=[";
        for (int i : settings.intervals) selection << i << ' ';
        selection << "] kickSolver=" << m_kickSolverName << " configured fixed b=" << settings.meanLogLoss;
        info() << selection.str() << endmsg;
      }
      const auto seedIndices = adapter.seedHitIndices(hits);
      m_seedHitIndices.assign(seedIndices.begin(), seedIndices.end());
      if (m_verbose) info() << "event=" << m_event << " track=" << m_trackIndex
          << " seed=" << m_seedSelectionName << " ordered-hit indices="
          << seedIndices[0] << ',' << seedIndices[1] << ',' << seedIndices[2] << endmsg;
      // Baseline families never inherit optional observations.
      auto optimize = [&](const breakpoint::FitSettings& variant, bool backward) {
        auto controls = freeLossControls;
        controls.beamSpot = variant.beamSpot;
        controls.chargedEcalEnergy = variant.chargedEcalEnergy;
        controls.chargedEcalEnergyMode = variant.chargedEcalEnergyMode;
        controls.neutralEcalEnergy = variant.neutralEcalEnergy;
        return breakpoint::FreeLossFitter(fitter).fit(hits, variant, controls, backward);
      };
      std::optional<breakpoint::FreeLossFitResult> primarySearch;
      if (searchLocation) {
        primarySearch = optimize(settings, m_ordinaryBackwardFilter || m_freeLossBackwardFilter);
        if (!primarySearch->fitted) {
          m_intervalSelectionStatus = -3;
          m_intervalSelectionError = primarySearch->diagnostics.error;
          if (m_freeLossFit) m_freeLossTuple.assign(primarySearch->diagnostics);
          throw std::runtime_error(m_intervalSelectionError);
        }
      }
      const auto paired = searchLocation ? *primarySearch->fitted :
          fitter.fit(hits, settings, m_ordinaryBackwardFilter);
      const bool material = searchLocation || !settings.intervals.empty();
      std::optional<breakpoint::PairedFitResult> freePair;
      std::optional<breakpoint::TrackLikelihoodResult> optimizedLikelihood;
      bool freeKFFallback = false;
      if (m_freeLossFit) {
        auto freeFit = searchLocation ? std::move(*primarySearch) :
            optimize(settings, m_freeLossBackwardFilter);
        m_freeLossTuple.assign(freeFit.diagnostics);
        if (freeFit.diagnostics.status == breakpoint::FreeLossStatus::Applied)
          optimizedLikelihood = freeFit.diagnostics.likelihood;
        freePair = std::move(freeFit.fitted);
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
      const auto& fit=paired.rts;
      m_kickSMm = fit.kickSMm;
      if (searchLocation && !fit.breakpoints.empty()) m_selectedIntervals = {fit.breakpoints.front().index};
      const auto* inward=m_ordinaryBackwardFilter && paired.backward ? &*paired.backward : nullptr;
      m_ordinaryLikelihood.assign(fit);
      if (!std::isfinite(fit.ip.omega) || fit.ip.omega == 0)
        throw std::runtime_error("Invalid IP curvature");
      m_fitPt = std::abs(m_bz * 2.99792458e-4 / fit.ip.omega);
      m_fitPtError = breakpoint::transverseMomentumError(fit.ip, m_bz);
      if (inward) {
        if (!std::isfinite(inward->ip.omega) || inward->ip.omega==0)
          throw std::runtime_error("Invalid backward IP curvature");
        m_backwardPt=std::abs(m_bz*2.99792458e-4/inward->ip.omega);
        m_backwardPtError = breakpoint::transverseMomentumError(inward->ip, m_bz);
        m_backwardTotalChi2=std::accumulate(inward->backwardChi2.begin(),inward->backwardChi2.end(),0.);
        m_backwardSeedForwardChi2=inward->chi2;
      }
      m_smoothedTotalChi2=fit.smoothedTotalChi2;m_smoothedSeedChi2=fit.smoothedSeedChi2;
      m_smoothedChi2=fit.smoothedChi2;m_smoothedMeasurementChi2=fit.smoothedMeasurementChi2;
      m_smoothedProcessChi2=fit.smoothedProcessChi2;m_smoothedNativeChi2=fit.smoothedNativeMeasurementChi2;
      m_smoothedChi2Status=fit.smoothedChi2Status;m_smoothedChi2Error=fit.smoothedChi2Error;
      if(m_smoothedChi2Status!=1) warning()<<"Smoothed chi2 unavailable: "<<m_smoothedChi2Error<<endmsg;
      if (inward) for(const auto& loss:inward->breakpoints) {
        m_backwardLoss.push_back(loss.fittedLogLoss);m_backwardLossVariance.push_back(loss.fittedVariance);
      }
      m_fitChi2 = fit.chi2;
      if (m_verifyReference) {
        const auto reference = adapter.referenceKF(hits, m_seedScale,false);
        if (inward) {
          const auto backwardReference = adapter.referenceKF(hits,m_seedScale,true);
          m_backwardReferencePt=std::abs(m_bz*2.99792458e-4/backwardReference.omega);
          m_backwardReferencePtError = breakpoint::transverseMomentumError(backwardReference, m_bz);
        }
        m_referencePt = std::abs(m_bz * 2.99792458e-4 / reference.omega);
        m_referencePtError = breakpoint::transverseMomentumError(reference, m_bz);
        if (!material &&
            (std::abs(m_fitPt / m_referencePt - 1) > 1.e-4 ||
             (inward && m_backwardSeedScale == 1.0 &&
              std::abs(m_backwardPt / m_backwardReferencePt - 1) > 1.e-4)))
          throw std::runtime_error("Empty-breakpoint/native-KF pT regression failed");
        info() << "event=" << m_event << " track=" << m_trackIndex
               << " breakpointPt=" << m_fitPt << " referenceKFPt=" << m_referencePt << endmsg;
      }
      m_localChi2 = fit.localChi2;
      m_persistentHits = fit.persistentHits;
      const auto appendMatrix = [](std::vector<double>& values, const TMatrixD& matrix) {
        for (int row = 0; row < matrix.GetNrows(); ++row)
          for (int col = 0; col < matrix.GetNcols(); ++col) values.push_back(matrix(row, col));
      };
      for (std::size_t j = 0; j < fit.persistentHits.size(); ++j) {
        appendMatrix(m_sixPredictedMean, fit.persistentPredicted[j].mean);
        appendMatrix(m_sixPredictedCov, fit.persistentPredicted[j].covariance);
        appendMatrix(m_sixFilteredMean, fit.persistentFiltered[j].mean);
        appendMatrix(m_sixFilteredCov, fit.persistentFiltered[j].covariance);
        appendMatrix(m_sixSmoothedMean, fit.persistentSmoothed[j].mean);
        appendMatrix(m_sixSmoothedCov, fit.persistentSmoothed[j].covariance);
        appendMatrix(m_sixTransport, fit.persistentTransport[j]);
        appendMatrix(m_sixNoise, fit.persistentNoise[j]);
        if (m_verbose) {
          for (const auto& named : std::vector<std::pair<const char*, const breakpoint::LossTrackState*>>{
              {"predicted6D", &fit.persistentPredicted[j]},
              {"filtered6D", &fit.persistentFiltered[j]},
              {"smoothed6D", &fit.persistentSmoothed[j]}}) {
            std::ostringstream dump;
            dump << std::setprecision(17) << named.first << " owner=" << fit.breakpoints.front().index
                 << " hit=" << fit.persistentHits[j] << " mean=[";
            for (int row = 0; row < 6; ++row) dump << named.second->mean(row, 0) << ' ';
            dump << "] covariance(row-major)=[";
            for (int row = 0; row < 6; ++row)
              for (int col = 0; col < 6; ++col) dump << named.second->covariance(row, col) << ' ';
            dump << ']';
            info() << dump.str() << endmsg;
          }
        }
      }
      if (inward) m_backwardChi2 = inward->backwardChi2;
      for (std::size_t i = 0; i < hits.size(); ++i) {
        m_filteredKappa.push_back(fit.filtered[i].mean(2, 0));
        m_filteredVariance.push_back(fit.filtered[i].covariance(2, 2));
        if (!fit.smoothed.empty()) {
          m_smoothedKappa.push_back(fit.smoothed[i].mean(2, 0));
          m_smoothedVariance.push_back(fit.smoothed[i].covariance(2, 2));
        }
        if (inward && !inward->backwardFiltered.empty()) {
          m_backwardKappa.push_back(inward->backwardFiltered[i].mean(2, 0));
          m_backwardVariance.push_back(inward->backwardFiltered[i].covariance(2, 2));
          m_backwardPredictedKappa.push_back(inward->backwardPredicted[i].mean(2, 0));
          m_backwardPredictedVariance.push_back(inward->backwardPredicted[i].covariance(2, 2));
        }
        if (m_verbose) info() << "event=" << m_event << " track=" << m_trackIndex
            << " hit=" << i << " r=" << m_hitR[i] << " localChi2=" << m_localChi2[i]
            << " filtered=" << m_filteredKappa.back() << " endpoint=" << fit.endpoint[i].mean(2, 0)
            << " varFiltered=" << m_filteredVariance.back()
            << " varEndpoint=" << fit.endpoint[i].covariance(2, 2) << endmsg;
        if (m_verbose) {
          // Complete state/covariance dumps make selected-interval mechanics
          // auditable without reducing them to only a curvature error bar.
          std::vector<std::pair<const char*, const breakpoint::TrackState*>> states{
              {"predicted", &fit.predicted[i]}, {"filtered", &fit.filtered[i]}};
          if (!fit.smoothed.empty()) states.push_back({"smoothed", &fit.smoothed[i]});
          if (inward && !inward->backwardFiltered.empty()) {
            states.push_back({"backward_predicted", &inward->backwardPredicted[i]});
            states.push_back({"backward_filtered", &inward->backwardFiltered[i]});
          }
          for (const auto& named : states) {
            std::ostringstream dump;
            dump << std::setprecision(17) << named.first << " hit=" << i << " mean=[";
            for (int row = 0; row < 5; ++row) dump << named.second->mean(row, 0) << ' ';
            dump << "] covariance(row-major)=[";
            for (int row = 0; row < 5; ++row)
              for (int col = 0; col < 5; ++col) dump << named.second->covariance(row, col) << ' ';
            dump << ']';
            info() << dump.str() << endmsg;
          }
        }
      }
      for (const auto& loss : fit.breakpoints) {
        m_breakpointIndex.push_back(loss.index);
        m_priorLoss.push_back(nan);
        m_localLoss.push_back(loss.localLogLoss);
        m_localVariance.push_back(loss.localVariance);
        m_fittedLoss.push_back(loss.fittedLogLoss);
        m_lossVariance.push_back(loss.fittedVariance);
        m_closure.push_back(loss.covarianceClosure);
        if (m_verbose) info() << "breakpoint=" << loss.index << " s_mm=" << fit.kickSMm
            << " local=" << loss.localLogLoss << " fitted=" << loss.fittedLogLoss
            << " variance=" << loss.fittedVariance << " closure=" << loss.covarianceClosure << endmsg;
      }
      m_rtsLoss = m_fittedLoss;
      m_rtsLossVariance = m_lossVariance;
      m_ordinaryIndex = publishTrack(*output, fit, hits, m_bz, fit.smoothedTotalChi2,
                                     adapter, m_caloStates[OrdinaryRTS]);
      m_fitStatus = 1;
      if (primary) m_photonCalo[0].assign(fit,adapter);
      if (inward) ordinaryBackwardIndex = publishTrack(*backwardOutput, *inward, hits, m_bz,
              m_backwardTotalChi2, adapter, m_caloStates[OrdinaryBackward]);

      // Retain the disabled collection's historical ordinary-copy convention.
      if (primary) {
        m_diffuseStatus = material ? 0 : 1;
        m_diffuseIndex = publishTrack(*diffuseRTSOutput, fit, hits, m_bz,
                                      fit.smoothedTotalChi2, adapter, m_caloStates[DiffuseRTS]);
      }
      m_diffusePt = m_fitPt;
      m_diffusePtError = m_fitPtError;
      m_diffuseIPParameters = {fit.ip.D0, fit.ip.phi, fit.ip.omega, fit.ip.Z0, fit.ip.tanLambda};
      m_diffuseIPCovariance.assign(fit.ip.covMatrix.begin(), fit.ip.covMatrix.end());

      // Never replace ordinary results. A failed/unsupported optimization
      // copies CompleteTracks itself, not a breakpoint or fresh KF refit.
      const auto& freeResult = freePair ? *freePair : paired;
      if (freeKFFallback) {
        m_freeLikelihood.invalidate("Free-loss output is input KF fallback; no breakpoint likelihood");
        try {
          const int rtsIndex = freeRTSOutput->size();
          const int backwardIndex = m_freeLossBackwardFilter ? freeBackwardOutput->size() : -1;
          m_freeLossTracks.assignKF(track, m_bz, rtsIndex, backwardIndex);
          freeRTSOutput->push_back(track.clone());
          if (backwardIndex >= 0) freeBackwardOutput->push_back(track.clone());
          m_caloStates[FreeRTS].assignFromTrack(track, m_bz, 2);
          if (backwardIndex >= 0) m_caloStates[FreeBackward].assignFromTrack(track, m_bz, 2);
          if (m_verbose) info() << "FreeLoss KF fallback event=" << m_event
              << " track=" << m_trackIndex << " inputPt=" << m_kfPt << endmsg;
        } catch (const std::exception& error) {
          m_freeLossTracks.reset();
          warning() << "Ordinary pair retained; input KF fallback unavailable: "
                    << error.what() << endmsg;
        }
      } else {
        if (freePair) {
          // The accepted Minuit trial already used this exact normalized
          // objective. Do not silently replace it with a different score.
          if (!optimizedLikelihood) m_freeLikelihood.invalidate("Accepted free fit has no likelihood");
          else {
            try { m_freeLikelihood.assign(*optimizedLikelihood); }
            catch (const std::exception& error) { m_freeLikelihood.invalidate(error.what()); }
          }
        } else {
          m_freeLikelihood = m_ordinaryLikelihood; // free fit off or no interval
        }
        const int freeRTSIndex = publishTrack(*freeRTSOutput, freeResult.rts, hits, m_bz,
                                              freeResult.rts.smoothedTotalChi2, adapter,
                                              m_caloStates[FreeRTS]);
        int freeBackwardIndex = -1;
        if (m_freeLossBackwardFilter && freeResult.backward) {
          const double freeBackwardChi2 = std::accumulate(freeResult.backward->backwardChi2.begin(),
                                                         freeResult.backward->backwardChi2.end(), 0.);
          freeBackwardIndex = publishTrack(*freeBackwardOutput, *freeResult.backward, hits,
                                           m_bz, freeBackwardChi2, adapter,
                                           m_caloStates[FreeBackward]);
        }
        m_freeLossTracks.assign(freeResult, m_bz, freePair ? 2 : 1, freeRTSIndex, freeBackwardIndex);
        if (primary) m_photonCalo[1].assign(freeResult.rts,adapter);
      }
      using Constrained=std::array<std::optional<breakpoint::PairedFitResult>,6>;
      auto runCaloConstraints = [&](breakpoint::CalorimeterFitTuple& calo,bool ecalOnly,
                                    const Constrained* sharedBeam) {
      Constrained constrained;
      const double chargedEnergy=ecalOnly ? m_chargedEcalMeasurementEnergy : m_chargedCaloEnergy;
      const double chargedError=ecalOnly ? m_chargedEcalMeasurementError : m_chargedCaloError;
      const double neutralEnergy=ecalOnly ? m_collectedNeutral.energy : m_neutralCaloEnergy;
      const double neutralError=ecalOnly ? m_collectedNeutral.sigmaEnergy : m_neutralCaloError;
      std::array<breakpoint::FitSettings, 2> cumulative{{settings, settings}};
      const auto chargedMode = !material ? breakpoint::ChargedEnergyMode::ElectronOnly
          : settings.chargedEcalEnergyMode;
      const bool resolvedSum = breakpoint::useResolvedEcalSum(chargedMode,
          material, m_collectedNeutralStatus == 2);
      m_recordChargedEcalEffectiveMode = chargedMode == breakpoint::ChargedEnergyMode::ElectronPhoton
          ? "ElectronPhoton" : "ElectronOnly";
      for (auto& variant : cumulative) variant.chargedEcalEnergyMode = chargedMode;
      std::array<const breakpoint::PairedFitResult*, 2> previous{{
          &paired, freeKFFallback ? nullptr : &freeResult}};
      int requestedMask = sharedBeam && constraintEnabled[0] ? 1 : 0;
      if (sharedBeam) for (std::size_t method=0;method<2;++method) {
        if ((*sharedBeam)[method]) {
          previous[method]=&*(*sharedBeam)[method];
          cumulative[method].beamSpot=(*sharedBeam)[method]->rts.beamSpot ?
              std::optional<breakpoint::BeamSpotSettings>(m_recordBeamSpotSettings) : std::nullopt;
        }
      }
      for (std::size_t kind=sharedBeam ? 1 : 0; kind<constraintEnabled.size(); ++kind) {
        if (!constraintEnabled[kind]) continue;
        requestedMask |= 1 << kind;
        for (std::size_t method=0; method<2; ++method) {
          const std::size_t i = 2*kind+method;
          auto variant = cumulative[method];
          bool available = false;
          if (kind == 0) {
            variant.beamSpot = m_recordBeamSpotSettings;
            available = true;
          } else {
            if (kind == 1 && m_chargedEcalMeasurementStatus == 2) {
              variant.chargedEcalEnergy = std::make_pair(
                  chargedEnergy, chargedError);
              // Raw parts enter the shared sum projection, even with the neutral switch off.
              if (resolvedSum) {
                variant.resolvedEcalSum = true;
                variant.neutralEcalEnergy = std::make_pair(
                    neutralEnergy, neutralError);
              }
              available = true;
            } else if (kind == 2 && material && m_collectedNeutralStatus == 2) {
              // Refit the separate observations; never add neutral on top of the sum.
              variant.resolvedEcalSum = false;
              variant.chargedEcalEnergyMode = breakpoint::ChargedEnergyMode::ElectronOnly;
              variant.neutralEcalEnergy = std::make_pair(
                  neutralEnergy, neutralError);
              if (method == 1) variant.delayedNeutral = m_delayedNeutralExperiment;
              available = true;
            }
          }
          calo.status[i] = available ? 2 : 1;
          calo.requestedMask[i] = requestedMask;
          bool optimized = false;
          try {
            if (available) {
              if (!searchLocation && method == 0) {
                constrained[i] = fitter.fit(hits, variant, false);
              } else if (method == 1 && (!m_freeLossFit || !material ||
                         (searchLocation && !(kind==2 && variant.delayedNeutral)))) {
                if (!constrained[2*kind]) throw std::runtime_error("Constrained ordinary fit unavailable");
                constrained[i] = constrained[2*kind];
                optimized = searchLocation && m_freeLossFit;
              } else {
                auto optimizedFit = optimize(variant, false);
                if (method == 1 || (searchLocation && m_freeLossFit))
                  calo.optimization[kind].assign(optimizedFit.diagnostics);
                if (!optimizedFit.fitted) throw std::runtime_error(optimizedFit.diagnostics.error);
                constrained[i] = std::move(optimizedFit.fitted);
                optimized = true;
              }
              cumulative[method] = variant;
              previous[method] = &*constrained[i];
            }
          } catch (const std::exception& error) {
            calo.status[i] = -1;
            calo.error[i] = error.what();
            warning() << constraintPrefixes[i] << error.what() << "; retain previous constraint stage" << endmsg;
          }
          // Missing/failed new measurements preserve earlier accepted constraints.
          if (!previous[method]) {
            const int index = ecalOnly ? -1 : constraintOutputs[i]->size();
            calo.tracks[i].assignKF(track, m_bz, index, -1);
            if (!ecalOnly) constraintOutputs[i]->push_back(track.clone());
            calo.calo[i].assignFromTrack(track, m_bz, 2);
          } else {
            const auto& endpoint = *previous[method];
            calo.mask[i] = (endpoint.rts.beamSpot ? 1 : 0)
                | (endpoint.rts.chargedEcalStep ? 2 : 0) | (endpoint.rts.neutralEcal ? 4 : 0);
            int index=-1;
            if (ecalOnly) recordCalorimeterState(endpoint.rts,hits,m_bz,adapter,calo.calo[i]);
            else index=publishTrack(*constraintOutputs[i],endpoint.rts,hits,m_bz,
                endpoint.rts.smoothedTotalChi2,adapter,calo.calo[i]);
            calo.tracks[i].assign(endpoint, m_bz,
                constrained[i] && (method == 0 || optimized) ? 2 : 1, index, -1);
            if (method == 0) calo.likelihood[kind].assign(endpoint.rts);
            if (kind == 0 && endpoint.rts.beamSpot) {
              m_beamMeasurements[method] = *endpoint.rts.beamSpot;
              m_beamApplied[method] = true;
            }
          }
        }
      }
      if (m_beamFsrLoss) {
        if (!sharedBeam) {
        if (!freeKFFallback) {
          calo.fsr.assignElectron(0,freeResult.rts.ip);
          assignFsrMaterial(calo.fsr.families[0], freeResult.rts);
        }
        if (constrained[1]) {calo.fsr.assignElectron(1,constrained[1]->rts.ip);assignFsrMaterial(calo.fsr.families[1], constrained[1]->rts);calo.fsr.families[1].mask=1;}
        calo.fsr.families[0].error=calo.fsr.families[1].error="FSR undetermined without ECAL; tracker-only endpoint retained";
        }
        std::shared_ptr<breakpoint::BeamSpotFsrResult> previousFsr;
        for(int stage=2;stage<4;++stage) {
          try {
            if(!m_chargedEcalMeasurement || m_chargedEcalMeasurementStatus!=2 || !m_beamSpotConstraint)
              throw std::runtime_error("Beam/charged ECAL observation unavailable");
            if(stage==3 && !m_neutralEcalMeasurement)
              throw std::runtime_error("Separate neutral stage disabled");
            if(stage==3 && m_collectedNeutralStatus!=2) {
              if(!previousFsr)throw std::runtime_error("No neutral or previous FSR result");
              calo.fsr.families[stage]=calo.fsr.families[stage-1];
              calo.fsr.families[stage].status=3;
              calo.fsr.families[stage].error="No neutral observation; retained110 without another update";continue;
            }
            auto variant=settings;variant.beamSpot=m_recordBeamSpotSettings;
            variant.beamSpotFsrLoss=true;variant.resolvedEcalSum=false;variant.delayedNeutral=false;
            variant.chargedEcalEnergy=std::make_pair(chargedEnergy,chargedError);
            variant.neutralEcalEnergy.reset();
            variant.chargedEcalEnergyMode=stage==2 && material
                ? breakpoint::ChargedEnergyMode::ElectronPhoton : breakpoint::ChargedEnergyMode::ElectronOnly;
            if(m_collectedNeutralStatus==2) {
              if(stage==2) {
                variant.chargedEcalEnergy->first+=neutralEnergy;
                variant.chargedEcalEnergy->second=std::hypot(variant.chargedEcalEnergy->second,neutralError);
              } else variant.neutralEcalEnergy=std::make_pair(neutralEnergy,neutralError);
            }
            breakpoint::PairedFitResult experiment;
            if(!material || (!searchLocation && !m_freeLossFit)) experiment=fitter.fit(hits,variant,false);
            else {
              auto fitted=optimize(variant,false);
              if(!fitted.fitted) {
                std::map<std::string,int> failures;
                for(const auto& trial:fitted.diagnostics.trials)if(!trial.valid)++failures[trial.error];
                std::ostringstream detail;detail<<fitted.diagnostics.error;
                for(const auto& failure:failures)detail<<"; "<<failure.second<<" trials: "<<failure.first;
                throw std::runtime_error(detail.str());
              }
              experiment=std::move(*fitted.fitted);
              if (stage==2) calo.materialFsrOptimized=true;
            }
            previousFsr=experiment.rts.beamFsr;
            if(!previousFsr)throw std::runtime_error("Missing FSR diagnostics");
            calo.fsr.assign(stage,*previousFsr,stage==2 ? 3 : 7);
            assignFsrMaterial(calo.fsr.families[stage], experiment.rts);
            if(m_verbose) {
              info()<<std::setprecision(17)<<"BeamSpotFSR mode="<<(ecalOnly ? "ECAL" : "primary")<<" event="<<m_event<<" track="<<m_trackIndex
                    <<" setup="<<(stage==2 ? 110 : 111)<<" energy="<<previousFsr->energy
                    <<" variance="<<previousFsr->variance<<" primaryEcal="<<previousFsr->firstEcalPart
                    <<" neutral="<<previousFsr->neutralPart<<" boundary="<<previousFsr->activeMask
                    <<" materialClosure="<<previousFsr->materialClosure<<" closure="<<previousFsr->nonlinearClosure<<" nll2="<<previousFsr->likelihood.nll2<<endmsg;
              for(std::size_t node=0;node<experiment.rts.smoothed.size();++node) {
                const auto& state=experiment.rts.smoothed[node];std::ostringstream dump;
                dump<<std::setprecision(17)<<"BeamSpotFSRState hit="<<node<<" mean=[";
                for(int j=0;j<5;++j)dump<<state.mean(j,0)<<' ';
                dump<<"] covariance=[";for(int i=0;i<5;++i)for(int j=0;j<5;++j)dump<<state.covariance(i,j)<<' ';
                dump<<']';info()<<dump.str()<<endmsg;
              }
            }
          } catch(const std::exception& failure) {
            calo.fsr.families[stage].status=-2;calo.fsr.families[stage].error=failure.what();
            warning()<<"BeamSpotFSR setup="<<(stage==2 ? 110 : 111)<<" failed: "<<failure.what()<<endmsg;
          }
        }
      }
      return constrained;
      };
      const auto constrained=runCaloConstraints(m_calo,false,nullptr);
      Constrained ecalOnlyConstrained;
      if (m_runBothCalo) ecalOnlyConstrained=runCaloConstraints(m_ecalOnly,true,&constrained);
      std::vector<std::pair<std::string, const breakpoint::FitResult*>> diagnosticFits{
          {"ordinary", &fit}, {"free_loss", freeKFFallback ? nullptr : &freeResult.rts}};
      for (std::size_t i=0; i<constrained.size(); ++i)
        if (constrained[i]) diagnosticFits.emplace_back(constraintPrefixes[i], &constrained[i]->rts);
      for (std::size_t i=2;i<ecalOnlyConstrained.size();++i)
        if (ecalOnlyConstrained[i]) diagnosticFits.emplace_back(std::string("ecal_only_")+constraintPrefixes[i],&ecalOnlyConstrained[i]->rts);
      for (const auto& named : diagnosticFits) {
        if (!named.second) continue;
        const auto& neutral = *named.second;
        if (m_verbose && neutral.beamSpot) {
          const auto& beam = *neutral.beamSpot;
          info() << std::setprecision(17) << "BeamSpotKF event=" << m_event << " track=" << m_trackIndex
                 << " family=" << named.first << " predicted=" << beam.predictedDrho
                 << " filtered=" << beam.filteredDrho << " smoothed=" << beam.smoothedDrho
                 << " affine=" << beam.smoothedAffineDrho << " variance=" << beam.beamVariance
                 << " innovationVariance=" << beam.innovationVariance << " chi2=" << beam.chi2
                 << " boundaryProcessChi2=" << beam.processChi2
                 << " boundaryCovarianceClosure=" << beam.covarianceClosure << endmsg;
          for (const auto* state : {&beam.predicted, &beam.filtered, &beam.smoothed}) {
            std::ostringstream dump;
            dump << std::setprecision(17) << "BeamSpotKF mean=[";
            for (int i=0;i<5;++i) dump << state->mean(i,0) << ' ';
            dump << "] covariance=[";
            for (int i=0;i<5;++i) for (int j=0;j<5;++j) dump << state->covariance(i,j) << ' ';
            info() << dump.str() << ']' << endmsg;
          }
          for (const auto& item : std::vector<std::pair<const char*, const TMatrixD*>>{
              {"source_mean", &beam.filtered.mean}, {"source_covariance", &beam.filtered.covariance},
              {"predicted_mean", &beam.firstHitPredicted.mean},
              {"predicted_covariance", &beam.firstHitPredicted.covariance},
              {"filtered_mean", &neutral.filtered.front().mean},
              {"filtered_covariance", &neutral.filtered.front().covariance},
              {"transport", &beam.transport}, {"noise", &beam.noise}}) {
            std::ostringstream dump;
            dump << std::setprecision(17) << "BeamBoundaryKF " << item.first << "=[";
            for (int i=0;i<item.second->GetNrows();++i)
              for (int j=0;j<item.second->GetNcols();++j) dump << (*item.second)(i,j) << ' ';
            info() << dump.str() << ']' << endmsg;
          }
        }
        if (m_verbose && neutral.chargedEcalStep) {
          std::visit([&](const auto& step) {
            info() << std::setprecision(17) << "ChargedEnergyKF event=" << m_event
                   << " track=" << m_trackIndex << " family=" << named.first << " pivot=[" << step.predicted.pivot.x << ' '
                   << step.predicted.pivot.y << ' ' << step.predicted.pivot.z << ']' << endmsg;
            for (const auto& item : std::vector<std::pair<const char*, const TMatrixD*>>{
                {"source_mean", neutral.persistentFiltered.empty() ? &neutral.filtered.back().mean
                    : &neutral.persistentFiltered.back().mean},
                {"source_covariance", neutral.persistentFiltered.empty() ? &neutral.filtered.back().covariance
                    : &neutral.persistentFiltered.back().covariance},
                {"predicted_mean", &step.predicted.mean}, {"predicted_covariance", &step.predicted.covariance},
                {"filtered_mean", &step.filtered.mean}, {"filtered_covariance", &step.filtered.covariance},
                {"transport", &step.transport}, {"noise", &step.noise}}) {
              std::ostringstream dump;
              dump << std::setprecision(17) << "ChargedEnergyKF " << item.first << "=[";
              for (int i=0;i<item.second->GetNrows();++i)
                for (int j=0;j<item.second->GetNcols();++j) dump << (*item.second)(i,j) << ' ';
              info() << dump.str() << ']' << endmsg;
            }
          }, *neutral.chargedEcalStep);
        }
        if (m_verbose && neutral.neutralEcal) {
          const auto& observation = *neutral.neutralEcal;
          info() << std::setprecision(17) << "NeutralEnergyKF event=" << m_event
                 << " track=" << m_trackIndex << " family=" << named.first << " measured=" << observation.energy
                 << " sigma=" << observation.sigma << " predicted=" << observation.predictedEnergy
                 << " filtered=" << observation.filteredEnergy << " smoothed=" << observation.smoothedEnergy
                 << " chi2=" << observation.chi2 << " IPpt="
                 << std::abs(m_bz * 2.99792458e-4 / neutral.ip.omega) << endmsg;
          for (const auto* state : {&observation.predicted, &observation.filtered, &observation.smoothed}) {
            std::ostringstream dump;
            dump << std::setprecision(17) << "NeutralEnergyKF mean=[";
            for (int i=0;i<6;++i) dump << state->mean(i,0) << ' ';
            dump << "] covariance=[";
            for (int i=0;i<6;++i) for (int j=0;j<6;++j) dump << state->covariance(i,j) << ' ';
            info() << dump.str() << ']' << endmsg;
          }
        }
      }
      if (m_verbose && !freeKFFallback) {
        for (std::size_t i = 0; i < hits.size(); ++i) {
          std::vector<std::pair<const char*, const breakpoint::TrackState*>> states{
              {"free_predicted", &freeResult.rts.predicted[i]},
              {"free_filtered", &freeResult.rts.filtered[i]},
              {"free_smoothed", &freeResult.rts.endpoint[i]}};
          if (m_freeLossBackwardFilter && freeResult.backward) {
            states.push_back({"free_backward_predicted", &freeResult.backward->backwardPredicted[i]});
            states.push_back({"free_backward_filtered", &freeResult.backward->endpoint[i]});
          }
          for (const auto& named : states) {
            std::ostringstream dump;
            dump << std::setprecision(17) << named.first << " hit=" << i << " mean=[";
            for (int row = 0; row < 5; ++row) dump << named.second->mean(row, 0) << ' ';
            dump << "] covariance(row-major)=[";
            for (int row = 0; row < 5; ++row)
              for (int column = 0; column < 5; ++column)
                dump << named.second->covariance(row, column) << ' ';
            dump << ']';
            info() << dump.str() << endmsg;
          }
        }
      }

      if (!primary) {
        // Oracle/reference controls belong to the primary tree. The companion
        // has already completed and published its own material hypotheses.
        if (!finishRow()) return StatusCode::FAILURE;
        continue;
      }
      // A truth-oracle failure leaves the reconstructed material solution intact.
      try {
        auto oracleSettings = settings;
        if (needTruthLoss) {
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
            oracleSettings.intervalMeanLogLoss.emplace(interval, b);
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

        std::unique_ptr<breakpoint::PairedFitResult> oracle;
        if (needTruthLoss)
          oracle = std::make_unique<breakpoint::PairedFitResult>(
              fitter.fit(hits, oracleSettings, m_truthBackwardFilter));
        const auto& extraPair = oracle ? *oracle : paired;
        const auto& truthRTS = extraPair.rts;
        const auto* truthBackward = m_truthBackwardFilter && extraPair.backward ?
            &*extraPair.backward : nullptr;
        if (oracle) m_truthLikelihood.assign(truthRTS);
        else m_truthLikelihood = m_ordinaryLikelihood;
        if (!std::isfinite(truthRTS.ip.omega) || truthRTS.ip.omega == 0 ||
            (truthBackward && (!std::isfinite(truthBackward->ip.omega) ||
                               truthBackward->ip.omega == 0)))
          throw std::runtime_error("Invalid truth-override endpoint curvature");

        // Use exactly the same endpoint representation and chi2 conventions.
        // With TruthOverride off, RTS copies the ordinary result; backward
        // copies only when its own run switch and ordinary backward are on.
        m_truthRTSPt = std::abs(m_bz * 2.99792458e-4 / truthRTS.ip.omega);
        m_truthRTSPtError = breakpoint::transverseMomentumError(truthRTS.ip, m_bz);
        if (truthBackward) {
          m_truthBackwardPt = std::abs(m_bz * 2.99792458e-4 / truthBackward->ip.omega);
          m_truthBackwardPtError = breakpoint::transverseMomentumError(truthBackward->ip, m_bz);
          m_truthBackwardChi2 = std::accumulate(truthBackward->backwardChi2.begin(),
                                                truthBackward->backwardChi2.end(), 0.);
          m_truthBackwardLocal = truthBackward->backwardChi2;
        }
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
        for (const auto& loss : truthRTS.breakpoints) {
          m_truthRTSLoss.push_back(loss.fittedLogLoss);
          m_truthRTSLossVariance.push_back(loss.fittedVariance);
        }
        if (truthBackward) for (const auto& loss : truthBackward->breakpoints) {
          m_truthBackwardLoss.push_back(loss.fittedLogLoss);
          m_truthBackwardLossVariance.push_back(loss.fittedVariance);
        }
        auto saveIP = [](const edm4hep::TrackState& ip, std::vector<double>& parameters,
                         std::vector<double>& covariance) {
          parameters = {ip.D0, ip.phi, ip.omega, ip.Z0, ip.tanLambda};
          covariance.assign(ip.covMatrix.begin(), ip.covMatrix.end());
        };
        m_truthKickSMm = truthRTS.kickSMm;
        saveIP(truthRTS.ip, m_truthRTSParameters, m_truthRTSCovariance);
        if (truthBackward) saveIP(truthBackward->ip, m_truthBackwardParameters, m_truthBackwardCovariance);
        truthRTSIndex = publishTrack(*truthRTSOutput, truthRTS, hits, m_bz,
                                     m_truthSmoothedChi2, adapter, m_caloStates[TruthRTS]);
        if (truthBackward) truthBackwardIndex = publishTrack(*truthBackwardOutput, *truthBackward,
                                          hits, m_bz, m_truthBackwardChi2, adapter,
                                          m_caloStates[TruthBackward]);
        m_truthResultCode = needTruthLoss ? 2 : 1;
        if (m_verbose) {
          for (std::size_t i = 0; i < hits.size(); ++i) {
            std::vector<std::pair<const char*, const breakpoint::TrackState*>> states{
                {"truth_rts", &truthRTS.endpoint[i]}};
            if (truthBackward) states.push_back({"truth_backward", &truthBackward->endpoint[i]});
            for (const auto& named : states) {
              std::ostringstream dump;
              dump << std::setprecision(17) << named.first << " hit=" << i << " mean=[";
              for (int row = 0; row < 5; ++row) dump << named.second->mean(row, 0) << ' ';
              dump << "] covariance(row-major)=[";
              for (int row = 0; row < 5; ++row)
                for (int col = 0; col < 5; ++col) dump << named.second->covariance(row, col) << ' ';
              dump << ']';
              info() << dump.str() << endmsg;
            }
          }
        }
      } catch (const std::exception& exception) {
        m_truthLikelihood.invalidate(exception.what());
        m_truthResultCode = m_truthOverrideStatus < 0 ? m_truthOverrideStatus : -4;
        truthRTSIndex = truthBackwardIndex = -1;
        m_truthRTSPt = m_truthRTSPtError = m_truthBackwardPt = m_truthBackwardPtError = nan;
        m_truthForwardChi2 = m_truthBackwardChi2 = m_truthSmoothedChi2 = nan;
        m_truthSmoothedStatus = 0; m_truthSmoothedError.clear();
        m_truthForwardLocal.clear(); m_truthBackwardLocal.clear(); m_truthSmoothedLocal.clear();
        m_truthSmoothedMeasurement.clear(); m_truthSmoothedProcess.clear(); m_truthSmoothedNative.clear();
        m_truthSmoothedSeed = nan;
        m_truthRTSParameters.clear(); m_truthRTSCovariance.clear();
        m_truthBackwardParameters.clear(); m_truthBackwardCovariance.clear();
        m_truthRTSLoss.clear(); m_truthRTSLossVariance.clear();
        m_truthBackwardLoss.clear(); m_truthBackwardLossVariance.clear();
        m_truthOverrideError = exception.what();
        warning() << "Ordinary pair retained; additional truth pair failed: " << exception.what() << endmsg;
      }
      if (!m_locationScanSetups.value().empty()) {
        try {
          std::optional<int> owner;
          if (!searchLocation) owner=settings.intervals.empty() ? -1 : settings.intervals.front();
          else if (truthPrepared && matchTruth()) {
            const auto* largest=largestOwnedBreakpoint();
            owner=largest ? largest->hitIndex : -1;
          }
          m_locationScan.run(fitter,hits,locationObservations(),freeLossControls,m_bz,owner,
                            m_neutralEcalMeasurement.value(),m_locationScanSetups.value());
          if (m_verbose) info() << "Truth endpoints retained; additional location scan event=" << m_event
              << " track=" << m_trackIndex << " points=" << m_locationScan.pointCount
              << " entries=" << m_locationScan.setup.size() << endmsg;
        } catch (const std::exception& failure) {
          m_locationScan.status=-1;
          m_locationScan.truthError=failure.what();
          warning() << "Truth endpoints retained; optional location scan failed: " << failure.what() << endmsg;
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
    if (m_file.use_count() == 1) m_file->Close();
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
