"""Run from the CEPCSW environment with gaudirun.py.

Edit the controls below, or use the BP_* environment variables for isolated
diagnostic jobs. Existing GSF/tracker cards are not involved.
"""
import os
import warnings
from configparser import ConfigParser


def fsr_loss_enabled(controls):
    old_key = "BP_BEAM_SPOT_FSR_LOSS"
    value = controls.get("BP_FSR_LOSS", controls.get(old_key, "1"))
    try:
        enabled = ConfigParser.BOOLEAN_STATES[value.lower()]
        if old_key in controls:
            if ConfigParser.BOOLEAN_STATES[controls[old_key].lower()] != enabled:
                raise ValueError("Conflicting BP_FSR_LOSS and BP_BEAM_SPOT_FSR_LOSS")
            warnings.warn(old_key + " was renamed to BP_FSR_LOSS", FutureWarning)
    except KeyError as error:
        raise ValueError("Expected a boolean for BP_FSR_LOSS") from error
    return enabled

# Reject retired steering before loading Gaudi or opening any input/output.
for _old, _replacement in (
    ("BP_ECAL_CONSTRAINT_INPUT", "BP_CALO_CONSTRAINT_INPUT"),
    ("BP_CHARGED_ECAL_ENERGY_MODE", "BP_CALO_ENERGY_MODE"),
    ("BP_CHARGED_ECAL_INPUT_CLUSTERS", "BP_CALO_CONSTRAINT_INPUT"),
    ("BP_RUN_BOTH_CALO", "BP_INCLUDE_HCAL"),
):
    if _old in os.environ:
        raise ValueError(f"{_old} was removed; use {_replacement}")
if float(os.environ.get("BP_MEAN_LOG_LOSS", "0")) != 0:
    raise ValueError("BP_MEAN_LOG_LOSS was retired: ordinary is the no-kick fit; use BP_FREE_LOSS_FIT=1 to fit the loss")
for _retired in ("BP_SIGMA_LOG_LOSS", "BP_DIFFUSE_AUGMENTED_RTS"):
    if _retired in os.environ:
        raise ValueError(_retired + " was removed from the single-kick model")
if os.environ.get("BP_LOCATION_SCAN_SETUPS", "").strip():
    raise ValueError("BP_LOCATION_SCAN_SETUPS was removed; use BP_KICK_SOLVER=DiscreteScan to fit reconstructed sites")
if "BP_LOSS_PRIOR_MODE" in os.environ:
    raise ValueError("BP_LOSS_PRIOR_MODE/LossPriorMode was removed; material fits condition on physical kick parameters")
if os.environ.get("BP_LOSS_STATE_MODE", "SingleKick7D") != "SingleKick7D":
    raise ValueError("BP_LOSS_STATE_MODE only accepts SingleKick7D; LocalMarginal was removed and Persistent6D is retired")
for _retired in ("BP_ABSOLUTE_NEUTRAL_RTS", "BP_ABSOLUTE_NEUTRAL_DIFFUSE_REFERENCE",
                 "BP_ABSOLUTE_NEUTRAL_REFERENCE_SOURCE", "BP_ECAL_LOSS_REFERENCE_MODE",
                 "BP_FREE_LOSS_ECAL"):
    if _retired in os.environ:
        raise ValueError(_retired + " was removed with neutral-cluster-constrained breakpoint fits")

if "BP_HIT_SCAN_MIN_NLL_GAIN" in os.environ:
    raise ValueError("BP_HIT_SCAN_MIN_NLL_GAIN was removed; use BP_KICK_SOLVER=DiscreteScan to fit reconstructed sites")

solver_mode = os.environ.get("BP_KICK_SOLVER", "")
interval_mode = os.environ.get("BP_INTERVAL_SELECTION_MODE")
if interval_mode is not None and interval_mode not in ("Truth", "Manual"):
    raise ValueError("BP_INTERVAL_SELECTION_MODE accepts Truth or Manual; use BP_KICK_SOLVER=DiscreteScan to fit reconstructed sites")
if not solver_mode.strip():
    raise ValueError("BP_KICK_SOLVER is required; select ThreeFamilies, FixedSite, DiscreteScan, ContinuousSimplex or Iterated7D")
