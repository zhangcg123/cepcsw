# BP110 summed ECAL energy, late kinks and recoil recovery

December 13, 2026 · `breakpoint-7d` · ECAL only · offline diagnosis

**The tracker recovered charged momentum on hard eBrem tracks. The measured
ECAL sum could accommodate very different partitions of the same energy.**
Fitted location and loss helped identify questionable material solutions.
Rejecting late, large solutions alone changed the recoil peak very little.
This study left reconstruction, steering and the installation unchanged.

## Sample and definitions

The campaign `higgs_eeHX_BP7D_SIMPLEX_EBREM_RAY_500jobs_200evt_20261213`
used the default installation with RecBreakpoint at `30be333`. Its 500 jobs
contained 100,000 generated eeHX events. The selection required two distinct
selected production-electron tracks of opposite sign with Baseline KF and
all four [BP110 hypotheses](../Reconstruction/RecBreakpoint/docs/single-kick-7d.md)
valid, each with actual constraint mask 3. This gave 83,972 pairs. Jobs
1, 11, …, 491 provided 8,353 development pairs. The other 450 jobs provided
75,619 evaluation pairs or 151,238 tracks. This partition had been examined
in previous studies. Rates below are conditional on those common valid fits.

Use each leg's summed photon birth energy separately for material eBrem and
tagged generator FSR. A hard leg has at least 1 GeV of the specified type.
For event categories take the larger leg sum independently for each type.
Clean tracks here have **both sums exactly zero**. The Neither event category
allows both types below 1 GeV. The hard-eBrem track control requires exactly
zero tagged FSR. Truth serves as a label and reference for this analysis.

## What the ECAL observation constrains

ContinuousSimplex varies the reconstructed path coordinate s and
b = log(p_before / p_after). Positive b increases curvature magnitude.
The [transport](../Reconstruction/RecBreakpoint/src/KalmanAdapter.cpp)
and [energy projection](../Reconstruction/RecBreakpoint/src/BreakpointFitter.cpp)
use the same loss convention. The single-kick ElectronPhoton configuration
disables continuous energy loss. The [BP110 input](../Reconstruction/RecBreakpoint/src/RecBreakpoint.cpp)
is the pre-reclustering charged ECAL energy plus collected neutral ECAL energy
in the 25/200 mrad half-window. There is one scalar observation.

```text
p_after              = p_before exp(-b)
predicted eBrem      = p_ECAL [exp(b) - 1]
predicted total      = p_ECAL exp(b) + F
r                    = measured total - p_ECAL exp(b)
F at the minimum     = max(0, r)
ECAL part of -2log L = log(2 pi S) + min(0, r)^2 / S
```

Here p_ECAL is the extrapolated charged momentum at that trial and S is
the innovation variance. The [FSR profiler](../Reconstruction/RecBreakpoint/src/BeamSpotFsrFitter.cpp)
leaves the charged trajectory unchanged when r is positive. The normalization
and tracking likelihood can still vary. For r below zero, F stays at zero
and the observation updates the trajectory. Even at F = 0 the product
p_after exp(b) equals p_before. When little tracking information constrains
p_after independently, the sum alone cannot resolve b. Leakage, incomplete
collection and unrelated deposits further limit its physical interpretation.

The KF already uses the propagation distances, hit geometry and errors.
For a fixed incoming tangent, a small transverse curvature difference
changes a downstream hit position by about half the curvature difference
times the squared transverse distance from the kink. This sensitivity
vanishes near the last hit. A last-interval kink has one downstream hit.
Its location and loss can trade against each other. The relevant check is
how strongly the data distinguish that kink from zero loss. Multiplying
the existing KF likelihood by another lever-arm weight would need an
independent justification.

### Worked example with an active ECAL constraint

