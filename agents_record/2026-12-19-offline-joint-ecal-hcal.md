# Can HCAL improve the pre-reclustering ECAL calibration?

**Yes for the single electron. The effect on recoil is smaller.** On 34,134 test electrons the joint calibration reduced the energy width by **7.2%**. For 17,068 electron pairs it reduced the recoil width by **1.9%**. Adding the full HCAL energy to the corrected ECAL estimate increased the median energy by 0.60% relative to truth.

## What goes into the correction

Start with **A**, the CyberPFA charged ECAL cluster energy plus the neutral ECAL cluster energies in the BP window, before reclustering. The window uses |Δθ| ≤ 25 mrad and |Δφ| ≤ 200 mrad. Keep CyberPFA's original calibration. For **H**, follow the same PFOs to their distinct HCAL clusters and multiply their summed energy by four once. The PFO energy itself never enters the sum.

An ECAL shower still depositing energy in the last layers can continue into HCAL. The ECAL profile already predicts some of the missing energy. HCAL adds a measurement of how much signal actually appears behind the shower. Deposits near the ECAL cluster and in the first HCAL layers can carry different information from deposits far away or deep inside HCAL.

The joint fit predicts **one correction to A**. It uses the ECAL shower profile, H/A, the HCAL depth and angular pattern, the hit count and the concentration of energy in those hits. The corrected energy is A divided by the fitted response. A single event can receive more or less energy than with the ECAL profile alone.

### The same barrel electron as in the ECAL study

For job 285, event 44, track 24, the charged and neutral ECAL clusters give **59.944 GeV**. The linked HCAL clusters give **0.108 GeV** before scaling and **0.432 GeV** after scaling. Of that scaled signal, 0.322 GeV falls in the first three HCAL layers. The 0.432 GeV in the last ECAL layer pair happens to be nearly equal and is a separate measurement.

| Estimate | Energy [GeV] |
|---|---:|
| Direct sum A + H | 60.376 |
| ECAL profile | 60.054 |
| Joint ECAL + HCAL fit | **60.098** |
| Generator electron and its FSR | 60.140 |

The joint fit changed this electron by **+44 MeV**. That shift is the difference between two fitted estimates. It is not a universal weight for HCAL.

## Test sample

| Calorimeter input | Electron σ_eff | Median error | Absolute error above 5% | Recoil σ_eff [GeV] |
|---|---:|---:|---:|---:|
| Pre ECAL | 1.624% | −0.240% | 15.31% | 3.320 |
| Pre ECAL + HCAL, direct sum | 1.628% | +0.382% | 16.26% | 3.934 |
| ECAL profile | 0.737% | +0.005% | 7.06% | 1.887 |
| ECAL profile followed by full HCAL addition | 1.120% | +0.603% | 10.97% | 2.698 |
| ECAL profile with HCAL total as one predictor | 0.708% | +0.008% | 6.83% | 1.871 |
| **Joint ECAL + HCAL fit** | **0.685%** | **+0.009%** | **6.73%** | **1.851** |

The electron column measures the calorimeter estimate alone relative to the generator electron plus its associated FSR. Tracker eBrem is already in that reference. The recoil column uses the same offline track combination, BP110 + FSR direction, energy uncertainty prescription and isolated-photon recovery for every row. No BP fit was rerun.

### Which showers benefit?

| Test electrons | Count | ECAL profile | Joint fit |
|---|---:|---:|---:|
| Barrel | 25,885 | 0.681% | 0.634% |
| Endcap | 8,249 | 0.929% | 0.856% |
| Last ECAL pair below 0.8% of local energy | 22,419 | 0.499% | 0.482% |
| Last ECAL pair from 0.8% to below 1.5% | 6,204 | 0.687% | 0.635% |
| Last ECAL pair at least 1.5% | 5,511 | 2.086% | 1.877% |

The relative improvement rises from **3.5% to 10.0%** across the depth groups. This is consistent with sensitivity to leakage. We cannot identify the origin of each HCAL deposit from the links alone. The 260 electrons with no linked HCAL signal show no improvement.

