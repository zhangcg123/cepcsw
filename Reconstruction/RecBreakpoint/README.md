# RecBreakpoint

The `breakpoint-7d` development branch fits a single material emission with
five electron helix coordinates, physical log loss `b`, and location `s` in mm.
The three reconstruction solvers share the normalized likelihood conditional
on the same physical pair. The maintained run publishes truth-interval
FixedSite, continuous SIMPLEX, and iterated 7D results for each selected
electron in one file, with shared H₀ and Hꜰ references. See
[the single-kick model, solver steering and tuple fields](docs/single-kick-7d.md)
for this branch, including the available interval modes and an example of the
per-site diagnostic scan. The Gaussian material-loss width and the diffuse
fit were removed from this branch. Descriptions of Persistent6D, prior-center
optimization and diffuse outputs below apply to archived software and files.
Regenerate frozen run cards that assign the removed Gaudi properties before
using them with this version.

For the separate baseline-KF dataset producer (no breakpoint or ECAL fit), see
[interval-identification tuple](docs/interval-identification-tuple.md) and
`options/run_interval_identification.py`. It preserves raw hits, forward,
native-smoothed and independent-backward diagnostics, and separate truth labels.

The retired LocalMarginal comparison is preserved in the
[historical walkthrough](../../agents_record/2026-10-19-retired-local-marginal-walkthrough.md).
The parent branch used Persistent6D for a selected breakpoint.

## Associated pre-HCAL in the calorimeter constraint (2026-11-17)

The maintained card, new batch manifests and compiled algorithm default to
ECAL-only. Set `BP_INCLUDE_HCAL=1` to include associated HCAL. This requires
`EcalConstraintInput=PreReclustering` and charged clusters from the same snapshot.
Read `include_hcal_energy` to identify the primary measurement in an existing file.

The selected charged PFO contributes its linked pre-HCAL clusters. A trackless,
zero-charge neutral PFO contributes its linked pre-HCAL only if at least one of
its eligible pre-ECAL clusters passes the existing ECAL window. HCAL-only neutrals
are not newly selected, and HCAL positions do not redefine the ECAL window.
ECAL collection, hit-support requirements, statuses and energies stay unchanged.
No final-PFO kinematics or reclustering energy remainders are read.

Each selected pre-HCAL cluster contributes `E_H = HcalEnergyScale * raw_energy`,
not the saved PFO energy. Duplicate links/PFO owners are unioned by cluster
identity; HCAL already used in the charged observation is excluded from its
neutral observation. Different tracks can share an observation, as with the
existing ECAL windows; this per-track fitter does not implement a correlated
joint two-track likelihood or an event-level photon ownership policy.

For each HCAL cluster, `sigma_H = 0.30 sqrt(E_H/GeV) GeV + 0.07 E_H` by the
user's specification. Terms add linearly; distinct cluster variances and the
ECAL/HCAL variances add in quadrature. No ECAL/HCAL covariance is modeled.
Zero HCAL retains the original observation/error arithmetic exactly. Missing
required collections and invalid associated HCAL energies fail explicitly.
The HCAL resolution is an assumed model, not a fitted response validation.

H0, HF, material110 and material110+FSR, optional scans and111 all consume the
same constructed charged/neutral observations through the existing fit paths.
000/100 remain tracker/beam-only. Existing neutral-delay and sum-projection
machinery is unchanged. Historical internal fitted-observation names containing
`ecal` now denote the combined observation when the switch is enabled;
raw source branches `free_loss_charged_ecal_energy{,_error}` and
`collected_neutral_ecal_energy{,_error}` remain strictly ECAL-only.

New per-track diagnostics: `include_hcal_energy`, `hcal_energy_scale`,
`hcal_stochastic_error`, `hcal_constant_error`; `charged_calo_pfo_indices` and
`collected_neutral_calo_pfo_indices`; `charged_calo_energy{,_error}` and
`collected_neutral_calo_energy{,_error}`. Prefixes `charged_hcal_` and
`collected_neutral_hcal_` each provide `energy`, `energy_error`,
`cluster_indices`, `cluster_raw_energy`, `cluster_energy`,
`cluster_energy_error`. Energies/errors are GeV; raw energies precede the
additional HCAL scale. HCAL diagnostics are empty/zero when disabled. No raw
calorimeter hits are duplicated in the flat tuple.

## Build and run

### Same-file ECAL-only and ECAL+HCAL comparison

Set `BP_RUN_BOTH_CALO=1` to save both measurements in one flat file. This
selects an HCAL-enabled primary and an ECAL-only comparison for each solver.
The two measurements share the input clusters, tracker000 and beam100 fits
within a solver. Calorimeter-dependent hypotheses are fitted for each measurement.

In paired mode, unprefixed result names refer to ECAL+HCAL.
The ECAL-only result names add `ecal_only_`, for example
`ecal_only_bp110_no_ebrem_no_fsr_minus2_log_likelihood`, `ecal_only_bp110_fsr_only_fsr_photon_energy_gev`,
`ecal_only_bp110_ebrem_only_electron_ip_parameters` and
`ecal_only_bp110_ebrem_and_fsr_electron_p4`. Statuses, applied/requested
masks, optimizer diagnostics, minimized likelihoods, covariances and fitted
losses remain separate. Both branches independently fall back to the shared
accepted beam/tracker result. H0 and HF are attempted before truth-location
matching in both branches, so a truth-hook failure does not discard them.

The ECAL-only family is flat-only: it publishes no extra EDM collection and
omits `*_rts_index` fields. Use its saved parameters directly. Its shared 000/100
fallbacks are the unprefixed fields. `run_both_calo` identifies the new layout;
`include_hcal_energy` still describes the primary. Raw ECAL measurements and
calibrated HCAL components are saved once and identify both observations.
There is no `_ecal_only.root` companion, second event tree or repeated input row.

The switch defaults off in the card/helper for single-mode workflows. It
requires primary HCAL enabled and location scans disabled; ordinary111 remains
supported when separately enabled. Existing outputs block overwrites. The worker
requires both result families, mode flags and complete event coverage before
completion. Retired two-file manifests are rejected before submission/start;
regenerate the unsubmitted campaign rather than editing frozen cards.

For REC-only production use `SAMPLE_REGION=higgs STAGES=breakpoint` with
`subbreakpointjobs.sh`. `WALLTIME_FLAVOUR=mid` is frozen in each manifest and
submitted with `hep_sub -wt mid`; `default` leaves scheduler selection unchanged.
Truth-assisted locations, H0/HF, floating FSR, neutral-delay handling and the
±25/±200 mrad neutral window retain their ordinary steering.

From the CEPCSW repository root:

```bash
source setup.sh
cmake --build build.105.0.0.x86_64-el9-gcc11-opt --target RecBreakpoint -j4
cmake -P build.105.0.0.x86_64-el9-gcc11-opt/Reconstruction/RecBreakpoint/cmake_install.cmake
BP_INPUT=/absolute/path/to/tracker.root \
BP_OUTPUT=/absolute/path/to/new_breakpoint_flat.root \
BP_INTERVAL_SELECTION_MODE=Truth BP_EVENTS=18 BP_SELECTED=11,16,17 BP_VERBOSE=1 \
build.105.0.0.x86_64-el9-gcc11-opt/run \
  gaudirun.py Reconstruction/RecBreakpoint/options/run_breakpoint.py
```

The dedicated card explicitly steers every package property. Existing files
are refused, never overwritten. Its tracker-only TDR_o1_v01 geometry must
match the input. `BackwardMode` is removed: each of the three backward filters
has its own run switch, default off.
The card rejects the retired `BP_BACKWARD_MODE` variable instead of ignoring it.

## Optional production-electron selection for eeH studies

The maintained run card and batch helpers default to
`BP_SELECT_TRUTH_PRODUCTION_ELECTRONS=1`, enabling
`SelectTruthProductionElectrons=True`. Set the variable to `0` for particle-gun
samples or all-track refits. The compiled property default remains false for
custom cards that omit it; previously frozen batch cards retain their steering.
The standalone `TruthElectronSelector` runs before expensive refits and location scans. This is a
truth-assisted CPU-saving study gate, **not** reconstructed PID or proof of a
pure on-shell ZH process. Nothing in REC, PFOs, clusters or CompleteTracks is
deleted, cloned or renumbered.

The selector requires a generator Higgs record, then exactly one stable
generator electron and positron (`abs(PDG)=11`, `generatorStatus=1`) without a
Higgs ancestor. It follows all parent links, including generator copy/shower
nodes. An explicit production-Z parent is not required: the current eeH
generator omits it. Higgs-decay electrons and Geant4 secondaries are excluded.
Additional non-Higgs generator electrons make the pair ambiguous and skip all
fits; this gate must be checked on each new generator/process record before use.

Each selected MC particle is matched using the same aggregated association
hit-count rule as `truth_pt`. A tied best MC match is unusable. Duplicate tracks
are ranked by matched-hit count, then purity (matched hits / track hits); an
exact tie is skipped. A missing/tied reconstructed partner does not discard the
other uniquely matched track. Original `input_track_index` and PODIO references
remain unchanged. Unselected tracks keep their baseline/truth/observation row,
with `status=0`, invalid refit indices, NaN refit endpoints and empty scan vectors.

Both `breakpoint` and event-side `neutral_pfos` trees save
`production_electron_selection_status`, `_error`,
`production_electron_mc_indices`, `production_electron_track_indices`, and
`production_electron_candidate_counts`. The vectors are ordered e-, e+; `-1`
means absent/unselected. Selection status: 0 disabled, 1 both tracks selected,
2 one selected, -1 no generator Higgs, -2 nonunique/missing truth pair,
-3 neither track uniquely reconstructed, -4 invalid ancestry/input.
The main-tree `production_electron_track_selected` is 0 disabled, 1 selected,
-1 skipped. Thus missing input truth is not confused with an event without tracks.

This option is independent of truth breakpoint-location selection, truth loss
override, fit constraints and `LocationScanSetups`; those run unchanged for the
selected tracks only. It does not select a closest-Z pair or change the fitter.

The inclusive eeHX full-chain launcher is `./subbreakpointhiggsjobs.sh`:
500 jobs x200 events from `E240.Pe1e1h_X.e0.p0.whizard195`, output directory
`higgs_eeHX_full_20261105`, submission group `cms`. It enables the truth
production-electron gate, retaining all other current card/fit/110-scan defaults.
It runs sim -> trk -> calodigi -> rec -> breakpoint. Verified job-owned sim,
trk and calodigi intermediates are removed downstream; REC and flat tuples stay.
No arguments (or `prepare`) prepares frozen cards without submitting;
`./subbreakpointhiggsjobs.sh submit-prepared` submits those existing cards.
`NEVT`, `SEED_FIRST/LAST`, `STDHEP_INPUT_PATTERN`, `OUTPUT_TUPLEPATH`,
`SUBMIT_GROUP` and `BP_*` can be overridden before preparation; later overrides
do not change frozen fit cards.

## RTS and optional backward endpoints

```text
Shared first-pass forward filter
  +--> RTS smoothing           --> BreakpointTracksRTS
  +--> optional backward hit refilter --> BreakpointTracksBackwardFilter
```

These are separate results, not CPU threads. Backward starts from the full
first-pass forward endpoint mean and its full covariance multiplied by
BackwardSeedScale (default100), revisits hits N-2 through 0, and uses
material-aware native IP propagation. RTS never consumes the backward-refiltered
states. Unconstrained RTS and backward endpoints use
`KalmanAdapter::propagateToIP`: native MarlinTrk propagation from the innermost
endpoint to (0,0,0), honoring MSOn/ElossOn. Independently executed truth/diffuse
fits and optional backward refilters retain this operation.
In any cumulative ordinary/free-loss stage containing the beam, RTS smooths back
through the stored native beam-to-first-hit transition and publishes that beam
state at IP. It does not traverse the boundary material a second time. The
optional backward refilter does not perform an additional beam update.
Backward still reuses forward hit evidence; it is NOT an independent Bayesian
smoother. Neither branch adds a beam-to-first-hit breakpoint.

The existing `OutputTracks` property now names the RTS collection (default
`BreakpointTracksRTS`); `OutputTracksBackwardFilter` names the other collection.
Two additional collections are declared:
`BreakpointTracksTruthOverrideRTS` and `BreakpointTracksTruthOverrideBackwardFilter`,
named by `OutputTracksTruthOverrideRTS` and `OutputTracksTruthOverrideBackwardFilter`.
The free-loss collections are also declared: `BreakpointTracksFreeLossRTS` and
`BreakpointTracksFreeLossBackwardFilter`, controlled by `OutputTracksFreeLossRTS`
and `OutputTracksFreeLossBackwardFilter`. It contains independently optimized
results when applied, ordinary copies otherwise where the corresponding
backward fit is enabled. The former separate beam-guided free-loss family is removed.
`BeamSpotConstraint` adds two independent beam-only RTS families.
`BreakpointTracksDiffuseAugmentedRTS` is an independent
exact-diffuse study controlled by `DiffuseAugmentedRTS`. The old neutral
penalty-only and absolute-prior refitters remain retired. The new optional
`NeutralEcalMeasurement` uses an actual scalar KF update in two cumulative neutral-stage
RTS families. Original `BreakpointTracksRTS` / `BreakpointTracksFreeLossRTS`
always remain unconstrained.

### Six cumulative constraint-stage families

Each switch enables one ordinary and one free-loss RTS result. All switches
default OFF. Enabled measurements accumulate in the saved-stage order
**beam -> charged -> neutral**. With all ON, the beam families contain beam;
the charged families contain beam+charged; the neutral families contain all
three. Disabled stages remain NaN and add nothing to later stages.
Each stage refits from the original seed/prior with its accumulated observations,
not from a previous posterior or fitted prior center. Thus hits are not counted
twice. The fitter applies observations at their physical sites (beam, neutral
at the breakpoint, charged at ECAL), not in output-stage order.

| Switch | Ordinary flat prefix | Free-loss flat prefix |
|---|---|---|
| BeamSpotConstraint | beam_spot_ordinary_rts_ | beam_spot_free_loss_rts_ |
| ChargedEcalMeasurement | charged_ecal_ordinary_rts_ | bp110_ebrem_only_ |
| NeutralEcalMeasurement | neutral_ecal_ordinary_rts_ | neutral_ecal_free_loss_rts_ |

