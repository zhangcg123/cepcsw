# Five measured shower ratios for the offline eeHX energy calibration

20 December 2026 · Matched comparison after the BP110 fit, using the existing Dec 19 production on branch `breakpoint-7d`.

**Five measured ratios retain 89% of the improvement in single-electron energy width and 91% in recoil width** achieved by the [Dec 19 full calibration](2026-12-19-offline-joint-ecal-hcal.md). The most useful extra information in this test was how the shower energy was shared across ECAL modules and staves. The full fit still gave narrower distributions.

| Energy estimate | Electron σ_eff / E | Electrons beyond ±5% | Recoil σ_eff | Recoil peak core σ | Pairs in 124–126 GeV |
|---|---:|---:|---:|---:|---:|
| Pre ECAL | 1.624% | 15.31% | 3.320 GeV | 0.465 GeV | 7,374 |
| Five ratios | 0.788% | 7.97% | 1.981 GeV | 0.265 GeV | 9,078 |
| Full fit | 0.685% | 6.73% | 1.851 GeV | 0.249 GeV | 9,292 |

For the electron width, the fraction retained is (1.624 − 0.788) / (1.624 − 0.685). The denominator is the improvement from pre ECAL to the full fit. The same calculation gives the recoil fraction. Paired 95% intervals are 87–91% and 88–94% respectively.

The electron panel shows the calorimeter estimate before combining it with momentum. The recoil panel applies the **same offline track combination** to each energy estimate. σ_eff is half the shortest interval containing 68% of all finite values, including those outside the plots. The core σ comes from a double-sided Crystal Ball fit over 120–130 GeV. The long tails make these two widths quite different.

## The five measurements

Start with **A**, the sum of the pre-reclustering charged ECAL cluster energy and the selected neutral ECAL cluster energies. CyberPFA has already calibrated them. We take A before BP applies its own depth correction. The neutral collection uses half-widths of 25 mrad in θ and 200 mrad in φ.

**L** is the sum of digitized crystal-bar energies in the local shower region. The track projection and charged cluster centre locate that region. A and L describe many of the same deposits. We compare them through their ratio and never add them together.

| Input | What we measure | Why the measurement helps |
|---|---|---|
| r | Local bar sum L divided by cluster sum A | Checks whether the local readout and the assigned energy agree. |
| f | Energy in the last crossed ECAL layer pair divided by L | A shower that is still active at the back may extend beyond ECAL. |
| h | Four times the nearby energy in HCAL layers 1–6 divided by A | A signal just behind the ECAL gives a second indication of leakage. |
| M | Fraction of L outside the highest-energy module ID in the barrel, or part ID in the endcap | Measures sharing across one detector division. |
| S | Fraction of L outside the highest-energy stave ID | Measures sharing across the other division. |

For h, we use HCAL hits in clusters linked to the same charged and selected neutral PFOs. A hit must be within 60 mrad of an ECAL centroid on its own PFO, measured from the IP. Multiplication by four sets the HCAL scale. The fit decides how much correction to apply. We add no separate HCAL energy afterward.

## Why measure boundary sharing?

Consider barrel showers with less than 1% of their local energy in the last ECAL pair and less than 1% outside the leading module. The table shows median energy residuals on the test sample. Only the stave sharing selection changes between rows.

| Outside leading stave | Electrons | Local bars L | CyberPFA sum A | Five ratios | Full fit |
|---|---:|---:|---:|---:|---:|
| Less than 0.1% | 6,977 | −2.43% | −0.22% | +0.01% | +0.01% |
| 40% to below 50% | 306 | −8.52% | +2.02% | −0.39% | −0.13% |

**The local bar sum can be low while the calibrated cluster sum is already high.** Increasing A whenever L looks low could make the second group worse. The two sharing measurements help interpret this disagreement. They do not prove that a particular shower crossed a dead gap. Radiation and nearby particles can also distribute energy across several detector segments.

## Follow one electron through the correction

For the same barrel electron as on Dec 19, job 285, event 44, track 24, A is 59.944 GeV. We predict the logarithm of the correction, so a positive value raises the energy.

$$
\ln\!\left(\frac{E_{\rm corr}}{A}\right) = c+w\ln r+bf+dh+G_M(M)+G_S(S)
$$

| Contribution | Measurement | Contribution to 100 × log correction |
|---|---:|---:|
| Constant for this group | — | +1.0044 |
| Local to assigned energy | r = 0.977079 | −1.0472 |
| Last ECAL pair | f = 0.007373 | +0.2170 |
| Early nearby HCAL | h = 0.004606 | +0.2035 |
| Module sharing | M = 0.000026 | +0.0004 |
| Stave sharing | S = 0.000263 | +0.0115 |
| **Sum** | | **+0.3896** |

