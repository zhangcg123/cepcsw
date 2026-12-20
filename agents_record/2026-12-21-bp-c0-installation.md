# C₀ in the default BP110 installation

## Scope

On December 21, 2026 the package and default installation on
`breakpoint-7d` changed to `7c1c942`. The user requested replacement of
the December 19 correction. That earlier installation was `9428468`.
Its run card and batch helper enabled `BP_ECAL_DEPTH_CALIBRATION=1` for one
eligible charged ECAL cluster with a verified empty neutral window, with
`0` selecting the original observation. The [December 19 checks](2026-12-19-bp-ecal-depth-calibration.md)
found a narrower single-cluster energy residual on the tested eeHX sample.
Use the earlier revision to reproduce that correction. The old property,
implementation and three depth-specific branches have been removed.
Existing flat tuples and frozen campaign directories were left untouched.

The [C₀ input and uncertainty reference](../Reconstruction/RecBreakpoint/docs/ecal-c0.md)
documents the new branches, the table of error factors and the physical
inputs. The single pre-reclustering shower energy replaces the native ECAL
sum before any fit. The linked early HCAL fraction indicates leakage. It
does not add HCAL energy to the observation. Every enabled BP110 hypothesis
uses the same energy and calibrated error, including when a neutral was
collected. `BP_C0_CALIBRATION=0` uses the native energy and error.

Only the first response stage of the [offline recoil study](2026-12-21-recoil-1338-reference.md)
is installed. The reduced response uses six slopes in each barrel group
and eight in each endcap group, plus intercepts. The separate track-guided
calorimeter correction, tracker combination, cluster recovery and two-leg
update remain offline. The old 3.625 GeV BP-only and 1.338 GeV full offline
widths refer to the December 19 inputs. Re-evaluate the chain on matched
pairs before quoting any new resolution.

## Reproducing the constants

The offline sources are in `TrackingPerformanceStudies`. Use the archived
`eehx_track_guided_recoil_20261220/reduced_c0.py` with
`reduced_c0_weights.json` entry `six_eight`, and the geometry from
`eehx_shower_edges_recoil_20261220/ends.npz`. Their frozen data hashes are

| File | SHA-256 |
|---|---|
| reduced_c0_weights.json | c9f08785bcbce64aca2a9f9b7a434dcaa8b8273b2a8ddd727fa1ad50f8ea5d51 |
| ends.npz | f144bdd97b206b28b20ac4f0b7b381f0f0a79fb07649d3fb7b1b944aa397c8cb |

The job split follows the existing `rebuild.jobsets()` with 300 training,
50 development, 50 confirmation and 100 test jobs. The training sample
contains 102,001 standard-response electrons with both BP110 + FSR
scores valid in the archived pair. Refit the log response per group using
`reduced_c0.fit`. For the same training electrons compute the absolute
residual divided by the nominal σ₀. Take its 68th percentile separately
in each group with and without a collected neutral. A fresh fit reproduced
all 64 response coefficients. The stored eight centers, 4,356 endcap
extents and 16 error scales matched the archived inputs and training
calculation exactly.

## Calorimeter uncertainty

The scaled error was chosen for better central coverage. In this table
coverage means the fraction with |C₀ − T| within the assigned error.
The energy estimates are identical before and after scaling. The absolute
and relative medians are taken separately over the electrons.

| Sample | Electrons | Coverage with σ₀ | Calibrated coverage | Median σ (GeV) | Median σ/C₀ |
|---|---:|---:|---:|---:|---:|
| Confirmation | 16,928 | 57.99% | 68.43% | 0.196 | 0.404% |
| Confirmation, no neutral | 13,532 | 61.24% | 68.36% | 0.171 | 0.348% |
| Confirmation, with a neutral | 3,396 | 45.02% | 68.67% | 0.329 | 0.724% |
| Confirmation, L/A ≥ 1 | 770 | 22.47% | 70.65% | 1.824 | 4.042% |
| Test | 34,134 | 58.07% | 68.11% | 0.196 | 0.405% |

