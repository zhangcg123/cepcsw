# Offline electron C₀ checkpoint · uncapped leakage

Use the charged-reference fit with uncapped x₁ as the offline reference
for the x₃ discussion. The [installed BP110 calibration](../Reconstruction/RecBreakpoint/docs/ecal-c0.md)
remains unchanged. The [Calo recalib guide](http://127.0.0.1:8000/calo_recalib/)
describes the offline fit.

## What to reproduce

- C is the linked charged pre-reclustering ECAL cluster energy. Use L/C
  for group selection and ln(L/C) for x₂. Multiply the local bar sum L
  by the exponential of the fitted log correction. The target T includes
  the generator electron after FSR and the birth energies of its associated
  FSR photons. The electron already includes its later tracker eBrem.
- x₁ = (E₁₆ + E₁₇ + H) / L. The two ECAL layer sums are already part
  of L. H is four times the linked HCAL hit energy in layers 1–6 within
  60 mrad of an ECAL centroid on the same PFO. H only informs the fit.
- Removed the 8.5% and 6% input limits. Kept the robust regression, the
  final log correction bound of the group median ±0.15 and the nominal
  uncertainty formula. Refit all 64 coefficients in eight groups and
  the 16 uncertainty scales on the same 102,001 showers from 300 jobs.
  The presence of collected neutrals selects the error scale.

## Matched evaluation

Relative σ_eff is half the shortest interval containing at least 68% of
(E − T)/T. Use all eligible selected electron legs including failed BP
fits. The evaluation jobs were excluded from fitting and have been used
in prior comparisons.

| Sample | Electrons | Capped x₁ | Uncapped x₁ |
|---|---:|---:|---:|
| 100 test jobs | 38,600 | 0.624% | 0.617% |
| 50 confirmation jobs | 19,257 | 0.608% | 0.597% |
| Combined | 57,857 | 0.619% | 0.612% |
| Either previous cap exceeded | 2,414 | 5.22% | 4.55% |

Within the affected subset, underestimates exceeding 10% fell from 520 to
469 and overestimates exceeding 10% rose from 24 to 29. Overall one-sigma
coverage after the refit is 67.4%. This measures calorimeter response.
The effect on BP110 recoil mass has yet to be tested.

The local analysis archive is
`TrackingPerformanceStudies/calo_recalib/charged_reference/`. The parent
holds the capped fit and paired check. The `uncapped/` directory holds
`refit.py`, frozen inputs and predictions for both evaluation sets,
`c0_charged_parameters.json` and the full coefficient and error tables.
Run `python3 -B TrackingPerformanceStudies/calo_recalib/charged_reference/uncapped/refit.py`
from the project root to replay the fit with the local training cache.

## Boundary sharing x₃

In the barrel use stave edges in view 0 and module edges in view 1.
Normalize the outermost-row energies in the leading segment and all
remaining segments separately by the same L. Pooling the remaining
segments does not guarantee adjacency. For job 340, event 86, track 4,
the stave fractions were zero. The module fractions were 0.298978 and
0.041159. Their geometric mean was 0.110931. The barrel transformation
and layer deficit of 0.002031 reproduced the saved x₃ of 0.127457.