if solver_mode not in ("ThreeFamilies", "FixedSite", "DiscreteScan", "ContinuousSimplex", "Iterated7D"):
    raise ValueError("Invalid BP_KICK_SOLVER: " + solver_mode)
continuous_kick_count = int(os.environ.get("BP_CONTINUOUS_KICK_COUNT", "1"))
if continuous_kick_count < 1 or (continuous_kick_count > 1 and (
    solver_mode not in ("ContinuousSimplex", "ThreeFamilies")
    or os.environ.get("BP_NEUTRAL_ECAL_MEASUREMENT", "0") == "1"
)):
    raise ValueError("BP_CONTINUOUS_KICK_COUNT above one requires ContinuousSimplex without a separate neutral measurement")
if solver_mode in ("FixedSite", "ThreeFamilies") and interval_mode is None:
    interval_mode = "Truth"
if solver_mode == "ThreeFamilies" and interval_mode != "Truth":
    raise ValueError("ThreeFamilies requires Truth interval selection")
if solver_mode not in ("FixedSite", "ThreeFamilies") and interval_mode is not None:
    raise ValueError("BP_INTERVAL_SELECTION_MODE supplies a FixedSite location; leave it unset for " + solver_mode)
truth_kick_mode = os.environ.get("BP_TRUTH_KICK_MODE", "Single")
if truth_kick_mode not in ("Single", "Multiple"):
    raise ValueError("BP_TRUTH_KICK_MODE accepts Single or Multiple")
if truth_kick_mode == "Multiple" and (
    interval_mode != "Truth" or os.environ.get("BP_NEUTRAL_ECAL_MEASUREMENT", "0") == "1"
):
    raise ValueError("BP_TRUTH_KICK_MODE=Multiple requires truth FixedSite without a separate neutral measurement")

# A manual index places the material kick after that zero-based hit.
try:
    breakpoint_intervals = [int(v) for v in os.environ.get("BP_INTERVALS", "").split(",") if v.strip()]
    if len(breakpoint_intervals) > 1 or any(i < 0 for i in breakpoint_intervals):
        raise ValueError
except ValueError as error:
    raise ValueError("BP_INTERVALS accepts one nonnegative hit index or an empty value") from error
if breakpoint_intervals and (solver_mode != "FixedSite" or interval_mode != "Manual"):
    raise ValueError("BP_INTERVALS requires FixedSite and BP_INTERVAL_SELECTION_MODE=Manual")
if interval_mode == "Manual" and not breakpoint_intervals:
    raise ValueError("BP_INTERVAL_SELECTION_MODE=Manual requires one nonnegative hit index in BP_INTERVALS")

from Gaudi.Configuration import INFO
from GaudiKernel.DataHandle import DataHandle
from Configurables import (
    ApplicationMgr, DetGeomSvc, GearSvc, PodioInput, RecBreakpoint,
    TrackSystemSvc, k4DataSvc,
)

# The calorimeter-reconstructed event retains CompleteTracks, tracker truth
# provenance, and ECAL/PFO collections for later external eBrem studies.
input_file = os.environ.get("BP_INPUT", "rec.root")
output_file = os.environ.get("BP_OUTPUT", "breakpoint_flat.root")
event_count = int(os.environ.get("BP_EVENTS", "10"))
selected_events = [int(v) for v in os.environ.get("BP_SELECTED", "").split(",") if v]

dsvc = k4DataSvc("EventDataSvc", input=input_file)
geometry = DetGeomSvc("GeomSvc")
geometry.compact = os.path.join(
    os.environ["DETCRDROOT"], "compact/TDR_o1_v01/TDR_o1_v01-onlyTracker.xml"
)
gear = GearSvc("GearSvc")
track_system = TrackSystemSvc("TrackSystemSvc")
reader = PodioInput("PodioReader", collections=[
    "CompleteTracks", "CompleteTracksParticleAssociation", "MCParticle",
    "CyberPFOPID", "EcalCluster", "GsfG4BremsPhotons", "GsfG4BremsPhotonSteps",
    "VXDTrackerHits", "ITKBarrelTrackerHits", "ITKEndcapTrackerHits",
    "TPCTrackerHits", "OTKBarrelTrackerHits", "OTKEndcapTrackerHits",
    # Passive per-track truth ECAL entrance, independent of breakpoint selection.
    "GsfG4MaterialSteps", "GsfSimTrackerHitG4StepLinks",
    "VXDCollection", "ITKBarrelCollection", "ITKEndcapCollection",
    "TPCCollection", "OTKBarrelCollection", "OTKEndcapCollection",
])

