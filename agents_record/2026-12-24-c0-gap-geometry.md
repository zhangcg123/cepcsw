# C₀ barrel G from the geometry of the edge rows

The [current rule](../Reconstruction/RecBreakpoint/docs/ecal-c0.md#which-edges-enter-g)
supersedes the [two-sided light requirement](2026-12-24-c0-facing-edges.md)
at `4010b0e`. Use the selected bars bordering a shared gap next to the
leading index. Include each bar independently. A neighbor's far row and
the outward face at either end of the barrel have no such gap. The
P–C window and track ownership still apply.

Pool the leading and neighboring energies separately across both gaps
and all nine depths in each view. Light on one side of an individual gap
can now contribute to G even when the facing row is dark. This also means
that energy from different gaps can enter the same geometric mean. G
alone cannot establish that a shower crossed a particular gap.

Only the barrel-only G term in x3 changes. Keep L, D, the other seven
inputs, mixed and endcap grouping, coefficients and uncertainty formula
fixed. The calibrated energy can change the numerical error. The default
installation is unchanged.

## Electron check

Reconstruct the bar sums from the same 150 REC jobs used in the previous
comparison. Use the same 43,581 barrel-only electrons in 27,101 events.
The truth target includes generator FSR. The relative σ_eff is half the
shortest interval containing at least 68% of (C₀ − T)/T.

| Quantity | Two-sided light | Geometry only |
|---|---:|---:|
| Relative σ_eff | 0.59165% | 0.59151% |
| Within one quoted error | 68.15% | 68.16% |
| Absolute relative error above 5% | 3,163 | 3,162 |

The paired 95% bootstrap interval for the width change was −0.00045 to
+0.00059 percentage points over 1,000 resamples of whole jobs within the
100-job and 50-job sets. Both samples have been inspected before.

The newly eligible rows held 0.01135% of the total local energy.
They had light in 21,377 showers. The value of x3 changed by more than
10⁻¹² in 9,860 showers. Only 17 calibrated energies changed by over 0.1%,
and one by over 1%.

The largest shift was in job 281, event 111, track 12. Module 22 had
8.15 GeV on the edge facing module 21 with no selected light opposite.
Module 23 had 1.17 GeV on its edge facing module 22. With the new rule,
G grew from 0.01545 to 0.07375 while D stayed at 0.00934. L remained
46.56 GeV. C₀ rose from 47.98 to 49.37 GeV for a 31.42 GeV truth target.
The track already had a large positive response error before the change.

## Implementation checks

The isolated C++ replay on jobs 2, 281, 400 and 431 reproduced the
independent x3 calculation within 1.2 × 10⁻¹⁶ for 1,152 common barrel
electrons. All 61 checked mixed and 326 endcap measurements agreed
exactly with the previous replay. The new unit tests fail under the old
veto and pass with the revised geometry.

The ECAL-only ContinuousSimplex check used floating FSR and verbose
dumps on job 281 events 111 and 127 and job 2 events 11, 16 and 17.
All four hypotheses had valid BP110 scores for every one of the ten
electrons in both builds. The saved C₀ inputs, energy and uncertainty
matched the independent C++ replay. Transport checks passed for all
30 beam-spot and 20 ECAL updates. With C₀ disabled on job 2, the contents
of all 987 breakpoint and 127 neutral-PFO branches matched exactly.
The electron comparison above measures the C₀ response. No population
recoil-mass comparison was run.
