# Remove mean shower depth from the BP110 C₀ measurement

The [previous layout](2026-12-24-c0-compact-indices.md) at `f04770b`
used x₆ for the endcap mean pair depth and x₇ for the barrel layer
deficit D. We removed mean pair depth entirely. The [current layout](../Reconstruction/RecBreakpoint/docs/ecal-c0.md)
has six consecutive inputs. The first five keep their definitions.
**x₆ now denotes D**. Both this input and its slope are zero in endcap
groups, including an exact tie in barrel and endcap light.

The new ROOT leaf is `ecal_c0_inputs[6]/D`. For seven-element tuples
use old indices `[0, 1, 2, 3, 4, 6]` to recover these inputs. The saved
endcap energies, errors and BP110 fits still belong to the old model.
No existing ROOT files were rewritten.

## Fit and uncertainty

The calibration corrects the local ECAL bar sum L. The response target
is log(T/L), with T equal to the electron energy after generator FSR plus
its associated FSR photon energies. Use the same charged reference,
bar acceptance, leakage, facing edges, mixed-shower weights and group
boundaries as the [December 24 fit](2026-12-24-c0-six-slopes.md).

Use 102,001 electrons from the 300 training jobs. Each group fits an
intercept and slopes for x₁ through x₅. Barrel groups also fit D. Keep
β₂ in [−1, 0] and β₁, β₃ and the barrel β₆ nonnegative. After the base
fit, use the same 6,046 mixed training showers to refit the two transition
coefficients per group. Recalculate both uncertainty scales per group
from the 68th percentile of the absolute training pull with and without
a collected neutral. All four barrel groups reproduce the original
coefficients and uncertainty scales exactly. All four endcap groups
have newly fitted coefficients and scales.

The frozen nine-column snapshots and their hashes are listed in the
[December 24 extraction record](2026-12-24-c0-six-slopes.md#extraction).
Keep zero-based columns `[0, 1, 2, 3, 5, 8]`. The local analysis folder
`TrackingPerformanceStudies/calo_recalib/charged_reference/no_mean_depth/`
contains the reproduction instructions. A second fit reproduced the
parameter table, input diagnostics and width intervals exactly.
The SHA-256 of `parameters.json` is
`468ec1c6a8ae1c561ba59f5b9c0990e59b9f4ceabafd9fdfa7fc675f51b3bd8e`.

## Same-electron comparison

Each width is half the shortest interval containing at least 68% of
(C₀ − T)/T, expressed as a percentage. The comparison uses the same
electrons before and after the change. These 200 jobs were excluded
from training and used to compare calibration choices.

| Sample | Electrons | Previous | Without mean depth |
|---|---:|---:|---:|
| Barrel groups | 61,204 | 0.6005% | 0.6005% |
| Endcap groups | 15,931 | 0.6361% | 0.6241% |
| All | 77,135 | 0.6079% | 0.6058% |

With 2,000 paired job resamples within the evaluation subsets, the 95%
interval for the width change was −0.0225 to −0.0011 percentage points
in the endcap and −0.0042 to +0.0003 overall. The inclusive change is
consistent with zero. The number of absolute residuals above 5% went
from 5,590 to 5,587.

The gallery uses its original 150 jobs (57,857 electrons) for consistency
across the six omission studies. In that sample the width went from
0.6059% to 0.6049% and the new one-sigma coverage was 67.37%.
The 3,404 mixed showers had a width of 0.7043% and coverage of 64.89%.
For 27,890 common pairs at 240 GeV with Baseline KF directions fixed,
the calorimeter-only recoil width went from 2.2611 to 2.2580 GeV.
The full BP110 recoil change would require rerunning the track fits.

## Verification

The [C++ table](../Reconstruction/RecBreakpoint/src/EcalC0Parameters.h)
reproduced the 57,857 calculated energies and calibrated uncertainties
within 3 × 10⁻¹⁴ GeV. The additional 19,278 comparison rows reproduced
the earlier offline trial without mean depth.

Compiled replay used 1,200 REC events from jobs 2, 111, 13, 113, 428
and 465 of the November 12 eeHX ECAL truth production. All 2,380
selected tracks retained the same status, accepted light, group and
surviving inputs. Of the 2,303 usable showers, 1,779 were barrel and
524 were endcap. All 1,779 barrel rows were bit-identical after the
input projection. The endcap energy changed on 518 rows. Across all
usable rows, the largest absolute differences from the offline fit
were 1.43 × 10⁻¹⁴ GeV in energy and 3.38 × 10⁻¹⁴ GeV in uncertainty.

The ECAL-only ContinuousSimplex checks used floating FSR and verbose
filter and smoother output for job 2 events 12, 11, 16, 17, 63 and 174,
job 111 event 18 and job 13 event 3. All 16 selected tracks kept all
four valid BP110 scores with beam and calorimeter mask 3. Their six
inputs, energies and errors matched the offline refit. Every one of
the 184 BP110 fields matched the previous build on all 10 barrel
tracks. The six endcap tracks changed by at most 0.164 GeV in measured
energy and 0.026 GeV in assigned uncertainty. The 84 control fields
and all 127 neutral PFO fields matched the previous build byte for byte.

With `BP_C0_CALIBRATION=0`, the six job 2 events reproduced all 987
other breakpoint fields and all 127 neutral PFO fields byte for byte.
Only the inactive input array changed length.

All 20 package tests passed before and after the package-only install.
The build, staged and default `libRecBreakpoint.so` files share SHA-256
`b217b9270e912a25a6f8a8b6ba70a3f11efe4f36e7c10836015f9cb7084c04ea`.
Job 2 event 12 ran through the default installation selected by
`setup.sh` and reproduced all 988 breakpoint and 127 neutral PFO
branches of the staged run byte for byte.
