# A shared seven-coordinate material breakpoint

Each material hypothesis uses the five helix parameters and one pair `(s,b)`.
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
the published endpoint. No Gaussian loss-prior center is optimized. Bounds
on the physical loss are shared across solvers. Frozen cards may still specify
`SigmaLogLoss`; this compatibility property does not enter the objective.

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

## Reading the results

The grouped run writes one ROOT file. Read its three track trees using the
same `(event_index, input_track_index)` key and the
`production_electron_track_selected` flag.

| Tree | Track result |
| --- | --- |
| `breakpoint` | Truth-interval FixedSite, input observables, and shared H₀ and Hꜰ |
| `breakpoint_ContinuousSimplex` | Continuous SIMPLEX fits and their status |
| `breakpoint_Iterated7D` | Iterated 7D fits and their status |

For example, `charged_ecal_free_loss_rts_pt` gives the BP110 electron IP
pT for the solver identified by its tree. Read `charged_ecal_free_loss_fsr_*`
in the same tree for that solver's floating-FSR result. Paired calorimetry
adds the `ecal_only_` family in each tree. A failed truth-interval match can
leave either reconstructed solver with a valid fit on the same row. Check
the status and actual constraint mask independently for each result.

### BP110 branches for offline hypothesis selection

The analysis chooses the hypothesis per track. For each field below,
concatenate the row's prefix and suffix. The FSR families use the same
track and photon suffixes. The material-only family groups its score under
`optimizer_` and its IP state under `rts_`.

| Hypothesis | Prefix | −2 log L | Electron IP helix | Status and actual mask |
| --- | --- | --- | --- | --- |
| H₀ | `null_110_` | `nll2` | `ip_parameters` | `fit_status`, `actual_constraint_mask` |
| Hꜰ | `fsr_only_110_` | `nll2` | `electron_ip_parameters` | `status`, `constraint_mask` |
| Hβ | `charged_ecal_free_loss_` | `optimizer_nll2` | `rts_ip_parameters` | `optimizer_status`, `constraint_status`, `constraint_mask` |
| Hβꜰ | `charged_ecal_free_loss_fsr_` | `nll2` | `electron_ip_parameters` | `status`, `constraint_mask` |

H₀ uses one-element score, fit-status and mask vectors for its single
reference entry. The three other scores are scalars. For a fitted FSR
result, `electron_p4` is the electron four-vector and `energy`, `px`,
`py`, `pz` are the fitted photon's components under the same prefix.
`charged_ecal_free_loss_*` also matches the longer Hβꜰ prefix; read the
exact branch names when comparing the two. The shared track key and the
input measurements are independent of these hypothesis prefixes.

- The free-loss optimizer fields `b` and `s_mm` are the physical log loss
  and fitted coordinate. The solver, call count, iteration count, attempt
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
  H₀/Hꜰ have no material location. The optional old stochastic diffuse-loss
  mode is retired; requests to enable it fail during configuration.

The optional independent backward refilter uses the inverse displaced jump.
The forward/RTS observation sequence supplies the material likelihood.

See the [single-kick model check](../../../agents_record/2026-12-01-single-kick-7d.md)
and the [three-solver publication check](../../../agents_record/2026-12-01-three-breakpoint-solver-families.md)
for the real-event inputs and results.
