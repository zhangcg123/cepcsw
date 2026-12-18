# December 19, 2026 · Charged ECAL response in RecBreakpoint

For the subsequent offline recoil study and next discussion, see the
[two ECAL energy checks](2026-12-19-bp110-ecal-energy-consistency.md).
Both checks start from the calibrated BP110 result and leave the installed fit unchanged.

Commit `9428468` on `breakpoint-7d` applies a depth-dependent response to
the charged ECAL measurement once before the ordinary, material and FSR fits.
The [implementation notes](../Reconstruction/RecBreakpoint/docs/ecal-depth-calibration.md)
define the geometry, observables, acceptance and status codes. The
[preceding status](2026-12-19-agents-before-ecal-depth.md) preserves the
installation record for the previous ray campaign.

## Data and calibration

The matching 500 files of 200 eeHX events each come from
`higgs_eeHX_BP7D_SIMPLEX_EBREM_RAY_500jobs_200evt_20261213` and
`higgs_eeHX_ISRFSRON_REC_ECALTRUTH_500jobs_200evt_20261112`.
Use job, event, track and linked pre-ECAL cluster index. Before calibration
the saved BP charged energy agreed with the single CyberPFA cluster energy.
The digitized bars supply local-to-cluster energy ratio r and last-pair
fraction f. The reconstructed correction uses neither tracking momentum nor
truth. The truth-selected eeHX electrons define the calibration and checks.

Use the previous offline study's job split. Permute jobs 1,11,…,491 using
NumPy default_rng(12122026) and the other 450 using default_rng(18122026).
Keep the final 20 and 80 jobs respectively out of fitting and model selection.
The remaining 400 jobs provide 80,000 events. The validation events were
used in earlier exploratory work on the same simulation.

Require one pre-reclustering charged cluster and a valid empty BP window
(25 mrad in θ, 200 mrad in φ, both half-widths). For calibration, require
zero tagged generator FSR. Use zero tracker eBrem in the barrel and allow
up to 100 MeV summed eBrem at birth in the endcaps to populate the lowest
ratio interval. The reference is the matched generator electron energy.
The energy, geometry and ratio requirements leave 12,931 barrel and 1,071
endcap examples for the fit. There are 1,814 and 158 respectively below
r = 0.95. The application uses no truth cuts.

Fit the cluster-to-generator energy ratio minus one to an intercept and
a slope times f, capped at 0.03. Fit both coefficients at three knots in r
by unit-weight soft-L1 least squares with transition 0.0007 in fractional
response. Five-fold tests by job within the 400 development jobs covered
the previous three bands, finer bins, extra slopes and continuous
interpolation with three to five knots. Three knots remove jumps between
the original bands and give comparable widths to the larger models.
The binary uses the frozen coefficients rounded to ten decimal places.

## Energy check on 20,000 reserved events

Each row uses the same tracks for every column and includes tracks that
kept their original energy. There is no successful-BP requirement.
The number is half the shortest interval containing at least 68% of
100 × (E/Egen − 1), in percent, with no tail removal. The ratio-only column
refits the same knots with the depth dependence removed. The three-band
column recalibrates the earlier piecewise method on the same training tracks.
Hard eBrem means summed photon birth energy above 1 GeV on this leg.

| Region and selected tracks | Tracks | Corrected | CyberPFA | Ratio only | Three bands | Refined depth |
|---|---:|---:|---:|---:|---:|---:|
| Barrel, hard eBrem and zero FSR | 2,598 | 2,164 | 1.378 | 1.336 | 1.155 | 1.024 |
| Endcaps, hard eBrem and zero FSR | 1,802 | 1,345 | 1.779 | 1.647 | 1.584 | 1.430 |
| Barrel, zero FSR | 9,825 | 8,468 | 0.990 | 0.937 | 0.781 | 0.728 |
| Endcaps, zero FSR | 2,564 | 1,948 | 1.679 | 1.539 | 1.432 | 1.268 |
| Barrel, zero FSR and zero eBrem | 3,600 | 3,136 | 0.893 | 0.837 | 0.689 | 0.656 |
| Endcaps, zero FSR and zero eBrem | 123 | 93 | 1.244 | 1.427 | 1.164 | 0.991 |

