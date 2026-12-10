# A shared seven-coordinate material breakpoint

All four BP110 hypotheses belong to the same single-kick model. The material
hypotheses Hβ and Hβꜰ use five helix coordinates and the pair `(s,b)`.
H₀ and Hꜰ set `b=0`. The location then has no effect and the tracking fit
uses five coordinates. Floating FSR adds an energy to the calorimeter
observation. `Iterated7D` names one solver for this model.
The positive loss `b = log(p_before/p_after)` gives
`kappa_after = exp(b) * kappa_before`. The fitted location `s` is measured in
mm along cumulative three-dimensional reconstructed hit chords, starting at
hit 0. Between hits, the incoming helix is followed by the corresponding
local arc length, its curvature jumps, and propagation continues with the
native detector transport and process noise. A kick exactly at a hit follows
that hit's measurement update. This path convention approximates continuous
material coordinates between the measured surfaces.

The fitter builds the cumulative hit distances on the first material trial
and reuses them for subsequent trials and hypotheses on the same track.
Each trial still propagates and smooths the helix for its own kick parameters.

## Objective

At each supplied physical pair the stochastic trajectory has five helix
coordinates. The filter and smoother condition these on the actual observations.
The likelihood integrates the Gaussian seed and material-process fluctuations
in the local linearization. Each Gaussian innovation contributes its squared
whitened residual, its log covariance determinant, and its dimension times
log(2π). Each enabled observation enters once. This defines a normalized
conditional score for comparing points within one observation model. The same
score decides whether a solver step improves the fit and is reevaluated for
the published endpoint. The solvers share bounds on the physical loss and
evaluate the likelihood without a Gaussian prior on it.

The 000, 100, 110 and 111 families select their usual tracker, beam and
calorimeter observations. For BP110 ElectronPhoton, charged plus collected
neutral energy constrains the propagated electron momentum times exp(b).
Ordinary fits are cumulative. Material solvers run only at the final
configured setup. With the default switches this is 110, and the material
000 and 100 output slots are empty. With separate neutral enabled the
material fit runs at the neutral stage. With charged ECAL off and beam on
it runs at 100, and with both off it runs at 000. Charged ECAL alone gives
010. Missing observations at the final stage do not trigger a new material
solve with fewer observations.
The run-card switch `BP_FSR_LOSS=1` profiles a separate nonnegative FSR
energy in the calorimeter observation. The H₀ and Hꜰ references retain their genuine
five-coordinate tracker fit with zero material loss and inactive location.
Hꜰ profiles the FSR energy. The 111 material fit uses the charged and neutral
observations separately. The ordinary track has no emitted eBrem photon to
constrain at that stage. Its 111 output carries the preceding ordinary
endpoint and the actual mask of that endpoint.

For BP110, compare H₀, Hꜰ, Hβ and Hβꜰ for one track using the same
calorimeter measurement. The default is ECAL-only. Require successful
fits with actual beam and calorimeter mask 3 and the same charged/neutral
sum. Each score is normalized −2 log L for the measurements used in the
fit. To test whether FSR adds information after allowing material loss,
subtract the Hβꜰ score from the Hβ score for the same solver. A small
positive difference can arise from fitting a fluctuation with the extra
nonnegative energy. The difference needs calibration to classify tracks.

The digits in 110 refer to beam, charged ECAL and the separate neutral
observation, respectively. `BP_FSR_LOSS` is a separate hypothesis switch.

| Beam spot | Charged ECAL | FSR loss | Eligible named BP110 scores |
| --- | --- | --- | --- |
| On | On | On | H₀, Hꜰ, Hβ and Hβꜰ |
| On | On | Off | H₀ and Hβ |
| Off | On | Either | None. The ordinary charged stage can still fit tracker + ECAL (010). |
| On | Off | Either | None. The beam stage can still fit tracker + beam (100). |
| Off | Off | Either | None. The tracker-only fit (000) remains available. |

