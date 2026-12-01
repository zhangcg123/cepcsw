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
if "BP_LOSS_PRIOR_MODE" in os.environ:
    raise ValueError("BP_LOSS_PRIOR_MODE/LossPriorMode was removed; material fits condition on physical kick parameters")
if os.environ.get("BP_LOSS_STATE_MODE", "SingleKick7D") != "SingleKick7D":
    raise ValueError("BP_LOSS_STATE_MODE only accepts SingleKick7D; LocalMarginal was removed and Persistent6D is retired")
_diagnostic_locations = (os.environ.get("BP_INTERVAL_SELECTION_MODE", "Truth") != "Truth"
                         or os.environ.get("BP_INTERVALS") or os.environ.get("BP_LOCATION_SCAN_SETUPS"))
solver_mode = os.environ.get("BP_KICK_SOLVER", "FixedSite" if _diagnostic_locations else "ThreeFamilies")
if solver_mode not in ("ThreeFamilies", "FixedSite", "DiscreteScan", "ContinuousSimplex", "Iterated7D"):
    raise ValueError("Invalid BP_KICK_SOLVER")
if solver_mode == "ThreeFamilies" and _diagnostic_locations:
    raise ValueError("ThreeFamilies requires Truth intervals and disabled location scans")
for _retired in ("BP_ABSOLUTE_NEUTRAL_RTS", "BP_ABSOLUTE_NEUTRAL_DIFFUSE_REFERENCE",
                 "BP_ABSOLUTE_NEUTRAL_REFERENCE_SOURCE", "BP_ECAL_LOSS_REFERENCE_MODE",
                 "BP_FREE_LOSS_ECAL"):
    if _retired in os.environ:
        raise ValueError(_retired + " was removed with neutral-cluster-constrained breakpoint fits")

if os.environ.get("BP_INTERVAL_SELECTION_MODE") == "HitScan" or "BP_HIT_SCAN_MIN_NLL_GAIN" in os.environ:
    raise ValueError("HitScan and BP_HIT_SCAN_MIN_NLL_GAIN were removed; use HitScanAll")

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

# Zero-based ordered-hit intervals: 5 means a loss AT hit[5], before outward
# propagation to hit[6]; inward propagation reaches hit[5] before inverse loss.
# Used only with IntervalSelectionMode=Manual. Empty then means the 5D reference.
# At most one interval is supported by the persistent loss fit.
breakpoint_intervals = [int(v) for v in os.environ.get("BP_INTERVALS", "").split(",") if v]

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
fit.OutputTracksDiffuseAugmentedRTS = "BreakpointTracksDiffuseAugmentedRTS"
fit.OutputTracksBeamSpotRTS = "BreakpointTracksBeamSpotRTS"
fit.OutputTracksBeamSpotFreeLossRTS = "BreakpointTracksBeamSpotFreeLossRTS"
fit.OutputTracksChargedEcalRTS = "BreakpointTracksChargedEcalRTS"
fit.OutputTracksChargedEcalFreeLossRTS = "BreakpointTracksChargedEcalFreeLossRTS"
fit.OutputTracksNeutralEcalRTS = "BreakpointTracksNeutralEcalRTS"
fit.OutputTracksNeutralEcalFreeLossRTS = "BreakpointTracksNeutralEcalFreeLossRTS"
fit.OutputStatus = "BreakpointStatus"
fit.OutputIndex = "BreakpointOutputIndex"
fit.OutputBackwardIndex = "BreakpointBackwardOutputIndex"
fit.OutputFreeLossStatus = "BreakpointFreeLossStatus"
fit.OutputFreeLossRTSIndex = "BreakpointFreeLossRTSIndex"
fit.OutputFreeLossBackwardIndex = "BreakpointFreeLossBackwardIndex"
fit.OutputTruthOverrideStatus = "BreakpointTruthOverrideStatus"
fit.OutputTruthOverrideRTSIndex = "BreakpointTruthOverrideRTSIndex"
fit.OutputTruthOverrideBackwardIndex = "BreakpointTruthOverrideBackwardIndex"
fit.OutputDiffuseAugmentedStatus = "BreakpointDiffuseAugmentedStatus"
fit.OutputDiffuseAugmentedIndex = "BreakpointDiffuseAugmentedIndex"
fit.BreakpointIntervals = breakpoint_intervals
# WHERE: choose the breakpoint intervals shared by ordinary and truth-override fits.
# Truth (default): select ONLY the eligible layer-owned breakpoint with the
# largest summed G4 eBrem momentum loss (ties: innermost). Every fit shares it.
# Both halves of one sensor and uniquely owned support map to the same hit.
# Shared/unassigned material, missing/ambiguous hits and the last hit cannot
# select a breakpoint; their emissions/statuses remain saved in the flat tuple.
# No eligible loss means no breakpoint, NOT necessarily no physical eBrem.
# Other loss locations are not fitted;
# keep BreakpointIntervals empty here, since the list is built for each track.
# Manual: use only BreakpointIntervals above, even if actual eBrem occurs elsewhere.
# HitScanAll: scan-only diagnostic, no ranking or NLL-gain cut. Save optimized
# 000/100/110 fits at EVERY silicon site and the first exact TPC row-0 hit,
# plus111 only when NeutralEcalMeasurement is ON,
# plus 5D null and truth-location
# controls in location_scan_* vectors. No refitted track family is published.
# Requires FreeLossFit and beam/charged switches ON, TruthOverride OFF.
# The neutral switch controls only inclusion of111, not passive collection for110.
# ExperimentalDelayedNeutral steers 111. Missing/failed observations retain the
# preceding accepted setup, with actual mask/source/status saved. The 111 null
# copies 110 because it has no loss parameter; do not compare its NLL gain to a
# neutral-constrained fit. TPC row0 is kind=3, independent of truth; if absent,
# no other TPC row substitutes. Other truth-only sites (kind=2) are not candidates.
# Every point/setup also saves the IP helix parameters (5), native covariance
# (21), reference point (3), time and location; use these SAME-entry states for
# momentum directions/recoil mass, never an inactive endpoint family's state.
# Auto: reserved; initialization fails, regardless of TruthOverride.
# Selection provides locations, not truth loss amounts, to the ordinary fit.
fit.IntervalSelectionMode = os.environ.get("BP_INTERVAL_SELECTION_MODE", "Truth")
# Keep every enabled approach's normal truth-location endpoint. Optionally scan
# only these free-loss setups AFTER publishing those endpoints; default [].
# [] disables location scans; the independent kind=0/setup110 reference is
# always attempted and saved in bp110_no_ebrem_no_fsr_*, including with scans disabled.
# Clear the list when FreeLossFit is OFF or mode is not Truth.
# 0=tracker,100=+beam,110=+charged,111=+separate neutral. Required switches must
# already be ON. No online ranking; full scan values go to location_scan_*.
# Examples: [110] scans only110; [0,100,110] scans all three; scan loss stays fitted.
# TruthOverride controls separate oracle endpoints, independently of this list.
# HitScanAll remains the older scan-only workflow; do not combine these controls.
location_scan_setups = [int(value) for value in os.environ.get("BP_LOCATION_SCAN_SETUPS", "").split(",") if value.strip()]
if "LocationScanSetups" in fit.getDefaultProperties():
    fit.LocationScanSetups = location_scan_setups