Job 477, event index 47, input track 6 had zero truth sums, 234 hits,
no collected neutral and 52.1120 GeV measured ECAL energy. Both FSR fits
returned F = 0. HβF put the kink in interval 232 (zero-based), at
s = 2130.52 mm, b = 0.99999943. Its saved eBrem energy was 32.9499 GeV.
Using the single-kick relation gives 19.1761 GeV just after the emission
and 52.1260 GeV before it. The Hꜰ IP electron energy was 52.1271 GeV.
The improvement Q = (−2 log L of Hꜰ) − (−2 log L of HβF) was only 0.0141.
The nonzero residual is allowed by the measurement uncertainty.

## Material identification and gate checks

Of 16,345 clean tracks, 3,571 had b > 0.99999 for HβF, including 2,540
at exactly 1, the allowed maximum. Of those 3,571, 3,526 were in the last
interval, 2,920 had fitted F = 0 and 3,486 had Q < 1. Median Q was 0.0215,
median fitted photon energy 32.61 GeV and median absolute change in electron
plus F energy relative to Hꜰ only 0.85 MeV. Hβ with F disabled also returned
b > 0.99999 on 3,026 clean tracks. Floating FSR cannot explain this alone.

For the ranking check, positives are 24,761 hard-eBrem tracks with zero
tagged FSR and negatives are the 16,345 clean tracks. Higher scores favor
material. The last column interpolates tied evaluation scores at the same
false-positive rate on the ROC curve. It describes separation, without
specifying a deployable threshold.

| Ranking variable | ROC area | Hard tracks retained at 3% clean acceptance |
|---|---:|---:|
| Increasing b | 0.589 | 1.37% |
| Increasing Q | 0.820 | 52.10% |
| Binned s and b | 0.835 | 47.56% |
| Binned Q, s and b | 0.855 | 51.76% |

Each binned score was (hard count + 0.5) / (clean count + 0.5) in a cell
using 2,718 hard and 1,839 clean development tracks. Edges use left-inclusive
bins with both exterior bins retained. The exploratory edges were
`s/mm = [50,200,500,1000,1500,1800,2100,2500]`,
`b = [1e-8,0.01,0.02,0.05,0.1,0.25,0.5,0.99999]` and
`Q = [0.05,0.2,1,2,5,10,50,200]`. Sparse cells can overfit. For example,
a combined-score cut accepting 50/1,839 clean development tracks accepted
902/16,345 clean evaluation tracks. The absolute coordinate s is measured
from the first hit and depends on path length and polar angle.

For a separate endpoint check, accept HβF on each leg passing the rule
and use Hꜰ on all other legs. This preserves floating FSR. A last-interval
fit has `breakpoint_interval[0] == hit_count - 2` under the HβF prefix.

| HβF rule | All tracks within 1% of truth pT | Pairs in 124–126 GeV | Pairs in 120–130 GeV |
|---|---:|---:|---:|
| Always | 73.27% | 31,308 | 54,485 |
| Reject last interval with b > 0.99999 | 73.29% | 31,313 | 54,486 |
| Require Q ≥ 5 and b > 0.02 | 74.89% | 31,202 | 54,409 |
| Same requirement and exclude the last interval | 74.84% | 31,204 | 54,409 |

The near-boundary veto moved 13 pairs into the narrow window and 8 out.
Use the location and bound flags to diagnose unreliable photon estimates.
A gate intended to improve recoil needs its own evaluation.

## Charged momentum and the visible energy

The pT residual uses the charged IP electron and generator pT. Effective
width is half the narrowest interval containing at least 68% of the sample.

| Fit on 24,761 hard-eBrem tracks with zero tagged FSR | Relative pT effective width | Within 1% |
|---|---:|---:|
| Baseline KF | 5.42% | 31.56% |
| H₀ | 5.58% | 31.65% |
| Hꜰ | 5.38% | 30.74% |
| Hβ | 1.50% | 60.53% |
| HβF | 2.40% | 50.79% |