This table assumes the separate neutral observation is off. Per-track input
availability and fit status determine which eligible scores have `score_valid=true`.
`BP_FREE_LOSS_FIT=0` disables the material solves. H₀ and, when FSR is
enabled, Hꜰ remain available. Read the validity flags before interpreting
a material output, especially when it carries a fallback track.
For example, ECAL-only eeHX event 3, track 25 gave H₀, Hꜰ, Hβ and Hβꜰ
scores of 2452.383843, 1504.320209, −104.136954 and −104.288847 at the
truth-selected fixed site. Turning off FSR preserved the H₀ and Hβ scores.
Turning off the beam left a finite material-fit score of −95.889535 with
mask 2 and `score_valid=false`.

## Choosing the solver

`BP_LOSS_STATE_MODE` identifies the **model**. Its only supported value on
this branch is `SingleKick7D`. In the earlier `Persistent6D` model, the site
was fixed and the tracker carried the loss as a sixth coordinate downstream
of the kick. The older `LocalMarginal` mode integrated the loss into the
five-coordinate track covariance. These two modes describe archived fits.

Set `BP_KICK_SOLVER` explicitly in the standalone card environment or when
preparing breakpoint jobs with the generic batch helper. The two named Higgs
launchers default to `ContinuousSimplex`. Jobs containing only upstream stages
can omit the solver. Each breakpoint run schedules one instance of
`RecBreakpoint` with one of the following solvers.

| Setting | Location and loss |
| --- | --- |
| `FixedSite` | Uses the truth or manual site and optimizes the physical loss there. |
| `DiscreteScan` | Fits loss at each distinct hit coordinate inside the search range and at both range endpoints. Selects the best qualified score. |
| `ContinuousSimplex` | Searches continuous loss and position with bounded SIMPLEX. Each trial evaluates the same conditional trajectory. |
| `Iterated7D` | Uses the seven-coordinate filter/smoother and its helix–kick correlations to propose steps. It accounts for the covariance-dependent score, checks steps against the full normalized likelihood and relinearizes after a successful step. |

The reconstructed solvers use the full measured hit path, including later TPC
rows and outer tracker hits. Both ends are inset by 0.01 mm, or by a quarter of
the path length for paths shorter than 0.04 mm. The kick lies after the first
hit and before the last hit. Truth and manual fixed-site controls use their
explicit hit coordinate. Reconstructed searches may cross a hit and change
the interval where the jump is applied. The production-electron truth selector,
when enabled, chooses **which tracks** to fit. Reconstructed solvers pick
**where to fit the loss** using the reconstructed measurements.

### Multiple reconstructed kicks

Set `BP_KICK_SOLVER=ContinuousSimplex` and `BP_CONTINUOUS_KICK_COUNT=2`
to float two locations and two nonnegative losses. The count is configurable
and defaults to one. Leave FixedSite interval steering unset.

For multiple kicks, ROOT Minuit2 SIMPLEX minimizes the same normalized
conditional likelihood. The fitter pairs each loss with its location, orders
the kicks along the measured hit path, and applies them before the next hit
update. More than one kick may fall in the same hit interval. The result can
keep the one-kick solution with unused losses set to zero when the additional
search finds no better converged candidate. The ordinary one-kick solver
supplies that boundary solution. No truth assignment is used by this search.

BP110 uses one combined ECAL observation for the sum of the losses, optionally
with floating FSR. Multiple reconstructed kicks require
`BP_NEUTRAL_ECAL_MEASUREMENT=0`. The tuple records `continuous_kick_count`
and, for each hypothesis, aligned `breakpoint_interval`,
`breakpoint_path_length_mm`, and fitted log-loss vectors. A single scalar path
length remains undefined for a multi-kick result.

### FixedSite interval selection

| `BP_INTERVAL_SELECTION_MODE` | What happens for each track |
| --- | --- |
| `Truth` (default) | Choose the eligible interval with the largest assigned Geant4 eBrem loss for the FixedSite control. The free-loss fit estimates the amount. |
| `Manual` | Requires exactly one zero-based hit index in `BP_INTERVALS`. For example, `5` places the kick just after hit 5 on the way to hit 6. Missing or empty input fails configuration. |