We get **59.944 × exp(0.003896) = 60.178 GeV**. The full fit gave 60.098 GeV. The simulated reference is 60.140 GeV. This example explains the arithmetic. The table at the top compares the full test sample.

**How many parameters are fitted?** There are five measured ratios and eight coefficients per group. Each sharing function G has two straight segments with a slope change at 6.5% and becomes flat at 25%. We cap f at 8.5% and h at 4%. The weight w lies between zero and one. The depth, HCAL and sharing slopes are nonnegative within a group.

We use separate coefficients for showers with most local energy in the barrel or in the endcap. Each region has four r ranges divided at 0.95, 0.975 and 1. This gives **64 response coefficients** across the detector. The full fit uses 1,238 across 30 groups, with 50 inputs in a typical well-populated group. Both methods estimate their coefficients from simulation.

## Which terms earn their place?

We removed one source of information at a time, refit on the same training jobs and kept the track combination fixed. Positive changes mean a wider distribution. The ranges are paired 95% intervals from 2,000 resamples of the 100 test jobs.

| Removed from the five-ratio fit | Increase in electron width, percentage points | Increase in recoil width, GeV |
|---|---:|---:|
| Both ECAL sharing fractions | +0.202 [0.185, 0.219] | +0.171 [0.123, 0.211] |
| Nearby HCAL | +0.046 [0.035, 0.058] | +0.020 [−0.007, 0.043] |
| Last ECAL pair | +0.004 [−0.006, 0.013] | +0.039 [0.014, 0.053] |

The HCAL term improved the single-electron width. **The recoil gain from HCAL alone is uncertain** on these jobs. The full ECAL-only profile from Dec 19 reached 0.737% and 1.887 GeV, ahead of the compact joint fit.

### How much does the grouping matter?

As a follow-up check we used the same five ratios with fewer sets of coefficients. A single formula with eight common coefficients gave 1.076% and 2.322 GeV. Separate barrel and endcap coefficients gave 0.999% and 2.247 GeV. Allowing a different response in the four ranges of r accounts for much of the remaining gain. This introduces a possible jump at a range boundary.

### Can a small change in the measurement cause a large jump?

We tested the two sets of coefficients immediately on either side of r = 0.95. We kept each electron’s other four measurements fixed. Among 848 test electrons within 0.0025 of that boundary, **258 would see the correction change by more than 1%** if they crossed it. This is a sensitivity test. It does not say that 258 electrons were measured incorrectly.

We then fitted a continuous correction. Its slope in log r can change at each boundary, but the two sides meet. The influence of the depth, HCAL and sharing terms changes gradually with r. This second check was designed after looking at the first results.

| Five-ratio treatment | Response coefficients | Electron σ_eff / E | Recoil σ_eff | Pairs in 124–126 GeV |
|---|---:|---:|---:|---:|
| Separate ranges, shown in plots | 64 | 0.788% | 1.981 GeV | 9,078 |
| Continuous, fixed shower slopes in each region | 22 | 0.903% | 2.113 GeV | 8,868 |
| Continuous, shower slopes vary with r | 58 | **0.771%** | **1.975 GeV** | **9,128** |

The 58-coefficient version narrows the electron width by 0.017 percentage points, with a paired 95% interval of 0.008 to 0.026. Its 0.006 GeV recoil improvement is compatible with zero (−0.011 to +0.024 GeV). We prefer continuity for stability. The 50 confirmation jobs gave 0.762% and 1.939 GeV for this version. We have checked continuity in r at fixed detector region. The choice of detector region remains discrete.

## What stays fixed

The 100 test jobs generated 20,000 eeHX events. We found 19,705 selected electron pairs, including 17,068 with valid BP110 + floating FSR scores on both tracks. Of their 34,136 electrons, 34,134 had usable calorimeter inputs. The other two retain the existing fallback in the mass calculation. All three recoil curves use the same pairs. There were 14, 5 and 12 undefined masses respectively. We count those as missed events. The recoil histogram weight is 7.04 fb × 10,000 fb⁻¹ / 20,000 = 3.52 per event. Table counts are unweighted.

The energy reference is the generator electron after FSR plus its associated FSR photons at birth. Tracker eBrem is already included in the electron energy at the IP. Truth selects the production electrons and supplies the simulation reference. The prediction uses reconstructed quantities.