For recoil, add each fitted F photon once along the fitted IP direction.
The IP electron already includes the material loss recovery. Of the 24,761
tracks above, 21,653 changed total visible energy by less than 100 MeV
between Hꜰ and HβF. Across all evaluation tracks with both F values positive,
79,056 of 79,087 met that condition. In job 466, event 190, track 11 the
electron energy rose from 35.488 to 38.379 GeV while F fell from 3.167 to
0.276 GeV. Each gave about 38.655 GeV total.

## Exploratory ECAL position test

Recoil uses nominal 240 GeV initial energy. Peak fractions below count
124–126 GeV before any display cut. Undefined recoil values count as misses.
The effective width includes physical tails. The KF excess control adds
max(0, ECAL sum − KF momentum at ECAL) along the Baseline KF IP direction.

| Method | Peak | Neither | FSR only | eBrem only | Both | 120–130 GeV | Effective width (GeV) |
|---|---:|---:|---:|---:|---:|---:|---:|
| Baseline KF | 22.52% | 62.81% | 0.43% | 18.13% | 0.16% | 45.92% | 7.143 |
| Hꜰ | 41.03% | 57.25% | 29.94% | 42.76% | 26.21% | 71.84% | 3.750 |
| HβF | 41.40% | 57.37% | 30.11% | 43.38% | 26.46% | 72.05% | 3.724 |
| KF plus excess | 41.66% | 58.46% | 30.27% | 43.33% | 26.50% | 72.03% | 3.737 |
| Scalar selector | 42.42% | 60.73% | 29.26% | 44.62% | 25.58% | 72.10% | 3.581 |
| Add measured positions | 43.51% | 62.52% | 29.79% | 45.98% | 25.65% | 72.76% | 3.338 |
| Add predicted rays as well | 43.49% | 62.47% | 29.59% | 46.02% | 25.65% | 72.91% | 3.303 |

The selector chose Baseline KF or HβF per leg. A ridge logistic fit learned
which reduced error against generator electron energy plus tagged FSR energy.
The training utility averaged exp(−error² / (2w²)) over w = 0.5, 2 and 5 GeV.
Weight each example by the absolute utility difference. The logit cut −0.5
came from five-fold comparisons on the development jobs. Application used
reconstructed variables only. Scalar inputs included the ECAL excess,
neutral energy, track and calorimeter uncertainties, direction, fitted F,
Q, b, the last-interval flag and energy differences. The position variant
added charged, neutral and combined centroid displacements from the KF
tangent along the charge-signed azimuthal normal and the perpendicular
transverse axis. The ray variant also used predicted centroid shifts from
the fitted material tangent and collinear IP F at the mean shower depth.
The positions and total energy are correlated. This was an offline selector,
not a new measurement in the KF.

With no neutral in the window, a signed shift above 3 mm occurred on
4,022/18,220 hard-eBrem tracks with zero tagged FSR and 240/15,805 clean
tracks. The position selector improved inclusive peak acceptance but lost
0.81 percentage points in Both relative to HβF. No default change is justified
without fresh validation, failed-fit coverage and explicit FSR checks.

## Reproduction inputs

Read the `breakpoint` rows by job, event and input track index. Use
`bp110_fsr_only_` and `bp110_ebrem_and_fsr_` with `minus2_log_likelihood`,
`electron_p4` and `fsr_photon_*_gev`. The joint prefix also supplies
`ebrem_log_loss`, `ebrem_path_length_mm`, `breakpoint_interval` and
`ebrem_ecal_entry_energy_GeV`. Check the pre-ECAL cluster indices in
`neutral_pfos` and the energy of the charged and collected neutral clusters
separately. Local study inputs were `per_leg.npz` and
`kf_guard_observations.npz` under `TrackingPerformanceStudies/bp_fsr_fallback_20261213`
and `electron_pt_residuals.npz` and `event_masses_by_radiation.npz` under
`TrackingPerformanceStudies/bp_z_mass_peak_20261213`. The event and track
joins were checked against the BP trees. No generated data or analysis
scripts are part of this record.
