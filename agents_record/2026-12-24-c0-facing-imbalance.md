# C₀ sharing and imbalance from the same facing rows

The [calibration reference](../Reconstruction/RecBreakpoint/docs/ecal-c0.md)
gives the detector geometry, response, error formula and tuple layout.
The [December 21 installation](2026-12-21-bp-c0-installation.md) at
`7c1c942` used the charged-plus-neutral reference. The
[charged-reference change](2026-12-24-bp-c0-charged-reference.md) at
`10d9775` introduced an uncapped leakage input and a single projected
bar window. The first checks of that change used an isolated build.

The comparison baseline here is the installed `e46e0fc` calibration.
It already used regional facing edges, a common logarithm and a
mixed-shower interpolation for x₃. It used all outermost rows for x₄.
The new x₄ uses exactly the same two facing-edge sums as x₃, computed
once per physical region and bar orientation. Each sum pools the nine
depths. A lit edge counts even when the row across the gap is dark.

For leading-edge energy Aᵣᵥ, neighboring-edge energy Bᵣᵥ and total local
ECAL energy L, the two inputs obey

```text
G       = Σᵣᵥ √(Aᵣᵥ Bᵣᵥ) / L
x₃      = −½ log(1 − min(0.99, 2G))
x₄      = Σᵣᵥ (√Aᵣᵥ − √Bᵣᵥ)² / L
2G + x₄ = Σᵣᵥ (Aᵣᵥ + Bᵣᵥ) / L
```

Only the x₃ contribution interpolates with the barrel fraction. The x₄
contribution is β₄ x₄. The other seven input definitions, including
endcap depth mismatch x₇ and barrel depth deficit x₉, are unchanged.
All hypotheses still use one C₀ energy and error. The nine-element
`ecal_c0_inputs` branch now carries the new x₄ in zero-based slot 3.
Reading that slot from earlier files requires the earlier coefficients.

## Extracting the response and uncertainty

Use the same 102,001 selected electrons in 300 training jobs. The
generator target T includes the electron after FSR and the tagged
generator FSR energy once. Use one row per electron with response
target log(T/L). Each group uses a separate intercept and seven barrel
or eight endcap slopes. The x₄ slope is free to have either sign.

1. Replace x₄ for every row, including mixed showers. In this first pass
   x₃ uses the common logarithm with facing edges in pure showers and
   pooled outermost rows in mixed showers. Fit every active coefficient
   in each group simultaneously.
2. Freeze that fit. Recompute x₃ from regional facing edges for the
   6,046 mixed training rows. Subtract the fixed terms and the
   (1 − M) share of the base x₃ term. Fit the remaining log response
   against M x₃ and M, with both fitted coefficients nonnegative.
3. Use the resulting clipped energy to compute each nominal error.
   For each group and neutral-presence flag, use the training 68th
   percentile of |C₀ − T| / σ₀ as the error multiplier.

Both regressions use iteratively reweighted least squares. For residual
r the weight is 1 / √(1 + (r/s)²), with s the larger of 0.0006 and
0.18 times the effective width of the regression target. Start at zero,
add 0.0005 to the normal matrix diagonal and stop after 32 iterations
or when the largest coefficient change falls below 2 × 10⁻⁸. The
leakage, sharing and active depth-mismatch or deficit coefficients
are nonnegative. The log(L/C) slope lies in [−1, 0].

The frozen training snapshot, reproducibility check and parameters are
local analysis artifacts under
`TrackingPerformanceStudies/calo_recalib/charged_reference/facing_x4/`.
Run `OPENBLAS_NUM_THREADS=1 python3 refit.py` there. The check reproduced
every center, response coefficient, transition coefficient and error
multiplier within 5 × 10⁻¹¹. The production values are in
[EcalC0Parameters.h](../Reconstruction/RecBreakpoint/src/EcalC0Parameters.h).

| File | SHA-256 |
|---|---|
| training.npz | `530f1b47c5a8f07741f9e5e3f52f1807b84114ddfc9750e317384784d5be0eb8` |
| parameters.json | `3427c5fd16c58cad71b8e49fc8cea06ad7af57ccc24c2a0e2b488ced0ad79f9e` |

## Paired energy comparison

The same 150 jobs outside the fit supply both columns. This sample
informed the geometry choice. The effective width is half the shortest
interval containing at least 68% of all selected values. The response
residual is (C₀ − T)/T. A mixed shower has local light in the barrel
and an endcap.