Every prefix has `pt`, `pt_error`, `ip_parameters`, `ip_covariance`, and
`calo_*` fields. Removing the final `rts_` gives the prefix for
per-hit chi2 breakdown, track-state diagnostics, result/index and constraint
status. Ordinary stages also have `likelihood_*` diagnostics. Free-loss stages
save the accepted likelihood only under `optimizer_nll2`, `optimizer_quadratic`
and `optimizer_logdet` (with optimizer status/error and trial diagnostics).
The redundant constrained `*_free_loss_likelihood_*` groups are not written.
The original unconstrained `free_loss_likelihood_*` group is unchanged.
If no optimization runs (OFF, unavailable measurement or ordinary-result copy),
the optimizer likelihood remains unavailable; check optimizer/constraint status.
`constraint_mask`
records applied observations (beam=1, charged=2, neutral=4); the corresponding
`constraint_requested_mask` records enabled observations through that stage.
For all ON and successful, the masks are 1,3,7 for both methods.
The corresponding six collections are `BreakpointTracks{BeamSpot,ChargedEcal,NeutralEcal}{,FreeLoss}RTS`,
explicitly named in the maintained card.

OFF performs no fit: scalar endpoint values are NaN, vectors empty, index -1,
collection empty, `constraint_status=0`. ON but missing a usable observation
or breakpoint copies the preceding accepted stage (`constraint_status=1`);
failed additions also retain that stage, with status -1 and an error. Ordinary
and free-loss retain their own successful measurement sets. Status 2 means
the new measurement was applied. The initial free-loss baseline can itself be an input-KF fallback; its
result status remains explicit. With FreeLossFit OFF or no selected breakpoint,
the enabled beam free variant copies the beam ordinary result. These six are
RTS-only; existing three backward switches continue to control only the
unconstrained ordinary/free-loss/truth families.

The main `breakpoint` tree saves neutral-cluster selection for its own input
track, even with no selected breakpoint or a failed tracking fit. These fields
also supply the optional neutral-energy KF measurement; collection uses no truth.

| Track-row branch | Meaning |
|---|---|
| collected_neutral_ecal_status | 0: no input AtCalorimeter reference; 1: valid reference, no qualifying cluster; 2: clusters selected; -1: collection error |
| collected_neutral_ecal_error | Error text for status -1 |
| collected_neutral_ecal_cluster_count | Number of selected unique hit-supported neutral ECAL clusters |
| collected_neutral_ecal_cluster_indices | Indices in ecal_constraint_input_clusters; pre-PFO indices are NOT final neutral_pfos-tree indices |
| collected_neutral_ecal_cluster_energy | Aligned per-cluster energies in GeV |
| collected_neutral_ecal_cluster_energy_error | Aligned per-cluster errors in GeV using the configured resolution |
| collected_neutral_ecal_energy | Sum of selected cluster energies in GeV |
| collected_neutral_ecal_energy_error | Quadrature sum of selected cluster errors in GeV |

No selection gives empty vectors, count zero and zero energy/error; status
distinguishes a missing track reference from an empty window. A collection
error gives empty vectors/count zero and NaN summed energy/error. Each track
uses its input KF ECAL reference point with the configured theta/phi windows.
Only neutral PFO clusters belonging to the selected ECAL collection with actual calorimeter
hits, finite positive energy and valid position qualify; a cluster is counted
once within a track. Different tracks may independently select the same cluster
when their windows overlap: this is not exclusive event-wide ownership.
The per-event `neutral_pfos` tree remains separate and records final CyberPFOPID,
unchanged. Track-row charged_pfo_* diagnostics also remain final-PFO information.
The constraint observations use `EcalConstraintInput`, default PreReclustering;
their source collection names are saved explicitly in each track row.
All track-output names must differ
from each other and the input. Each successful result contains IP, first-hit,
last-hit, and, when native extrapolation succeeds, ECAL-face (`AtCalorimeter`)
states and the original ordered hits. The ECAL-face state starts from that
result's own outermost fitted endpoint; it is not copied from `CompleteTracks`
and the last hit is not updated a second time. The same native barrel/endcap
layer propagation and nearest-face choice used by the baseline are applied.
Failure of this extra extrapolation leaves the IP/hit fit intact. Fixed
input-row mappings are
`BreakpointOutputIndex` (RTS) and `BreakpointBackwardOutputIndex`.
`BreakpointStatus` is 1 for a successful ordinary RTS fit, -1 for failed fit and 0 for
excluded input; absent outputs map to -1. Current fit failures fail the pair,
rather than publishing one branch under the other's name.

The flat tuple retains both branch names. With a backward switch off, that
filter is not run: its collection is empty, its index is -1, and its flat
endpoint/chi2 fields are NaN with per-hit vectors empty. Three
`*_backward_filter_enabled` flat fields record the effective switches.
`breakpoint_pt` remains an RTS alias. Every IP momentum endpoint has a
matching `*_pt_error` one-sigma field in GeV: `kf`, `breakpoint`/`rts`,
`backward`, `free_loss_rts`, `free_loss_backward`,
`truth_override_rts`, `truth_override_backward`, and `diffuse_augmented`.
The optional `reference_kf` and `reference_backward_kf` checks have the same
field. These are fit-covariance errors, not empirical resolution estimates.
For an EDM endpoint with curvature `omega` and packed covariance element
`covMatrix[5]=Var(omega)`, the stored value is
`sigma(pT) = pT*sqrt(Var(omega))/abs(omega)`. Missing or invalid endpoint
covariance yields NaN. The removed `backward_mode` branch no
longer misleadingly labels a row that now contains both results.

The calorimeter state is saved for the input KF, the original seven
endpoint families, and the six cumulative constraint-stage families listed above.
The original prefixes are `kf_`, `rts_`, `backward_`,
`free_loss_rts_`, `free_loss_backward_`, `truth_override_rts_`,
`truth_override_backward_`, and `diffuse_augmented_rts_`. Each prefix has
`calo_status`, `calo_error`, `calo_pt`, `calo_pt_error`, `calo_p`, `calo_parameters`,
`calo_covariance`, and `calo_reference_point_mm`. Parameters are the EDM
`(D0, phi, omega, Z0, tanLambda)` at the ECAL face; covariance is the packed
21-entry EDM covariance. Status 1 means native extrapolation succeeded, 2
means an input-KF state was copied (including a fit fallback), 0 means no
output, and -1 means the state was unavailable or extrapolation failed.
`calo_pt_error` uses that family's calorimeter-state covariance and the same
curvature formula. A charged-energy measurement is already incorporated in
its family's updated covariance; no extra shower error is added afterward.
Unavailable numerical fields are NaN/empty. The default card writes only
the flat tuple; add the optional `PodioOutput` from the card to serialize the
EDM track collections themselves. Optional neutral measurements use the existing
`free_loss_*` diagnostics and `free_loss_rts_*` endpoint fields.

## Neutral-energy KF measurement in free-loss RTS

On `breakpoint-delayed-neutral`, `ExperimentalDelayedNeutral=false` preserves
the original algorithm. Enable the branch experiment with
`BP_EXPERIMENTAL_DELAYED_NEUTRAL=1`, together with `FreeLossFit` and
`NeutralEcalMeasurement`. It changes only the neutral-constrained free-loss RTS
family: each Minuit trial first smooths without the neutral observation, then
conditions all states on that observation using the smoother cross-covariances.
There is no repeated tracker-hit processing or loss-Jacobian iteration. Ordinary,
diffuse, truth, and earlier cumulative constraint families remain unchanged.
Missing neutral input retains the existing fallback. The validated branch build
was installed into the project-default runtime on 2026-10-28; the compiled and
standalone-card delayed-update defaults remain OFF. The current submission
campaign explicitly enables it and freezes the switch into each job card. See the
[experiment contract and regression results](docs/delayed-neutral-experiment.md).

`NeutralEcalMeasurement=false` is the compiled/card default. Enable with
`BP_NEUTRAL_ECAL_MEASUREMENT=1`. This and `ChargedEcalMeasurement` steer BOTH
separate ordinary augmented KF/RTS and free-loss variants with the same selected observations.
They work in ordinary fitting even with `FreeLossFit=false`. Old
`FreeLossChargedEcalMeasurement` / `FreeLossNeutralEcalMeasurement` properties
were renamed; the corresponding old `BP_FREE_LOSS_*_ECAL_MEASUREMENT` environment
variables are rejected, not silently ignored. Regenerate prepared batch cards.
Enabling both charged and neutral produces a charged stage and a later
charged+neutral stage; both also contain beam when that switch is enabled.
The independently executed diffuse and truth-centered fits are unchanged.
`FreeLossBackwardFilter` remains default OFF and affects only the original,
unconstrained result. The six constraint variants have no backward outputs.
Native MarlinTrk tracker-hit updates remain unchanged; this new scalar helper
is needed because its observation depends on the package's sixth loss coordinate.

For each trial of the loss-prior center, the shared Persistent6D fitter:

1. Introduces `b=log(p_before/p_after)` with the existing `SigmaLogLoss` and
   applies the existing loss mapping at the selected breakpoint.
2. At that same position, after the loss but **before** propagation through
   any further material, inserts a scalar neutral-energy measurement site.
3. Updates the full six-dimensional mean/covariance, then continues all native
   tracker updates. If requested, the charged-energy ECAL-face update follows.
4. Smooths back through every site, including the neutral site. The cluster's
   measured energy/error remain fixed; the fitted photon-energy estimate changes.

In KalTest coordinates `(drho, phi0, kappa, dz, tanLambda, b)`, with
`kappa=charge/pT` in GeV^-1, the predicted neutral energy and nonzero derivatives
are (neglecting electron mass):

```text
p_after = sqrt(1 + tanLambda^2) / abs(kappa)
h       = p_after * (exp(b) - 1)
H[kappa]     = -h/kappa
H[tanLambda] = h*tanLambda/(1 + tanLambda^2)
H[b]         = p_after*exp(b)
r = measured_E - h;  R = measured_sigma_E^2
S = H*P*H^T + R;     K = P*H^T/S
x_updated = x_predicted + K*r
P_updated = (I-K*H)*P*(I-K*H)^T + K*R*K^T
```

The measurement is the sum of collected hit-supported neutral ECAL energies.
For each cluster `sigma_E = 0.011*sqrt(E) + 0.004*E` in GeV by default;
independent cluster variances add. Synthetic/no-hit clusters are excluded.
Both charged and neutral scalar energy observations use `EnergyMeasurementSite`,
a six-dimensional `TKalTrackSite` specialization, and native `TVKalSite::Filter()`
just like tracker hits. The specialization supplies only the linearized energy
observation and its derivative; it does not implement a separate Kalman gain or
covariance update. Curvature-sign crossings are rejected for both observations.
The shared full-track Gaussian likelihood includes this scalar observation
exactly once, with its covariance determinant and normalization. No additional
neutral penalty or independently derived Gaussian prior on b is added.
The prior-center optimizer still retains the configured `SigmaLogLoss`.

`neutral_ecal_{ordinary,free_loss}_constraint_status` records OFF (0),
unavailable observation/breakpoint with previous-stage copy (1), applied (2), or
failed with previous-stage copy (-1). Original-family measurement-status fields stay
zero because those original families no longer consume optional observations.

The `neutral_ecal_free_loss_*` branches include optimizer diagnostics, normalized
likelihood, complete per-hit chi2 breakdown, IP and calorimeter pT/errors.
`neutral_ecal_free_loss_optimizer_neutral_ecal_*` retains measured/predicted/filtered/smoothed
photon energy/error, innovation variance/chi2, all three six-dimensional states
and covariances. `smoothed_affine_energy` and `smoothed_chi2` use the frozen
measurement Jacobian for the complete Gaussian score; `smoothed_energy` uses
the nonlinear energy formula at the final state. The measurement term and birth
process penalty of the virtual site are grouped with receiving tracker hit i+1
in the per-hit chi2 lists; native tracker-only residuals remain separate.

This is an experimental constraint, not evidence of better resolution. All
selected neutral energy is assigned to the one selected loss: contamination,
multiple emissions and wrong interval association can bias it. Charged/neutral
energy errors are currently treated as independent despite possible shared
calorimeter reconstruction/calibration correlations.
Trials whose neutral update or smoothed neutral state crosses zero curvature
relative to its prediction are rejected: the energy Jacobian cannot be used
across that momentum pole. The affine and nonlinear photon estimates can still
differ substantially without crossing it; both are saved to expose this limit.

## Loss state and interval ownership

`Persistent6D` uses the Gaussian loss prior configured
by `MeanLogLoss` and `SigmaLogLoss`. The experimental primary `Unconstrained`
and `Fixed` modes, their `LossPriorMode` selector, and their dedicated tuple
diagnostics were removed on 2026-09-29. The card and batch planner explicitly
reject the retired `BP_LOSS_PRIOR_MODE` variable rather than silently changing
a requested fit. Old Gaudi cards assigning `LossPriorMode` must be regenerated.
The separate `FreeLossFit` optimizer and Gaussian truth-prior pair remain.
Since 2026-09-30, free-loss trials optimize the Gaussian prior center while
retaining the SAME `SigmaLogLoss` as ordinary and truth-prior fits.
The retired mathematical contract is preserved in
[the historical record](../../agents_record/2026-09-29-retired-unconstrained-loss-contract.md).

### Archived exact-diffuse augmented RTS experiment

`DiffuseAugmentedRTS=True` adds a separate result; it never replaces ordinary
RTS, backward filtering, free-loss, or truth-centred outputs. It supports one
selected interval. Truth interval selection supplies the interval index only,
not the loss magnitude. At birth the persistent six-dimensional state adds
`b=log(p_before/p_after)` with an exact rank-one diffuse covariance
`P = P_finite + κ u uᵀ`, `κ → ∞`, rather than any finite Gaussian prior.
`P_finite(b,b)=1` is solely a decomposition reference; it does not constrain
the fitted b. Native material-aware propagation and the 6D loss Jacobian are
shared with Persistent6D. Until a downstream hit identifies b, a special
exact-diffuse scalar measurement update is used; subsequent hits use the
ordinary native KalTest 6D update. A rectangular 5D→6D transition and the
limiting diffuse RTS gain bring downstream information back to inner hits.

`diffuse_augmented_status` is 0 for a disabled ordinary copy, 1 for a
no-interval ordinary copy, 2 for a fitted diffuse result, and -1 for an
underidentified/failed input-KF copy. Its collection index is row-mapped in
`BreakpointDiffuseAugmentedIndex`; the fit status is also in
`BreakpointDiffuseAugmentedStatus`. The flat tuple stores the IP momentum,
parameters/covariance, fitted b and variance, and per-hit filtered/smoothed
b values. Row-aligned six-dimensional predicted/filtered/smoothed means,
finite covariance blocks, transport/noise, and hit indices are also recorded.
For a successful diffuse fit, `diffuse_augmented_eloss` is the signed
momentum-loss estimate in GeV at the first hit after the selected interval:
`p_after * (exp(b)-1)`, with
`p_after = sqrt(1+tanLambda^2)/abs(kappa)` from that hit's smoothed 6D state.
`diffuse_augmented_eloss_error` is its one-sigma linear propagated error,
using the full joint covariance of `(kappa, tanLambda, b)`, including their
off-diagonal correlations. This is a tracker momentum-loss proxy, not an
independently reconstructed photon energy. The two fields are NaN for
disabled/copied or failed diffuse fits.
`diffuse_augmented_predicted_unresolved` and
`diffuse_augmented_filtered_unresolved` mark states whose full covariance is
still infinite; their stored finite block is only `P_finite`, not a physical
total covariance. A negative fitted b is retained as a diagnostic rather
than clipped. The finite innovation chi-square excludes the
diffuse-consuming scalar measurement and is **not** an absolute likelihood
comparable to the Gaussian-prior ordinary/free/truth fits. No diffuse backward
endpoint or calibrated model selection is claimed. This method remains an
unvalidated experiment.