if not globals().get("_in_memory_chain", False):
    # New compact/FSR truth is optional for legacy REC files. Inspect metadata only.
    import ROOT
    _truth_input = ROOT.TFile.Open(input_file,"READ")
    if not _truth_input or _truth_input.IsZombie():
        raise RuntimeError("Cannot inspect input truth collections: " + input_file)
    _truth_branches = {b.GetName().split("/")[0] for b in _truth_input.Get("events").GetListOfBranches()}
    for _name in ("GsfG4MaterialStepSpans","GsfG4FsrPhotons","GsfG4FsrPhotonSteps","GsfGeneratorFsrLinks"):
        if _name in _truth_branches: reader.collections += [_name]
    _truth_input.Close()

fit = RecBreakpoint("RecBreakpoint")
fit.InputTracks = "CompleteTracks"
# Truth-assisted eeH study gate, before any refit/scan. Does not filter REC/PFOs.
# Require a unique stable generator e-/e+ outside Higgs ancestry; no explicit Z
# parent is required (some generators omit it). Ambiguities are flagged/skipped.
# Unselected tracks retain baseline/truth rows and original input_track_index.
fit.SelectTruthProductionElectrons = os.environ.get("BP_SELECT_TRUTH_PRODUCTION_ELECTRONS", "1") == "1"
fit.OutputTracks = "BreakpointTracksRTS"
fit.OutputTracksBackwardFilter = "BreakpointTracksBackwardFilter"
fit.OutputTracksFreeLossRTS = "BreakpointTracksFreeLossRTS"
fit.OutputTracksFreeLossBackwardFilter = "BreakpointTracksFreeLossBackwardFilter"
fit.OutputTracksTruthOverrideRTS = "BreakpointTracksTruthOverrideRTS"
fit.OutputTracksTruthOverrideBackwardFilter = "BreakpointTracksTruthOverrideBackwardFilter"
fit.OutputTracksBeamSpotRTS = "BreakpointTracksBeamSpotRTS"
fit.OutputTracksBeamSpotFreeLossRTS = "BreakpointTracksBeamSpotFreeLossRTS"
fit.OutputTracksChargedEcalRTS = "BreakpointTracksChargedEcalRTS"
fit.OutputTracksChargedEcalFreeLossRTS = "BreakpointTracksChargedEcalFreeLossRTS"
fit.OutputTracksNeutralEcalRTS = "BreakpointTracksNeutralEcalRTS"
fit.OutputTracksNeutralEcalFreeLossRTS = "BreakpointTracksNeutralEcalFreeLossRTS"
fit.OutputTracksFsrOnlyRTS = "BreakpointTracksFsrOnlyRTS"
fit.OutputTracksChargedEcalFreeLossFsrRTS = "BreakpointTracksChargedEcalFreeLossFsrRTS"
fit.OutputTracksNeutralEcalFreeLossFsrRTS = "BreakpointTracksNeutralEcalFreeLossFsrRTS"
fit.OutputStatus = "BreakpointStatus"
fit.OutputIndex = "BreakpointOutputIndex"
fit.OutputBackwardIndex = "BreakpointBackwardOutputIndex"
fit.OutputFreeLossStatus = "BreakpointFreeLossStatus"
fit.OutputFreeLossRTSIndex = "BreakpointFreeLossRTSIndex"
fit.OutputFreeLossBackwardIndex = "BreakpointFreeLossBackwardIndex"
fit.OutputTruthOverrideStatus = "BreakpointTruthOverrideStatus"
fit.OutputTruthOverrideRTSIndex = "BreakpointTruthOverrideRTSIndex"
fit.OutputTruthOverrideBackwardIndex = "BreakpointTruthOverrideBackwardIndex"
fit.BreakpointIntervals = breakpoint_intervals
# FixedSite interval selection. DiscreteScan, ContinuousSimplex and Iterated7D locate the kick themselves.
# Truth (default): Single selects the eligible layer-owned breakpoint with the
# largest summed G4 eBrem momentum loss (ties: innermost). Multiple fits all
# distinct eligible layer-owned sites with positive loss.
# Both halves of one sensor and uniquely owned support map to the same hit.
# Shared/unassigned material, missing/ambiguous hits and the last hit cannot
# select a breakpoint; their emissions/statuses remain saved in the flat tuple.
# No eligible loss means no breakpoint, NOT necessarily no physical eBrem.
# keep BreakpointIntervals empty here, since the list is built for each track.
# Manual: use only BreakpointIntervals above, even if actual eBrem occurs elsewhere.
# Selection provides the location for the FixedSite material fit. Ordinary always has no site.
fit.IntervalSelectionMode = interval_mode or ""
if truth_kick_mode == "Multiple":
    fit.TruthKickMode = truth_kick_mode
