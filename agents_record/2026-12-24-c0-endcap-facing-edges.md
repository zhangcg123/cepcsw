# Facing edges in the pure endcap C₀ measurement

The change from `d78137b` affects G for showers with positive local light
only in an endcap. The [C₀ input definitions](../Reconstruction/RecBreakpoint/docs/ecal-c0.md#which-edges-enter-g)
give the rule for both regions. The [barrel rule](2026-12-24-c0-gap-geometry.md)
and [separate depth term](2026-12-24-c0-separate-gap-depth.md) are unchanged.
Mixed showers keep the original all-edge G. The P–C rectangle, ownership,
L, charged reference, early HCAL indicator, other seven inputs, coefficients,
error factors and BP110 fit are unchanged. The numerical uncertainty can
change when the corrected energy changes.

## Geometry

Use the frozen TDR_o1_v01 crystal spans in `EcalC0Parameters.h`.
Within each endcap, find the leading stave and part independently over
all accepted bars. For an outermost x row, step to the next stave in
the direction of the edge and check the y spans at the same crossed
pair. For a y row, step to the next part and check x. Accept a row
once if the two indices include the leading index and at least one active
opposing segment has positive transverse overlap. There is no wrap.
The opposite row may be dark. Pool each side over all depths before
taking the geometric mean.

The earlier offline test required the same transverse index. It lost
eight faces next to the central opening. For a (part, stave) with both
indices in {4, 6}, the edge towards index 5 in x faces (3, 5) or (7, 5).
In y it faces (5, 3) or (5, 7). The corrected test includes these
contacts on both endcaps. It uses active bar spans and does not model
the passive material inside a gap.

An independent enumeration found 268 undirected contacts. Each accepted
contact had positive separation below 40 mm along the measured coordinate
in this geometry. The separation was a cross-check. The code uses adjacency
and transverse overlap. All 44,352 C++ decisions agreed with the enumeration
over 112 active segments, nine crossed pairs, two views, two sides and 11
possible leading indices. The regression test failed on the previous source
and passed on this source, including the offset faces, outer rim, hole,
far rows and dark opposite rows.

## ECAL-only checks

Use the December 22 eeHX selection and the November 12 ECALTRUTH REC
production. Match job, event and input track.
The target T is generator electron energy after FSR plus its tagged generator
FSR energy once. The width is half the shortest interval containing at least
68% of 100(C₀/T − 1) before any response cut.

Replay both C++ versions on identical REC inputs from the 100 test and
50 confirmation jobs. Of 59,538 selected tracks in 30,000 events,
57,863 received C₀ in both versions and 1,675 had no usable observation.
Use the 57,857 historical comparison rows for the response. The
[six additional eligible rows](2026-12-24-bp-c0-charged-reference.md)
also matched exactly across versions. The new implementation agreed
with the corrected offline calculation to within 3 × 10⁻¹⁶ on the inputs
and 4 × 10⁻¹⁴ GeV on energy and uncertainty.

| Region | Electrons | Width before | Width after | Coverage before | Coverage after | Beyond ±5% before and after |
|---|---:|---:|---:|---:|---:|---:|
| Pure barrel | 43,594 | 0.588267% | 0.588267% | 68.12% | 68.12% | 3,166 |
| Pure endcap | 10,859 | 0.579163% | 0.579578% | 68.36% | 68.33% | 670 |
| Mixed | 3,404 | 0.884899% | 0.884899% | 54.99% | 54.99% | 316 |

Barrel and mixed results were identical. G changed by more than 10⁻¹²
for 538 pure endcap showers. The earlier equal-index test would have
changed 1,376. For 31 electrons the energy changed by more than 0.1%,
including five by more than 1%. A paired bootstrap with 2,000 resamples
of whole jobs within each split gave a 95% interval of [−0.00039,
+0.00123] percentage points for the endcap width change. This supports
the geometry correction with no measurable gain in resolution.

The full ContinuousSimplex comparison used isolated libraries with verbose
beam and ECAL dumps. It covered job 13 event 158, job 2 events 11, 16 and
17, job 111 event 71 and job 281 events 111, 127 and 149. Both builds
passed transport checks for 48 beam and 32 ECAL updates. The validity of
all four hypotheses agreed for all 16 electrons. In both builds, track 27
of job 13 event 158 failed the affine versus full energy check in both
floating-FSR fits. Its C₀ changed from 14.8425 to 14.4297 GeV. Track 32
of job 111 event 71 retained the offset neighbor, with G changing from
0.211726 to 0.211520 and C₀ from 57.8604 to 57.8570 GeV. With C₀ disabled
on the three job 2 events, all 987 track and 127 neutral PFO branches
matched exactly, including their array offsets.

The default installation and build libraries remain at their
[December 21 calibration](2026-12-21-bp-c0-installation.md). No population
BP110 or recoil-mass run was performed.

## Mixed showers, exploratory offline study only

The existing mixed G pools barrel z with endcap x and barrel azimuth
with endcap y. These views do not identify the same physical gap. Simply
calculating facing edges separately within each region also discards
information about whether the shower occupies the transition.

Keep the same local bars and measure two quantities separately.

1. Find the two leading indices **within each detector region**. Apply
   the corresponding facing-edge rule. Sum the geometric means of the
   two side energies over regions and views, then divide once by L.
   Call this G_local. Use F(G_local) in a barrel-majority group and
   G_local directly in an endcap-majority group.
2. Measure M = 2√(L_barrel L_endcap)/L. It is zero for a pure shower
   and one for equal energy in the two regions. It measures how evenly
   the light is shared. Nearby unrelated activity can also increase M.

Replace only the original β₃ x₃ contribution to the log response. Write U
for the transformed local input in step 1. The trial uses

```text
(1 − M) β₃ U + M (a U + b)
```

As the contribution from the second region vanishes, this term approaches
the pure-region rule. For equal contributions it becomes a U + b. Hold
the original intercept, seven other slopes, clipping center and group
assignment fixed. Subtract the fixed terms and (1 − M) β₃ U from log(T/L).
Fit nonnegative a and b jointly against M U and M using the original
robust procedure. Reuse the two correlated inputs in a single regression
and supply only one energy measurement to the KF.

| Group | Training electrons | a | b |
|---|---:|---:|---:|
| 0 | 813 | 0.61739893 | 0.00188155 |
| 1 | 927 | 0.74096178 | 0 |
| 2 | 732 | 0.39305383 | 0.02584157 |
| 3 | 1,763 | 0.56579415 | 0.01263522 |
| 4 | 42 | 0.54998474 | 0.01125321 |
| 5 | 295 | 0.77702277 | 0.04241192 |
| 6 | 471 | 0.61960332 | 0.01927780 |
| 7 | 1,003 | 0.68522143 | 0.02379147 |

Five folds by job within the 300 original training jobs gave 0.7257%
against 0.8438% for the existing C₀. Only the two new slopes per group
were refitted in each fold. The base terms had already been trained on
these jobs. Freeze the coefficients from all 6,046 mixed training electrons
for the following checks.

| Mixed sample | Electrons | Current width | Trial width | Current median | Trial median |
|---|---:|---:|---:|---:|---:|
| 100 test jobs | 2,293 | 0.9217% | 0.7644% | −0.2236% | −0.0363% |
| 50 confirmation jobs | 1,111 | 0.8105% | 0.7027% | −0.2061% | −0.0048% |
| Combined | 3,404 | 0.8849% | 0.7451% | −0.2173% | −0.0265% |
| Each region above 10% of L, subset | 680 | 1.7934% | 1.1538% | −0.5955% | −0.0525% |
| Remaining subset | 2,724 | 0.6713% | 0.6383% | −0.1825% | −0.0218% |
| Separate 50 development jobs | 1,181 | 0.9305% | 0.8177% | −0.2189% | −0.0419% |

In the combined sample the number beyond ±5% fell from 316 to 295.
Of the tracks crossing this threshold, 31 moved in and 10 moved out.
The paired 95% job bootstrap interval for the width change was
[−0.182, −0.102] percentage points. Replacing the mixed rows alone in
the 57,857-electron comparison changed the overall width from 0.6079%
to 0.5955%. These are single-electron energy errors.

Refitting only the local facing-edge slope gave 1.0140%. Giving the
transition a separate term a U + b M gave 0.8042%. The latter worsened
the 946 lightly mixed development showers from 0.6534% to 0.6916%.
This prompted the interpolation test above. The same 946 now give
0.6596%, with a paired width-change interval of [−0.049, +0.047]
percentage points. The other 235 development showers improved from
1.9343% to 1.2796%. The samples are separate from coefficient fitting
but have informed model design. The bootstrap does not cover that choice.

Recomputing the existing C₀ error with the trial energy changed one-sigma
coverage from 54.99% to 63.75% on the 3,404 showers. As a separate check,
multiply the variance by 1 + c M with c = 1.32508, the training 68th
percentile of ((E_trial − T)²/σ_trial² − 1)/M. This gives 68.04% coverage
overall and 74.41% for the 680 showers with substantial light on both
sides. The variance factor leaves the energy width unchanged. Group 4
has only 42 training examples. Further stability and BP110 checks are
needed before adopting either change.
