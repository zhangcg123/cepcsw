# C₀ barrel edge sharing

The [later geometry rule](2026-12-24-c0-gap-geometry.md) supersedes this
test. At `4010b0e`, G required positive light on each facing row at a
shared physical gap somewhere in the nine layers of its view. The check
ran separately on each side of the leading index at fixed transverse
index. The algorithm pooled accepted leading and neighboring energies
within a view before taking their geometric mean. The azimuthal module
index wraps from 31 to 0.
The z stave index ends at 14.

Only G in x3 changes, and only for showers with all accepted bars in the
barrel. Keep D, the other seven inputs, the coefficients, the uncertainty
formula and the BP fit unchanged. Endcap and mixed showers retain their
previous grouping. The two sides of a gap can light up at different depths.
The isolated comparison uses the [charged reference](2026-12-24-bp-c0-charged-reference.md)
at `10d9775` as the control. The default installation remains at `7c1c942`.

## Electron comparison

Replay the same 150 REC jobs from the December 22 campaign with the same
ordered input tracks. Of 59,538 selected tracks in 30,000 events, 57,863
had a C₀ measurement in both versions. Eligibility, L, C, the neutral tag,
the response group and all inputs except x3 agreed exactly. All 11,991
endcap and 2,276 mixed measurements were unchanged. Of 43,596 barrel-only
measurements, 10,009 changed x3 by more than 10⁻¹² and 13 changed energy
by more than 1%. The largest energy change was a 5.94% decrease in job 281,
event 127, track 6. An independent cell-ID calculation reproduced the new
x3 to within 3.4 × 10⁻¹⁶.

Use the 43,581 barrel-only electrons common to the earlier edge comparison
and these replay inputs. The 15 additional barrel-only entries were checked
separately. Relative σ_eff is half the shortest interval containing at least
68% of (C₀ − T)/T, with associated generator FSR included in T.

| Same electrons | Previous G | Facing G |
|---|---:|---:|
| Relative σ_eff | 0.59162% | 0.59165% |
| Within one quoted error | 68.16% | 68.15% |
| Absolute relative error above 5% | 3,162 | 3,163 |

The 95% paired bootstrap interval for the width change was −0.00087 to
+0.00047 percentage points. Resample whole jobs 1,000 times within the
100-job and 50-job sets. Both sets have been inspected before. This
comparison shows no measurable change in single-electron resolution.

## Fit integration

Run ECAL-only ContinuousSimplex with floating FSR and verbose dumps on
job 281 events 111 and 127 and job 2 events 11, 16 and 17. All four BP110
hypotheses returned valid scores on all ten electrons in both builds.
The C₀ energies and uncertainties matched the separate calibration replay.
The beam and ECAL transport checks passed on 30 and 20 edges respectively.
With C₀ disabled on the three job 2 events, all 987 breakpoint and 127
neutral-PFO branches matched the reference, including offsets. No
population-level recoil-mass comparison was run.