# FixedSite uses the Truth/Manual location. Other solvers locate the material
# kick from reconstructed hits and fit its physical log momentum loss.
fit.KickSolver = "FixedSite" if solver_mode == "ThreeFamilies" else solver_mode
if solver_mode == "ContinuousSimplex" and continuous_kick_count > 1:
    fit.ContinuousKickCount = continuous_kick_count
fit.SolverResultTree = ""
fit.SeedScale = 1.0
# Scale the full copied first-forward endpoint covariance for BackwardFilter
# only. The mean and RTS are unchanged. Positive finite values; 1 preserves it.
# Default 100 inflates all covariance entries by 100 (standard deviations by 10).
fit.BackwardSeedScale = float(os.environ.get("BP_BACKWARD_SEED_SCALE", "100.0"))
# These switches skip the corresponding inward KF computation, not just output
# serialization. Disabled backward collections are empty and tuple indices are -1.
# Their flat endpoint values are NaN; RTS results remain available.
fit.OrdinaryBackwardFilter = os.environ.get("BP_ORDINARY_BACKWARD_FILTER", "0") == "1"
fit.FreeLossBackwardFilter = os.environ.get("BP_FREE_LOSS_BACKWARD_FILTER", "0") == "1"
fit.TruthOverrideBackwardFilter = os.environ.get("BP_TRUTH_BACKWARD_FILTER", "0") == "1"
# Three usable 2D hits in radius order; N//2 is the middle (upper for even N).
# FirstThree restores the original short-lever-arm prefit for comparisons.
fit.SeedHitSelection = os.environ.get("BP_SEED_HIT_SELECTION", "FirstMiddleLast")
# RTS is always produced; the three backward continuations are independently optional.
# Reject the retired environment control rather than silently ignoring it.
if "BP_BACKWARD_MODE" in os.environ:
    raise ValueError("BP_BACKWARD_MODE/BackwardMode was removed; use the three backward-filter switches")
# All solvers use this model. H0 and FSR-only evaluate its b=0 submodel with s inactive.
fit.LossStateMode = "SingleKick7D"
# Angular half-windows: theta +/-25 mrad (50 mrad total), phi +/-200 mrad.
fit.NeutralLossThetaWindowMrad = float(os.environ.get("BP_NEUTRAL_THETA_MRAD", "25"))
fit.NeutralLossPhiWindowMrad = float(os.environ.get("BP_NEUTRAL_PHI_MRAD", "200"))
# Per-cluster sigma_E [GeV] = a*sqrt(E [GeV]) + c*E [GeV]; independent cluster
# variances are added. These are provisional resolution assumptions.
fit.NeutralLossStochasticError = float(os.environ.get("BP_NEUTRAL_STOCHASTIC", "0.011"))
fit.NeutralLossConstantError = float(os.environ.get("BP_NEUTRAL_CONSTANT", "0.004"))
# Enable material fits. FixedSite optimizes b at the selected location;
# reconstructed-location solvers fit both b and s. Ordinary needs no solver.
# Run material solvers only at the last configured measurement stage.
fit.FreeLossFit = os.environ.get("BP_FREE_LOSS_FIT", "1") == "1"
# FSR families for 110/111 plus independent no-material bp110_fsr_only_* (H_F).
# 000/100 keep FSR undetermined; this switch controls H_F too.
fit.ExperimentalBeamSpotFsrLoss = fsr_loss_enabled(os.environ)
# Cumulative observations are beam -> charged -> separate neutral. The primary
# publishes the shared ordinary KF/RTS result for each enabled stage. Each
# material solver publishes its free-loss result for the final setup. At BP110 the ordinary
# endpoint and H0 use the same fit. Tracker-only endpoints omit all three observations.
# Unavailable or failed measurements retain the preceding available endpoint.
# constraint_mask records applied observations: beam=1, charged=2, neutral=4.
# Old free-loss-only environment names must not silently disable a requested measurement.
for retired, replacement in (("BP_FREE_LOSS_CHARGED_ECAL_MEASUREMENT", "BP_CHARGED_ECAL_MEASUREMENT"),
                             ("BP_FREE_LOSS_NEUTRAL_ECAL_MEASUREMENT", "BP_NEUTRAL_ECAL_MEASUREMENT")):
    if retired in os.environ:
        raise ValueError(retired + " was renamed to " + replacement)
