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
The run-card switch `BP_FSR_LOSS=1` profiles a separate nonnegative FSR
energy in the calorimeter observation. The H₀ and Hꜰ references retain their genuine
five-coordinate tracker fit with zero material loss and inactive location.
Hꜰ profiles the FSR energy. The 111 separate-observation family uses its
charged and neutral observations separately.

For BP110, compare H₀, Hꜰ, Hβ and Hβꜰ for one track using the same
calorimeter measurement. The default is ECAL-only. Require successful
fits with actual beam and calorimeter mask 3 and the same charged/neutral
sum. Each score is normalized −2 log L for the measurements used in the
fit. To test whether FSR adds information after allowing material loss,
subtract the Hβꜰ score from the Hβ score for the same solver. A small
positive difference can arise from fitting a fluctuation with the extra
nonnegative energy. The difference needs calibration to classify tracks.

## Choosing the solver

`BP_LOSS_STATE_MODE` identifies the **model**. Its only supported value on
this branch is `SingleKick7D`. In the earlier `Persistent6D` model, the site
was fixed and the tracker carried the loss as a sixth coordinate downstream
of the kick. The older `LocalMarginal` mode integrated the loss into the
five-coordinate track covariance. These two modes describe archived fits.

The maintained electron run uses `BP_KICK_SOLVER=ThreeFamilies`. One event
loop fits each selected electron with `FixedSite` at the truth interval,
`ContinuousSimplex`, and `Iterated7D`. The run card schedules one
`RecBreakpoint` instance per family. Its Gaudi `KickSolver` property takes
one of the four values below. An explicit single-solver setting runs that
family alone using the standard output names.

| Setting | Location and loss |
| --- | --- |
| `FixedSite` | Uses the existing truth/manual site selection. The ordinary control takes the configured actual loss. The free-loss family optimizes the physical loss at that site. |
| `DiscreteScan` | Fits loss at each reconstructed silicon site and the first eligible TPC row 0. Selects the best qualified score. |
| `ContinuousSimplex` | Searches continuous loss and position with bounded SIMPLEX. Each trial evaluates the same conditional trajectory. |
| `Iterated7D` | Uses the seven-coordinate filter/smoother and its helix–kick correlations to propose steps. It accounts for the covariance-dependent score, checks steps against the full normalized likelihood and relinearizes after a successful step. |

The two continuous methods search between hit 0 and the last eligible
reconstructed site. Truth and manual fixed-site controls may explicitly use a
later owning hit. Reconstructed searches may cross a hit and change the
interval where the jump is applied. The production-electron truth selector,
when enabled, chooses **which tracks** to fit. Reconstructed solvers pick
**where to fit the loss** using the reconstructed measurements.

### Fixed intervals and the optional per-site diagnostic

| `BP_INTERVAL_SELECTION_MODE` | What happens for each track |
| --- | --- |
| `Truth` (default) | Choose the eligible interval with the largest assigned Geant4 eBrem loss for the FixedSite control. The free-loss fit estimates the amount. |
| `Manual` | Supply one zero-based hit index through `BP_INTERVALS`. For example, `5` places the kick just after hit 5 on the way to hit 6. An empty list gives the no-kick control. |
| `HitScanAll` | Run the per-site diagnostic alone. Requires free-loss, beam and charged ECAL on, truth override and floating FSR off. Site results are written for analysis. |

`BP_LOCATION_SCAN_SETUPS` asks **which measurements to use at every trial
site** for an additional diagnostic alongside the ordinary truth-interval
results. Empty (default) skips it. For example, with `FixedSite`, `Truth`
and free loss enabled, `BP_LOCATION_SCAN_SETUPS=110` tries a kick after
each eligible silicon hit and after the first eligible TPC row-0 hit. At each
site it fixes the location, refits the loss with tracker hits, beam spot
and ECAL, and saves the site, fit status, fitted loss, IP track and score in
`location_scan_*`. It also records a no-kick reference and any eligible
truth-only control site. The normal FixedSite output keeps its truth interval.
The separate solver `BP_KICK_SOLVER=DiscreteScan` selects a site and
publishes the resulting material fit.

The allowed entries are `0` (tracker only), `100` (tracker and beam),
`110` (tracker, beam and the ECAL sum in the default ElectronPhoton mode)
and `111` (tracker, beam, charged ECAL and a separate neutral observation).
A comma-separated list such as `100,110` requests both at each site.
Entries must be unique and their observation switches enabled. The grouped
`ThreeFamilies` run requires an empty list. H₀ is attempted independently.

For example, in eeHX REC file 1, event 3, input track 5, selecting only
`110` produced eleven scan entries: nine silicon sites, one TPC row-0 site,
and the no-kick reference. Input track 25 in the same event had eight silicon
sites and ten entries in total. The number of entries follows the track.

## Reading the results

The grouped run writes one ROOT file. Read its three track trees using the
same `(event_index, input_track_index)` key and the
`production_electron_track_selected` flag.
Each tree saves the ordinary RTS helix and covariance at the interaction
point as `rts_ip_parameters` and `rts_ip_covariance`.

| Tree | Track result |
| --- | --- |
| `breakpoint` | Truth-interval FixedSite, input observables, and shared H₀ and Hꜰ |
| `breakpoint_ContinuousSimplex` | Continuous SIMPLEX fits and their status |
| `breakpoint_Iterated7D` | Iterated 7D fits and their status |

### BP110 branches for offline hypothesis selection

Choose one prefix per hypothesis. In paired calorimetry, add `ecal_only_`
in front of the prefix for the ECAL-only measurement. A normal ECAL-only
run uses the unprefixed measurement.

| Hypothesis allowed in the fit | Prefix | Tree in a grouped run |
| --- | --- | --- |
| Neither material eBrem nor FSR | `bp110_no_ebrem_no_fsr_` | `breakpoint` |
| FSR only | `bp110_fsr_only_` | `breakpoint` |
| Material eBrem only | `bp110_ebrem_only_` | Solver's own tree |
| Both material eBrem and FSR | `bp110_ebrem_and_fsr_` | Solver's own tree |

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

Earlier 7D files used `null_110_nll2[0]`, `fsr_only_110_nll2`,
`charged_ecal_free_loss_optimizer_nll2` and
`charged_ecal_free_loss_fsr_nll2` in the order shown above. On new
files H₀ uses the same scalar score and mask layout as the three other
hypotheses. The grouped trees still use the same track key.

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
view with floating FSR enabled. For a grouped run, join its H₀ and Hꜰ
references from `breakpoint` by `(event_index, input_track_index)`.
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

The optional independent backward refilter uses the inverse displaced jump.
The forward/RTS observation sequence supplies the material likelihood.

See the [single-kick model check](../../../agents_record/2026-12-01-single-kick-7d.md)
and the [three-solver publication check](../../../agents_record/2026-12-01-three-breakpoint-solver-families.md)
for the real-event inputs and results.
