# BP110 resolved and partially merged showers, 22 December 2026

**Decision.** Leave C₀, its error and the production fit unchanged.
The resolved shower measurement often changes how the fit shares energy
between the electron and FSR. The present trials show no clear improvement
in recoil mass. The partly merged shower covariance is unreliable for
multiple photons. A threshold on overlapping photon rays corrected some
FSR mistakes at the cost of more hard eBrem mistakes.

The [gallery](http://127.0.0.1:8000/bp110_joint_resolved_20261222/) and
[December 22 review](http://127.0.0.1:8000/daily/2026-12-22/) show seven
figures. The [earlier pilot](2026-12-22-bp110-material-prior-pilot.md)
describes the location prior and the initial neutral observation. The
[BP110 discussion](../Reconstruction/RecBreakpoint/docs/c0-bp110-discussion.md)
distinguishes production from the offline estimator. The [1.338 GeV
reference](2026-12-21-recoil-1338-reference.md) records the historical
estimator.

This is an offline comparison on eeHX with ISR and FSR. The likelihood of the calibrated sum C₀ is unchanged. For one charged and one resolved neutral cluster, we also use their angular offsets and relative energies to update the electron, the material loss and FSR in a joint calculation.

**Resolution** is half the width of the narrowest interval containing at least 68% of all finite reconstructed recoil masses. No mass window is imposed for that calculation. The native check measures what changes when the position and loss are refitted. The larger historical check measures what changes when they are held fixed. Neither comparison uses the later C₁ track-guided energy calibration.

## Does the additional shower measurement improve recoil?

**The fit changes the estimated electron and FSR energies substantially on some tracks. The recoil width shows no clear improvement.** In 69 of the 70 cases where the fitted electron energy moved by more than 100 MeV, the fitted FSR energy moved in the opposite direction.

We selected 16 pairs in each of 12 additional jobs before looking at the results. Each pair has at least one electron with a separate neutral above 1 GeV. There are **192 pairs and 209 qualifying electrons**. This selection favors difficult events. The widths in this table describe that subset. They cannot be compared directly to the inclusive 1.33 GeV goal.

Both columns use the same offline BP110 control with integrated FSR, a DD4hep location prior and a weighted combination of material and no-kink candidates. The new column also uses the measured cluster separation and relative energy **inside each Simplex trial**. Both fits repeat the KF and RTS calculation as the position and loss move.

| Recoil stage | Sum alone, GeV | With shower information, GeV | Change in MeV, paired 95% interval | Large errors |
|---|---:|---:|---:|---:|
| Direct BP110 combination | 2.535 | 2.563 | +28 [−238, +522] | 24 → 24 |
| After separate recovery | 2.337 | 2.126 | −211 [−566, +290] | 18 → 19 |
| After the soft Z update | 2.091 | 2.093 | +2 [−337, +258] | 15 → 16 |

We resampled the same complete events in both columns 2,000 times. All three intervals include zero. A large error means an invalid mass or a deviation of at least 5 GeV from the generated recoil against the electrons and tagged FSR. All 192 pairs had finite masses in both reconstructions. The bare Baseline KF width in this selected sample was 16.257 GeV.

One qualifying track, job 395, event 64, track 24, failed under every candidate. Both arms retained Baseline KF for that track. The other 208 qualifying tracks gave all three candidates with the new shower information. The two samples of 112 and 96 pairs used in the earlier location study had only 49 qualifying pairs between them. The 1.059 GeV width on the 96 pairs was unchanged. These earlier samples and the new 192 pairs are disjoint. The broader historical confirmation analysis has already used the jobs supplying the 192 pairs.

### Where does the extra information go?

The electron energy moved by more than 1 GeV on **29** tracks. The electron plus FSR energy moved by that much on only **9**. Of the 70 electron changes above 100 MeV, 33 left the total within 50 MeV of its previous value. The median absolute change in direct recoil mass was 19.3 MeV. We also rescaled each original electron plus FSR four-vector to its new fitted energy while holding its momentum-to-energy ratio and direction fixed. The resulting mass differed from the full update by a median absolute 0.016 MeV.

For these 209 electrons the width of the relative pT residual decreased from 11.64% to 10.80%. The paired change was −0.84 percentage points, with a 95% interval of −3.13 to +1.85. The median absolute error increased from 2.45% to 2.65%. Nine errors above 5% were corrected and eight were introduced.

| Truth radiation per electron | Electrons | pT error above 5%, sum alone | With shower information | Also favor tracking when rays overlap |
|---|---:|---:|---:|---:|
| Neither above 1 GeV | 8 | 0 | 0 | 0 |
| Only eBrem above 1 GeV | 92 | 46 | 48 | 58 |
| Only FSR above 1 GeV | 66 | 21 | 19 | 1 |
| Both above 1 GeV | 43 | 26 | 25 | 19 |
| Total | 209 | 93 | 92 | 78 |

The last column is a separate test. When two plausible photon predictions overlap, use only tracking and beam evidence to weight the material and no-kink candidates. The track metric improves overall, at the cost of ten new large errors on hard eBrem alone. The direct recoil width increases from 2.563 to 2.761 GeV. After the soft Z update it changes from 2.093 to 2.056 GeV. Neither change establishes a recoil benefit.

**Why did this rule behave differently at fixed sites?** We checked the identical 209 job, event and track keys. At the archived solutions, 71 tracks passed the availability, ray and energy requirements. Only 22 also passed the angular overlap requirement. After refitting, 143 passed the preliminary requirements and 78 passed the angular requirement. Only 17 triggered the rule in both studies. With no material prior the refit still triggered it 94 times. The candidates change which tracks reach the decision. An angular threshold chosen at one set of solutions does not transfer reliably to the other.

### Is one of the model assumptions hiding an improvement?

* Of 84 qualifying electrons with a leading hard truth emission inside the fitted path, the ordinary continuous search placed 21 within 20 mm. Including the DD4hep prior raised this to 35. With the new shower measurement those counts were 19 and 31. Better location estimates alone did not guarantee better recoil.
* Without the location prior, the combined final width changed from 2.001 to 1.834 GeV. With only the no-kink candidate it changed from 2.088 to 1.820 GeV. The paired 95% intervals on these changes were −454 to +181 MeV and −492 to +40 MeV. These are exploratory checks, too uncertain to select a winner.
* At some locations the search missed a better score. Rescoring the alternative solution found without the prior under the same prior recovered better scores on 13 control and 15 new tracks. The resulting final widths were 2.094 and 2.093 GeV.
* The neutral's largest simulated contribution came from the electron on 61 tracks, eBrem on 76, FSR on 64 and other sources on 8. The native ECAL weights inherit crystal-bar sharing. They indicate energy attribution and cannot certify a unique photon identity.


## What goes into a Simplex trial

For one electron, the matched pre-reclustering charged cluster and one neutral cluster can look like two showers. We require exactly one collected neutral above 1 GeV, exactly one matched charged cluster and no shared neutral. Both fits use **one** calibrated C₀ energy and its installed uncertainty. The primary fit remains ECAL-only. Linked early HCAL light can indicate leakage through the existing C₀ correction. No HCAL energy is added.

1. For a proposed material position s and log momentum loss b, run the native tracker and beam constraint. The tracker determines a trajectory with a change of curvature at s. The momentum decrease gives a tangent photon prediction. The no-kink candidate skips this change.
2. Compare the observed angular displacement of the neutral from the charged cluster and the logarithm of their energy ratio with the prediction. Use bending-signed Δφ and Δθ in mrad, based on the directions from the IP to the two centroids. For eBrem, extrapolate the tangent from the trial emission. For FSR, start with the electron direction at the IP. Both displacements use the projected electron position at ECAL.
3. Allow the neutral to be associated with eBrem, FSR or neither. Both photons can be present in the event, even though only one can explain the observed neutral in a given component of this model. An unavailable material projection supplies no evidence for eBrem. The model also allows zero FSR and no material emission.
4. Integrate the FSR energy and the tracker energy fluctuation together. Score this trial with the resulting joint likelihood. Use its mean and covariance to update the trajectory and its RTS smoothing. Repeat as the optimizer changes s and b. The measured neutral is already in C₀. We never add its energy again.

### How the same ECAL energy enters only once

Let h be the pre-update prediction at the ECAL, equal to the electron momentum there times exp(b) in the single-kick approximation. Let V be the propagated variance of h and R the squared C₀ uncertainty. Let t represent a fluctuation in h in units of √V. For an FSR energy F, the predicted total is

```text
T = h + √V t + F
u = (C₀ − T) / √R
y = (signed Δφ, Δθ, log(E_neutral / E_charged))
```

The observation has two parts. The first is the Gaussian measurement of the total. The second asks how plausible y is **given that total-energy residual u**. The calibrated photon distributions of y shift and change width with u. For a photon with proposed energy E, the energy contrast is centered around log[E / (T − E)]. The model includes correlations among the two angles and the energy fraction. In the unrelated component, a broad distribution describes y.

At each trial, weight these alternatives and average over F and t. The FSR prior has a zero-energy component and eleven positive bins. The photon weights use the previously fitted regional frequencies times E²/(E² + 1 GeV²). The remaining weight belongs to the broad component. These are provisional weights. The normalization of the existing energy likelihood stays in the score.

The first two moments of t and F determine the shift and uncertainty. Their covariance is important because increasing one can decrease the other. The native scalar KF update and a covariance correction carry these moments to the track. We vary the predicted positions along the track's energy uncertainty using the correlations with the IP, the material point and ECAL. The remaining positional spread is empirical. This approximates the full spatial covariance.

### One neutral, two credible explanations

In job 26, event 32, track 19, the measured neutral carries **7.95 GeV** and lies **26.98 mrad** away in signed azimuth. The no-kink fit predicts FSR at 25.00 mrad with 8.87 GeV. The material fit predicts eBrem at 24.28 mrad with 8.87 GeV. These are predictions at their own fitted points. The observed energy and angle fit both explanations.

| Electron in the direct combination | Electron energy, GeV | FSR energy, GeV | Sum, GeV |
|---|---:|---:|---:|
| Control | 38.711 | 8.882 | 47.593 |
| With shower information | 47.511 | 0.075 | 47.586 |
| Simulation reference | 38.654 | 8.926 | 47.580 |

The new fit assigns almost 9 GeV to the wrong component. The change in their sum is about **8 MeV**. The simulated track has no tagged eBrem. A resolved neutral therefore does not identify its source on its own.

## How to read the comparison

Both arms use integrated FSR and the same location prior. The location prior smooths the DD4hep radiation-length distribution over 20 mm, normalizes along the reconstructed path and retains a 10% uniform component. The two material searches use identical starts. The direct result combines the material and no-kink candidates using tracker and full-likelihood gains. If only one succeeds it is used. If both fail we retain Baseline KF. Earlier tracker safeguards stay active. The original combination also uses cluster geometry to reduce the weight of some material solutions. To test sensitivity to reusing that geometry, we removed the older angular preference for these electrons in both fits. The final widths were then 2.091 and 2.095 GeV.

The next step optionally recovers one unused cluster or uses a track fallback. The last step applies the existing two-electron update with a soft constraint on the dielectron mass. No Higgs mass constraint enters. The recoil is calculated at 240 GeV using the fitted electrons and their FSR four-vectors. The electron at the IP already contains its fitted material loss. The offline C₁ stage is absent.

The native tests use the same REC inputs as the new production. We checked 4,112 C₀ measurements and errors in 12 completed production jobs against the offline inputs. They agree within floating-point precision. The private reruns leave production and the installed fitter unchanged.

## How much reach does the resolved measurement have?

For a larger test, start with the **same archived material solutions** used for the C₀ study. The input pairs passed the existing BP validity and electron selections. No new location search runs here. Keep each original loss estimate, including its local adjustment. Keep C₀ and its error unchanged. Apply the new angular and energy sharing measurement to the no-kink and material candidates at those points.

Use the saved material photon ray from the relevant fit, the Baseline KF entrance for the electron and the stored electron direction at the IP for FSR. Use the measured bend to orient the azimuth. Hold the directions fixed through this update. The stored trajectory gives an approximate inverse momentum response. The old location can still reflect the former energy calibration. The native rerun above addresses that limitation on a smaller sample.

| Historical sample | Pairs before cuts on mass | Qualifying pairs | Qualifying electrons | Above 4% error | Other unchanged | Updated electrons |
|---|---:|---:|---:|---:|---:|---:|
| Test | 17,068 | 4,678 | 5,024 | 309 | 16 | 4,699 |
| Confirmation | 8,465 | 2,321 | 2,491 | 196 | 6 | 2,289 |

Above 4% relative C₀ uncertainty, retain the previous free-FSR fallback. We also keep the control if either original candidate is unavailable, the response is numerically unstable or either new candidate fails the linearization check. Two new candidate updates failed that check on the test sample and one on confirmation. When the material photon projection is missing, its specific angular term is switched off. Every pair stays in the evaluation.

| Pairs | Stage | Sum alone, GeV | With shower information, GeV | Change in MeV, paired 95% interval |
|---|---|---:|---:|---:|
| 17,068 | BP110 blend | 1.81192 | 1.80673 | −5.19 [−14.33, +5.13] |
| 17,068 | After recovery | 1.45581 | 1.45033 | −5.48 [−14.69, +4.06] |
| 17,068 | After soft Z | 1.42735 | 1.42214 | −5.20 [−11.80, +3.43] |
| 8,465 | BP110 blend | 1.76802 | 1.75940 | −8.62 [−23.23, +4.12] |
| 8,465 | After recovery | 1.49943 | 1.49312 | −6.31 [−17.37, +6.32] |
| 8,465 | After soft Z | 1.48527 | 1.48377 | −1.51 [−12.90, +12.76] |

The intervals resample complete jobs 2,000 times. Omitting the older angular preference for the affected tracks in both arms moves the final changes to −3.41 and −0.97 MeV. The number of large errors in the recovered electron plus FSR energy falls on both samples. Almost as many electron momentum errors are introduced as removed.

| Among qualifying electrons | Test, sum → shower | Confirmation, sum → shower |
|---|---:|---:|
| Electron + FSR energy wrong by more than 1 GeV | 866 → 858 | 449 → 431 |
| FSR alone wrong by more than 1 GeV | 2,486 → 2,481 | 1,285 → 1,274 |
| Electron pT wrong by more than 5% | 1,814 → 1,812 | 928 → 928 |

**One failure matters at this precision.** The test sample has one nonphysical direct mass and two after recovery under either method. Confirmation has no invalid direct mass. In job 97, event 182 the direct masses are 124.54 and 124.37 GeV. The downstream recovery adds the same 49.68 GeV cluster to track 1. The control falls to 4.82 GeV and the new recoil mass squared becomes −14.70 GeV². This is the one additional invalid mass. On the 8,464 pairs with finite mass in both reconstructions, the final widths are **1.48384 and 1.48377 GeV**. Their difference is −0.08 MeV with a paired interval of −12.06 to +13.57 MeV.

For the test sample, large mass errors after the soft Z update change from 628 to 626. For confirmation, both have 304. Those counts include invalid masses and errors of at least 5 GeV relative to the generated recoil against the electron pair and its tagged FSR. The width itself uses each finite reconstructed distribution before any mass window.

### A trade-off behind the inclusive numbers

Use the total eBrem photon energy at birth and the total tagged FSR energy for each electron. A hard contribution is above 1 GeV. This split is for evaluation only.

| Qualifying electron | Test tracks | pT error above 5%, sum → shower | Confirmation tracks | pT error above 5%, sum → shower |
|---|---:|---:|---:|---:|
| Neither hard | 241 | 0 → 0 | 118 | 0 → 0 |
| Hard eBrem alone | 2,276 | 1,404 → 1,410 | 1,159 | 747 → 750 |
| Hard FSR alone | 1,529 | 51 → 43 | 739 | 14 → 12 |
| Both hard | 978 | 359 → 359 | 475 | 167 → 166 |

The same distinction shows up in fitted FSR. On tracks with hard eBrem alone, FSR errors over 1 GeV change from 1,526 to 1,541 and from 815 to 818. On tracks with hard FSR alone, they change from 340 to 321 and from 181 to 169. These counts describe the subset with one resolved neutral above 1 GeV. They do not measure the efficiency of finding a photon.

### Letting the tracker decide when the rays overlap

We tested a simple rule from the first 49 pairs. Consider fits where the no-kink candidate predicts over 1 GeV of FSR, the material candidate predicts over 1 GeV of eBrem and the two electron energies differ by more than 1 GeV. Compare the predicted photon directions using both angular coordinates, corrected for the measured centroid biases. If they differ by less than one pooled angular spread, let the tracker and beam likelihood alone decide how much weight to give the material candidate. Both candidate fits still use C₀.

| Among tracks that trigger this rule | Test | Confirmation |
|---|---:|---:|
| Tracks | 655 | 305 |
| pT errors above 5% before → after the rule | 314 → 338 | 154 → 168 |
| Fixed errors | 28 | 12 |
| New errors | 52 | 26 |
| Change in the error fraction, percentage points | +3.66 [+0.95, +6.35] | +4.59 [+0.34, +8.77] |

This rule produces a net 43 and 22 more errors on hard eBrem alone, while preventing 22 and 7 errors on hard FSR alone. The total is worse in both samples. A track with an early material loss can have little evidence for it in the hits. Giving the tracking evidence exclusive control in ambiguous cases loses genuine material radiation.

## Partially merged showers in the barrel

**Can one cluster supply two useful measurements?** We want the distance between the shower axes and the fraction of energy carried by the smaller shower. Those two estimates can move together. For example, increasing the separation can make a weaker second shower fit the same shoulder in the measured energy distribution.

The December 18 analytic fit compares one shower with two showers in the nine azimuthal ECAL planes. Each shower has a narrow core and a wider halo. The model accounts for bar widths and gaps. Its two axes share a tilt and the energy fraction may vary with depth. A split is accepted if the improvement in the first three planes passes the original cut. No tracking prediction steers that fit.

The 100 test jobs provided 22,911 barrel electron candidates with no collected neutral in the pre-reclustering window. The other electron in each event is unrestricted. A missing neutral does not establish that the photon merged with the electron. The fit reported 3,299 splits. It accepted 26 of 3,600 tracks with no tagged eBrem or FSR.

### What the two axes measure

For the first check, require exactly one tagged photon, both ECAL entrances and photon energy above 1 GeV at entry. The truth distance is the electron entry radius times the absolute wrapped azimuthal difference at entry, in mm. The measurement starts with the distance between the fitted axes at the energy-weighted mean depth. The smaller share is the smaller entry energy divided by the sum of the two entry energies. The fit does not assume which shower came from the photon.

| Reference | All eligible | Accepted | Fraction | Median distance error | Median share error |
|---|---:|---:|---:|---:|---:|
| eBrem, below 15.2 mm | 566 | 33 | 5.8% | 2.84 mm | 3.58 percentage points |
| eBrem, at least 15.2 mm | 437 | 297 | 68.0% | 1.73 mm | 1.11 percentage points |
| All eBrem | 1,003 | 330 | 32.9% | 1.81 mm | 1.24 percentage points |
| All FSR | 431 | 145 | 33.6% | 2.04 mm | 0.74 percentage points |

All errors in this table are absolute errors on accepted splits. The plot includes 475 such splits. Ten truth separations above 65 mm are beyond the displayed axes and remain in the statistics. This table uses the azimuthal separation. The earlier December 18 table used three-dimensional distance.

### How to read the uncertainty check

We estimate the median bias, spreads and correlation in each measured-distance interval using 50 development jobs. The boundaries are 22.8 and 38.0 mm. Another 50 jobs set the size of the joint ellipse intended to contain 68% of the measurements. The original single-photon errors cover 357 of 475 single-photon splits. On a wider sample, they cover 1,537 of 2,135 cases with one hard photon and 248 of 807 with several. Here a hard photon has **birth** energy above 1 GeV. A track with one hard photon may also have soft photons.

For the second plot we calibrate again using single and multiple photons together. We use the leading photon at birth as the reference when both it and the electron have a recorded ECAL entry and the photon enters with more than 1 GeV. Of the 3,299 reported splits, 2,942 have this reference. The other 357 remain in the split count.

The first estimate uses fitted distance alone. The second also measures how closely the predicted fractions reproduce the observed fraction of energy in every strip. We sum the log of the observed-to-model fraction ratio weighted by measured energy. We separate better and poorer profile fits at the development median within each distance interval.

| Test group | Tracks | Distance only | With profile agreement |
|---|---:|---:|---:|
| Better profile fit | 1,611 | 78.2% | 69.6% |
| Poorer profile fit | 1,331 | 56.3% | 67.8% |
| One hard photon | 2,135 | 79.4% | 80.4% |
| Several hard photons | 807 | 38.8% | 38.0% |

These rows show two different partitions of the same 2,942 tracks. **The profile identifies less reliable measurements.** It does not settle whether the second shower corresponds to the leading photon. The typical uncertainty region grows for poorer profiles. Across all tracks, its mean area increases by about 51%. The second plot is exploratory. We have kept these partially merged measurements outside the BP110 update.

## FSR probability in the full historical samples

Keep the existing C₀ energy, its uncertainty, the fixed material locations and the subsequent reconstruction steps. Replace the two FSR spectra for tracks with and without a neutral by eight spectra. Split by barrel or endcap and by zero neutrals, one neutral up to 1 GeV, one above 1 GeV, or several neutrals. All twelve photon-fraction bins and the training split stay the same. No extra angular or energy-sharing score is used here.

| Pairs | Stage | Original width | New width | Change in MeV, paired 95% interval |
|---|---|---:|---:|---:|
| 17,068 | Direct | 1.81192 GeV | 1.81181 GeV | −0.11 [−4.55, +5.71] |
| 17,068 | After recovery and soft Z update | 1.42735 GeV | 1.42903 GeV | +1.69 [−5.09, +4.75] |
| 8,465 | Direct | 1.76802 GeV | 1.76807 GeV | +0.05 [−7.80, +4.35] |
| 8,465 | After recovery and soft Z update | 1.48527 GeV | 1.48455 GeV | −0.72 [−8.31, +5.12] |

The FSR bin predictions improved slightly on both samples. The changes in recoil width were consistent with zero. These paired intervals use 2,000 resamples of complete jobs. The 17,068-pair set contains one invalid direct mass and two invalid final masses under both choices. The other set has no invalid masses. The widths use all finite masses before any mass window. This test replays the historical C₀ calculation at fixed sites. The new native Simplex trials are separate.

## What if the shape informs the FSR probability?

An accepted split tells us that energy may be shared. It leaves open whether the second shower comes from eBrem, FSR or another source. On the barrel sample with no collected neutral, sort the measured shower into four classes. Keep unresolved showers in their own class. For accepted splits, use smaller energy shares below 10%, from 10% to below 30%, and at least 30%.

Use 50 development jobs to estimate how often each shape and FSR fraction occur together. Allow that distribution to vary smoothly with the standardized residual of the existing energy sum, since the same deposits contribute to both measurements. In a second version also allow dependence on material radiation. During training, the two material classes use the 1 GeV truth threshold. During reconstruction, interpolate using B²/(B² + 1 GeV²), where B is the proposed material photon energy. The no-kink fit uses B = 0. This test reuses the archived sites and the C₀ measurement once. It does not insert a fitted separation as an additional independent KF hit.

| Accepted splits | Error threshold | Original | Shape | Shape and fitted material loss |
|---|---|---:|---:|---:|
| 2,766 test tracks | Electron + FSR energy above 1 GeV error | 398 | 363 | 357 |
| | FSR above 1 GeV error | 1,002 | 1,063 | 1,045 |
| | Electron pT above 5% error | 420 | 423 | 422 |
| 1,388 confirmation tracks | Electron + FSR energy above 1 GeV error | 200 | 181 | 177 |
| | FSR above 1 GeV error | 472 | 501 | 496 |
| | Electron pT above 5% error | 186 | 188 | 189 |

The profile reduces large errors on the sum while increasing errors on the FSR contribution. For example, among 1,650 test tracks with hard eBrem and at most 1 GeV of FSR, large FSR errors rise from 641 to 694. Among 591 with hard FSR and at most 1 GeV of eBrem, they fall from 167 to 150.

On all pairs, the final width changes from 1.427 to 1.442 GeV on the test sample and from 1.485 to 1.477 GeV on confirmation. The effects have opposite signs. This follow-up was motivated by the observed errors. Its confirmation jobs were already used in the earlier shower study. It remains exploratory.

## How much of the earlier 1.338 GeV result came from these events?

The earlier analysis used a second track-guided energy correction C₁ and a different combination of measurements. To see which events accounted for the difference, substitute the final result of that older analysis for selected **whole pairs** in the archived C₀ calculation. Keep every other pair unchanged and recalculate the inclusive width.

| Where the earlier C₁ result is substituted | Test, GeV | Confirmation, GeV |
|---|---:|---:|
| Nowhere, C₀ calculation throughout | 1.427 | 1.485 |
| Only pairs eligible for this resolved measurement | 1.378 | 1.443 |
| Only the remaining pairs | 1.392 | 1.390 |
| Everywhere | 1.338 | 1.350 |

This comparison uses the older result as a benchmark. It cannot isolate C₁ from the rest of that reconstruction. The gain from switching only the eligible pairs was 49 MeV on test and 42 MeV on confirmation. Improving these pairs matters, but the earlier result also gained on the rest of the sample. The widths of mixed samples do not add linearly.

**Next test.** Keep C₀ and its uncertainty fixed. Check when the measured shower pattern predicts a bias in the *total* energy accepted by the fit, after accounting for the existing C₀ residual. That question is distinct from deciding which photon produced a particular cluster. Require a reduction in the dressed energy error and the recoil width before making any change to production.

## Which fit and which events

All native reruns used
`higgs_eeHX_ISRFSRON_REC_ECALTRUTH_500jobs_200evt_20261112`.
The original sample identifies the reconstructed production electrons
using simulation. Their truth radiation and direction never set a trial
site, loss or photon identity. The independent measurement check used
completed outputs from
`higgs_eeHX_BP7D_SIMPLEX_C0_500jobs_200evt_20261222`.
The archived solutions used
`higgs_eeHX_BP7D_SIMPLEX_ECAL_DEPTH_500jobs_200evt_20261219`
and the frozen C₀ replay inputs. The December 19 correction sets the
history of those sites. It does not supply the C₀ energy used here.

For the additional native measurement test, seed 8320261222 selected
jobs 8, 156, 181, 186, 235, 242, 334, 353, 395, 428, 462 and 464 out
of the 38 remaining jobs. Job, zero-based event and input track index
identify each electron. The predeclared comparison in `preflight.md`
holds fixed the prior and the two fits' starts. The following comparisons
include the original samples so the small earlier width can be traced.

| Native sample | Pairs | Qualifying electrons | Direct control → joint, GeV | Final control → joint, GeV |
|---|---:|---:|---:|---:|
| Initial four jobs | 112 | 35 | 1.58321 → 1.58321 | 1.21955 → 1.26214 |
| Earlier twelve follow-up jobs | 96 | 19 | 1.41703 → 1.41622 | 1.05913 → 1.05913 |
| Subset of those two studies with at least one qualifying electron | 49 | 54 | 1.69661 → 1.60988 | 1.25421 → 1.30344 |
| Additional twelve jobs, resolved pairs only | 192 | 209 | 2.53522 → 2.56306 | 2.09148 → 2.09314 |

Rotating the FSR direction towards the measured neutral according to
its association probability at fixed energy gives 2.08828 GeV. These
are post-fit diagnostics. Neither is used in the primary comparison.

The true number of photons in a reconstructed cluster remains uncertain.
Among 208 qualifying material solutions with the prior, the following
table compares the largest contributor by inherited cluster weight with
the largest probability in the joint shower model. The calibration
describes event classes, so these numbers do not estimate the efficiency
for finding a unique photon.

| Largest simulated contribution | Broad component | eBrem | FSR |
|---|---:|---:|---:|
| Emitting electron or other | 35 | 27 | 7 |
| eBrem | 17 | 32 | 26 |
| FSR | 13 | 23 | 28 |

## Checks on the numerical procedure

* The scalar limit without the additional measurement reproduced the
  analytic moments and score on 600 inputs. All 183 earlier controls
  matched on 61 legs. Twenty-one inactive results matched exactly.
  The other 162 joint outcomes were valid. In job 2, events 0, 11, 16,
  17 and 122, automatic starts reproduced all 60 outcomes. Omitting
  unused fits reproduced the remaining 39 outcomes.
* For 384 tracks and 209 eligible shower inputs there were 1,779 fit
  requests. The six failures all belong to job 395, event 64, track 24.
  Both no-kink solutions failed the FSR energy consistency check. Both
  versions of each material fit had no finite starting vertex. This
  leaves 624 accepted new endpoints, out of 627 requested.
* An independent SciPy integral changed the fitted FSR mean by at most
  3.93 × 10⁻⁸ GeV on those 624 endpoints and the score by at most
  1.72 × 10⁻⁶. The smallest eigenvalue of the normalized joint
  covariance was 0.01069. Recomputing the DD4hep density from 320,737
  material samples along 384 tracks reproduced the material scores
  at 1,182 active solutions within 3 × 10⁻¹⁴.
* Jobs 235, 242 and 353 of the offline test were interrupted. We
  resumed from an overlapping event and checked byte equality on the
  overlap for each. The replay verifies every requested result or
  recorded failure. The reason for interruption was not established.
* On 4,112 matching selected tracks across 12 completed production jobs,
  the largest C₀ energy and error differences were 2.85 × 10⁻¹⁴ and
  1.51 × 10⁻¹⁴ GeV or less. Thirty-four tracks overlapped the native
  trial lists. Checksums of the 60 BP source files and the installed
  library were unchanged.

The repeated samples help diagnose the mechanism. We have no fresh
background or off-shell Z check and no independent demonstration that
this model meets the inclusive target. The exploratory rules are
unsuitable for production selection on this evidence.

## Numerical checks and reproduction

Private C++ probes compiled into a scratch directory used the same REC
inputs and the default installation for unchanged libraries. They did not
modify the package, its steering, the default binaries or the running
C₀ production. The development source revision was `da3513e`. No
additional Condor jobs were submitted.

The dedicated study folder under `TrackingPerformanceStudies/` is
`bp110_joint_resolved_20261222/`. The two archives below are local
analysis products. The check regenerates summary numbers and figures
from stored fit outputs. It does not rerun trajectory transport. A full
native rerun also needs the original CEPCSW build and the November REC
files. The extracted `joint/README.md` lists the individual checks,
probe sources and input conventions.

```bash
here=TrackingPerformanceStudies/eehx_track_guided_recoil_20261220/inputs
scratch=$(mktemp -d /tmp/bp110-resolved.XXXXXXXX)
tar -xzf "$here/bp110_material_prior_20261222.tar.gz" -C "$scratch"
tar -xzf "$here/bp110_joint_resolved_20261222.tar.gz" -C "$scratch"
bash "$scratch/joint/replay.sh" > "$scratch/validation.log" 2>&1
grep 'Reproduced' "$scratch/validation.log"
```

Both extracts were replayed in a clean temporary directory. Eleven
material-prior references and 29 joint-study JSON references reproduced.
The seven plots matched byte for byte. The files are uncommitted local
analysis artifacts. The stored SHA-256 digests are below.

```text
7027881af7f83327e6f474824d792da63108fceb3322f12901b8db9e30cd814d  bp110_material_prior_20261222.tar.gz
d643625d88ed8ae86b841936cdf1483f8e44d8c20e9219280195134f51e9f855  bp110_joint_resolved_20261222.tar.gz
```