For hard eBrem with zero FSR the median residual moved from −0.342% to
−0.070% in the barrel and from +0.474% to +0.006% in the endcaps. Fractions
beyond ±5% changed from 13.93% to 12.51% and from 21.92% to 21.09%.
The central resolution gain leaves substantial tails.

Resampling entire training and validation jobs independently, with 500
refits, gave central 95% ranges of [−0.458, −0.268] and [−0.566, −0.197]
percentage points for the hard-track width change relative to CyberPFA.
Relative to the ratio-only fit these ranges were [−0.410, −0.209] and
[−0.363, −0.080]. The clean endcap change relative to CyberPFA spans zero
with only 123 tracks. These are sample uncertainties at fixed model choice.

## Integration checks

* Eight C++ tests and 13 focused Python tests passed. The Python checks
  also passed against the staged files, using the local REC and digitization
  templates. The full-chain eeHX wrapper test passes in the working tree.
  In a Git-only copy it encounters the pre-existing missing region placeholder
  in the simulation card, reproduced at `0506de1`. No simulation card changed.
* The C++ replay read the digitized banks again for all 500 jobs.
  It matched every offline application decision for 141,711 barrel and
  39,868 endcap profiles, including 28,326 and 7,980 from the reserved jobs.
  The correction applied to 97,216 barrel and 22,488 endcap profiles.
  All measured ratios and last-pair fractions matched. The largest energy
  difference was below 2.85 × 10⁻¹⁴ GeV. Both implementations evaluate
  the strict endcap cut directly in mm.
* The previous binary and the new disabled mode agreed on all 977 existing
  track branches across 117 rows and all 127 event branches for job 25,
  events 0, 11, 16 and 17. The comparison used the uncompressed branch data
  on common entries, excluding ROOT file metadata.
* With the new binary, compare `BP_ECAL_DEPTH_CALIBRATION=0` and `1`
  using `ContinuousSimplex`, BP110, `BP_FSR_LOSS=1`, `BP_TRUTH_OVERRIDE=0`
  and ECAL-only. Events 0, 1, 4, 5, 7, 11, 16 and 17 contained 259 input rows,
  15 selected electrons, five calibrated barrel tracks and four calibrated
  endcap tracks. Four selected legs had collected neutrals and two lacked
  an eligible charged observation. All four scores changed on the nine
  calibrated legs with unchanged validity. The Baseline KF, 000 and 100
  pT values stayed identical, as did the event tree and all existing
  fields of the 250 uncorrected rows.
* With both digitized collections withheld from the reader, event 4 kept
  42.374756 and 61.535645 GeV for the endcap and barrel legs, with status −4.
  All previous fields agreed with the disabled run.
* A prepared REC-only batch card ran locally on event 0. With matching
  `BP_TRUTH_OVERRIDE=0` it reproduced all 981 track and 127 event branches
  of the direct run. Leaving the truth diagnostic on changed only its 60
  truth fields. No production jobs were submitted.
* The package-only installation through the configured CMake install script
  updated the module and its Gaudi configuration. The filesystem reported
  clock skew during compilation. The log shows recompilation and linking.
  Build and installed library SHA-256 both equal
  `684553e87602c4ea7e4d6c6e5f485be7b4b5f856719db4c6489b55bec2ff7dab`.
  With only `setup.sh` and no calibration environment override, all 981
  track and 127 event branches agreed with the enabled build-tree run.

The local reproduction archive is
`TrackingPerformanceStudies/ecal_hit_only_split_20261218/offline/bp_ecal_depth_20261219.tar.gz`.
It keeps compact inputs and analysis scripts outside Git. Existing REC
and BP files remain unchanged. The BP checks establish the measurement
path. Momentum and recoil-mass resolution still require an on/off population
comparison. Retain the current uncertainty law until its coverage is measured.