| Region | Electrons | x₄ changed by more than 10⁻¹² | Previous width | Facing-edge width | Within new ±σ |
|---|---:|---:|---:|---:|---:|
| Barrel only | 43,594 | 279 | 0.5883% | 0.5861% | 67.64% |
| Endcap only | 10,859 | 756 | 0.5770% | 0.5714% | 67.99% |
| Mixed | 3,404 | 3,100 | 0.7486% | 0.7416% | 62.98% |
| Inclusive | 57,857 | 4,135 | 0.5963% | 0.5937% | 67.43% |

Refitting all eight groups also changes energies on tracks whose x₄
itself stayed fixed. Absolute residuals above 5% fell from 4,134 to
4,130. Uncertainty coverage is still low for mixed showers. The
endcap-majority group with L/C in [0.975, 1) has just 42 mixed
training rows. Its transition coefficients merit an independent check.

A paired bootstrap resampled whole jobs 2,000 times within the 100-job
test and 50-job confirmation samples, holding the fitted parameters
fixed. The 95% interval for the inclusive width change was
[−0.00387, −0.00024] percentage points. For 27,890 complete pairs,
using C₀ energies and fixed Baseline KF directions with no mass cut,
the recoil width moved from 2.23689 to 2.23390 GeV. The corresponding
interval [−6.91, +4.11] MeV includes zero. This comparison cannot
establish a gain in the full BP110 recoil fit.

## BP110 checks

The ECAL-only tests used ContinuousSimplex and floating FSR. The
calibration test covers the barrel azimuthal seam, a missing physical
neighbor, a dark opposite row, an illuminated far edge, both endcaps
and opposite imbalances in mixed showers. Holding the depth dip fixed
while moving a deposit between the near and far edge changes only x₃
and x₄ among the nine inputs. All 20 package tests passed before and
after the package-only installation.

Compare the previous installation and the new build on the original
REC input at `higgs_eeHX_ISRFSRON_REC_ECALTRUTH_500jobs_200evt_20261112`.
The verbose runs used the following zero-based event indices.

| REC job | Events | Selected tracks | Changed x₄ above 10⁻¹² |
|---|---|---:|---:|
| 2 | 12 | 2 | 1 |
| 2 | 11, 16, 17 | 6 | 0 |
| 2 | 63, 174 | 4 | 3 |
| 111 | 18 | 2 | 1 |
| 13 | 3 | 2 | 1 |

All 16 tracks had C₀ applied. All four hypotheses supplied valid
scores with beam and ECAL mask 3 in each run. The new C₀ energies and
errors matched the offline reference exactly on these tracks. The eight
other inputs were identical. The 88 selected control branches, including
the tracker-only and beam-only checks, and all 127 neutral PFO branches
matched byte for byte. With `BP_C0_CALIBRATION=0`, all 988 breakpoint
and 127 neutral PFO branches matched on the six job 2 events.

The default installation selected by `setup.sh` now loads the verified
RecBreakpoint library. Its SHA-256 is
`8389ffe4e1ef2bc40d5f5b56048a2bde4d8ead7f674ec6687a3d81da0c5f7dad`.
The preceding installation had SHA-256
`ebce1a3b2f8000bbc1fb5706e588d1c8a9ad771e02eebd250e485f8c76a0498c`.
No batch cards, tracking algorithm or tuple fields changed for x₄.
Rerunning job 2 events 12, 63 and 174 through the default installation
reproduced every branch of the staged build byte for byte.

## Direct calorimeter replay

The 150 comparison files contain 30,000 events. The replay used the saved
track keys of the December 22 BP production, with 59,538 selected tracks
in 29,998 events. It rebuilt both pre-reclustering candidate sets, assigned
the digitized bars jointly per event and ran the compiled C₀ calculation.
It did not rerun tracking at this scale. The earlier and new replays agree
on all track keys, status, L, C, H, neutral counts and response group.
There were 1,675 tracks without a usable charged observation and 57,863
successful measurements. Six were outside the frozen comparison sample
as in the [charged-reference check](2026-12-24-bp-c0-charged-reference.md).

On the 57,857 common tracks, the largest absolute differences from the
offline calculation were 3.34 × 10⁻¹⁶ or less for the nine inputs,
2.85 × 10⁻¹⁴ GeV or less for C₀ and 6.40 × 10⁻¹⁴ GeV or less for its
error. The eight saved x₃-baseline files provided 3,183 further row
comparisons. All unchanged inputs matched exactly. Among the 57,863
applied measurements, 2,301 had zero sharing and positive imbalance,
and 574 had zero for both.
