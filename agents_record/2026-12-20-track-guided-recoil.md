# Which tracking information improves electron recoil?

20 December 2026 · Offline study on `breakpoint-7d` following [the crystal-edge and radiation recovery study](2026-12-20-shower-edge-recoil.md).

**The recoil σ_eff went from 1.4783 to 1.3378 GeV on the same 17,068 test pairs.** The 9.5% reduction has a paired 95% interval of 7.4–11.6%. At fixed previous calorimeter energy and uncertainty the result was 1.4144 GeV. Changing only the inner-track momentum gave 1.4698 GeV. The largest single change came from projecting paths through the detector to estimate shower losses. The fitted peak core narrowed by only 10 ± 9 MeV.

The [December 20 review](http://127.0.0.1:8000/daily/2026-12-20/) and the [study page](http://127.0.0.1:8000/eehx_track_guided_recoil_20261220/) contain the comparisons. The uncommitted analysis archive is `TrackingPerformanceStudies/eehx_track_guided_recoil_20261220/`. See its `REPRODUCE.md` and checksums. No reconstruction package, production card, installation or tuple was changed for this study.

## Sample and metric

Use the existing `higgs_eeHX_BP7D_SIMPLEX_ECAL_DEPTH_500jobs_200evt_20261219` production at 240 GeV. The original BP110 fit has one material kick, floating FSR and the ECAL-only observation. The additional offline estimator uses the existing local digitized ECAL sum L, charged plus collected neutral pre-reclustering ECAL cluster sum A, and the previous linked early HCAL information on its established factor-four scale. L and A share energy and never get added together. The cluster windows have half-widths of 25 mrad in θ and 200 mrad in φ.

The production electron selection is truth-assisted. Score the same selected pair and input-track IDs for every method. Require two valid BP110 + FSR results for the principal comparison. Of 20,000 simulated test events, 19,705 have a selected pair and 17,068 pass this validity requirement. No further cut depends on the new estimator. A confirmation set has 8,465 valid pairs among 9,835 selected pairs. Each split consists of complete jobs. Three hundred jobs determine the response, 50 support development, 100 give the test result and 50 provide confirmation. These samples have appeared in earlier work. The recipes, tables and evaluation code for the main study were frozen before their new test and confirmation comparisons. The site sum, compact table and BP removal are later diagnostic checks.

Compute σ_eff as half the shortest span covering at least ceil(0.68 n) of the finite masses before any display window. One previous and one combined test result are non-real. Counting every attempt in n gives 1.4791 and 1.3383 GeV. Use each generator electron after FSR and before tracker radiation for the charged pT reference. For the dressed truth recoil add its associated generator FSR four-vectors once. Never add tracker eBrem to an electron already estimated at the IP. Generator energies supply calibration targets on training jobs and evaluation labels. Event inference uses neither the Higgs mass nor any recoil mass. A 10 ab⁻¹ spectrum gives each entry weight 7.04 fb × 10,000 fb⁻¹ divided by all generated events of that sample. The counts below are unweighted.

## Recipe

1. **Predict where a shower crosses inactive material.** Project the KF ECAL entrance, BP material-photon ray and fitted collinear FSR direction at 18 depths. Estimate distance to the inclined barrel module faces and z edges, or to the nearest endcap modules. Approximate exposure as the integral across a ±7.5 mm strip for a Gaussian of width 6 (0.75 + j/21) mm at layer j, starting at zero. Use the fitted fractions only as weights. For Q = score(Hꜰ) − score(HβF) above 5 the eBrem fraction is the fitted charged energy times (1 − exp(−b)) divided by the previous calorimeter estimate, clipped to 0–0.8. Use the fitted FSR energy over the previous estimate, capped at 0.8 and at the remaining fraction. Assign the balance to the electron. The weights sum to one.
2. **Estimate lost light.** Compare those paths with the energy in the nearest two strips, the depth distribution and the light on either side. Use the existing robust log response of dressed energy over L with 14 earlier terms and 16 path or activity terms in eight region and L/A groups. See `guided.py`, `geometry.py` and `detector.py`. The relative error is the quadrature sum of 0.0026 √(45/C) and 0.15 times the clipped leakage proxy 0.978 − L/C, with C in GeV. C is bounded to 10–85 GeV in the stochastic term, the proxy to 0–0.35 and the error to 0.001–0.04. A fixed-calorimeter comparison keeps the preceding measurement and error.
3. **Check the inner momentum.** Compare sampled forward momenta with the last forward value of the ordinary beam-constrained trajectory. Require Q above 15, a change of at least three estimated standard deviations, a site fraction in (0.25, 1.005), a sampled point at or before that site in (0.12, 0.996), a relative error below 0.05, an inner momentum above Baseline KF, agreement with the BP charged momentum and combined uncertainty below 0.03. The trajectory coordinate here is the distance from the origin relative to the final hit. The significance uses a difference of nested variances and is approximate. Use the inner momentum in 2,944 of 34,136 legs, including 2,741 with over 1 GeV of eBrem. Preserve the earlier two-component loss combination and detached-cluster checks elsewhere.
4. **Account for asymmetric response.** Measure the distribution of log(true dressed energy / local estimate), divided by an estimated fractional resolution. Group by calorimeter error, track-to-calorimeter pull, collected neutral activity, unused nearby energy and agreement of track plus neutral energy with C. Keep 41 quantiles in each of 288 bins, with a pooled fallback below 36 entries. If either leg already triggered a detached addition, overlap replacement or KF guard, leave that pair alone. Otherwise weight the two legs' energy combinations by 1 / [(mₑₑ − 91.19 GeV)² + (1.5 GeV)²], marginalize over the partner and use the median on each leg eligible for an update. This is a soft Z assumption. The old detached-cluster rule already used a Z comparison.

## What changes the width?

| Same test pairs | Recoil σ_eff, GeV | Recoil-error σ_eff, GeV | 124–126 GeV | Absolute error ≥5 GeV or invalid |
|---|---:|---:|---:|---:|
| Baseline KF | 7.247 | 5.723 | 3,760 | 7,711 |
| Stored BP110 + FSR | 3.625 | 1.757 | 7,319 | 2,942 |
| Previous | 1.478 | 0.536 | 9,993 | 651 |
| Inner momentum alone | 1.470 | 0.530 | 10,020 | 650 |
| Response and Z update alone | 1.421 | 0.516 | 10,024 | 620 |
| Inner momentum and response, previous calorimeter | 1.414 | 0.514 | 10,046 | 618 |
| Path correction alone | 1.383 | 0.482 | 10,202 | 602 |
| Path correction and inner momentum | 1.379 | 0.478 | 10,213 | 601 |
| Also use the response median | 1.369 | 0.470 | 10,257 | 600 |
| Full combination | **1.338** | **0.464** | **10,278** | **584** |

Use 2,000 paired whole-job resamples conditional on the fitted response. The relative reduction is 4.32% [2.86, 5.88] for the fixed-calorimeter change, 0.57% [−0.07, 1.18] for the inner momentum alone and 6.47% [4.53, 8.39] for the path correction alone. These overlap. The full combination reduces the recoil-error width by 13.51% [11.49, 15.21] and gives 285 [224, 351] more pairs in 124–126 GeV. The number in 120–130 GeV rises from 14,235 to 14,293.

The separate sample gives 1.5202 → 1.3503 GeV. Five held-out predictions, each calibrated on the other 400 jobs, give 1.4998 → 1.3601 GeV over 85,024 valid pairs, a 9.32% reduction [8.54, 10.15] with improvement in all five groups. These groups include the development data. On all 98,437 selected pairs with KF direction and offline energy on failed BP legs the result is 1.578 → 1.443 GeV. Substituting the complete KF four-vector for failed legs on the 19,705 test pairs gives 1.990 → 1.830 GeV.

| Sample | Test pairs | Previous | Fixed calorimeter | Combined |
|---|---:|---:|---:|---:|
| Neither | 3,892 | 0.777 | 0.774 | 0.746 |
| eBrem only | 7,338 | 1.223 | 1.166 | 1.104 |
| FSR only | 2,165 | 2.253 | 2.193 | 2.089 |
| Both | 3,673 | 2.233 | 2.133 | 2.015 |
| Barrel pair | 10,218 | 1.510 | 1.433 | 1.336 |
| Mixed pair | 5,451 | 1.366 | 1.318 | 1.259 |
| Endcap pair | 1,399 | 1.778 | 1.715 | 1.683 |

All widths are in GeV. A radiation tag means that the sum of that type exceeds 1 GeV on either electron. The two tags can be on different legs. Barrel means |cos θ| below 0.8 from the KF direction.

## Does the breakpoint itself matter?

Hold the measured calorimeter inputs and training jobs fixed. Remove all fitted kink quantities, the floating FSR, BP score, inner-track replacement and BP direction. Use only the KF extrapolation in the path correction. Refit the response for that combination. The KF-only control keeps the common truth-selected, BP-valid population. Destroying the stored BP fit values in the control leaves its predictions unchanged.

| Cumulative restoration | Test σ_eff, GeV | Recoil errors ≥5 GeV or invalid |
|---|---:|---:|
| KF path only | 1.378 | 640 |
| BP direction | 1.369 | 633 |
| Also BP score | 1.352 | 590 |
| Also pre-kink momentum | 1.350 | 589 |
| Also photon paths | 1.338 | 584 |

The incremental benefit of fitting a breakpoint over the new KF-path control is 2.93% [1.59, 4.20] on test and 3.00% [1.02, 4.97] on confirmation. The old 1.478 GeV estimator already used BP information. In the new recipe the score and direction carry much of the benefit. The photon paths alone improve the test width by 0.89% [−0.11, 1.88] after the other changes.

Across all five groups, including the development data, the width drops from 1.399 to 1.360 GeV when BP is restored. The estimated gain is 2.78% [2.17, 3.38]. Severe errors fall from 3,167 to 2,945. These comparisons use the new combination on both sides. The calorimeter observations are identical. The projected path used to interpret them changes.

| Radiation category | Pairs | KF path, GeV | With BP, GeV | Reduction with paired 95% interval |
|---|---:|---:|---:|---:|
| Neither | 19,788 | 0.767 | 0.756 | 1.5% [0.4, 2.2] |
| eBrem only | 36,600 | 1.179 | 1.136 | 3.6% [2.7, 4.7] |
| FSR only | 10,596 | 2.068 | 2.044 | 1.1% [−0.3, 2.1] |
| Both | 18,040 | 2.162 | 2.101 | 2.8% [1.7, 4.2] |

Each flag requires more than 1 GeV on at least one electron. The largest incremental BP benefit is in eBrem-only events. There is no clear gain for FSR alone. These are exploratory subgroups, with separate intervals for each comparison.

## Additional charged-electron checks

| σ_eff of the relative charged pT residual | Baseline KF | BP110 + FSR | Combined | Sum over sites |
|---|---:|---:|---:|---:|
| Inclusive | 0.810% | 0.733% | 0.436% | 0.395% |
| Zero tagged eBrem and FSR | 0.209% | 0.301% | 0.180% | 0.175% |
| eBrem above 1 GeV | 5.516% | 2.555% | 2.153% | 2.053% |
| Both above 1 GeV on this leg | 5.932% | 3.910% | 4.105% | 3.586% |

A tracker-only test of signed curvature changes gives 0.600% inclusive. For filtered state x and covariance P, smoothed state y and covariance S, and signed unit curvature direction q, use the local score qᵀP⁻¹(y−x) divided by √[qᵀP⁻¹(P−S)P⁻¹q]. The maximum over hits has no calibrated Gaussian significance. The combined charged estimate protects KF if the observed bend does not support BP. It limits ambiguous excess using the BP charged momentum. Never add this diagnostic to a dressed four-vector.

A separate check integrates the one-jump local likelihood at possible sites with approximate material weights and a no-jump component. Compare this with the calorimeter under zero and positive FSR, then take conditional log energies at the median momentum correction. This reduces the inclusive charged pT width by 9.33% [7.73, 10.64] versus Combined, with more ≥5% errors, 3,377 → 3,442. Confirmation gives 0.416% → 0.384%. Replacing the dressed energy using this alternative and the existing response table changes the recoil width to 1.348 GeV on test and 1.383 GeV on confirmation. Keep it as a charged-only diagnostic. The same energy can be divided more accurately while its sum changes very little.

## Limits and reproducibility

- The fitted double-sided Crystal Ball core in 120–130 GeV goes from 0.2581 to 0.2476 GeV. The paired leave-one-job-out change is −10.4 ± 9.4 MeV. The centre moves from 125.0254 to 125.0299 GeV, a change of +4.5 ± 5.5 MeV. Median signed recoil error goes from +33 to +41 MeV. No clear core improvement follows.
- Of 3,633 clean legs, 16 → 19 have errors of at least 5% in energy including radiation. All original 16 persist, 12 after detached recovery. Three more come from the local energy. At least 5 GeV away from the true Z pole, the count of severe recoil errors changes from 172 to 175 of 2,644 test pairs. Within 2 GeV of the reconstructed pole the overall count grows from 10,471 to 10,806. A separate control removing all Z information in both recipes gives 1.547 → 1.442 GeV. Validate the signal shape and backgrounds independently before deployment.
- A 13-term detector response gives 1.364 GeV. Keeping the full detector response and using just three quantiles in each of 54 bins for the combination gives 1.352 GeV on test and 1.360 GeV on confirmation. Reducing both gives 1.377 and 1.413 GeV. The full model remains the primary result.
- During development an additional timing-based two-shower test could distinguish displaced deposits, but assigning excess light to tracker loss degraded the charged estimate when both types of radiation were hard. A depth interpolation using the conditional covariance of intact showers changed the development width by less than 1%. Neither is in the primary result.
- A direct REC and BP readback of seven jobs reproduced the decisions for 1,384 pairs and 11,383 candidates to within 1.43 × 10⁻¹⁴ GeV per final four-vector component. The curvature score agreed with 256 synthetic linear likelihood checks. Numerical response fits, main spectra, grouped uncertainties and plots were replayed in a clean analysis environment. Use the separate archived hashes for the later diagnostic controls.