Set `BP_TRUTH_KICK_MODE=Multiple` to fit one loss per eligible hit interval
with positive Geant4 eBrem loss. Emissions mapped to the same interval share
one kick. The default is `Single`, which uses the largest group as above.
This selection has no 1 GeV photon cut. Multiple selects sites from truth and jointly fits the loss
magnitudes with bounded Minuit2 SIMPLEX using the existing normalized
conditional likelihood. Each loss is between zero and `BP_FREE_LOSS_MAX_LOG_LOSS`.
The fit uses the single-site solver when just one eligible site is available.
Tracks without an eligible site retain the existing no-site handling.
With `BP_TRUTH_OVERRIDE=1`, the separate truth-override endpoint fixes the
loss at each selected site to its Geant4 value.
With `BP_TRUTH_OVERRIDE=0`, the diagnostic produces no track. The flat
schema stays readable across runs. Its result status is 0, its fit vectors
are empty, its momentum and score are NaN, and its EDM track index is −1.
With override enabled, status 2 identifies a truth fit and status 1 identifies
an ordinary copy when FixedSite found no applicable interval. Negative status
identifies a failed diagnostic.

Truth Multiple requires truth FixedSite. The combined
BP110 ECAL projection uses the sum of the fitted log losses in the existing
total-energy model. Floating FSR is still profiled in that same observation.
The separate neutral observation in BP111 requires a single kick and is
incompatible with Multiple.

In the flat tuple, `truth_kick_mode` records the steering and
`selected_breakpoint_interval` records the selected site list. For BP110,
`bp110_ebrem_only_rts_fitted_log_loss` and
`bp110_ebrem_and_fsr_fitted_log_loss` align with their respective
`breakpoint_interval` vectors in hit order. The scalar `ebrem_log_loss`
records the total. `ebrem_path_length_mm` is undefined for multiple sites.

For DiscreteScan, ContinuousSimplex or Iterated7D,
leave the interval mode unset and the list empty. These solvers choose their
own sites. An explicit index requires both `FixedSite` and `Manual`.
H₀ and Hꜰ have no material location. The ordinary track always has an empty
site list, including in runs with a manual site for the material fit.

```bash
export BP_KICK_SOLVER=ContinuousSimplex  # normal eeHX run
```

For a manual control, set `BP_KICK_SOLVER=FixedSite`,
`BP_INTERVAL_SELECTION_MODE=Manual` and e.g. `BP_INTERVALS=5`.
Regenerate frozen breakpoint cards that inferred a solver or passed a fixed
interval mode to a reconstructed solver. Regenerate former grouped cards with one solver per run.
Regenerate cards assigning the retired Gaudi property `MeanLogLoss`.
An explicit zero in the old environment variable `BP_MEAN_LOG_LOSS` is
accepted. Use the fixed-site free-loss result to estimate an eBrem loss.

To migrate a card that used `BP_INTERVAL_SELECTION_MODE=HitScanAll`, remove
that setting and set `BP_KICK_SOLVER=DiscreteScan` for the discrete search.
It uses the same per-site loss optimizer and normalized likelihood for the same
observations and material hypothesis. It publishes the winning fit. The old
per-setup endpoint table (`location_scan_*`) belongs to historical tuples.
The [per-site comparison](../../../agents_record/2026-12-01-retire-hitscanall.md)
gives a measured zero-loss tie and a track with a distinct minimum.

## Reading the results

Each run writes one track tree, `breakpoint`. Identify a row by
`(event_index, input_track_index)` and use `production_electron_track_selected == 1`
when the selector is enabled. The tree saves the tracker-only ordinary RTS helix and
covariance at the interaction point as `rts_ip_parameters` and
`rts_ip_covariance`. This is a new fit to the selected hits with no material
site. The input Baseline KF momentum is `kf_pt`. The beam and charged-ECAL
ordinary outputs are in the same tree. For a successful
BP110 observation, the charged ordinary endpoint and H₀ come from the same
fit. Hꜰ uses the same no-kick model and profiles FSR energy.

