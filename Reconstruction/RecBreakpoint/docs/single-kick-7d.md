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
Floating FSR, when selected, profiles a separate nonnegative energy in the
calorimeter observation. The H₀ and Hꜰ references retain their genuine
five-coordinate tracker fit with zero material loss and inactive location.
Hꜰ profiles the FSR energy. The 111 separate-observation family uses its
charged and neutral observations separately.

## Choosing the solver

The run card and batch helper accept `BP_KICK_SOLVER`. The Gaudi property is
`KickSolver`. The branch model is `LossStateMode=SingleKick7D`.

| Setting | Location and loss |
| --- | --- |
| `FixedSite` (card default) | Uses the existing truth/manual site selection. The ordinary control takes the configured actual loss. The free-loss family optimizes the physical loss at that site. |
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

- The free-loss optimizer fields `b` and `s_mm` are the physical log loss
  and fitted coordinate. `solver`, `calls`, `iterations`, `attempts`, `converged`, status, and
  `trial_s_mm`/ `trial_b`/ `trial_objective_nll2` record the search.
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

The implementation and mechanical validation are recorded in
[the December 1 branch record](../../../agents_record/2026-12-01-single-kick-7d.md).
