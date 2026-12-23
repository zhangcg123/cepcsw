# Separate C₀ coefficients for barrel edge sharing and depth dips

The [source calibration](../Reconstruction/RecBreakpoint/docs/ecal-c0.md)
now fits β₃ F(G) + β₇ D in each barrel group. At `98c7e46` these slopes
were tied. The [geometric rule for G](2026-12-24-c0-gap-geometry.md)
and the edge weighting in D are unchanged. G pools light across depths.
D uses both sides' edge light within the same layer to weight a local dip.
The observables can share deposits. Their coefficients are fitted together
and BP110 gets one energy and one variance.

The eight-element `ecal_c0_inputs` branch is the same size. In barrel
groups, slot 2 now stores F(G) alone and slot 6 stores D. Slot 7 remains
zero. The endcap groups keep their original definitions and fitted
parameters. Mixed showers still use the majority of local energy to select
the region, with a tie assigned to the endcap. Any endcap contribution
retains the original all-edge grouping for G.

## Extract the response

Use the 300 original training jobs and the 102,001 selected electrons from
the [charged-reference fit](2026-12-23-c0-uncapped-leakage.md). Match by job,
event and input track. Take the pre-reclustering charged reference, neutral
tag and early HCAL indicator from the December 22 production. Recompute
bar membership from the REC ECALBarrel and ECALEndcaps banks with both
selected tracks competing in the P–C rectangle. The current window changed
L on 41 rows by more than 10⁻⁸ GeV and moved one row from endcap to barrel.
All selected training rows still met the light requirement.

Refit the 82,007 barrel-group rows. In each group jointly minimize the
robust log-energy residual for the intercept and seven slopes. Use the
generator electron after FSR plus its tagged generator FSR once as T.
Use the existing fit weights and bounds, including nonnegative β₃ and β₇.
Recalculate the clipping center and both neutral-tag error scales using
the training rows alone. The nominal error formula is unchanged. The four
endcap fits remain frozen from the earlier training selection.

| Group | Electrons | β₃ for F(G) | β₇ for D | k without neutral | k with neutral |
|---:|---:|---:|---:|---:|---:|
| 1 | 15,707 | 0.381005 | 0.325809 | 1.216028 | 2.066022 |
| 3 | 18,698 | 0.410874 | 0.636268 | 1.278946 | 2.912459 |
| 5 | 31,964 | 0.471082 | 0.599700 | 1.025176 | 3.825071 |
| 7 | 15,638 | 0.425050 | 0.627683 | 13.474120 | 2.043730 |

The [header](../Reconstruction/RecBreakpoint/src/EcalC0Parameters.h)
holds all 68 coefficients, eight centers and 16 error factors. The local
analysis directory is
`TrackingPerformanceStudies/calo_recalib/charged_reference/split_g_d`.
Run `OPENBLAS_NUM_THREADS=1 python3 refit.py` there to check the frozen
parameters. The refit reproduced the JSON byte for byte. The training
snapshot and the offline script are analysis artifacts outside Git.

| Local file | SHA-256 |
|---|---|
| `barrel_training.npz` | `00527ed8566a5a0f72c7c4fae612014160c6d3a54809c0c0a0ce347182f5c6b5` |
| `c0_charged_parameters.json` | `f8662471bd2bfbfb199dc61e380f379deab80355b37480ed69b05104c851d683` |

## Matched evaluation

Evaluate the same 57,857 eligible electrons from the 100 test and 50
confirmation jobs. These jobs are disjoint from training but were inspected
in earlier studies. The metric is half the shortest interval containing at
least 68% of (C₀ − T)/T. The barrel-only column uses the 43,581 common
tracks of the preceding geometry study. The inclusive column also covers
13 further barrel-only showers, 2,272 mixed showers assigned to the barrel
and 11,991 endcap-group showers.

| Response | Barrel-only σ_eff/E | Inclusive σ_eff/E | Within ±σ, inclusive | Absolute error above 5%, inclusive |
|---|---:|---:|---:|---:|
| Previous source at `98c7e46` | 0.59151% | 0.61196% | 67.42% | 4,151 |
| Refit with equal slopes | 0.59160% | 0.61185% | 67.43% | 4,152 |
| Refit with separate slopes | 0.58796% | 0.60789% | 67.39% | 4,152 |

For the inclusive width change with respect to the equal-slope refit,
the paired 95% bootstrap interval is −0.00648 to −0.00114 percentage
points. Resample whole jobs 1,000 times within the test and confirmation
sets, holding the fitted parameters fixed. This is a small single-electron
core change. The number of large errors is stable. For the 2,272 mixed
showers assigned to the barrel, the fraction within one quoted error is
only 52.51%. No improvement in recoil-mass resolution has been established.

## Isolated C++ checks

The test holds a 12, 8, 12 GeV layer pattern fixed while moving light from
a neighbor's far row to its facing row. Only the sharing input changes.
The test checks the two energies against independent predictions and checks
the edge-weighted deficit in both cases.

Replay REC jobs 2, 281, 400 and 431. All 1,541 eligible C₀ observations
agree with the offline computation. The maximum absolute differences
were 1.95 × 10⁻¹⁶ for the inputs, 1.43 × 10⁻¹⁴ GeV for the energy and
2.31 × 10⁻¹⁴ GeV for the scaled error. The replay includes 1,215
barrel-group showers, of which 1,090 have D above zero. The 326 endcap
results and all 50 ineligible rows match the previous source exactly.

Run ECAL-only ContinuousSimplex with floating FSR and verbose output on
job 281 events 111 and 127 and job 2 events 11, 16 and 17. All ten
electrons returned valid BP110 scores for all four hypotheses in both
builds. C₀ inputs, energy and uncertainty matched the independent replay.
The transport checks passed on 30 beam and 20 ECAL updates. With C₀
disabled on the three job 2 events, all 987 breakpoint and 127 neutral
PFO branches matched the prior build, including array offsets.

The [calibration page](http://127.0.0.1:8000/calo_recalib/) and
[boundary inputs](http://127.0.0.1:8000/calo_recalib_x3/) describe the
source implementation. The default installation and build libraries
retain their [December 21 calibration](2026-12-21-bp-c0-installation.md).