The samples were separate from training but reused for previous studies.
Correct central coverage does not guarantee accurate tails or a better
BP likelihood. Some endcap groups have little confirmation data. The
calibration is trained on selected eeHX electrons. Check other processes,
detector conditions and changes of collection window separately.

## Implementation checks

The comparison used the existing November 12 ECAL-truth REC files,
ECAL-only, the production-electron selector and floating FSR. No simulation,
PFA, GSF or shared tracking code was changed. Only RecBreakpoint was installed.
The default `setup.sh` loaded the new library and Python configuration from
`InstallArea/x86_64-el9-gcc11-opt`. Its library and configuration agreed
byte for byte with the tested build.

* Nine focused C++ tests passed, including analytic barrel and endcap
  examples and missing, malformed and overlapping input checks.
  Nineteen Python card and batch checks passed in both the working tree
  and a copy of the staged BP package using the local card fixtures.
* In job 25, events 0, 1, 4, 5, 7, 11, 16 and 17, disabling C₀ gave identical
  uncompressed data to the previous binary with its depth correction off in
  all 978 common track branches across 259 rows and all 127 event branches.
* A 200-event input replay of job 2 used the ordinary and FSR-only fits with
  material optimization disabled. It selected 399 electrons. Thirteen had
  no usable charged measurement. Of 386 with C₀, one lacked a complete pair
  in the offline reference. All 385 comparable showers, including 76 with a
  neutral, agreed in group, A, L and H. Maximum differences in C₀ and its
  error were below 3 × 10⁻¹⁴ GeV. The FSR-only input fields agreed exactly.
  Only 378 of the 386 had successful H₀ and Hꜰ scores. A usable observation
  alone does not ensure a successful fit.
* Repeating the eight job 25 events through the default installation
  with C₀ enabled selected 15 electrons. Thirteen had usable measurements
  and all four scores. The other two lacked a charged ECAL observation.
  Across the 246 rows without a correction all 978 common fields agreed
  with the disabled run. The event tree, 000/100 results and native cluster
  fields were unchanged. On the 13 corrected rows the fitted material
  interval changed for four tracks. This was an input routing check with
  the separate truth diagnostic enabled for both binaries.
* Job 2, events 0, 1, 3, 7, 8, 9, 10, 11, 14, 16, 17, 19, 26, 31, 35, 45,
  57, 58 and 122, used the full ContinuousSimplex solver with
  `BP_TRUTH_OVERRIDE=0`. All 35 usable showers among the 38 selected tracks
  produced all four scores. Twelve had collected neutrals. The material-only
  predicted energy plus residual reproduced C₀ exactly, and the FSR-only
  observed energy and error matched the stored C₀ fields. The flag for a
  second arithmetic sum of native components was never set.
* The default installation processed job 2 events 20, 60 and 122 with
  the same four fits and truth override off. This added the two remaining
  uncertainty groups. All 987 branches for event 122 matched the isolated
  binary over 34 rows. The combined full-fit sample covered all 16 groups
  and all four scores on 52 distinct calibrated tracks in 29 events.
  These were selected regression cases. Use a matched population test
  before drawing conclusions about tracking or recoil resolution.

## Inspecting a shower in the installed fit

Job 2 event 122 is the worked pair in the December 21 reference. The
original offline chain used the longer response model and additional
steps. Use these numbers when reproducing the **reduced C₀** alone.
All energies and errors are in GeV. Each of these tracks has at least one
selected neutral.

| Event / track | A | L | Group | C₀ | Nominal σ₀ | Calibrated σ |
|---|---:|---:|---:|---:|---:|---:|
| 122 / 4 | 75.74437 | 73.64322 | 2 | 75.53011 | 0.15530 | 0.19978 |
| 122 / 22 | 27.44000 | 26.45574 | 3 | 27.25368 | 0.09579 | 0.19177 |

For comparison, job 2 event 20 track 16 has A = 3.69906 and L = 40.28425.
The reconstructed energy is 45.22737. The factor 11.364 in group 7
with a neutral raises the error to 6.86073. Such large disagreements
between the window and the local shower need particular care in other
samples. The calibration makes no claim to identify which contributing
particle owns that energy.