All four kick solvers apply to the final free-loss setup. Read
`free_loss_rts_ip_parameters` for a tracker-only run, and the Hβ and Hβꜰ
prefixes below for the default BP110 run. The earlier material EDM
collections are empty and the matching flat fields carry their inactive
status and index `-1`. In earlier 7D files, a reconstructed solver could put
an optimized material endpoint in `rts_ip_parameters`. Use the named H₀
prefix to compare no-kick BP110 across file versions.

The `kick_solver` branch identifies the solver. The `neutral_pfos` tree holds event-level calorimeter and photon information.

H₀ is one ordinary BP110 fit with an empty material-site list. In historical tuples,
its `point=0`, `kind=0` and `hit=-1` identified this no-kick hypothesis in the scan
table. Current tuples omit those location and optimizer placeholders. H₀ retains
its score, validity, actual constraint mask and fitted IP state. The empty
`persistent_*` per-hit diagnostics from the retired 6D fit have also been removed.

The ordinary tracker-only fit has no material site. Its former unprefixed
`breakpoint_interval`, `prior_log_loss`, `local_log_loss`, `fitted_log_loss`,
`smoothed_log_loss`, the local/fitted/smoothed variance fields and
`covariance_transport_closure` were always empty in this workflow and have
been retired. Material-hypothesis and truth-override fields retain their prefixes.

### BP110 branches for offline hypothesis selection

Choose one prefix per hypothesis. Each run writes one calorimeter
measurement selected by `BP_INCLUDE_HCAL`. Older paired files use an
additional `ecal_only_` prefix for the ECAL-only results.

| Hypothesis allowed in the fit | Prefix | Track tree |
| --- | --- | --- |
| Neither material eBrem nor FSR | `bp110_no_ebrem_no_fsr_` | `breakpoint` |
| FSR only | `bp110_fsr_only_` | `breakpoint` |
| Material eBrem only | `bp110_ebrem_only_` | `breakpoint` |
| Both material eBrem and FSR | `bp110_ebrem_and_fsr_` | `breakpoint` |

All four use **the same suffixes** for these quantities:

| Suffix | Meaning |
| --- | --- |
| `minus2_log_likelihood` | Scalar raw −2 log L, including the covariance normalization |
| `score_valid` | This row has a finite score from the requested full BP110 hypothesis |
| `constraint_mask` | Actual applied measurements. Full BP110 has mask 3 (beam and calorimeter). |
| `electron_ip_parameters` | Five fitted electron helix parameters at the interaction point |

For example, read `bp110_ebrem_only_score_valid` before using
`bp110_ebrem_only_minus2_log_likelihood`. A fallback may supply a usable
track, and even a finite diagnostic score, while its requested hypothesis
has `score_valid=false`. A fitted loss at its zero boundary is allowed.
For a four-way comparison, also check that the four fits used the same
observations. Hypothesis selection and any score thresholds belong in analysis.

The material hypotheses expose `ebrem_log_loss` and
`ebrem_path_length_mm`. The FSR hypotheses expose `electron_p4`,
`fsr_photon_energy_gev` and `fsr_photon_px_gev`, `fsr_photon_py_gev`,
`fsr_photon_pz_gev`. The four-vector convention is (E, px, py, pz).
H₀ and Hβ save the electron's packed EDM `electron_ip_covariance` (21
elements). Hꜰ and Hβꜰ save `joint_ip_energy_covariance` (6×6) and
`joint_p4_covariance` (8×8) including electron–photon correlations.
Stage and optimizer statuses remain available under their own hypothesis.

### Floating-FSR EDM tracks

The new collections store the fitted electron helix. The photon energy and
four-vector remain in the flat tuple.