### What changed in the peak?

The fitted double-sided Crystal Ball core narrowed from **0.267 to 0.249 GeV**. Its centre moved from 125.035 to 125.030 GeV. The number of pairs between 124 and 126 GeV rose from 9,255 to 9,292. Only 12 more pairs entered the wider 120–130 GeV window, from 13,793 to 13,805. The tails still limit the full recoil resolution.

| Evaluation group | Electron σ_eff | Recoil σ_eff [GeV] |
|---|---:|---:|
| 50 confirmation jobs | 0.714% → 0.665% | 1.841 → 1.845 |
| 100 test jobs | 0.737% → 0.685% | 1.887 → 1.851 |
| Both groups together | 0.730% → 0.678% | 1.874 → 1.850 |

Across the two groups, the width reductions are **7.2% for energy** and **1.3% for recoil**. The paired 95% intervals are 6.0–8.2% and 0.2–2.2%, respectively. The confirmation sample alone shows essentially no change in the full recoil width.

### Why the previous ECAL result was 1.831 GeV

The earlier offline estimate substituted a local crystal-bar estimate on 1,564 of 34,134 electrons. Here both main fits start from CyberPFA's cluster sum on every usable electron. Keeping the earlier substitution as a separate control, HCAL changed the electron width from 0.720% to 0.669% and recoil from 1.831 to 1.788 GeV on the test jobs. The main cluster-based result of 1.851 GeV does not beat that earlier 1.831 GeV reference.

### How to read the plots

We used 300 jobs to fit the calibration, 50 to choose the HCAL inputs and 150 to evaluate the frozen choice. Plots show the 100 test jobs. σ_eff is half the shortest interval containing 68% of all finite entries, including those outside the displayed range. Twelve recoil masses are undefined for each main calibration. The 10 ab⁻¹ weight is 7.04 fb × 10,000 fb⁻¹ divided by all 20,000 generated test events. Tables use unweighted counts.

Barrel denotes absolute cosine of the Baseline KF polar angle below 0.8. A barrel or endcap pair has both electrons in that region. All pairs includes mixed pairs. Intervals resample 200-event jobs together 2,000 times with the calibration fixed.

## December 19, 2026 · Reproduction and interpretation

The user authorized an offline HCAL test on top of the native pre-reclustering calibration. The inputs came from `higgs_eeHX_BP7D_SIMPLEX_ECAL_DEPTH_500jobs_200evt_20261219` and the REC paths in its completion manifests. No CyberPFA, BP110, run-card or installation change was made. These results concern the [offline track and profile estimate](2026-12-19-offline-track-ecal-profile.md). The [prior calibration examples](2026-12-19-offline-ecal-profile-calibration.md) document the ECAL features and reference.

### Matching and inputs

Use the job, event index and CompleteTracks index of the two selected opposite-sign production electrons. There were 98,437 such pairs in 100,000 generated events. Of the 19,705 selected pairs on the 100 test jobs, both BP110 + FSR scores were valid for 17,068. Both tracks enter the mass calculation. Two of the 34,136 legs lacked a usable profile and retained the existing fallback for the mass. The single-leg comparison needs a finite positive ECAL cluster sum and over 1 GeV in local bars.

Read `charged_calo_pfo_indices` and `collected_neutral_calo_pfo_indices` from each BP row. Check ownership and reproduce both ECAL sums against `CyberPFOPreReclustering` and `EcalClusterPreReclustering` in the matching REC event. Each charged owner must link to the input track. The selected neutral owners are trackless. Follow these same owners to `HcalClusterPreReclustering` and `HcalHitsPreReclustering`. The test adds no new HCAL-only candidates. Sum each HCAL cluster ID once per leg and check against its hit energy. No repeated or cross-leg HCAL cluster IDs were found across the 500 jobs. Cluster uniqueness does not guarantee a pure shower.