Before combining with track momentum or recovering an extra isolated photon, we can also place the calorimeter energy on the saved BP direction. In that case the three recoil widths are 4.123, 2.482 and 2.188 GeV respectively.

We keep Baseline KF momentum, the saved BP110 + floating FSR direction and score, the original uncertainty prescription, the rule that protects compatible KF tracks and the same isolated-photon recovery. The weights can change when the energy difference changes. This is an offline combination after tracking. **We did not refit BP110.**

The plotted track combination still uses the Dec 19 uncertainty model. For the five-ratio energy estimate, only 55.0% of absolute log energy errors fall within its quoted scale. An independent check used the 68th percentile of the absolute log error in each of the eight training groups. Test coverage became 67.9% and the recoil width became 1.932 GeV. The 124–126 GeV count fell from 9,078 to 8,916. A smaller 68% width can therefore coexist with fewer events near the peak.

The training set contained 102,001 electrons from 300 jobs. We chose the form on 50 development jobs, then checked it on 50 confirmation jobs and the 100 test jobs. The confirmation sample gave 0.774% and 1.960 GeV. All groups are disjoint by job. The earlier reference results on these data were already known. The quoted intervals keep the fitted coefficients fixed. This is a retrospective simulation study.

## Audit and reproduction

The archived study is in `TrackingPerformanceStudies/eehx_five_ratios_20261220/`. See its `REPRODUCE.md` and the [Dec 19 input provenance](2026-12-19-offline-joint-ecal-hcal.md). All saved scripts, coefficient files, figures, job-level statistics and gallery metadata stay outside Git. Only this record is tracked.

- The source campaign is `higgs_eeHX_BP7D_SIMPLEX_ECAL_DEPTH_500jobs_200evt_20261219`. We reused the Dec 19 offline profiles, linked HCAL summaries, split indices and response benchmarks. No production software, run card, default installation or batch was changed for this check.
- The electron correction uses a positive finite A and L above 1 GeV. The local energy counts both ends of each crystal bar once. M and S are each one minus the largest fraction of L in the corresponding readout ID. The two grouping indices use barrel module and stave, or endcap part and stave. No truth energy, radiation category or recoil mass enters the prediction.
- The fit minimizes a robust residual in log energy. At each iteration with residual vector e, assign weights 1 / sqrt(1 + (e / scale)²). The scale is the larger of 0.0006 and 0.18 times the effective width of the log training target in the fit group. The diagonal regularization is 0.0005. The bounded solve stops at an absolute coefficient change below 2 × 10⁻⁸ or after 32 iterations. Both sharing functions start at zero. The first coefficient multiplies min(u, 0.065), the second multiplies min(u, 0.25) − min(u, 0.065).
- The continuous follow-up replaces the intercept and independently fitted slopes of log r in each range by a common intercept per region and four joined linear segments. Each base slope is bounded between zero and one. For the 58-coefficient model, interpolate the six shower slopes linearly between r = 0.9375, 0.9625, 0.9875 and 1.0125, holding the first or last slope set outside those nodes. The 22-coefficient check shares one set of six slopes per region. We tested the limits on both sides of all seven nodes. This enforces continuity in r only. It does not impose global monotonicity on the full correction.
- With all 19,705 selected test pairs and Baseline KF substituted for invalid BP legs, the three recoil widths are 4.252, 2.639 and 2.472 GeV. When requiring finite masses for all compared estimates, 17,053 pairs remain and give 3.320, 1.977 and 1.849 GeV. The primary ranking is unchanged.
- The archived test and confirmation electron and recoil arrays for pre ECAL, full ECAL and full joint calibration were reproduced exactly. A second fit reproduced the compact coefficients. A clean replay reproduced 49 electron, 27 recoil and 13 fallback arrays, plus both figure rasters. All 20 double-sided Crystal Ball cross-checks, covering the 120–130 and 123.5–128 GeV fit windows on both evaluation sets for five variants, returned status 0 and covariance quality 3. The narrower-window core sigmas for pre ECAL, five ratios and full joint are 0.469, 0.267 and 0.255 GeV.
- The original five-ratio coefficient file including reduced fits has SHA-256 `790e85758d3edac3edf7fe3e6e5863386c2b26ec748ff6eff82825ece774b0e2`. The two continuous follow-up fits are in the file with SHA-256 `119f171ad3c31a64d52a33c0e319be5d5ea70faecb162b50ad670f8d7db14652`. The follow-up design used the observed sensitivity near r cutoffs. The same test sample cannot independently validate that design.
