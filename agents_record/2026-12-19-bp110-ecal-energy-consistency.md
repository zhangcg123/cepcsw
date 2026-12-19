# December 19, 2026 · BP110 recoil mass and two ECAL energy checks

**Resume here.** Two offline checks reduced the inclusive recoil mass
σ_eff from 3.625 to 2.699 GeV. Most of the gain came from the tails. The
user wants to discuss how to obtain a substantially larger improvement,
including in the peak. No new reconstruction, installation or jobs were
requested for this handoff. Both checks operate on saved four-vectors.

For the subsequent [offline track and ECAL profile estimator](2026-12-19-offline-track-ecal-profile.md),
use its separate record. It retains these two checks as a comparison.

## What to reproduce

Use the December 19 ECAL-only ContinuousSimplex production
`higgs_eeHX_BP7D_SIMPLEX_ECAL_DEPTH_500jobs_200evt_20261219` with floating
FSR and the [installed depth correction](2026-12-19-bp-ecal-depth-calibration.md).
The 500 jobs contain 100,000 generated eeHX events. Follow the same job
split as the calibration. The 100 reserved jobs contain 20,000 generated
events, 19,705 selected opposite-sign pairs and 17,068 pairs with valid
Baseline KF and BP110 + FSR on both legs. Include barrel, endcap and mixed
pairs. No requirement was placed on the other three BP hypotheses.

For each electron independently, start from the fitted IP electron plus
its fitted FSR four-vector once, denoted by `P_BP`. The fitted IP electron
already includes material loss recovery. Do not append a separate eBrem
photon or any neutral from the energy constraint.

| Symbol | Measurement in GeV |
|---|---|
| T | Original pre-reclustering charged cluster `getEnergy()`, after CyberPFA calibration and before the BP depth correction |
| N | Sum of collected neutral ECAL energies in the BP window, with half-widths of 25 mrad in θ and 200 mrad in φ |
| D | Energy of the local digitized ECAL bars across nine crossed pairs, summing both ends once per bar |
| L | Local response estimate `D / 0.974` |
| K, B | Energy of the Baseline KF IP electron and energy component of `P_BP`, respectively |

Use the [local bar selection](../Reconstruction/RecBreakpoint/docs/ecal-depth-calibration.md)
around the charged cluster. The offline study also read the REC bars for
windows with neutrals and charged energies outside the normal correction
range. The saved BP patch ratio alone cannot reproduce those cases.
Require a valid BP fit, T > 0 and finite D ≥ 1 GeV. Keep a valid BP result
unchanged when the profile is unavailable.

1. **A, suspected excess assigned energy.** With zero collected neutrals,
   `D < 0.95 T` and `L ≤ K`, replace that leg with the bare Baseline KF
   four-vector. This affected 5,340 of 34,136 legs.
2. **B, suspected missing assigned energy.** When `D > T + N` and
   `L > B`, use `(L / B) P_BP`. This replaces the total energy while
   preserving its direction. This affected 1,101 legs.

The two cases are disjoint. They changed one or both legs in 5,827 events.
These decisions use no radiation truth, recoil mass, fitted kink score or
truth energy. T, N and D share deposits. Treating D as an independent
measurement or adding it to T + N would double count information.

The 0.95 threshold was chosen on development jobs. The factor 0.974 is
the rounded median D / Egen of 0.973778 for 5,831 development tracks
with no tagged radiation, an empty window and 0.970 < D / T < 0.986.
Extrapolating this response to case B remains an assumption.

## Paired results on the 100 reserved jobs

| Method | σ_eff in GeV | 124–126 GeV | 120–130 GeV | DSCB peak in GeV | DSCB core σ in GeV |
|---|---:|---:|---:|---:|---:|
| Baseline KF | 7.247 | 3,760 | 7,784 | — | — |
| BP110 + FSR | 3.625 | 7,319 | 12,327 | 124.961 | 0.420 |
| A only | 2.907 | 7,950 | 12,560 | 124.986 | 0.396 |
| A and B | 2.699 | 8,082 | 12,886 | 124.986 | 0.393 |

Counts are unweighted. The gallery uses 7.04 fb × 10,000 fb⁻¹ / 20,000
per event. Compute σ_eff as half the shortest interval containing at least
68% of finite recoil masses over the full spectrum. Eight BP and six revised
masses were unphysical. Restricting to the common physical pairs preserves
the widths to two decimals. The 25.5% relative reduction has a 23.5–27.9%
paired 95% bootstrap interval from 2,000 resamples of jobs at fixed settings.
The double-sided Crystal Ball fit over 120–130 GeV gives only a 6% change
in core width and a +25 MeV shift in fitted peak position.

| Radiation category | Pairs | Baseline KF σ_eff | BP110 + FSR σ_eff | A and B σ_eff |
|---|---:|---:|---:|---:|
| Neither | 3,892 | 0.92 | 1.80 | 1.20 |
| eBrem only | 7,338 | 6.12 | 3.05 | 2.14 |
| FSR only | 2,165 | 10.00 | 5.11 | 4.47 |
| Both | 3,673 | 14.02 | 6.55 | 5.00 |

Widths are in GeV. For each radiation type, sum its photon birth energies
on each leg separately. Tag the event if either leg reaches 1 GeV. The two
tags may come from different legs. These labels are diagnostic only.
Keeping all 19,705 pairs and assigning Baseline KF to failed BP legs on
both sides of the comparison gives 4.64 → 3.47 GeV.

Check A alone reduced the count below 120 GeV from 809 to 310 but raised
the count at or above 130 GeV from 3,924 to 4,192. After both checks those
counts were 357 and 3,819. Of the 867 barrel legs raised by B, 77% moved
closer to truth. For 87, other or unassigned sources supplied over 10% of
the local bar energy. Across both regions, 45.8% of B legs still miss the
generator electron plus associated FSR energy by more than 5%.
The reserved jobs have appeared in earlier studies. Backgrounds and
independently generated samples remain unchecked.

## Next discussion

The main target is the total electron plus radiation energy. In a diagnostic
on the same 17,068 pairs, retaining the BP energy and replacing each leg's
four-vector divided by its energy with the truth equivalent gave 3.629 GeV.
Replacing only the energies with truth while preserving the BP directions
gave 0.514 GeV. This isolates sensitivity to energy. It is not a forecast
of achievable resolution.

First separate the remaining energy errors into missed deposits, unrelated
activity, and genuine shower leakage. Quantify which dominates the core
and each tail. Then test a single ECAL response model with a bias and
uncertainty conditional on the bar profile and neutral activity. Keep the
option of zero eBrem and zero FSR. Use a shower split only if it adds
information beyond the total. Compare against both the installed fit and
the two offline checks on the same pairs. Require clean-track protection,
check the peak shift and measure both core and full-spectrum widths.
Discuss the design with the user before changing reconstruction.

The [December 19 study](http://127.0.0.1:8000/bp110_ecal_energy_consistency_20261219/)
is under `TrackingPerformanceStudies/bp110_ecal_energy_consistency_20261219/`.
The local analysis artifacts include `reserved.npz`, `frozen.py`,
`frozen.sha256`, `metrics.json`, `peaks.json` and `render.py`. From that
directory, `sha256sum -c frozen.sha256` checks the decision code and
`python3 frozen.py` exercises both decisions and the unchanged cases.