# Experimental terminal scalar KF update: one linked charged ECAL shower
# constrains energy (not position) before RTS smoothing, also without a breakpoint.
# Uses native KalTest detector transport F/Q and Filter(), as tracker hits do.
# CyberPFA may have used the input track momentum when constructing this shower.
fit.ChargedEcalMeasurement = os.environ.get("BP_CHARGED_ECAL_MEASUREMENT", "1") == "1"
# Sub-options of ChargedEcalMeasurement, shared by ordinary and free-loss RTS.
# Shared charged/neutral source: PreReclustering uses CyberPFOPreReclustering
# and its EcalClusterPreReclustering links; FinalPFO uses CyberPFOPID/EcalCluster.
# Missing pre collections are an error, never a silent switch to final PFOs.
# Final-PFO diagnostic branches/neutral_pfos tree remain final-PFO information.
fit.CaloConstraintInput = os.environ.get("BP_CALO_CONSTRAINT_INPUT", "PreReclustering")
fit.IncludeHcalEnergy = os.environ.get("BP_INCLUDE_HCAL", "0") == "1"
fit.HcalEnergyScale = float(os.environ.get("BP_HCAL_SCALE", "4.0"))
fit.HcalStochasticError = float(os.environ.get("BP_HCAL_STOCHASTIC", "0.30"))
fit.HcalConstantError = float(os.environ.get("BP_HCAL_CONSTANT", "0.07"))
if fit.IncludeHcalEnergy and fit.CaloConstraintInput != "PreReclustering":
    raise ValueError("BP_INCLUDE_HCAL requires PreReclustering; set BP_INCLUDE_HCAL=0 for FinalPFO")
# ElectronOnly:110 uses charged energy to constrain the electron, even with a neutral.
# Default ElectronPhoton:110 measures electron+photon energy using p_ECAL*exp(b), mass ignored;
# use charged energy alone without a collected neutral, charged+neutral sum otherwise.
# 111 always uses separate charged-electron and neutral-photon measurements.
# In BP110 the no-kick hypothesis uses the same collected sum and predicts p_ECAL.
# ElectronPhoton requires ElossOn=False for its sum model.
# Requested/base mode and effective110 mode are saved separately.
fit.CaloEnergyMode = os.environ.get("BP_CALO_ENERGY_MODE", "ElectronPhoton")
# Optional measurement in the final cumulative neutral-stage families. Uses the
# collected hit-supported ECAL energy as a scalar observation of p_after*(exp(b)-1)
# at the fitted material breakpoint.
# Uses the same native KalTest Filter() as charged energy; no photon-position hit.
# No usable neutral/no selected breakpoint retains earlier enabled constraints;
# a failed stage also retains the preceding accepted result and records the error.
# These six extra families are RTS-only. The measured energy is never changed;
# fitted and smoothed photon-energy estimates are recorded separately.
fit.NeutralEcalMeasurement = os.environ.get("BP_NEUTRAL_ECAL_MEASUREMENT", "0") == "1"
# ElectronPhoton resolved110 with one breakpoint and BOTH usable energies uses ONE
# terminal ECAL update (also when NeutralEcalMeasurement is OFF),
# E=E_charged+E_neutral, sigma=hypot(sigma_charged,sigma_neutral), predicted
# p_ECAL*exp(b). Stage111 ALWAYS refits charged electron + separate neutral;
# it does not add neutral on top of110's sum. Delayed-neutral still steers111.
# A no-kick track has no separate material-photon measurement at 111.
if "BP_RESOLVED_ECAL_ENERGY_MODE" in os.environ:
    raise ValueError("BP_RESOLVED_ECAL_ENERGY_MODE was removed; use BP_CALO_ENERGY_MODE")