| Fit | Base EDM collection | Flat index in that event's collection |
| --- | --- | --- |
| Hꜰ | `BreakpointTracksFsrOnlyRTS` | `bp110_fsr_only_rts_index` |
| Hβꜰ at the charged stage, per solver | `BreakpointTracksChargedEcalFreeLossFsrRTS` | `bp110_ebrem_and_fsr_rts_index` |
| Joint fit at the separate neutral stage, per solver | `BreakpointTracksNeutralEcalFreeLossFsrRTS` | `neutral_ecal_free_loss_fsr_rts_index` |

All solvers use the same EDM collection names. Index `-1`
indicates no track in that collection for the row. A joint fit that reuses
the Hꜰ endpoint because it has no site keeps index `-1`. If the fitted
FSR energy is zero at the bound, the track still qualifies for publication.
The standard card writes these flat indices. Persisting the EDM tracks
requires `PodioOutput`. Earlier paired files published the secondary
calorimeter view through flat fields.

Earlier 7D files used `null_110_nll2[0]`, `fsr_only_110_nll2`,
`charged_ecal_free_loss_optimizer_nll2` and
`charged_ecal_free_loss_fsr_nll2` in the order shown above. On new
files H₀ uses the same scalar score and mask layout as the three other
hypotheses.

The [compatibility reader](../options/bp110_schema.py) exposes these names
on existing flat files. Pass a complete track row so it can check the
fit status, actual measurements and optimizer provenance in older schemas.
For example, with the options directory on the Python path:

```python
from bp110_schema import canonical_row

track = canonical_row(tree.arrays(entry_start=i, entry_stop=i + 1)[0].to_list())
material = "bp110_ebrem_only_"
joint = "bp110_ebrem_and_fsr_"
if track[material + "score_valid"] and track[joint + "score_valid"]:
    q_fsr = track[material + "minus2_log_likelihood"] - track[joint + "minus2_log_likelihood"]
```

This compares the two material hypotheses within one solver and calorimeter
view with floating FSR enabled. H₀ and Hꜰ are on the same track row.
The archived 6D production recorded enough information to identify fitted
joint scores. Its unsaved joint loss and path length remain unavailable.
The [tuple migration check](../../../agents_record/2026-12-01-bp110-hypothesis-tuple-schema.md)
records the fallback and zero-loss controls.

### Material solver diagnostics

- The BP110 material fields `ebrem_log_loss` and `ebrem_path_length_mm`
  are the physical log loss and fitted coordinate. The solver, call count, iteration count, attempt
  count and convergence status summarize the search. The full diagnostic tree
  also records the individual trials (`trial_s_mm`, `trial_b` and
  `trial_objective_nll2`). Use the corresponding single-solver run for a
  continuous solver's full trial history.
  Use the solver-independent fit status. Legacy Minuit-only, prior-center
  and prior-width fields can be unavailable.
- When `b=0`, all physical locations give the same kick. A recorded trial
  coordinate in that case is an optimizer coordinate. `location_active`
  states whether the fitted kick is nonzero. Its value gives no uncertainty
  or significance for the location.
- The published helix and its covariance are conditional on the selected
  `(s,b)`. A conditional material-loss variance of zero means that the
  endpoint refit held this parameter fixed. The EDM track uses conditional
  helix degrees-of-freedom bookkeeping. No marginal uncertainty on the
  measured location or physical loss follows from that zero. The collinear
  photon projection starts at the fitted fractional position and uses the
  conditional covariance of the incoming helix. A zero-strength kick has no ray.
- Use the existing fit, attempt, fallback and actual-constraint fields to
  distinguish a converged material solution from an inherited endpoint.
  H₀/Hꜰ have no material location.

The outward filter supplies the predictions and transitions for RTS smoothing.
The package publishes the smoothed electron endpoint for each successful fit.

See the [single-kick model check](../../../agents_record/2026-12-01-single-kick-7d.md)
and the [three-solver publication check](../../../agents_record/2026-12-01-three-breakpoint-solver-families.md)
for the real-event inputs and results.