An interval i is radius-ordered `hit[i] -> hit[i+1]`, not a detector layer ID.
IntervalSelectionMode selects the source of the breakpoint list independently
of LossStateMode (how losses are fitted) and TruthOverride (extra truth-centered pair):

| IntervalSelectionMode | Behavior |
|---|---|
| Truth (compiled/card default) | Select the eligible layer-owned breakpoint with the largest summed Geant4 eBrem momentum loss; ties choose innermost |
| Manual | Use BreakpointIntervals exactly; [] is the no-breakpoint reference |
| HitScanAll | Scan-only: optimized 000/100/110 at every silicon site plus TPC row 0, null and truth reference; optional111; no location selection or published refit |
| Auto | Reserved reconstruction-based finder; initialization fails explicitly until implemented |

### Preserve truth-location endpoints and choose additional scans

Every processed/selected track now independently attempts a genuine no-breakpoint
setup-110 reference, even with `LocationScanSetups=[]`, in Manual mode, with
FreeLossFit/FSR floating off, or when later truth-location matching fails.
It reuses the scan's native 5D KF/RTS null implementation, before selecting any
material interval, and saves one `kind=0`, `hit=-1`, `setup=110` entry under
`bp110_no_ebrem_no_fsr_*`. No loss coordinate, loss-prior optimization or floating FSR is
introduced. With configured ElectronPhoton and a collected neutral it observes
the same C+N with `hypot(sigma_C,sigma_N)` as the scan null; ElectronOnly or no
neutral uses C. No previous fitted posterior supplies its seed.

Read its scalar `score_valid`, `minus2_log_likelihood` and `constraint_mask`
alongside `electron_ip_parameters` and `electron_ip_covariance`. The fit and
attempt diagnostics retain their original one-entry layout for a selected track. Missing beam/charged
ECAL inputs leave a failed entry with NaN score/state, not an inherited 100/000
result. Unselected tracks remain status0 with empty vectors. Loss/prior fields
stay NaN and Minuit status is -99. Truth-reference fields are inactive because
this fit uses no truth hooks. Unexpected reference errors do not abort the
ordinary endpoints. This is passive output, with no ranking or selector.

The optional location scan and its existing `location_scan_*` fields retain
their previous behavior. When enabled, its own setup-110 null can be compared
directly with `bp110_no_ebrem_no_fsr_*`. No scan is needed to produce the independent
reference. Existing tuples do not gain these branches without rerunning BP;
REC files remain valid.

Use `IntervalSelectionMode="Truth"` for the normal endpoint families. Existing
`FreeLossFit`, `BeamSpotConstraint`, `ChargedEcalMeasurement` and
`NeutralEcalMeasurement` switches continue to control their truth-location
fits, independently of the `LocationScanSetups` list. The standard card and
batch helpers default to FreeLossFit/beam/charged ON, neutral OFF, and
`LocationScanSetups=[]` (no scan). The compiled scan default remains `[110]`;
the maintained card explicitly overrides it. The current card steering is:

```python
fit.IntervalSelectionMode = "Truth"
fit.FreeLossFit = True
fit.BeamSpotConstraint = True
fit.ChargedEcalMeasurement = True
fit.NeutralEcalMeasurement = False
fit.LocationScanSetups = []  # opt in with [110] or [0,100,110]
```

This preserves the enabled truth-location free-loss000/100/110 results in
their normal collections and endpoint branches without scanning locations.
111 can likewise be retained by enabling the neutral switch, without
requiring a111 scan. Truth supplies the existing eligible breakpoint location,
not fitted loss amounts; `TruthOverride` remains a separate diagnostic switch.

The normal truth-location workflow runs first. Additional scans then restart
from the original hits/seed/prior, never a truth-fit posterior. They do not
change the selected truth breakpoint, published endpoints or their status.
An optional scan exception is tagged in `location_scan_status/truth_error`
without invalidating already-published truth-location results.

Allowed scan entries are0/100/110/111, unique and canonically sorted. A nonempty
list requires Truth and FreeLossFit.100 requires beam ON,110 beam+charged ON,
111 all three ON. Scans run only the requested configurations; an omitted
predecessor supplies its raw configured observations, not an extra optimization.
Missing/failed observations can copy an earlier successful **requested** setup
at the same point. If none exists, that entry stays invalid/NaN: an unrequested
fallback setup is not secretly fitted. Actual source/mask/status remain saved.

Manual, HitScanAll, or FreeLossFit=False require LocationScanSetups=[]
(BP_LOCATION_SCAN_SETUPS=''), which is already the maintained card/helper default.
Explicitly enabling scans requires compatible constraints. Old frozen cards
are not rewritten; regenerate them to adopt the new default.

Null, VXD/ITK, exact TPC row0 and passive eligible truth references retain the
same point definitions. The requested setup entries and full IP states are
saved in `location_scan_*`; no online best-location choice is made. Existing
main truth-location endpoint families are now active alongside those vectors.
A truth site already in the candidate list uses that point's scan entry as its
scan-side reference; other truth sites are appended as before. These additional
diagnostic fits do not replace the separately preserved normal endpoint families.

Batch environment: `BP_LOCATION_SCAN_SETUPS=110`, `0,100,110`, or empty; it is
frozen into cards with all other steering. Old frozen cards are not rewritten.
The dedicated Higgs launcher selects Truth plus this list (default empty)
and writes future cards to a fresh output path. Explicitly empty
BP_LOCATION_SCAN_SETUPS disables all scans while preserving normal truth fits.

### Scan-only data for offline location studies

`IntervalSelectionMode="HitScanAll"` with `LocationScanSetups=[]` records fits; it does not rank locations,
apply an NLL-gain threshold or select an endpoint. It requires FreeLossFit and the
beam/charged input switches ON, TruthOverride OFF. NeutralEcalMeasurement
controls only whether111 entries are included; its default is OFF. Passive
neutral collection still supplies resolved ElectronPhoton110's sum. Missing
measurements are allowed. ExperimentalDelayedNeutral controls111 timing only
when explicitly enabled. All fits call the maintained
BreakpointFitter/FreeLossFitter, not another KF implementation.

The `location_scan_*` vectors contain one aligned entry per `(point, setup)`:

- Point 0 is the separate 5D no-breakpoint control. Reconstructed VXD/ITK sites
  and the first exact reconstructed TPC row-0 hit follow in track-hit order,
  excluding the final track hit. A missing row-0 hit is not replaced by another
  TPC row. All TPC/OTK measurements remain in every fit.
- A truth owner already in this list points to that same point without another
  fit; this includes the effective TPC-inner-wall owner at row 0. Any other
  eligible truth owner adds a `kind=2` reference-only point last. Missing truth
  never removes or reorders reconstructed candidates.
- Each point has three entries, `setup=[0,100,110]`, or four with111 explicitly
  enabled. Read the saved setup/point labels, never assume a fixed four-entry
  stride. These are requested
  configurations, not a ranking. `actual_constraint_mask` uses bit values
  beam=1, charged=2, neutral=4. Every new stage starts a fresh fit with the
  previously accepted observations, never a previous fitted prior or posterior.
- Missing/failed observations retain the preceding accepted setup at the SAME
  point. In particular, an enabled111 with missing neutral copies110. Status/source/error fields
  distinguish a real fit from a copy. Failed 000 fits are NaN, not invented NLLs.
- No-breakpoint controls have no loss coordinate: their 111 entry copies 110,
  even when a neutral exists. It is explicitly not a same-observation null for
  a neutral-constrained fit. No artificial zero-photon likelihood is introduced.

Saved fields: `point`, `kind` (0 null,1 silicon,2 truth-only,3 TPC row-0 candidate), `hit`, `system`,
`layer`, `setup`, `actual_constraint_mask`, `source_setup`, fit/attempt/Minuit
statuses, `nll2`, likelihood `chi2`, `log_determinant`, `measurement_dimensions`,
IP `pt`/`pt_error`, optimized `prior_center`, posterior `fitted_log_loss` and
`fitted_variance`, and errors. Fit status 2 means newly fitted, 1 inherited,
-2 no valid fit; attempt status 0 means no new fit, 2 success, -2 failure.
`minuit_status` describes the saved fit; `attempt_minuit_status` describes the
new attempt, including a failed attempt whose output inherited an earlier fit.

`truth_point` identifies the point shared by all four truth references (-1 if
unavailable); truth status is 1 matched/no eligible owner (null reference),
2 matched/eligible owner, -1 unavailable. This is not truth energy override.
`location_scan_status=1` means data recorded, not correct location or good fit.
Main `status=2` and `interval_selection_status=6` denote scan-only rows.
There is no selected interval. Usual refit collections are empty and their flat
endpoint fields remain NaN/inactive; matched input-KF/truth/PFO data are retained.
Use the per-point `location_scan_pt` values, not the inactive refit families.
Each scan entry also saves the complete native IP state, from the SAME fit
as its NLL and pT:

- `location_scan_ip_parameters`: flattened blocks of 5 values in EDM order
  `[D0, phi, omega, Z0, tanLambda]` (mm, rad, 1/mm, mm, dimensionless).
- `location_scan_ip_covariance`: flattened blocks of 21 values, the native EDM
  lower triangle in row-major order for `[D0, phi, omega, Z0, tanLambda, time]`.
  The leading 15 values are the fitted five-dimensional helix covariance.
  The fitter does not estimate time; its native time/covariance entries are
  preserved rather than interpreted as a timing measurement.
- `location_scan_ip_reference_point`: flattened `[x,y,z]` blocks of 3, in mm.
- `location_scan_ip_time` and `location_scan_ip_location`: one value per scan
  entry, copied from the native state. A failed fit has NaN floating fields
  at the same fixed strides and location=-1; an inherited fit copies its
  accepted source state exactly, including the no-breakpoint control.

For scan entry j, use parameters `[5*j:5*j+5]`, covariance `[21*j:21*j+21]`
and reference point `[3*j:3*j+3]`. With its saved pT, the momentum is
`(pT*cos(phi), pT*sin(phi), pT*tanLambda)`, in GeV. This supports recoil-mass
calculation after an offline site choice. It does not choose a site or add
the separate charged-energy 2-sigma analysis-fallback diagnostics. Older
tuples must be regenerated to obtain these fields; sim/rec are unchanged.

Offline scans must include both candidate kinds 1 and 3; kind 2 is never a
blind candidate. Existing silicon-only tuples do not acquire the new point
without rerunning the breakpoint stage; sim/rec inputs remain valid.

Choose locations later in analysis. Do not compare raw NLLs across different
measurement sets or treat a missing/inherited constraint as an applied one.

#### Same-observation no-breakpoint reference

For `LocationScanSetups` and `HitScanAll`, the 110 null uses the same
measured ECAL input as its non-null 110 candidates:

| Configured charged mode | Collected neutral | Null ECAL observation | Candidate ECAL observation |
|---|---|---|---|
| ElectronOnly | either | C, sigma_C | C, sigma_C |
| ElectronPhoton | absent | C, sigma_C | C, sigma_C |
| ElectronPhoton | present | C+N, hypot(sigma_C,sigma_N) | C+N, hypot(sigma_C,sigma_N) |

C and N are fixed raw reconstructed observations, collected independently of
truth or the scanned site. The null is still a **5D electron-only** KF/RTS fit:
it predicts electron energy, introduces no loss coordinate or Gaussian loss
prior, and does not run Minuit. A breakpoint candidate predicts the configured
electron or electron+photon energy and optimizes the loss-prior center as before.
This changes neither ordinary no-breakpoint endpoint families nor non-null
location fits, including passive truth-location scan references.

The sum is consumed once before the null fit; it is not also added as a
separate neutral measurement. Its actual scan mask remains 3 with beam+ECAL,
and `location_scan_resolved_ecal_sum_applied=1` identifies the summed observation
even for `kind=0`. The null's prior center/posterior loss/variance stay NaN.
Missing/failed measurements retain the existing per-point requested-setup
fallback rules. A 111-only null remains invalid rather than inventing a 110 fit;
with 110 also requested it may inherit 110, but is not a same-observation null
for the separate C/N 111 hypothesis.

No new steering is required. Previously generated tuples are unchanged: in the
old runtime, a resolved 110 null used only C and its sum flag was 0 while the
candidates used C+N. Do not treat that old NLL difference as a same-observation
likelihood ratio. Rerun only breakpoint tuples to obtain corrected null scores;
REC/sim and non-null fit results do not need regeneration for this correction.
Comparing the same observation does not require equal fitted-parameter counts,
but an NLL-gain threshold must still be calibrated for the loss boundary and
location search; it is not automatically a chi-square significance or eBrem
probability. No online no/light-eBrem decision is added here.

### Retired ranked selector

`IntervalSelectionMode="HitScan"`, `HitScanMinNllGain` and
`BP_HIT_SCAN_MIN_NLL_GAIN` were removed. Use `HitScanAll` with
`LocationScanSetups=[]` and `TruthOverride=False` for reconstructed-location
studies. It retains the 5D no-breakpoint hypothesis and complete candidate IP
states/covariances in `location_scan_*`. It performs no online ranking,
post-selection refit or selected-track publication. Analysis must explicitly
choose whether to compare the null with the reconstructed candidates.
The obsolete `hit_scan_*` fields are no longer written. Existing ROOT files
remain readable with their original schemas; regenerate frozen cards that
set the removed property. The retained Truth and Manual output families and
the Truth-plus-LocationScanSetups workflow are unchanged. In particular,
removing the ranked selector does not decouple those additional scans from
the initial Truth-match requirement.

For all available Higgs REC events (current inventory249 files x200), without rerunning sim/rec:

```bash
./subbreakpointhiggsscanjobs.sh
./subbreakpointhiggsscanjobs.sh submit-prepared
```