# Branch experiment: delay only the neutral free-loss update until after the
# first RTS pass, then condition the whole trajectory through cross-covariances.
# Requires FreeLossFit and a selected breakpoint/neutral; ordinary stays unchanged.
fit.ExperimentalDelayedNeutral = os.environ.get("BP_EXPERIMENTAL_DELAYED_NEUTRAL", "0") == "1"
fit.ChargedEcalStochasticError = float(os.environ.get("BP_CHARGED_ECAL_STOCHASTIC", "0.011"))
fit.ChargedEcalConstantError = float(os.environ.get("BP_CHARGED_ECAL_CONSTANT", "0.004"))
fit.FreeLossMaxLogLoss = float(os.environ.get("BP_FREE_LOSS_MAX_LOG_LOSS", "1.0"))  # upper bound on the physical b
fit.FreeLossMaxCallsPerStart = int(os.environ.get("BP_FREE_LOSS_MAX_CALLS", "180"))
fit.FreeLossTolerance = float(os.environ.get("BP_FREE_LOSS_TOLERANCE", "0.001"))
# Separate beam-only ordinary/free-loss RTS families; original endpoints unchanged.
# Beam KF measurement BEFORE the first tracker hit.
# Explicit transverse beam site (no z hit), then native material-aware transport
# to hit 0 using MSOn/ElossOn. Its F/Q are retained for RTS back to the beam.
# Publish the smoothed beam state at IP; do not traverse boundary material twice.
# Included ONCE in the likelihood; no separate beam-guided objective or extra penalty.
# Also works with no breakpoint and with FreeLossFit=False. Default OFF.
for retired in ("BP_FREE_LOSS_BEAM_SPOT_OBJECTIVE", "BP_BEAM_FREE_LOSS_BACKWARD_FILTER"):
    if retired in os.environ:
        raise ValueError(retired + " was removed; use BP_BEAM_SPOT_CONSTRAINT")
fit.BeamSpotConstraint = os.environ.get("BP_BEAM_SPOT_CONSTRAINT", "1") == "1"
fit.BeamSpotX = float(os.environ.get("BP_BEAM_SPOT_X", "0.0"))  # mm
fit.BeamSpotY = float(os.environ.get("BP_BEAM_SPOT_Y", "0.0"))  # mm
fit.BeamSpotSigmaX = float(os.environ.get("BP_BEAM_SPOT_SIGMA_X", "0.0145"))  # mm
fit.BeamSpotSigmaY = float(os.environ.get("BP_BEAM_SPOT_SIGMA_Y", "3.6e-5"))  # mm
# The truth control fixes physical b at the layer-owned Geant4 loss.
# It runs independently after reconstructed-location families.
fit.TruthOverride = os.environ.get("BP_TRUTH_OVERRIDE", "1") == "1"
# Repeated relinearization was retired; enabled endpoints use one pass.
for retired in ("BP_MAX_ITERATIONS", "BP_ITERATION_TOLERANCE"):
    if retired in os.environ:
        raise ValueError(retired + " was removed; RecBreakpoint is one-pass only")
fit.MaxChi2PerHit = 1.e100
fit.MSOn = True
fit.ElossOn = False
fit.TruthMaxEndpointDistance = 5.0  # mm, validation of associated hooks, not spatial matching
fit.VerboseDump = os.environ.get("BP_VERBOSE", "0") == "1"
fit.VerifyKFReference = os.environ.get("BP_VERIFY_KF", "0") == "1"
fit.SelectedEventIndices = selected_events
fit.OutputFile = output_file  # Existing files cause failure, never overwrite.
fit.OutputLevel = INFO