elif location_scan_setups:
    raise ValueError("LocationScanSetups requires the updated RecBreakpoint runtime")
# FixedSite uses the Truth/Manual location. Other solvers locate the material
# kick from reconstructed hits and fit its physical log momentum loss.
fit.KickSolver = "FixedSite" if solver_mode == "ThreeFamilies" else solver_mode
fit.SolverResultTree = ""
# FixedSite ordinary and truth controls evaluate an exact physical b.
fit.MeanLogLoss = float(os.environ.get("BP_MEAN_LOG_LOSS", "0.0"))
# Retained solely to read the numerical steering on frozen cards.
fit.SigmaLogLoss = float(os.environ.get("BP_SIGMA_LOG_LOSS", "0.001"))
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
fit.LossStateMode = "SingleKick7D"
# The rank-one diffuse 6D prior is retired. Enabling it is an error.
fit.DiffuseAugmentedRTS = os.environ.get("BP_DIFFUSE_AUGMENTED_RTS", "0") == "1"
# Angular half-windows: theta +/-25 mrad (50 mrad total), phi +/-200 mrad.
fit.NeutralLossThetaWindowMrad = float(os.environ.get("BP_NEUTRAL_THETA_MRAD", "25"))
fit.NeutralLossPhiWindowMrad = float(os.environ.get("BP_NEUTRAL_PHI_MRAD", "200"))
# Per-cluster sigma_E [GeV] = a*sqrt(E [GeV]) + c*E [GeV]; independent cluster
# variances are added. These are provisional resolution assumptions.
fit.NeutralLossStochasticError = float(os.environ.get("BP_NEUTRAL_STOCHASTIC", "0.011"))
fit.NeutralLossConstantError = float(os.environ.get("BP_NEUTRAL_CONSTANT", "0.004"))
# FreeLossFit optimizes actual b at the selected site with FixedSite.
# A floating-location solver always optimizes both physical parameters.
fit.FreeLossFit = os.environ.get("BP_FREE_LOSS_FIT", "1") == "1"
# FSR families for 110/111 plus independent no-material bp110_fsr_only_* (H_F).
# 000/100 keep FSR undetermined; this switch controls H_F too.
fit.ExperimentalBeamSpotFsrLoss = fsr_loss_enabled(os.environ)
# Cumulative constraint stages for ordinary augmented KF/RTS and free-loss.
# The original rts_* and free_loss_rts_* remain unconstrained. Each ON switch
# saves TWO RTS families, accumulating enabled constraints in this output order:
# beam -> charged -> neutral. All ON: beam; beam+charged; beam+charged+neutral.
# This is output-stage order; the fitter applies measurements at their physical sites.
# Each stage starts from the original seed/prior with its accumulated measurements,
# not from an earlier fitted posterior. Each free stage has its own optimization.
# OFF: empty collection, NaN scalar endpoints, empty vectors, index -1.
# ON but unavailable/failed: preceding accepted stage copy, constraint_status 1/-1.
# constraint_mask records applied observations: beam=1, charged=2, neutral=4.
# FreeLossFit=False copies the constrained ordinary result into its free variant.
# Diffuse/truth-centered fits and original backward endpoints remain unchanged.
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
fit.EcalConstraintInput = os.environ.get("BP_ECAL_CONSTRAINT_INPUT", "PreReclustering")
fit.RunBothCalo = os.environ.get("BP_RUN_BOTH_CALO", "0") == "1"
fit.IncludeHcalEnergy = os.environ.get("BP_INCLUDE_HCAL", "1" if fit.RunBothCalo else "0") == "1"
if fit.RunBothCalo and not fit.IncludeHcalEnergy:
    raise ValueError("BP_RUN_BOTH_CALO requires BP_INCLUDE_HCAL=1")