The first command only prepares frozen cards. Input defaults to
`higgs_full_20261030`, output to `higgs_location_scan_truth_20261104`, group to `cms`
(override `SUBMIT_GROUP`). It reads all200 events from every available input
in IDs1..250, skipping absent file123:249 jobs and49,800 input events. The
new scan runtime must be installed first. This replaces the removed ROOT output
campaign of200 files x first50 events; its old cards/logs remain unchanged.
New cards now use **Truth + LocationScanSetups=[]**, preserving all enabled
truth-location endpoint families without additional location scans. Set
BP_LOCATION_SCAN_SETUPS=0,100,110 to opt into those scans.111 is OFF; explicitly enable its neutral switch and include
111 in the scan list to add that scan. No neutral
measurement is fitted separately by default, but collected neutral energy is
still used by resolved ElectronPhoton110. Truth locations remain passive
reference fits in each tuple, never truth energy overrides.
SigmaLogLoss=0.001 and prior-center upper bound 1 are unchanged; truth loss
override, diffuse and backward filters are OFF. Per-point fits and truth-location
references share each flat tuple. External rec files are retained. Missing
input files are skipped, so check the reported eligible-job count before submit.

Scanning is opt-in and expensive. Neighboring sites can be indistinguishable,
end losses can be underconstrained, and one breakpoint can approximate several
physical emissions. Tune detection thresholds on independent no-loss controls;
successful execution is not location-efficiency or pT-recovery validation.

Truth follows reconstructed-hit associations and exact embedded G4 provenance.
`TruthBHLossEventData::matchBreakpoints` resolves each emission's owner and its
accepted hit. Both halves of a sensitive traversal belong to that same hit;
audited barrel support/cooling follows its physical sensor assembly, never
nearest radius. Shared structures and unresolved/missing/ambiguous hits are
recorded but cannot select a breakpoint. Unknown passive layouts fail closed.
Explicit effective barrel rules map the IP beam pipe to VXD layer 0 and the
TPC inner wall to row 0 when that subsequent target has a usable exact track
association. They preserve actual emission position/material path and record
`truth_ebrem_effective_owner_rule` (1/2; 0 otherwise). Missing target layers
are not replaced by another hit. These relocate a pre-layer physical loss to
the existing owner-hit loss map; they are not a validated geometry equivalence.
See [truth-layer-ownership.md](docs/truth-layer-ownership.md) for the contract.
The selected index i means a loss at hit[i], before outward propagation to
hit[i+1]; inward propagation reaches hit[i] before applying inverse loss and
updating measurement i. The outermost hit has no supported outward interval.
Several eligible emissions at the same hit are summed. Select the maximum
positive sum without an additional loss threshold; other losses are not fitted.
Physical hook-to-hook material integrals are unchanged and remain separate.
The ordinary fit receives only the indices: its MeanLogLoss/SigmaLogLoss prior
is NOT replaced by truth. TruthOverride must separately be enabled to set loss
prior centers in the additional pair. All Geant4 metadata remain diagnostic apart
from this explicit location selection and the optional loss override.

Truth with no eligible eBrem selects an empty list and runs the ordinary 5D
reference, with copied extra outputs. This is separately labelled from no
recorded eBrem. Invalid truth fails the affected track
with interval-selection status/error; it never means a guessed empty list.
A nonempty BreakpointIntervals list is rejected outside Manual mode, so it
cannot silently be ignored. Dedicated-card control: BP_INTERVAL_SELECTION_MODE.
The card loads truth collections for Truth selection even if TruthOverride=False.
Previously prepared cards predate this control/default change: regenerate them
in a new output directory. Explicit fixed-list comparisons must now set Manual;
do not patch a checksum-protected prepared card in place.

At most one interval is supported by the ordinary and truth-prior fits.
Negative or duplicate entries fail initialization;
out-of-range entries fail the affected track. This ordering targets outward,
noncurling barrel tracks.

```text
b = log(p_before / p_after)
fractional loss = 1 - exp(-b)
kappa_after = exp(b) * kappa_before
```

Loss is collapsed at the upstream surface. Outward: update upstream hit,
apply loss, propagate, update downstream hit. Backward: propagate to upstream
surface, apply inverse loss, then update its hit. It is not a fitted emission
position inside the interval. No BH mixture is used.

### Persistent6D (compiled/card default)

Before birth the filter is 5D. At the configured upstream hit it introduces
one independent b prior. The full 6D mean/covariance then stays live at EVERY
downstream prediction and native KalTest update, with b applied only once.
The joint RTS recursion crosses the rectangular 6D-to-5D birth boundary.

```text
ordinary transport: J6 = diag(F_track,1), Q6 = diag(Q_track,0)
measurement: H6 = [H_track,0]
```

The zero H_b does not prevent measurement updates of b through track/b cross
covariance. The sixth coordinate is never native KalTest t0. All physical
transport and measurement updates use native interfaces. The parallel
backward continuation uses the established local-joint inward loss treatment
on the common forward endpoint's 5D marginal, not a new persistent inward
six-dimensional implementation.

### TruthOverride

The default diagnostic chain is Truth interval selection + Persistent6D +
TruthOverride=True. The effective interval list is shared by both pairs:

```text
select intervals for this track
  -> ordinary RTS/backward: fit losses using MeanLogLoss/SigmaLogLoss priors
  -> extra RTS/backward: use matched Geant4 b as the prior center, SAME SigmaLogLoss
```

Both pairs use the same fitting code and SigmaLogLoss
controls. Truth changes only the prior center of each selected b; later hits
can update b and its variance. Track covariance, native material/MS and
measurement updates remain active. Manual
selection shares its supplied list in exactly the same way. TruthOverride does
not discover additional intervals. With an empty effective list the extra pair
is copied (result status1), even though the switch is on. With a nonempty list,
successful oracle results have status2. Auto remains an initialization error.

```python
fit.IntervalSelectionMode = "Truth"  # select locations for this track
fit.LossStateMode = "Persistent6D"   # ordinary pair fits the loss
fit.TruthOverride = True           # additional oracle pair; compiled/card default True
fit.BreakpointIntervals = []  # Manual-only; Truth builds the effective list
# Three RTS endpoints; their backward partners require separate run switches.
# With FreeLossFit=False its RTS output copies ordinary RTS.
```

The additional prior centers come from embedded event truth:
reconstructed hit -> MCRecoTrackerAssociation -> SimTrackerHit -> exact
Geant4 step/fraction hook. All ordered hits require unambiguous monotonic
hooks on one primary electron. TruthMaxEndpointDistance validates associated
positions, never chooses a nearest hit.

For each eligible layer-owned breakpoint, sum the recorded momentum losses
of its process-subtype 3 steps. Use the pre-step momentum of the earliest such
emission: `z=1-sum(delta_p_ebrem)/p_before_first_emission`, `b=-log(z)`.
Other process types are excluded, but the recorded pre/post momentum change
of an eBrem step can include continuous loss in that same step. Invalid sums
are marked ineligible, not clipped. No hook-interpolated momentum is reused
as the denominator after changing ownership.
Only MeanLogLoss is replaced per interval for the extra pair. SigmaLogLoss is
identical in both pairs, and the extra fitted b need not equal truth. A Manual
interval with no eBrem gets prior center b=0, not a permanently fixed zero loss.
The fitter accepts generic per-interval prior centers; it has no separate
TruthOverride loss-state mode or truth-specific update. Native material, MS,
ionization steering, seeds and upstream loss placement remain unchanged.

The card conditionally loads the six tracker association/SimTrackerHit sets,
GsfG4MaterialSteps and GsfSimTrackerHitG4StepLinks. It uses no side CSV/ROOT
helper or GSF execution. The module reuses TruthBHLossEventData's event reader
and adds its breakpoint ownership method inside RecBreakpoint. The identification
tupliser uses that same method for all candidate labels. Legacy GSF callers
still use matchTrack; that workflow is not migrated.
Invalid truth fails
only the additional oracle pair; the ordinary outputs remain available.
truth_override_status 0 means off/empty, 1 valid input, -1 invalid
event input, -2 invalid track match, -3 out-of-range interval. There is no
ordinary-loss fallback on truth failure. An input loading failure can occur before tuple output.

With `TruthOverride=False`, the additional pair copies the already computed
ordinary pair (including covariances, hits and chi2); it does not rerun a fit.
Truth interval selection can still read material truth. An empty effective
interval list also copies the ordinary pair.
With True and nonempty intervals, a separate call to the same fitter generates
both truth-centered endpoints with the same loss-state mode, prior sigma, seed
scales, hit selection and material settings. Both pairs are one-pass fits.
No truth-centered state
feeds back into the ordinary pair. The old public `LossStateMode="TruthOverride"` fails clearly:
keep `LossStateMode="Persistent6D"` and set the independent `TruthOverride` bool.
The old internal fixed-loss path has also been removed.
Dedicated-card environment control: `BP_TRUTH_OVERRIDE=1` (default 1).
Set BP_TRUTH_OVERRIDE=0 to copy ordinary results into the extra pair instead.
Already prepared cards preserve their old values/default expressions; regenerate
them in a new output directory to adopt the new default.

`truth_override_result_status` and the input-row-aligned EDM
`BreakpointTruthOverrideStatus` distinguish: 0 absent/not attempted, 1 copied,
2 oracle success, -1/-2/-3 truth input/match/interval failure, -4 oracle fit failure.
Here status2 now means a truth-centered adjustable-prior fit. Historical tuples
without truth_override_loss_treatment retain their old fixed-b meaning; do not
mix them with new results or describe old resolution/chi2 plots as this method.
Index maps are `BreakpointTruthOverrideRTSIndex` and
`BreakpointTruthOverrideBackwardIndex`; missing outputs map to -1. Check this
result status rather than assuming that a truth-named branch used truth.
Flat branches `truth_override_rts_pt`, `truth_override_backward_pt`,
`truth_override_{forward,backward,smoothed}_chi2` and their `_local_chi2` vectors
save the extra pair's results. The smoothed score also has status/error fields.
New metadata: truth_override_loss_treatment="PriorCenter" and
truth_override_prior_sigma_log_loss record the definition and shared prior sigma.
truth_override_{rts,backward}_fitted_log_loss and corresponding
_fitted_log_loss_variance vectors save the updated b posterior; they align with
breakpoint_interval (including copied results). truth_override_log_loss remains
the matched truth input, NOT the fitted output. Invalid extra results have empty
posterior vectors. The treatment/sigma fields describe
configuration; the result status still distinguishes active, copied and failed.
`truth_override_{rts,backward}_ip_parameters` hold `(D0,phi,omega,Z0,tanLambda)`
at the origin; `_ip_covariance` copies all 21 packed EDM covariance elements.
The first 15 describe the fitted five-parameter helix; the trailing time
row/column is carried from EDM and is not a fitted loss coordinate.
Failed extra results have NaN scalar results and empty vectors, not copies.
An ordinary-pair failure currently leaves the extra pair unattempted (status 0).

Truth vectors retain interval, retained_fraction, log_loss, momentum_before,
ebrem_loss, tx0, first_step/last_step and start_fraction/end_fraction under the
truth_override_ prefix; scalar error, G4 track ID and max endpoint distance are
also saved. Truth t/X0 is passive. Manual with an empty list needs no loss truth;
Truth selection needs it to determine whether the effective list is empty.

## One-pass fits and seeds

Each pair runs one forward filter, one RTS smoother and one
optional backward refilter. There is no repeated relinearization loop.
Persistent6D supports at most one interval.
Empty intervals use the ordinary 5D reference. No new fitted-loss positivity
constraint is imposed.

RTS starts at the final forward updated state/covariance and uses buffered
forward transitions. It neither restarts a filter nor consumes the backward
refilter. BackwardSeedScale does not affect RTS. The backward refilter copies
the forward endpoint and scales its full covariance once; it still reuses
forward evidence and is not an independent Bayesian smoother.
backward_seed_forward_chi2 records that pair's forward bookkeeping.

MaxFitIterations and RelinearizationTolerance have been removed.
BP_MAX_ITERATIONS and BP_ITERATION_TOLERANCE are rejected by the maintained
card and batch preparation, not silently ignored. Old prepared cards assigning
the removed Gaudi properties must be regenerated; existing tuples are unchanged.
Iteration-only flat fields are removed: one_pass_pt, fit_iterations,
iteration_*, backward_fit_iterations, backward_iteration_* and
truth_override_{rts,backward}_fit_iterations. The original four endpoints, fitted loss means
and variances, per-hit states, and all three per-hit chi2 lists/totals remain.
The original iteration contract is preserved in
agents_record/2026-09-10-breakpoint-readme-before-iteration-removal.md.