In the test legs 33,874 had positive linked HCAL energy. The scaled median was 0.270 GeV and the 90th percentile was 1.552 GeV. Decode the 48 layers as (cellID >> 9) & 63 for barrel system 22 and (cellID >> 10) & 63 for endcap system 30. Compute opening angles at the IP between HCAL hits and the nearest ECAL centroid on the same PFO. These are independent of the neutral-collection window.

### Response fit

Let L be the local digitized ECAL bar sum and r = L/A. For each of 15 r ranges in two calorimeter regions, fit log(A/E_ref) by robust, iteratively reweighted least squares on 102,001 training legs. E_ref is the production electron after generator radiation plus the birth energies of its linked FSR photons. It enters calibration and evaluation only. Use the earlier ECAL basis with a log(r) term above unity. The two main response fits retain A throughout. As in the earlier study, bound the fitted log response within ±0.12 of the training centre expressed relative to the starting energy. For r above unity the centre is shifted by log[A/(L/0.974)].

Development compared seven sets of additional HCAL predictors on 16,975 legs using the single-leg width subject to median and tail limits. The selected fit used up to 15 extra terms. They include saturated H/A at 0.012, 0.06 and 0.25, measured contributions in layers 1, 1–3, 4–6 and deeper, contributions within 30 and 60 mrad, energy in layers 1–6 within 60 mrad, two products with late ECAL activity, charged-owner HCAL energy, hit count and the square root of the sum of squared hit energies. Bins with fewer than 450 training legs retain just one HCAL predictor. Use A times the exponential of the negative predicted log response. No mass target entered the calibration or model choice.

Only the calorimeter central value varies in the main comparison. The offline track combination uses the earlier fractional errors, Baseline KF inputs, BP score, protection rule, BP direction and the same optional isolated photon. The weights can respond to the new energy difference. The individual component errors and the direction are fixed. There is no second addition of the in-window neutrals, fitted FSR or eBrem.

### Checks and limits

- The HCAL model was fixed before reading its confirmation and test performance. The earlier ECAL result on those test jobs was already known. The 2,000 paired resamples use whole jobs with seed 20261219 and fixed coefficients. The test interval for the electron reduction is 5.71–8.51% and for the recoil reduction 0.59–3.28%.
- The test recoil width before the track combination and extra photon falls from 2.273 to 2.188 GeV. The combined single-electron width falls from 0.461% to 0.442%. On all 19,705 pairs with Baseline KF replacing failed BP legs, recoil improves from 2.514 to 2.472 GeV.
- A separate response fit starting from the fixed sum A + H gives 0.755% for energy and 2.022 GeV for recoil. Giving the measured HCAL pattern its own coefficients works better. One cannot infer which particles caused individual deposits.
- The primary widths agree on the common subset of 17,056 finite masses. Both 120–130 and 123.5–128 GeV binned double-sided Crystal Ball fits converged with covariance quality 3 on the confirmation and test pairs. Narrowing the fit range changes the test core widths to 0.271 and 0.255 GeV. No significance claim is based on the fitted widths alone.
- For the separate uncertainty study, rescale the old working errors using training residual widths in bins of region, original estimated error and last-layer fraction. Test recoil changes from 1.872 to 1.836 GeV in the two cluster-based fits. The respective fractions within one assigned error are 66.90% and 66.93%. This is an offline check. A new in-filter BP measurement and its uncertainty would require a paired rerun.
- The earlier local-bar substitution control yields 1.789 to 1.793 GeV on confirmation. Pooling both evaluation groups, the substitution control improves from 1.820 to 1.790 GeV. The influence of the 4.6% substitution subset is comparable to the HCAL gain in recoil.

Local artifacts are in `TrackingPerformanceStudies/eehx_joint_ecal_hcal_20261219`. Its `REPRODUCE.md` describes input regeneration, tests and plotting. The frozen response hash for `models.json` is `4a5fa3bd95692fdaccb07dca596fe380c6618ea1456151cb92d141eac1297098`. A fresh run using the stored HCAL summaries reproduced the test leg residuals, recoil masses and numerical report exactly. All study outputs and analysis scripts remain outside Git.