fit.HcalEnergyScale = float(os.environ.get("BP_HCAL_SCALE", "4.0"))
fit.HcalStochasticError = float(os.environ.get("BP_HCAL_STOCHASTIC", "0.30"))
fit.HcalConstantError = float(os.environ.get("BP_HCAL_CONSTANT", "0.07"))
if fit.IncludeHcalEnergy and fit.EcalConstraintInput != "PreReclustering":
    raise ValueError("BP_INCLUDE_HCAL requires PreReclustering; set BP_INCLUDE_HCAL=0 for FinalPFO")
# Empty: use the charged shower directly linked by the selected PFO.
# Optional alternate energy collection (e.g. TrkMergedECAL): unique hit-provenance
# matching is retained. Legacy campaign: FinalPFO plus TrkMergedECAL.
fit.ChargedEcalInputClusters = os.environ.get("BP_CHARGED_ECAL_INPUT_CLUSTERS", "")
# ElectronOnly:110 uses charged energy to constrain the electron, even with a neutral.
# Default ElectronPhoton:110 measures electron+photon energy using p_ECAL*exp(b), mass ignored;
# use charged energy alone without a collected neutral, charged+neutral sum otherwise.
# 111 always uses separate charged-electron and neutral-photon measurements.
# No breakpoint: charged energy measures electron only. Neutral collection stays
# passive even when its separate-measurement switch is OFF.
# ElectronPhoton requires ElossOn=False for its sum model.
# Requested/base mode and effective110 mode are saved separately.
fit.ChargedEcalEnergyMode = os.environ.get("BP_CHARGED_ECAL_ENERGY_MODE", "ElectronPhoton")
# Optional measurement in the final cumulative neutral-stage families. Uses the
# collected hit-supported ECAL energy as a scalar observation of p_after*(exp(b)-1)
# at the breakpoint, updating all six coordinates and their correlations.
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
# 000/100 stay unchanged. Missing either part retains the ordinary routing;
# no-breakpoint controls remain electron-only and 111 copies 110. Requires ElossOn=False.
if "BP_RESOLVED_ECAL_ENERGY_MODE" in os.environ:
    raise ValueError("BP_RESOLVED_ECAL_ENERGY_MODE was removed; use BP_CHARGED_ECAL_ENERGY_MODE")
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
if fit.EcalConstraintInput not in ("PreReclustering", "FinalPFO"):
    raise ValueError("EcalConstraintInput must be PreReclustering or FinalPFO")
if fit.EcalConstraintInput == "PreReclustering":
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
                             "EcalConstraintInput=FinalPFO (BP_ECAL_CONSTRAINT_INPUT=FinalPFO)")
    reader.collections += _pre_collections
if fit.ChargedEcalMeasurement:
    _charged_source = str(fit.ChargedEcalInputClusters)
    if _charged_source and _charged_source not in reader.collections:
        reader.collections.append(_charged_source)
if fit.IntervalSelectionMode in ("Truth", "HitScanAll") or (fit.TruthOverride and (fit.KickSolver != "FixedSite" or fit.BreakpointIntervals)):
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
# Each solver processes the same input rows; the primary owns the shared truth
# and calorimeter records. Each solver evaluates its own enabled calo branches.
fits = [fit]
if solver_mode == "ThreeFamilies":
    writers = [name for name, default in fit.getDefaultProperties().items()
               if isinstance(default, DataHandle) and default.mode() == "W"]
    for solver in ("ContinuousSimplex", "Iterated7D"):
        companion = fit.clone("RecBreakpoint" + solver, KickSolver=solver,
                              SolverResultTree="breakpoint_" + solver,
                              TruthOverride=False, TruthOverrideBackwardFilter=False)
        for name in writers:
            setattr(companion, name, str(getattr(fit, name)) + "_" + solver)
        fits.append(companion)
ApplicationMgr(TopAlg=[reader, *fits], EvtSel="NONE", EvtMax=event_count,
               ExtSvc=[dsvc, geometry, gear, track_system], OutputLevel=INFO)