# Derive input needs from the final property values, including manual edits.
if fit.CaloConstraintInput not in ("PreReclustering", "FinalPFO"):
    raise ValueError("CaloConstraintInput must be PreReclustering or FinalPFO")
if fit.CaloConstraintInput == "PreReclustering":
    _pre_collections = ["CyberPFOPreReclustering", "EcalClusterPreReclustering",
                        "EcalHitsPreReclustering", "HcalClusterPreReclustering",
                        "HcalHitsPreReclustering"]
    if not globals().get("_in_memory_chain", False):
        # The legacy PodioInput can dereference a missing collection instead of failing cleanly.
        import ROOT
        _input = ROOT.TFile.Open(input_file, "READ")
        if not _input or _input.IsZombie():
            raise ValueError("Cannot open breakpoint input: " + input_file)
        try:
            _events = _input.Get("events")
            _missing = [name for name in _pre_collections if not _events or not _events.GetBranch(name)]
        finally:
            _input.Close()
        if _missing:
            raise ValueError("Missing pre-reclustering inputs: " + ", ".join(_missing) +
                             "; regenerate rec with the PFA snapshot exporter or explicitly set "
                             "CaloConstraintInput=FinalPFO (BP_CALO_CONSTRAINT_INPUT=FinalPFO)")
    reader.collections += _pre_collections
if fit.IntervalSelectionMode == "Truth" or (fit.TruthOverride and (fit.KickSolver != "FixedSite" or fit.BreakpointIntervals)):
    reader.collections += [
        "VXDTrackerHitAssociation", "ITKBarrelTrackerHitAssociation", "ITKEndcapTrackerHitAssociation",
        "TPCTrackerHitAss", "OTKBarrelTrackerHitAssociation", "OTKEndcapTrackerHitAssociation",
    ]

# Reconstructed solvers can publish when truth provenance is unavailable; the
# grouped FixedSite control records the same missing-truth status as usual.
if solver_mode != "FixedSite" and not globals().get("_in_memory_chain", False):
    _optional_truth = {"MCParticle", "CompleteTracksParticleAssociation", "GsfG4BremsPhotons",
                       "GsfG4BremsPhotonSteps", "GsfG4MaterialSteps", "GsfSimTrackerHitG4StepLinks",
                       "VXDCollection", "ITKBarrelCollection", "ITKEndcapCollection",
                       "TPCCollection", "OTKBarrelCollection", "OTKEndcapCollection",
                       "VXDTrackerHitAssociation", "ITKBarrelTrackerHitAssociation", "ITKEndcapTrackerHitAssociation",
                       "TPCTrackerHitAss", "OTKBarrelTrackerHitAssociation", "OTKEndcapTrackerHitAssociation"}
    reader.collections = [name for name in reader.collections
                          if name not in _optional_truth or name in _truth_branches]

# The flat tuple is written by RecBreakpoint. To persist the event collections:
# from Configurables import PodioOutput
# writer = PodioOutput("PodioWriter", filename="breakpoint_edm.root",
#                      outputCommands=["keep *"])
# Append writer to TopAlg below when wanted.
# Each solver processes the same input rows. The primary owns the ordinary fits,
# H0/H_F, truth controls and common observations. Companions publish material fits.
fits = [fit]
if solver_mode == "ThreeFamilies":
    writers = [name for name, default in fit.getDefaultProperties().items()
               if isinstance(default, DataHandle) and default.mode() == "W"]
    for solver in ("ContinuousSimplex", "Iterated7D"):
        companion = fit.clone("RecBreakpoint" + solver, KickSolver=solver, IntervalSelectionMode="",
                              SolverResultTree="breakpoint_" + solver,
                              OrdinaryBackwardFilter=False, TruthOverride=False, TruthOverrideBackwardFilter=False)
        if truth_kick_mode == "Multiple":
            companion.TruthKickMode = "Single"
        if solver == "ContinuousSimplex" and continuous_kick_count > 1:
            companion.ContinuousKickCount = continuous_kick_count
        for name in writers:
            setattr(companion, name, str(getattr(fit, name)) + "_" + solver)
        fits.append(companion)
ApplicationMgr(TopAlg=[reader, *fits], EvtSel="NONE", EvtMax=event_count,
               ExtSvc=[dsvc, geometry, gear, track_system], OutputLevel=INFO)