FirstMiddleLast selects first/middle/last usable 2D hits (N//2 middle).
FirstThree restores the older prefit. SeedScale uniformly scales native loose
FullLDCTracking-style variances. The seed uses hit positions as a starting
estimate; do not interpret its fitted covariance as independent data.
VerifyKFReference evaluates BOTH native no-breakpoint references; empty-list
pT must match within 1e-4 relatively for RTS and for backward when
BackwardSeedScale=1. The native backward reference remains unscaled: at other
scales its pT is saved as a comparison, without imposing an equality gate.
Stored CompleteTracks can differ because pattern recognition, merging,
retries and steering are not rerun here.

## Three default-on chi2 lists

All vectors are indexed in outward hit order, length hit_count:

| Flat vector | Definition |
|---|---|
| forward_local_chi2 | Native forward update increments; local_chi2 is its retained alias |
| backward_local_chi2 | Native inward update increments; last hit is 0 because it is a copied seed, not another update |
| smoothed_local_chi2 | Final RTS complete quadratic objective assigned to each hit |

The smoothed score uses the SAME last-pass affine model as the KF/RTS:
measurement penalties use original V and measurement derivatives at the
filter's reference states. Incoming process penalties use the stored Q,
including the independent loss birth prior once. The initial seed penalty is
added once at hit 0. No extra b penalty is added after it was included at birth.
It is a complete quadratic objective, not a calibrated probability or a
normalized likelihood for comparing models with different covariances.

Components are persisted as smoothed_measurement_chi2, smoothed_process_chi2
and scalar smoothed_seed_chi2. smoothed_native_measurement_chi2 separately
evaluates the nonlinear native measurement at the final smoothed mean, to
expose differences from the affine objective. It is hit-only and does not
replace the complete score.

This complete-score breakdown is always written for ordinary, free-loss and
truth-override RTS results, with no prefix, `free_loss_` and
`truth_override_`, respectively. No card switch is needed. Each prefix has
`smoothed_measurement_chi2`, `smoothed_process_chi2` and
`smoothed_native_measurement_chi2` vectors in outward hit order, plus scalar
`smoothed_seed_chi2`. For a valid score:

```text
smoothed_local_chi2[i] = smoothed_measurement_chi2[i]
                      + smoothed_process_chi2[i]
                      + (i == 0 ? smoothed_seed_chi2 : 0)
smoothed_chi2 = sum(smoothed_local_chi2)
```

The native measurement vector is not added to that sum. Disabled extra fits
copy the ordinary breakdown along with their ordinary endpoints. Absent/failed
extra fits and an input-KF fallback have empty breakdown vectors and a NaN seed
term; the existing status/error fields distinguish these cases. A failed score
evaluation can retain partial diagnostics: only use the complete decomposition
when `smoothed_chi2_status == 1`. These are RTS contributions, not a new
decomposition of the backward innovation score or of stored CompleteTracks.
Older tuples lack the two extra-prefix breakdowns and require refitting to
obtain them.

For an RTS transition, let d=x_smoothed_target-x_predicted_target and
u=P_predicted_target^-1*d. The conditional mean of its process deviation is
w=Q*u; its penalty is u^T Q u. This avoids inverting singular scattering Q or
injecting fictitious noise into a deterministic/static b. It also handles the
rectangular birth boundary. The score is evaluated at RTS means, not arbitrary
candidate states where this conditional identity would not hold.

Totals forward_chi2 (alias filter_chi2), backward_chi2 and smoothed_chi2 equal
their corresponding vector sums. smoothed_chi2_status is 1 valid, 0 not
evaluated, -1 evaluation failed; an error string accompanies failure.
Diagnostics do not alter the fitted state: a score failure retains endpoints
but marks total smoothed chi2 NaN. The RTS EDM track carries smoothed_chi2;
the backward EDM track carries backward_chi2. Their retained NDF bookkeeping
is total forward measurement dimensions minus five, not a calibrated
degrees-of-freedom prescription for fitted losses and priors.

Do not add the forward and backward totals: their evidence overlaps.
For a consistent exact linear-Gaussian model, the complete RTS objective
equals the innovation quadratic sum. Native nonlinear post-update residual
evaluation and numerical approximations can produce differences in this
extended KF; the separate terms make those differences auditable.

## Properties

`BP_FSR_LOSS=1` is the default in the maintained card and batch helper. It
sets the compiled Gaudi property `ExperimentalBeamSpotFsrLoss`. It adds separate
110/111 electron + FSR-photon output families; ordinary control endpoints remain
separate. 000/100 keep FSR undetermined. Set the variable to `0` to disable.
The same switch now also writes the independent `bp110_fsr_only_*` H_F fit for
every processed track: genuine 5D trajectory plus floating FSR, with no material
interval, before truth matching. It shares H0's configured ECAL observation and
does not replace any existing endpoint or choose a hypothesis automatically.
See [floating FSR: equations, outputs and limits](docs/beamspot-fsr-loss.md).


Optional normalized-likelihood free-loss fitting is now implemented in this
package, not in an external prototype. Set `FreeLossFit=True` to add a separate
FreeLoss RTS result with the shared Gaussian fitter at the optimized prior center. The ordinary
RTS result and its tuple fields are never replaced. The
compiled, standalone and batch default is true. Set `BP_FREE_LOSS_FIT=0` and
`BP_LOCATION_SCAN_SETUPS=''` to disable it and its dependent scans for newly prepared jobs.
Previously prepared cards are not changed. This is an implementation promotion, not a
claim of physics validation. See [Free-loss fitting](docs/free-loss-fit.md)
for the model, code organization, output contract and limitations.

For each prior-center trial, Minuit calls `evaluateFitLikelihood` on the shared
fit: `quadratic + log det S_all + M log(2*pi)`. Without terminal charged ECAL,
`quadratic` comes directly from the complete RTS measurement + process + seed
score. With charged ECAL, it uses the captured-model marginal quadratic
(including any neutral measurement) plus the terminal charged innovation
quadratic. The beam factor is counted once in either path. These are equivalent
factorizations for the same fixed affine Gaussian model. `S_all` is the joint
measurement covariance, not the smoothed state covariance. No reference-trajectory
iteration is introduced. See [the exact objective](docs/smoothed-objective.md).
`ChargedEcalMeasurement` (compiled/card default **true**;
`BP_CHARGED_ECAL_MEASUREMENT=1`) is an experimental measurement for both
ordinary and free-loss fits. With exactly one charged PFO from the selected input
linked to the input track, it selects its hit-supported ECAL shower(s).

`EcalConstraintInput` is the shared source selector for charged and neutral
observations (compiled/card default **PreReclustering**):

| Value | PFOs | Linked ECAL clusters |
|---|---|---|
| PreReclustering | CyberPFOPreReclustering | EcalClusterPreReclustering |
| FinalPFO | CyberPFOPID | EcalCluster |

The default uses the actual saved pre-PFO track/cluster links, without geometric
or constituent-hit rematching. The neutral collector takes trackless, zero-charge,
hit-supported ECAL clusters from the same PFO source, still within the input KF
ECAL-reference theta/phi window. No PID requirement, HCAL addition, synthetic
neutral, energy-error change or KF/objective modification is introduced.
Missing pre-PFO collections are an error; no silent final-PFO fallback is allowed.
An existing collection with no eligible cluster retains the existing earlier-stage
fallback behavior. Passive neutral collection uses this selector even when its
fit constraint is off.

`ChargedEcalInputClusters` remains an optional energy-source override; its new
compiled/card default is the empty string, meaning the linked ECAL collection
selected above. To reproduce the previous maintained merged-source campaign,
set `EcalConstraintInput="FinalPFO"` and `ChargedEcalInputClusters="TrkMergedECAL"`.
For an explicit alternate snapshot, every linked charged-cluster hit identity (cell ID
and copied 3D position, not calibrated energy or new collection index) must
belong to exactly one input cluster. The source may contain additional hits
absent from the final cached hit list. No match or multiple matches leave the
constraint unavailable/ambiguous; there is no nearest-cluster fallback, whole-
event energy sum, truth matching, or new track-link output. Deduplicate selected
source clusters before adding energy/errors. This selection does not relabel
the independent neutral clusters in `TrkMergedECAL` as charged.

`ChargedEcalEnergyMode` is a sub-option under that same constraint:

| Value | Predicted scalar energy at ECAL |
|---|---|
| `ElectronOnly` | Charged energy measures only the electron: `p = sqrt(1+tanl^2)/abs(kappa)`, with or without a neutral |
| `ElectronPhoton` (compiled/card/batch default) | With one breakpoint: `p*exp(b)`; use charged energy alone without a neutral, charged+neutral total when collected |

The routing is automatic and shared by ordinary and free-loss RTS, including
HitScanAll:

| Track situation | Charged stage110 | Neutral stage111 (when enabled) |
|---|---|---|
| No selected breakpoint | Charged energy measures electron only | Copy preceding accepted stage |
| One breakpoint, no collected neutral | Charged energy measures electron only or electron+photon, according to ChargedEcalEnergyMode | Copy preceding accepted stage |
| One breakpoint, collected neutral, ElectronOnly | Charged energy measures electron only | Charged electron and neutral photon measured separately |
| One breakpoint, collected neutral, ElectronPhoton | Charged+neutral total measures electron+photon total | Charged electron and neutral photon measured separately |

ElectronPhoton resolved110 uses one terminal ECAL measurement:
```text
measured energy = charged energy + collected neutral energy
measurement sigma = hypot(charged sigma, collected neutral sigma)
predicted energy = p_track_at_ECAL * exp(b)
```
The neutral energy comes from the existing passive collection, so this also
works with NeutralEcalMeasurement=False. Sum requires a valid charged observation,
collected neutral energy and one breakpoint; no artificial loss coordinate is
introduced for an unbroken track. No extra neutral update or component likelihood
is added to110. 000/100 remain ECAL-free.

When enabled,111 attempts the separate observations from the original seed/prior,
not the Sum110 posterior. Ordinary111 uses the early neutral update; free-loss111
uses the existing ExperimentalDelayedNeutral choice. A failed111 can retain
Sum110 as an explicitly flagged fallback, not a selectable111 sum workflow.
Missing charged observations retain the preceding stage at110;111 may still
use an available neutral. Existing missing/failed fit routing is unchanged.

The sum uses the existing six coordinates and native KF update, with
H[2]=-E/kappa, H[4]=E*tanl/(1+tanl^2), H[5]=E; other entries are zero.
Electron-only uses the same first two derivatives and H[5]=0. Full covariance,
including track/loss cross-covariance, enters the update. Each measurement is
included once in its ordinary/free-loss likelihood. No new output family,
reference iteration, containment correction or photon-detection claim.

ElectronPhoton requires ElossOn=False: its single-loss sum model assumes no
other energy change before ECAL. ElectronOnly does not acquire this restriction
merely because a neutral was collected, and is never overridden to use the sum.
Quadrature assumes independent charged/neutral measurement errors and does not
establish an inclusive performance improvement.

The former ResolvedEcalEnergyMode property and BP_RESOLVED_ECAL_ENERGY_MODE
environment control are removed. Remove old assignments/environment exports
and regenerate prepared cards; stale environment requests are rejected instead
of silently ignored. The obsolete requested-mode tuple scalar
resolved_ecal_energy_mode is also removed. Historical tuples are unchanged.

Actual treatment remains recorded as <family>rts_resolved_ecal_sum_applied and
location_scan_resolved_ecal_sum_applied. Sum110 with beam has mask3, not7:
there is one terminal total-energy observation, not a separate neutral update.
Use the flag with mask/dimensions to distinguish Sum from charged-only fallback.
Raw charged/neutral energies and errors remain separately saved.
charged_ecal_effective_energy_mode reports the actual routed110 model;
111 uses its separate measurements regardless. Historical111Sum and optional
Sum110 files remain identifiable through the actual applied flags. Do not
compare NLL values for different observation models as equal-dimensional tests.

Example steering for the charged/neutral constraints:

```python
fit.ChargedEcalMeasurement = True
fit.EcalConstraintInput = "PreReclustering"
fit.ChargedEcalInputClusters = ""
fit.ChargedEcalEnergyMode = "ElectronPhoton"  # or "ElectronOnly", resolved or unresolved
fit.NeutralEcalMeasurement = True  # applied only with a collected neutral and a breakpoint
fit.ElossOn = False
```

The maintained card loads the selected pre-PFO graph even for passive neutral
collection. An alternate charged energy collection is added only when the charged
constraint is enabled. The input controls and `BP_CHARGED_ECAL_ENERGY_MODE`
are frozen into prepared batch jobs. For example,
`BP_CHARGED_ECAL_MEASUREMENT=1 BP_ECAL_CONSTRAINT_INPUT=PreReclustering
BP_CHARGED_ECAL_ENERGY_MODE=ElectronPhoton BP_NEUTRAL_ECAL_MEASUREMENT=1`.
Old cards that omit the selector now inherit the new compiled pre-PFO default:
reprepare them with explicit FinalPFO for legacy inputs, or with the new card
for regenerated rec files. Do not silently edit frozen cards. Native
propagation takes the outer tracker state to the ECAL face; the propagated
state, transport Jacobian and process noise come together from the same
`TKalDetCradle::Transport` machinery used by tracker-hit propagation. These are
lifted to six dimensions when a breakpoint exists, retaining b and all its
correlations; unbroken tracks retain the native five dimensions. No finite-difference Jacobian or covariance-subtraction
estimate of process noise is used. The scalar energy measurement updates that
ECAL-face state. RTS first traverses this ECAL-to-last-tracker edge, then the
ordinary tracker edges inward. For a successful ON fit, the updated ECAL-face
state is also the published `charged_ecal_ordinary_rts_calo_*` /
`bp110_ebrem_only_rts_calo_*` state. No cluster position enters the
measurement. Each free-loss trial scores the tracker likelihood plus the
conditional ECAL-energy likelihood.
The provisional per-cluster error is
`a*sqrt(E/GeV) GeV + c*E`, with independent variances summed (`a=0.011`,
`c=0.004` by default). The energy derivative at ECAL is analytic in curvature
and tan(lambda), plus b in sum mode; the last-tracker-to-ECAL transport uses native double-precision
state, Jacobian and process noise at the same surface pivot. Verbose output dumps
the source/predicted/filtered six-dimensional states and covariances and the
ECAL edge F/Q for closure checks. This is not yet a calibrated calorimeter
measurement. CyberPFA may have used the input track
momentum to construct the charged shower, so the observation may not be
independent of the tracker fit. The flat tuple records
`free_loss_charged_ecal_measurement_status` (0 off, 1 no usable cluster,
2 selected for the fit, 3 ambiguous charged PFO/source match, -1 selection error), measured energy/error, predicted energy,
innovation variance and chi2. Original `free_loss_rts_*` and `rts_*` endpoints
remain unconstrained for every switch combination. Only the neutral update
requires a selected breakpoint; unavailable/failed additions preserve the preceding
accepted constraints with an explicit status. The legacy `free_loss_charged_ecal_*` selection
fields remain the shared charged observation (status 2 means selected, not success).
`charged_ecal_input_clusters`, `charged_ecal_energy_mode`,
`charged_ecal_source_cluster_indices` and `charged_ecal_selection_error`
record the source and interpretation of that observation.
`ecal_constraint_input`, `ecal_constraint_input_pfos`, and
`ecal_constraint_input_clusters` record the common selector and resolved PFO/ECAL
names; the charged override, when present, is separately recorded by
`charged_ecal_input_clusters`. Pre-PFO cluster indices refer to the rec snapshot,
not to the unchanged final-PFO diagnostic tree. The main tree still saves all
selected neutral energies and errors directly.

Steering (ordinary and free-loss share these inputs):

```python
fit.EcalConstraintInput = "PreReclustering"  # default; alternative: "FinalPFO"
fit.ChargedEcalInputClusters = ""           # direct linked ECAL energy
```

The batch helper freezes `BP_ECAL_CONSTRAINT_INPUT` (default PreReclustering)
and `BP_CHARGED_ECAL_INPUT_CLUSTERS` into the generated card. New manifests
requesting PreReclustering require the pre-PFO/cluster/hit collections during
rec verification, before deleting their owned calodigi input. Existing manifests
without this new control retain their previous rec-validation contract.
No submission-script stage/path/group setting is changed. Deployment requires
both the PFA snapshot exporter and this breakpoint consumer; old rec files need
rec regeneration, or explicit FinalPFO selection. Neither update is installed
by a build alone.
Ordinary and free-loss likelihoods use the same score routine, including neutral
in the captured tracker model and the charged conditional likelihood once.

### Shared beam-spot KF measurement

`BeamSpotConstraint=false` (card/environment `BP_BEAM_SPOT_CONSTRAINT=0`) is
independent of the charged/neutral switches and `FreeLossFit`. It enables the
beam-only ordinary/free-loss families, including tracks without a breakpoint.
The old beam-guided optimizer, output collections, branches and backward
switch are removed. Regenerate prepared cards; retired environment names fail
explicitly rather than silently selecting another behavior.

The loose three-hit prefit is expressed at `(BeamSpotX, BeamSpotY, 0)`.
This is an explicit first measurement site: measured `drho=0`,
`H=(1,0,0,0,0)`. Native `TVKalSite::Filter()` updates all five seed coordinates
and their covariance there. The native IP vacuum layer supplies the navigation
anchor, not an additional measurement. Native `AddAndFilter()` then propagates
to the first tracker hit through the configured detector material and updates
that hit exactly once. Its native `F` and `Q` are retained; `MSOn` and `ElossOn`
control material effects as for tracker-to-tracker transport.
RTS returns through that boundary transition to the beam site. The published
IP state/covariance come from the smoothed beam state; only a coordinate
repivot to the origin is needed for an offset beam mean. Do not propagate
again from the innermost hit and count boundary material twice. There is no z hit.
The scalar beam variance is
`cos(phi0_beam)^2*sigmaX^2 + sin(phi0_beam)^2*sigmaY^2`, frozen at the seed.
No external beam score is appended after RTS.

Likelihood accounting uses
`p(beam,hits,ECAL) = p(beam|original seed) * p(hits,ECAL|beam)`.
The complete RTS breakdown uses the original beam seed penalty, the beam
measurement residual (in the first hit's measurement contribution), and the
beam-to-hit process penalty (in the first hit's process contribution).
The transported beam-conditioned covariance at hit 0 is used for the conditional
Gaussian model. Its normalization is combined with the initial beam innovation
variance, not another smoothed covariance or a repeated beam update.
Beam-only output state covariances therefore include this measurement.
The beam width is projected once using the seed direction, not an iterated
vertex fit. Affine and nonlinear drho fields now coincide at the beam pivot.
Boundary process chi2 and covariance closure are saved; verbose output contains
the native source/predicted/filtered states, `F` and `Q`.

| Property | Compiled default | Meaning |
|---|---|---|
| InputTracks | CompleteTracks | Input hit-list tracks |
| OutputTracks | BreakpointTracksRTS | RTS collection |
| OutputTracksBackwardFilter | BreakpointTracksBackwardFilter | Optional inward-filter collection; empty when disabled |
| OutputTracksFreeLossRTS | BreakpointTracksFreeLossRTS | Optimized RTS, or exact ordinary RTS copy |
| OutputTracksFreeLossBackwardFilter | BreakpointTracksFreeLossBackwardFilter | Optional optimized backward filter; empty when disabled |
| OutputTracksTruthOverrideRTS | BreakpointTracksTruthOverrideRTS | Oracle RTS or ordinary RTS copy |
| OutputTracksTruthOverrideBackwardFilter | BreakpointTracksTruthOverrideBackwardFilter | Optional oracle backward; empty when disabled |
| OrdinaryBackwardFilter | false | Run the ordinary inward refilter; otherwise leave its output absent |
| FreeLossBackwardFilter | false | Run the accepted free-loss backward refit; optimization trials never run backward |
| TruthOverrideBackwardFilter | false | Run the truth-prior backward refit when TruthOverride applies |
| OutputTracksDiffuseAugmentedRTS | BreakpointTracksDiffuseAugmentedRTS | Exact-diffuse augmented RTS or ordinary copy; input KF fallback on failure |
| TruthOverride | true | Extra pair uses truth b prior centers with SAME SigmaLogLoss/mode; otherwise copy ordinary pair |
| IntervalSelectionMode | Truth | Truth, Manual, scan-only HitScanAll, or reserved/unimplemented Auto |
| LocationScanSetups | [110] | Card/batch override: [] (scan off). Additional scans alongside retained Truth endpoints: unique0/100/110/111, enabled approaches only; requires Truth and FreeLossFit; explicit [] disables; BP_LOCATION_SCAN_SETUPS |
| BreakpointIntervals | [] | Manual-only radius-ordered hit intervals; must be empty outside Manual |
| MeanLogLoss | 0 | Finite in [0,5]: ordinary Gaussian prior center; truth-prior pair uses matched truth centers instead |
| SigmaLogLoss | 0.001 | Positive finite Gaussian-prior sigma shared by ordinary, free-loss and truth-prior fits; retained in every optimizer trial and final refit |
| LossStateMode | Persistent6D | Compatibility property for prepared cards; only Persistent6D is accepted. TruthOverride is a separate bool |
| DiffuseAugmentedRTS | true | Independent one-interval, flat-prior 6D KF/RTS fit; ignores SigmaLogLoss |
| NeutralLossThetaWindowMrad, NeutralLossPhiWindowMrad | Compiled: 10, 200; maintained card/batch: 25, 200 | Positive angular half-windows [mrad] about input `AtCalorimeter` direction for reconstructed neutral-cluster selection; card/batch theta total width is 50 mrad |
| NeutralLossStochasticError, NeutralLossConstantError | 0.011, 0.004 | Provisional per-cluster `sigma_E = a sqrt(E/GeV) GeV + c E`; selected cluster variances add independently |
| FreeLossFit | true | Normalized-likelihood optimization of the Gaussian loss-prior center for one Persistent6D interval; input KF fallback on failure/unsupported interval |
| ChargedEcalMeasurement | true | Two cumulative charged-stage RTS families; ChargedEcalEnergyMode chooses electron-only or total-energy treatment |
| EcalConstraintInput | PreReclustering | Common charged/neutral PFO source: PreReclustering or FinalPFO; BP_ECAL_CONSTRAINT_INPUT |
| ChargedEcalInputClusters | empty | Use selected PFO-linked ECAL collection; optional alternate collection uses hit matching; BP_CHARGED_ECAL_INPUT_CLUSTERS |
| ChargedEcalEnergyMode | ElectronPhoton | 110: ElectronOnly always charged-only; ElectronPhoton uses charged energy without a neutral, charged+neutral total when collected; no breakpoint uses electron-only;111 stays separate; BP_CHARGED_ECAL_ENERGY_MODE |
| NeutralEcalMeasurement | false | Two cumulative neutral-stage RTS families; inherit enabled beam/charged, add a post-loss scalar KF update retaining track/loss correlations |
| ExperimentalDelayedNeutral | false | Branch experiment: delay neutral free-loss RTS measurement until after initial smoothing; BP_EXPERIMENTAL_DELAYED_NEUTRAL; ordinary and other families unchanged |
| ChargedEcalStochasticError, ChargedEcalConstantError | 0.011, 0.004 | Provisional positive per-cluster sigma_E coefficients; `BP_CHARGED_ECAL_STOCHASTIC` and `BP_CHARGED_ECAL_CONSTANT` |
| RunBothCalo | false | Same-file ECAL-only control for the HCAL-enabled primary, sharing tracker/beam fits; requires scans off; `BP_RUN_BOTH_CALO` |
| IncludeHcalEnergy | false | `BP_INCLUDE_HCAL=1` adds associated pre-HCAL to the calorimeter observations |
| HcalEnergyScale | 4.0 | Multiply pre-HCAL cluster energies once; `BP_HCAL_SCALE` |
| HcalStochasticError, HcalConstantError | 0.30, 0.07 | Per-cluster sigma in GeV = `0.30 sqrt(E_H/GeV) GeV + 0.07 E_H`, with calibrated E_H; `BP_HCAL_STOCHASTIC`, `BP_HCAL_CONSTANT` |
| BeamSpotConstraint | true | Two separate beam-only ordinary/free-loss RTS families, using an initial transverse beam measurement and usable without a breakpoint |
| BeamSpotX, BeamSpotY | 0 mm, 0 mm | Transverse beam mean for the initial scalar KF measurement |
| BeamSpotSigmaX, BeamSpotSigmaY | 0.0145 mm, 0.000036 mm | Positive beam widths; projected into local drho for one Gaussian likelihood term |
| FreeLossMaxLogLoss | 1 | Upper bound on the optimized prior center, finite in (0,5]; lower bound zero. Does not truncate the Gaussian or bound the fitted posterior loss |
| FreeLossMaxCallsPerStart | 180 | Positive maximum Minuit function calls per start; does not include the coarse/local scans |
| FreeLossTolerance | 0.001 | Positive finite MIGRAD tolerance |
| SeedScale | 1 | Positive finite scale of five loose seed variances |
| BackwardSeedScale | 100 | Positive finite scale of the full copied first-forward endpoint covariance; mean and RTS unchanged |
| SeedHitSelection | FirstMiddleLast | FirstMiddleLast or FirstThree |
| MaxChi2PerHit | 1e100 | Positive finite native update acceptance limit |
| MSOn | true | Native multiple-scattering noise |
| ElossOn | false | Native deterministic ionization correction |
| TruthMaxEndpointDistance | 5 | Positive finite mm validation tolerance on associated hooks |
| VerboseDump | false | Full state/covariance dumps |
| VerifyKFReference | false | Native reference checks for both endpoints |
| SelectedEventIndices | [] | Zero-based selected entries; empty means all |
| OutputFile | breakpoint_flat.root | New flat output file |

All existing EDM writer names remain configurable. The track
properties retain their existing names. Status/index properties are
`OutputStatus`, `OutputIndex`, `OutputBackwardIndex`, `OutputFreeLossStatus`,
`OutputFreeLossRTSIndex`, `OutputFreeLossBackwardIndex`,
`OutputTruthOverrideStatus`, `OutputTruthOverrideRTSIndex`,
`OutputTruthOverrideBackwardIndex`, `OutputDiffuseAugmentedStatus`, and
`OutputDiffuseAugmentedIndex`. Their defaults are the corresponding existing
`Breakpoint*` collection names, explicitly assigned in the maintained card.
The same-file ECAL-only comparison uses flat result branches and adds no EDM
writers.

`truth_pt` now means the pT of the MC particle matched to **this row's**
`CompleteTracks` track by `CompleteTracksParticleAssociation`; it no longer
repeats the event's generator-electron pT on unrelated track rows. The
association producer's weight is a count of reconstructed track hits attributed
to an MC particle. The flat row saves `truth_track_hit_count`,
`truth_best_mc_hit_count`, `truth_linked_hit_count`, and
`truth_match_purity = truth_best_mc_hit_count / truth_track_hit_count`.
`truth_match_status` is 0 for no positive association, 1 for a unique largest
weight, and 2 for a tie. Missing/tied rows have NaN `truth_pt` rather than an
arbitrarily assigned particle. A unique match additionally records
`truth_mc_index`, PDG, generator/simulator status, energy, momentum x/y/z,
charge, vertex/endpoint x/y/z, and parent MC indices. This is a flat snapshot
of the associated MC particle, not a copied PODIO object.
The ratio `truth_linked_hit_count / truth_track_hit_count` distinguishes
unlinked hits from a competing MC particle's linked hits. These are passive
diagnostics; truth interval selection and TruthOverride retain their separate
association-driven contracts. For primary-electron pT resolution, require a
valid unique match to the generator-status primary and retain the existing
topology/track-completeness selection; a short fragment can have purity 1.

Every track row also saves `truth_ecal_entry_{x,y,z}` (mm) and
`truth_ecal_entry_{px,py,pz}` (GeV), plus `truth_ecal_entry_g4_track_id`,
`truth_ecal_entry_step_number`, and `truth_ecal_entry_status`. These are the
post-point of the matched particle's first recorded outside-to-ECAL boundary,
not an extrapolation or the MCParticle endpoint. The match follows the unique
track-matched MCParticle through `GsfSimTrackerHitG4StepLinks.simHit.MCParticle`
to its unique Geant4 track ID, then reads the flagged `GsfG4MaterialSteps` entry.
No generator index or Geant4 ID is assumed. Status codes are:

| Status | Meaning |
|---|---|
| 1 | Unique entry with finite position and momentum |
| 0 | Unique Geant4 identity, but no recorded entry |
| -1 | No unique track-matched MCParticle |
| -2 | No matching MC-to-Geant4 provenance link |
| -3 | Multiple Geant4 IDs, duplicate entries, or inconsistent entry PDG |
| -4 | Nonfinite entry position or momentum |
| -5 | Step or provenance-link input unavailable |

For every status other than 1, position/momentum are NaN and step number is -1.
A uniquely resolved Geant4 ID is retained even without an entry. Status 0
does **not** establish that the particle failed to reach ECAL: legacy simulation
files and unrecorded arrivals have the same status. Only newly simulated data
with the entrance recorder can provide these fields; rerunning reconstruction
cannot recover an entrance absent from simulation. The maintained card reads
the necessary truth collections regardless of breakpoint selection mode.
These passive fields never affect fitting. Within the same event, the recorded
Geant4 ID can be compared with `neutral_pfos.ebrem_photon_parent_g4_track_id`;
the photon arrays remain independent of reconstructed neutral clusters.

Each track row also records all `CyberPFOPID` charged PFOs whose track link is
that exact `CompleteTracks` object: `charged_pfo_count`, PFO index/PDG/energy,
and flattened PID hypothesis PDG/likelihood arrays keyed by PFO index. Its
ECAL-only clusters have `charged_ecal_cluster_count` (the exact count, not a
capped flag), PFO/cluster indices, energy, and x/y/z position arrays. The
PFO count and cluster count are distinct; zero and multiple matches remain
visible without silently selecting one. HCAL clusters are not mixed into these
ECAL arrays.

The same flat ROOT file contains a companion `neutral_pfos` TTree with **one
row per processed event**, including an empty row when no neutral PFO exists.
Its `event_index` joins to the per-track `breakpoint` TTree; neutral PFO
index/PDG/energy and ECAL-cluster PFO/cluster indices, energies, and x/y/z
positions are stored once for the event, not repeated for every charged track.
The event row also contains the same passive pre-reclustering ECAL snapshot
schema as `RecGsfFlatTuple`:

| Branches | Meaning |
| --- | --- |
| `pre_ecal_available` | 1 when both pre-PFO and pre-ECAL collections are loaded; 0 with empty vectors when both are absent |
| `pre_ecal_cluster_index`, `pre_ecal_cluster_hit_count` | Original ECAL cluster index and reconstructed constituent-hit count |
| `pre_ecal_cluster_energy`, `pre_ecal_cluster_x/y/z` | Original pre-reclustering energy (GeV) and position (mm), in collection order |
| `pre_ecal_pfo_charge` | Charge indexed by original `CyberPFOPreReclustering` PFO index |
| `pre_ecal_pfo_track_pfo_index`, `pre_ecal_pfo_track_input_index` | Parallel PFO-to-`CompleteTracks` link vectors |
| `pre_ecal_pfo_cluster_pfo_index`, `pre_ecal_pfo_cluster_index` | Parallel PFO-to-pre-ECAL-cluster link vectors; HCAL links are excluded |

Join this snapshot to `breakpoint` rows using `event_index`. PFO charge and
track links identify charged and trackless neutral ownership; the arrays include
all pre-ECAL clusters, including those unrelated to the selected electrons.
Individual calorimeter hits are not duplicated. The default `PreReclustering`
card loads both snapshots and their relation targets. Legacy `FinalPFO` cards
may omit them and then record availability 0. A partial snapshot or an invalid
PFO track/ECAL link fails explicitly, as in the GSF exporter. These fields are
passive and do not change the ECAL observations or fits. Existing flat files
do not acquire these branches; they require regeneration.

The existing final-PFO fields describe CyberPFO reconstruction ownership, not a neutral-cluster
truth match. The same event row also stores one entry per recorded primary-
electron eBrem photon in parallel `ebrem_photon_*` arrays. The photon index,
Geant4 track ID, parent track ID, and parent step number identify its origin;
`birth_{x,y,z}` (mm) and `birth_{energy,px,py,pz}` (GeV) give its emission
location and four-momentum. `ecal_entry_{x,y,z}` (mm) and
`ecal_entry_{energy,px,py,pz}` (GeV) are the post-point values of the first
recorded photon step entering an ECAL volume, not an extrapolation to a
cluster. `ecal_entry_status=1` means that step exists; status 0 means no
recorded ECAL entry, with step number -1 and entry coordinates/four-momentum
set to NaN. These truth-photon arrays are event-level and do not assert a
match to any neutral PFO or cluster. Older flat files retain the former
event-level meaning of `truth_pt` and have no `neutral_pfos` tree; do not
silently combine their `truth_pt` values with the new track-matched schema.

For every photon, `ebrem_photon_last_step_*` saves its highest-numbered
recorded Geant4 step, whether or not it entered ECAL: step number, process
subtype, pre/post step and track status, volume copy numbers, `post_in_ecal`,
pre/post positions (mm), energies and momentum components (GeV), times (ns),
step length (mm), and energy deposit (GeV). `last_step_status=1` means a step
was found. With no recorded step it is 0, integer step fields are -1, and
floating-point step fields are NaN; the photon's birth record remains intact.
The final-step process and track status help identify absorption, conversion,
or escape, but they are raw Geant4 codes and not a reconstructed PFO match.

New simulations also populate parallel `fsr_photon_*` arrays in `neutral_pfos`,
using exactly the same birth, ECAL-entry and last-step fields. Additional
`fsr_photon_{generator_mc_index,emitter_mc_index,final_electron_mc_index,origin_status}`
fields retain generator ancestry. Origin status 1 is unique, 2 is ambiguous;
an unavailable/ambiguous index is -1. `fsr_truth_available=0` means the input
lacks the three FSR collections; empty arrays in that case do not establish
zero FSR. With all three collections present it is 1, including events with
no tagged photons. FSR is identified from outgoing generator electron-copy
ancestry, with no angular/energy matching. `parent_g4_track_id` is the final
electron's G4 ID when known; `parent_step_number=-1` distinguishes generator
emission from a material step. No ECAL-cluster truth assignment is implied.
See [the embedded truth format](../../Simulation/GsfTruthEventData/README.md).

The simulation's default compact format keeps full hit hooks, emissions and
ECAL entrances, with omitted non-eBrem material intervals in
`GsfG4MaterialStepSpans`. The shared truth reader and interval-identification
algorithm accept this optional collection and still read old full-step files.
Invalid provenance remains invalid. The original-photon last-step checkpoint
reproduces the existing photon tuple fields without retaining the intermediate
trajectory. New compact files must retain their span collection throughout
reconstruction; `CompactTruthRecords=false` enables full simulation truth for
direct regression/debugging. These additions never steer the fit.

The dedicated card exposes `fit.BackwardSeedScale` and optional environment
variable `BP_BACKWARD_SEED_SCALE` (default100). All 25 covariance entries are
scaled, preserving correlation coefficients; standard deviations scale by
sqrt(BackwardSeedScale). The effective value is saved in every flat row as
`backward_seed_scale`. This control does not create a fresh backward seed,
scale the independent breakpoint loss prior, or change the forward fit/RTS.

## Other automatic tuple information

### Passive collinear photon projection at ECAL

`rts_photon_calo_*` and `free_loss_rts_photon_calo_*` are default-on derived
diagnostics for the unconstrained ordinary and free-loss RTS results. They
never enter the fit, objective, ECAL measurements or endpoint selection.
No extra KF parameter, measurement or photon propagation noise is introduced.
No backward, diffuse, truth or cumulative-constraint output family is changed.

For the one selected breakpoint `i`, the ray starts at the fitted position of
`smoothed[i]`, immediately before the outward loss mapping, along its outward
electron tangent. The origin is **not** the IP and is not borrowed from truth.
The breakpoint location itself still follows the configured interval selector.
The common loss mapping changes curvature, not direction, at this site.
The straight ray intersects the same native barrel/endcap ECAL entrance
surfaces used by the existing electron extrapolation. It uses generic
`TVSurface` geometry with `TStraightTrack`, deliberately bypassing charged-helix
intersection specializations. The nearest valid positive ray intersection wins.
No nominal cylindrical ECAL radius is substituted for native geometry.

If `x(a,t)` is the native straight ray and `S(x)=0` the selected surface, its
surface-aware position derivative is
`J = dx/da - (dx/dt) * [(dS/dx)*(dx/da)] / [(dS/dx)*(dx/dt)]`.
The output covariance is `J*C*J^T`, using **all** entries of the smoothed 5D
track covariance. This is the exact relevant marginal of the augmented
posterior for this collinear location model: the ray has zero direct
derivative with respect to the loss scalar, and its curvature derivative is
also zero. Position/direction correlations are retained; loss-induced
uncertainty already present in the track marginal is not discarded.

Branches include `status`, `error`, `breakpoint_hit`, `surface_index`,
`origin_mm`, unit `direction`, `position_mm`, full row-major 3x3
`covariance_mm2`, and full row-major 2x2 `z_phi_covariance` in the order
`(z [mm], phi [rad])`. The source `source_mean` (KalTest order),
`source_covariance` (5x5), `source_pivot_mm` and `position_derivative` (3x5)
are saved for numerical auditing. `surface_index` is only an index into that
runtime's face list, not a stable detector identifier.

`fitted_log_loss` and the signed diagnostic energy
`energy_GeV = p_before * (1-exp(-b))` use the fitted breakpoint quantities.
The ray is a conditional collinear hypothesis, not an identified photon.
Status 1 means a geometrically valid projection; 0 means no fitted breakpoint
state (including no interval or input-KF fallback), with empty vectors/NaNs;
-1 means projection failure with an error string. A failed projection never
invalidates an otherwise accepted electron fit. No photon point is invented
for no-breakpoint controls.

Uncertainty is tracking-only and first order. It excludes unknown emission
position within a layer, finite bremsstrahlung opening angle, photon
conversion/scattering and geometry/calibration uncertainties. Free-loss track
covariance remains conditional on the optimized prior centre: Minuit centre
uncertainty is not added. The generic ray/surface covariance is tested against
finite differences and 6,000 correlated sampled rays; this is not physical
photon-position coverage validation. Check `RecBreakpointPhotonProjection`
with CTest.

All runs also save the `free_loss_*` fields described in
[the free-loss schema](docs/free-loss-fit.md#flat-tuple-contract).
The retired `beam_guided_free_loss_*` family and free-loss external-beam
penalty diagnostics are no longer written. Common beam configuration is saved
as `beam_spot_constraint_enabled`, position and widths in mm.
`ordinary_beam_spot_*` / `free_loss_beam_spot_*` are diagnostic aliases for the
new beam-only families (not the unconstrained baseline). They retain `applied`,
predicted/filtered/smoothed drho, smoothed affine drho, measurement/innovation
variances, innovation chi2, smoothed measurement chi2,
`boundary_process_chi2` and `boundary_covariance_closure`. Ignore the numeric
fields when `applied=false`; they are not a failed-fit substitute.
The base optimizer diagnostics are inactive/NaN/empty when unused; its additional endpoint
fields then copy the ordinary results exactly. Failed/unsupported optimization
instead copies the original input KF (free_loss_result_status=3). Its stored
score is free_loss_kf_chi2; unavailable breakpoint per-hit vectors are empty and
refit totals NaN. Existing tuple fields and the
four earlier collections retain ordinary/truth-prior meanings regardless of
FreeLossFit. FreeLoss track covariances now include posterior loss uncertainty
and track/loss correlations from the same Gaussian fitter. They still condition
on the optimized prior center; Minuit's error on that center is NOT SigmaLogLoss
and is not added to the covariance. `free_loss_treatment="PriorCenter"` and
`free_loss_prior_sigma_log_loss` distinguish these outputs from historical fixed-b
tuples. `free_loss_prior_mean_log_loss` names the optimized center explicitly;
`free_loss_b` remains its compatibility alias, not the posterior loss.
The legacy `free_loss_covariance_conditional` fixed-b flag is false.
`Track.chi2` retains its existing
quadratic meaning; `free_loss_nll2` separately records the fitting objective.

The flat tuple also records the same normalized full-track likelihood for
each RTS family as `ordinary_likelihood_*`, `free_loss_likelihood_*`,
and `truth_override_likelihood_*`.
Each prefix has `status` (1 valid, 0 absent,
-1 unavailable or evaluation failed), `nll2`, `quadratic`, `logdet`,
`measurement_dimensions`, `latent_dimensions`, and `error`. All use
`nll2 = quadratic + logdet + measurement_dimensions * log(2*pi)`, with the
quadratic from the dispatch described above, not always a direct copy of the
complete RTS measurement + process + seed score. Free-loss
optimized rows copy the accepted optimizer objective (also retained under
`free_loss_nll2`). Disabled/empty-interval free and truth rows copy the
ordinary likelihood. A free-loss input-KF fallback has no breakpoint
likelihood. Likelihood failures are passive and do not discard valid tracks.
Persistent6D RTS fits capture the required Gaussian
model. Older tuples lack these new fields and must be regenerated.

The tuple has one row per attempted track, including failures. It retains
ordered hit cells/radii/z, truth/KF pT, reference KF pT, filtered/smoothed kappa
and variance, backward predicted/filtered kappa and variance, and truth
override provenance. fitted_log_loss*, local_log_loss* and smoothed_log_loss*
now always refer to RTS; backward_fitted_log_loss* refers to inward results.

Interval selection saves interval_selection_mode, interval_selection_status
(0 not attempted, 1 Manual, 2 Truth with selected loss, 3 Truth with no recorded
emission, 4 Truth with emissions but no positive eligible loss, -1 invalid event truth, -2 invalid
track association), interval_selection_error and selected_breakpoint_interval.
The effective indices are retained even if the subsequent fit fails. Truth
selection additionally saves interval_selection_truth_ebrem_loss (GeV),
_retained_fraction, _g4_track_id and _max_endpoint_distance (mm). The loss/z
vectors align with the selected intervals and are empty in Manual mode. A valid
empty truth list has status3 or4, not an error. Selection truth failure prevents
ordinary fitting; a later oracle-only failure still preserves ordinary tracks.

Default-on per-emission ownership branches are documented in
[truth-layer-ownership.md](docs/truth-layer-ownership.md). Counts distinguish
no unique material owner from a known owner with no usable reconstructed hit.

Persistent6D additionally stores persistent_hit_index and row-aligned
persistent_{predicted,filtered,smoothed}_mean (6 entries per hit), corresponding
_covariance (36 row-major entries), persistent_transport and
persistent_process_noise (36 entries each). These describe the final RTS
forward pass. The saved 6D birth process noise excludes the independent b
prior already present in its input P; the complete-score boundary construction
includes that prior once when crossing from 5D. Empty-list 5D reference
fits have empty persistent vectors. Enabling the extra truth pair
does not change these ordinary diagnostics. b permanently belongs to
the configured interval, never the current hit or native t0.

Covariance transport closure above 1e-3 fails the affected track. Passive
chi2-score errors are separately tagged. Flat output is default; commented
PodioOutput lines remain in the dedicated card for optional serialization.

## Independent batch workflow

Use the root scripts `subbreakpointjobs.sh` and `dump_breakpoint.sh`.
This workflow is independent of GSF and does not run its fitter.
The shared loss-prior sigma is controlled by BP_SIGMA_LOG_LOSS in
subbreakpointjobs.sh (default0.001). The batch helper defaults the shared
beam/charged/neutral constraints to `110`, with explicit `BP_*` overrides
supported. The standalone card and batch helpers use free-loss/beam/charged
ON, neutral OFF, and scans OFF. The compiled scan default remains [110].
Set BP_NEUTRAL_ECAL_MEASUREMENT=1 to opt into111 truth-location results.
The dedicated Higgs scan launcher preserves normal Truth-mode endpoints and
independently defaults LocationScanSetups to[] (scan off). Explicitly enabling111
does not scan it unless included in that list. Successful 111 jobs save unconstrained,
beam-only, beam+charged, and beam+charged+neutral results for ordinary/free-loss
RTS; all backward defaults remain OFF. Other fit physics remains in
options/run_breakpoint.py. Supported BP_* environment values are frozen at
preparation along with the complete card. The card consumes the submitted
sigma, with the same 0.001 fallback for direct standalone runs and in C++.
Every algorithm-specific Gaudi property and configurable track collection is
explicitly assigned in the maintained card; a source/card audit test checks coverage.
Prepared cards containing the retired likelihood-audit property must be
regenerated before use with the updated plugin; do not edit checksummed cards.
The default Truth selection chooses per-track locations from embedded Geant4
provenance. HitScanAll records reconstructed-location fits without online selection;
the reserved Auto spelling is still not implemented. Manual
uses one configured list for every track; an empty Manual list is the baseline.

The current submission helper defaults to `STAGES=breakpoint`, reading existing
REC files in `sim_large_barrel_20261026` and writing new flat tuples under
`breakpoint_delayed_neutral_20261028`. It enables
`BP_EXPERIMENTAL_DELAYED_NEUTRAL=1`, which is inert unless the separate-neutral
stage is explicitly enabled. Default110 still collects neutrals passively for
ElectronPhoton's resolved sum. Earlier flat tuples and REC inputs are retained.
Run `./subbreakpointjobs.sh` to prepare and submit this campaign, or override
`DRY_RUN=1` and a separate output path to prepare without submitting.
For a new full simulation campaign explicitly set
`STAGES=sim,trk,calodigi,rec,breakpoint` and a fresh output directory.
The full chain freezes the shared
`DumpGsfTrks/sim.py.bk` together with the downstream cards at preparation.
No existing input tuple is needed for this chain. Newly prepared full-chain
jobs use `DumpGsfTrks/full_chain.py.bk`: SIM, tracking, calorimeter digitization,
PFA/PID and breakpoint run in ONE sequential Gaudi event loop. Only REC and the
breakpoint flat tuple are written into OUTPUT_TUPLEPATH. SIM/TRK/calodigi
collections pass in memory; their ROOT files and deletion steps are absent.
The generated `full_chain.py` embeds the frozen stage-card sources and can also
be run locally through `gaudirun.py`. The submission wrapper now defaults to
`MEMORY_MB=8000`: the combined process retains full simulation geometry and PID
models together. Explicit memory overrides remain available. Existing prepared manifests retain their
original separate-stage execution.
INPUT_TUPLEPATH is unused for this complete chain, but must still differ from
OUTPUT_TUPLEPATH. Existing outputs/cards are never overwritten.

Prepare a new full-chain campaign without submitting:

```bash
DRY_RUN=1 STAGES=sim,trk,calodigi,rec,breakpoint \
OUTPUT_TUPLEPATH=breakpoint_barrel_full_20261018 \
./subbreakpointjobs.sh
```

For partial chains, explicitly set STAGES. For example, prepare from existing
simulation files without submitting:

```bash
DRY_RUN=1 NEVT=200 SEED_FIRST=1 SEED_LAST=2 \
SAMPLE_REGION=barrel INPUT_TUPLEPATH=sim_large_barrel_20261001 \
OUTPUT_TUPLEPATH=breakpoint_barrel STAGES=trk,calodigi,rec,breakpoint \
./subbreakpointjobs.sh
```

After inspecting the generated cards, submit those exact prepared jobs:

```bash
./subbreakpointjobs.sh submit breakpoint_barrel
```

Omit DRY_RUN=1 on the first command to prepare and submit immediately. Do not
rerun preparation over the same sample/output directory; use `submit` after
a dry run. DRY_RUN=1 also works with `submit` to print commands only.
The scripts use IHEP `hep_sub -g GROUP -mem ... -argu JOB.json`.
Set `SUBMIT_GROUP` in `subbreakpointjobs.sh` (current campaign default `higgs`), or override it:
`SUBMIT_GROUP=higgs ./subbreakpointjobs.sh`. It is read at submission time,
including `SUBMIT_GROUP=higgs ./subbreakpointjobs.sh submit OUTPUT_DIR` for
already-prepared jobs; cards/checksums do not change.
Scheduler stdout/stderr are preserved in each job's submitted.json.
The worker sources the project's `setup.sh` and launches `gaudirun.py` directly
once for a newly prepared complete chain, or once per stage for partial/legacy
jobs, using the standard `InstallArea` runtime like a manual
`source setup.sh; ./run.sh CARD.py` run. It no longer selects a build-directory
launcher. Install verified builds before submission; rebuilding alone does not
update this runtime. Cards are frozen at preparation, but libraries are not.
Do not rebuild/install shared runtime libraries while campaign jobs are active.

| Control | Default | Meaning |
|---|---|---|
| STAGES | sim,trk,calodigi,rec,breakpoint | Any nonduplicated subset of these stages; physical order always used |
| INPUT_TUPLEPATH | sim_large_barrel_20261018 | Existing predecessor tuples; unused in the full chain; must differ from output |
| OUTPUT_TUPLEPATH | sim_large_barrel_20261026 | Results/cards/logs; existing files or run-card directories block preparation rather than being overwritten |
| NEVT | 200 | Maximum events per job |
| SEED_FIRST / SEED_LAST | 1 / 500 | Inclusive seed/file indices; generated sim/trk cards use that RNG seed |
| SAMPLE_REGION | barrel | `barrel`, `endcap` or `higgs`: use region-and-seed filenames; empty restores legacy naming |
| PARTICLES / THETAS / TRANSVERSE_MOMENTA | e- / 85 / 2.0 | Particle remains active; theta and pT are filename labels only when SAMPLE_REGION is empty |
| MEMORY_MB | 5000 | Scheduler memory request |
| WALLTIME_FLAVOUR | default | Frozen scheduler walltime; default omits `-wt`; test/short/mid/long/special pass through |
| BP_RUN_BOTH_CALO | 0 | Enable both calorimeter measurements in one file with location scans off. An explicit `BP_INCLUDE_HCAL=0` conflicts with paired mode. |
| DRY_RUN | 0 | 1 prepares/prints without calling scheduler |
| BP_SIGMA_LOG_LOSS | 0.001 | Finite positive prior sigma of b=-log(z), shared by ordinary, free-loss and truth-assisted fits |
| BP_NEUTRAL_THETA_MRAD / BP_NEUTRAL_PHI_MRAD | 25 / 200 | Neutral-collection angular half-windows [mrad]; theta total width is 50 mrad; frozen into every newly prepared manifest/card, with explicit overrides preserved |
| CEPCSW_BREAKPOINT_DIR | script directory | Project worktree |

For the default full barrel chain, simulation produces `sim-barrel-SEED.root`;
downstream outputs are `trk-barrel-SEED.root`, `calodigi-barrel-SEED.root`,
`rec-barrel-SEED.root`, and `breakpoint_flat-barrel-SEED.root`.
The breakpoint fitter reads **rec**, not trk. New breakpoint-batch REC cards keep
the reconstructed ECAL/HCAL hits, final and pre-reclustering clusters/PFOs,
`CompleteTracks` and tracker-hit provenance, MC particles, and dedicated
electron/eBrem/FSR truth. The selected cluster energies and positions feed the
enabled ECAL constraint; their flat-tuple copies are diagnostics.

After PFA/PID finishes, the REC output omits the four raw simulated ECAL/HCAL
hit collections, their four contribution collections, and the four
digitized-hit-to-SimHit association collections (`ECALBarrelAssoCol`,
`ECALEndcapsAssoCol`, `HCALBarrelAssoCol`, `HCALEndcapsAssoCol`). Direct
digitized-hit-to-MC `*ParticleAssoCol` collections remain. Explicit collection
names are used: reconstructed cluster hits must not be dropped. SIM/tracker/
calodigi production and all fit settings are unchanged. The policy and expected
omissions are frozen in each newly prepared job; old frozen cards/manifests
and external REC inputs remain readable with their existing content.

The charged measurement follows the PFO's exact track link and ECAL clusters.
Neutral energy comes from hit-supported neutral ECAL clusters in the configured
angular window around the track's calorimeter reference. Resolved
ElectronPhoton110 applies one scalar ECAL observation of charged plus collected
neutral energy, with their errors combined in quadrature, to the predicted
`p_ECAL*exp(b)`. The native KF update and RTS correlations constrain the track
and loss coordinate; the measurement also contributes to the free-loss NLL.
Preserving these reconstructed hits, clusters, PFOs and links preserves this
measurement without retaining raw simulated calorimeter deposits in REC.

Raw shower-deposit studies or calorimeter re-digitization require a separate
SIM/calodigi source. Do not assume job-owned intermediate files survive cleanup:
the current campaign worker can also remove SIM after verified tracker
pass-through. Check the frozen manifest's cleanup outcomes. This REC policy
does not rewrite existing production files or alter intermediate cleanup rules.
`submit` selects only prepared cards matching the current `SAMPLE_REGION`, so
old `e--2.0-85-*` manifests in the same directory are not resubmitted.
For existing reconstructed inputs, set STAGES=breakpoint and point
INPUT_TUPLEPATH at their `rec-barrel-SEED.root` directory. An external
`trk-barrel-SEED.root` can feed `STAGES=calodigi,rec,breakpoint` only if it
retains the simulated calorimeter hit collections. To read older
momentum/theta-named files, set `SAMPLE_REGION=''` and use the legacy labels;
the predecessor file still needs the corresponding stage-name prefix.
To regenerate the current barrel flat tuples with newly added passive photon
fields, keep the existing REC files and use a **new** output directory:

```bash
STAGES=breakpoint INPUT_TUPLEPATH=sim_large_barrel_20261001 \
OUTPUT_TUPLEPATH=breakpoint_barrel_photonlast_20261003 \
SAMPLE_REGION=barrel NEVT=200 SEED_FIRST=1 SEED_LAST=100 \
./subbreakpointjobs.sh
```

The helper skips missing REC seeds; it neither reruns simulation/reconstruction
nor overwrites the old `breakpoint_barrel/` flats. The new tuples, generated
cards, and logs go under the specified output directory. Use `DRY_RUN=1`
first if you want to inspect cards before submission; then submit those frozen
cards with:

```bash
./subbreakpointjobs.sh submit breakpoint_barrel_photonlast_20261003
```

When STAGES includes sim, SAMPLE_REGION also sets its gun
theta range (endcap 10--40 degrees, barrel 40--85 degrees); gun energy remains
configured in `DumpGsfTrks/sim.py.bk`. Examples of optional fit
overrides: `BP_INTERVAL_SELECTION_MODE=Truth BP_TRUTH_OVERRIDE=1`, or
`BP_INTERVAL_SELECTION_MODE=Manual BP_INTERVALS=5 BP_BACKWARD_SEED_SCALE=100`.
Interval5 here is only an example, NOT a recommended automatic truth interval.
All BP_* values supported by the dedicated card except its job I/O/event-count
fields are captured; BP_BACKWARD_MODE remains retired and is not supported.
Unset BP_SELECTED normally means all events; explicit selection is available
for isolated batch smoke tests. Job I/O and NEVT come from workflow controls.

Edit the BP_SIGMA_LOG_LOSS default in subbreakpointjobs.sh, or override it for
one preparation with BP_SIGMA_LOG_LOSS=0.01 ./subbreakpointjobs.sh. Changing this
value does not change already prepared cards: use a new output directory and
prepare new cards. The submit-existing command retains their frozen values.

During preparation, missing or zero-byte external predecessor inputs cause that
sample to be skipped, with its sample label and path printed. Other valid seeds
are still prepared/submitted; the final summary reports the skipped count.
This covers every omitted predecessor: sim for trk, trk for calodigi,
calodigi for rec, and rec for breakpoint. A predecessor generated in the same job needs no
existing input. If all samples are skipped, preparation exits with an error
without creating cards or submitting anything. Other validation errors (such
as existing outputs or template drift) still abort preparation before submission.

Output layout for each sample:

```text
OUTPUT_TUPLEPATH/
  breakpoint_flat-barrel-SEED.root
  rec-barrel-SEED.root                # retained ECAL reconstruction and tracker provenance
  calodigi-barrel-SEED.root           # removed after verified rec, if made in this job
  trk-barrel-SEED.root                # removed after verified calodigi, if made in this job
  sim-barrel-SEED.root                # only if sim selected; follows intermediate cleanup policy
  outlog/barrel-SEED.out, .err
  runcards/barrel-SEED/
    job.json, sim.py, trk.py, calodigi.py, rec.py, breakpoint.py  # frozen selected stages
    full_chain.py                    # new complete-chain jobs execute this one card
    submitted.json                  # successful scheduler submission
    started.json, completed.json    # worker lifecycle
```

For new complete-chain jobs, SIM/TRK/calodigi files shown above are NOT
created; `completed.json` records `not_written_in_memory`. REC is written
before the breakpoint algorithm creates its extra endpoint collections.
The common geometry is the SIM card's full detector geometry (DD4hep mode);
the TRK SimplePIDSvc parameters are retained when the calodigi card also
configures that singleton. No PodioInput is scheduled in the combined loop.
Only standalone-file metadata checks are skipped; RecBreakpoint still checks
its required collections at execution. One process shares random services,
so identical seeds do not promise bitwise agreement with separate-process
simulation/digitization. Physics settings and fit controls are not retuned.

The flat tuple contains ordinary RTS/backward and oracle/copied RTS/backward
results. No breakpoint EDM file is written by the default card. For partial
chains and previously prepared separate-stage jobs, once
`calodigi` passes ROOT/tree/collection verification, the worker removes its
own `trk` tuple. Once `rec` passes verification, it removes its own
`calodigi` tuple. It never removes an external input or the `rec` tuple;
a stage without its immediate consumer keeps its output. Job-owned SIM
handling follows the frozen job and worker cleanup policy; inspect the
recorded outcomes rather than assuming a raw simulation copy remains.
Breakpoint fit failures do not affect this cleanup because the durable `rec`
tuple has already passed verification, and failure tags remain in the flat
tuple. The cleanup checks the exact expected path and its production-time file
identity (device/inode/size/modification time), refuses symlinks or changed
files, and records both outcomes in completed.json under
`intermediate_cleanup`. Removed intermediates can be regenerated from retained
predecessors, or by rerunning earlier stages with the generator/frozen cards;
they are not moved to trash. Filtered REC does not retain raw calorimeter
deposits for re-digitization. Existing
completed campaigns are not cleaned retroactively. A selected stage consumes a predecessor
made in the same job, otherwise an external predecessor from the input path.
Cards are checksum-checked by the worker; never edit a frozen card in place.
Use a new output directory for a changed physics setup. The software/library
is NOT snapshotted: keep the branch/build stable while jobs are queued/running.

The worker verifies readable nonempty ROOT trees and required downstream
collections before deleting an intermediate. It also verifies flat branches
and reports fit-success counts, but fit success is not a cleanup criterion.
Invalid oracle rows remain tagged; inspect truth_override_result_status before analysis. This output
check is not physics validation. Failed jobs retain outputs/started marker for
diagnosis and cannot blindly overwrite/restart; use a new output directory.
Duplicate submissions are rejected once submitted.json exists.

Simulation, tracker, calorimeter-digitization, and calorimeter-reconstruction
cards are read-only templates from DumpGsfTrks. Only generated copies receive
filenames, seed/event count and simulation particle. The generated tracker
card also reads simulated calorimeter hits so they survive into calodigi;
generated calodigi/rec cards carry the reconstructed tracker collections and
Geant4 material/primary-bremsstrahlung-photon provenance through to rec.
Shared GSF templates remain unchanged.
The hard-coded simulation energy/theta ranges are NOT changed by filename
labels; inspect sim.py.bk before selecting sim. The current breakpoint fitter
still assumes outward radius-ordered noncurling barrel tracks. The one-event
local smoke of the new four-stage chain verified a nonempty `EcalCluster` and
`CyberPFO`, retained CompleteTracks and G4 provenance, a successful breakpoint
flat output, and identical KF/RTS/free-loss/diffuse pT for the paired old/new
entry. A second one-event smoke with primary eBrem verified nonempty photon
and photon-step collections in rec (three photons and 1,606 path steps) and
again reproduced the old breakpoint pT. This is an I/O regression gate, not
ECAL-eBrem physics validation.

Earlier syntax/planning tests and local worker smoke results are recorded in
`agents_record/2026-09-09-recbreakpoint-independent-batch.md` (repository root).
No Condor submission was performed for the ECAL-flow change.

## Evidence and limits

The exact pre-change documentation is preserved in
[the outgoing README](../../agents_record/2026-09-09-recbreakpoint-readme-before-parallel.md).
Historical tests in the dated persistent6D, relinearization, backward-iteration
and TruthOverride records retain their original mode-specific meanings.
The paired-publication regression and complete-score gates are recorded in
[the parallel implementation record](../../agents_record/2026-09-09-recbreakpoint-parallel-endpoints-chi2.md).

No reconstruction-based interval discovery, positivity enforcement or exact
within-interval loss placement is implemented. Native material/mass
conventions remain unchanged. Successful execution, convergence or smaller
chi2 is not population validation or proof of better momentum reconstruction.
