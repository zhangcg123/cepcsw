# December 19, 2026 · How we calibrate the ECAL energy of one electron

When an electron radiates a photon, the ECAL may see one merged shower
or a charged cluster and a separate neutral cluster.
For the recoil calculation we want **one energy for the electron and its
radiation**. We can estimate that total even when the two showers overlap.

## Follow one electron through the correction

Take job 285, event 44, track 24 in the barrel.

1. **Add the clusters.** CyberPFA assigns 52.313 GeV to the charged ECAL cluster. Nearby neutral ECAL clusters contribute 7.631 GeV. Their pre-reclustering sum is **59.944 GeV**.
2. **Check the same shower in the crystal bars.** The nearby bars sum to 58.570 GeV. The clusters already contain much of that signal, so adding the two sums would count energy twice. Here the bar sum is smaller, so we keep **59.944 GeV** as the starting energy.
3. **Use the shower shape to estimate the bias.** For this pattern of deposits, the fit predicts that the starting energy is about **0.18% too low**.

### What shape do the bars show?

We divide each bar’s energy by the **58.570 GeV** in all the selected bars.
These fractions tell us where the energy went. We read the shower from
front to back in nine pairs of crossed layers. Each pair measures two
perpendicular directions across the shower.

| What we measure | What this electron looks like |
|---|---|
| Where the shower peaks | Pairs 3 and 4 contain **56.51%** of the energy together. |
| How much reaches the back | Pair 8 contains **1.23%**. Pair 9 contains **0.432 GeV**, or **0.7373%**. |
| How far the shower spreads sideways | Bars more than 22 mm from the shower centre in their measured direction carry **15.78%** of the energy. Those beyond 60 mm carry **1.42%**. |

We find the energy-weighted centre separately in each direction, then
refine it twice using bars within 30 mm of the current centre. The fit
keeps the two directions separate at 22 mm. For this electron, **4.80%**
of the total bar energy lies beyond 22 mm in one view and **10.98%** in
the other. This lets the fit distinguish a shower stretched mostly in one
direction from one spread evenly in both.

### How does the shape change the energy?

For this barrel electron, the bar sum divided by the cluster sum is
**58.570 / 59.944 = 0.9771**. That selects a calibration fitted to **32,630**
other barrel electrons with ratios in the range 0.975 ≤ ratio < 0.980. We learned the
weights by comparing their starting energies with their simulated energies.

The fit predicts the logarithm of the ratio **starting energy / true energy**.
It multiplies each input by its fitted weight and adds the results.

- The last layer pair carries **0.7373%** of the bar energy. Its fraction times the fitted weight gives one term, **0.007373 × (−0.09897) = −0.000730**.
- The other 35 terms together give **−0.001106**. They include the shower depth, sideways spread, energy concentration, track angle and combinations of these quantities. Some also use the last pair.
- The sum is **−0.001836**. Taking the exponential gives **0.998166**. In other words, we expect this shower’s starting energy to be **99.817%** of the true energy.

Dividing out that predicted response gives **59.944 / 0.998166 = 60.054 GeV**.
The **+0.110 GeV** correction comes from the whole pattern. The 0.432 GeV
in the last pair is already part of the shower.

We pass **60.054 GeV** and its estimated uncertainty of **0.128 GeV** to
the track combination. The uncertainty tells it how much to trust the
corrected energy.

We can now check the answer against the simulated energy of the electron
and its radiation, **60.140 GeV**. We kept this event out of the calibration
fit and used its true energy only for this check.

## Why the shape helps

Two showers can have the same cluster sum. One may have faded by the last
layer while the other is still depositing energy there. We use a separate
simulation sample to learn how far the measured energy typically falls
below or above the true value for each pattern. The correction can go in either
direction. It does not require a separate energy estimate for the photon.

**Where tracking enters.** The track tells us where to look in the ECAL.
Once we have the corrected energy and its uncertainty, we combine it with
the Baseline KF momentum offline. We retain the BP110 + FSR direction and
likelihood information. The fitted kink, Kalman states and installed ECAL
measurement stay unchanged. The [companion study](http://127.0.0.1:8000/eehx_track_ecal_profile_20261219/)
explains the combination and the separate recovery of isolated photons.

## How to read the plots

- In **Recoil controls**, compare **No response fit** with **Full estimate**. On the same 17,068 electron pairs, the correction narrows the recoil width σ_eff from **2.892 to 1.831 GeV**.
- In **Energy controls**, compare **Starting energy** with **Profile fit**. This isolates the change in one electron’s ECAL energy before combining it with the track.
- In the **barrel and endcap depth plots**, points farther right have a larger share of energy in the last pair of layers. Points below zero indicate a typical underestimate, and points above zero indicate an overestimate.

## Which energy enters the correction?

| Symbol | What is measured |
|---|---|
| A · cluster sum | Original CyberPFA pre-reclustering charged ECAL energy plus the collected neutral ECAL energies. The window about the KF entrance has half-widths of 25 mrad in θ and 200 mrad in φ. |
| D · BP depth | Charged energy after the installed BP depth correction plus the same neutrals. The installed correction requires an eligible single charged cluster and an empty neutral window. D is a comparison. |
| H · local deposit | Sum of the two readout ends of each selected digitized ECAL bar, counted once per bar. This is a second view of much of the energy in A. |
| U · starting energy | Use A for H ≤ A. Use H divided by 0.974 for H > A. The factor 0.974 is a fixed empirical scale for this starting value. |
| C · profile fit | Correct U for the expected response given the shower profile and the ratio r = H/A. This C enters the offline track combination. |

**Never add A and H.** A already includes CyberPFA's cluster corrections.
The offline method starts before the installed BP depth correction, which
avoids applying that correction twice. Of 34,134 usable test legs, 32,570
start with A and 1,564 start with H divided by 0.974. The second case can
recover energy absent from an assigned cluster. A nearby unrelated deposit
can produce the same signature.

### How the local deposit is built

1. Read ECALBarrel and ECALEndcaps. Pair the two ends with the same cell ID and keep positive total bar energies. Preselect bars within 0.405 rad of either leg's KF direction at the IP, entry ray or charged centroid ray.
2. Give each bar to the nearer leg by the smallest angle to those three directions. A bar has at most one owner. The KF entry is used for the association. Two other rays define the integration region.
3. At each bar's depth, project the KF IP direction and the ray from the IP to the charged centroid. In the barrel use azimuthal arc length and z at that radius. In the endcap use x and y at that z. Span the interval between the two projected points in each coordinate.
4. Extend the interval by 150 mm on each side in the measured coordinate. In the less precise coordinate add a further 110 or 140 mm in the barrel, depending on orientation, or 170 mm in the endcap. Sum the accepted bars to obtain H.

The calibration requires finite positive A and H above 1 GeV. The two
unusable test legs both keep the KF energy. The general fallback for
missing A and H above 1 GeV takes the larger of KF energy and H/0.974.

### What the response fit learns

The training target E_ref is the generator electron energy **after FSR and
before material loss**, plus the birth energies of its linked generator FSR
photons. The electron energy already includes the energy later transferred
to material eBrem. Adding eBrem again would double count it. The single-leg
energy plot labels this same reference E_gen.

$$
y=\ln(U/E_{\rm ref}),\qquad \widehat{y}=\sum_j \beta_j x_j,\qquad C=U\exp(-\widehat{y}).
$$

When a measured profile tends to underestimate energy, the predicted log
response is negative and the correction raises U. A positive response
lowers it. The fit can correct either sign.

- Group showers by region and by 15 intervals in H/A. More than half the local bar energy in the barrel selects the barrel calibration. The other showers use the endcap calibration.
- For the nine crossed layer pairs, record the energy shares of both views, the last and penultimate pair fractions and the depth centroid. Add angle, energy outside the dominant module, lateral tails, early shower concentration and low-energy bar fractions.
- Fit a robust linear combination of these measured quantities and fixed transformations in each group. The 300 training jobs provided 51,003 valid pairs and 102,001 usable legs. The 30 groups use 2–36 terms each, 866 coefficients in total. Clip the predicted log response to the training median in that group ±0.12.
- At application time only reconstructed quantities enter the energy estimate. Truth defines the production-electron sample, the training targets and the performance checks. Neither the Z mass nor the Higgs mass enters the correction.

### Two examples from the reserved jobs

All energies are in GeV. The identifiers are job, zero-based event and
input track. These values stop at C, before combining with KF.

| Track | A | H | U | Predicted log response × 100 | C | E_ref |
|---|---:|---:|---:|---:|---:|---:|
| 285 / 44 / 24 | 59.944 | 58.570 | 59.944 | −0.184 | 60.054 | 60.140 |
| 2 / 0 / 16 | 48.889 | 66.092 | 67.856 | −6.211 | 72.204 | 74.604 |

The first A includes 7.631 GeV of collected neutral ECAL energy. In the
second example the switch to the local deposit supplies most of the
change. The fitted correction adds another 4.35 GeV and still leaves an
underestimate of 2.40 GeV.

## What happens when we remove one ingredient?

On the same 17,068 eeHX pairs, switching on the fitted ECAL response
narrows the recoil σ_eff from **2.892 to 1.831 GeV** with both the track
combination and isolated photon recovery enabled. The reduction is
**36.7%** (95% paired interval 34.7–38.5%). The fitted core also narrows
from 0.475 to 0.266 GeV.

Every row uses the same pairs. The event counts are unweighted. The third
column is the core width from a double-sided Crystal Ball fit over 120–130 GeV.

| Offline estimate | Recoil σ_eff [GeV] | Core σ [GeV] | Events at 124–126 GeV | Events at 120–130 GeV |
|---|---:|---:|---:|---:|
| Full estimate | **1.831** | 0.266 | **9,318** | 13,827 |
| Remove fitted ECAL response | 2.892 | 0.475 | 7,586 | 13,088 |
| Remove KF energy combination | 2.066 | 0.330 | 8,619 | 13,836 |
| Remove extra photon | 1.981 | 0.262 | 9,117 | 13,529 |

The three increases in σ_eff are **1.061, 0.236 and 0.150 GeV**.
They overlap because changing the ECAL energy also changes its compatibility
with the track. Adding the three differences would give a misleading total.

We also tried all six orders of adding the three ingredients, starting with
the uncorrected offline energy **U** at the BP direction (3.641 GeV). For each
ingredient we averaged the reduction at the step where it was added.

| Ingredient | Average reduction [GeV] | Share of the 3.641 → 1.831 GeV reduction |
|---|---:|---:|
| Fitted ECAL response | 1.245 | 68.8% (66.9–70.8%) |
| Baseline KF energy combination | 0.400 | 22.1% (20.2–23.8%) |
| Additional isolated photon | 0.166 | 9.2% (7.7–10.7%) |

**The starting point matters.** The production BP110 + FSR result is
3.625 GeV. The earlier two ECAL checks gave 2.699 GeV. Both use different
energy estimators. The 68.8% describes the three switches inside the new
offline calculation. It cannot be assigned directly to either earlier result.
Starting instead from the installed ECAL energy at the same direction
(3.933 GeV), the complete change of ECAL energy accounts for 73.3% of that
reduction. In this second test the ECAL change also includes choosing U.
With tracking and photon recovery on, substituting the installed ECAL
measurement for C gives 3.186 GeV, versus 1.831 GeV with C.

## How much comes from the shower shape?

For this check we repeated the calibration on the original training jobs
with progressively more inputs. All rows retain the nominal ECAL uncertainty,
track combination rules and extra photon candidates. The first numerical
column measures the single-leg residual before combining with the track.

| Response model | Single-leg σ_eff [%] | Final recoil σ_eff [GeV] |
|---|---:|---:|
| U, no fitted response | 1.522 | 2.892 |
| One constant per region and H/A interval | 1.337 | 2.325 |
| Also use the last layer pair | 1.090 | 2.195 |
| Up to nine terms including angle and depth | 0.968 | 2.003 |
| Full profile, up to 36 terms | 0.720 | 1.831 |

A region and ratio correction alone removes 0.567 GeV. The remaining
profile terms remove another 0.494 GeV in this order. The full fit uses
correlated inputs. This comparison cannot isolate true energy leakage
from clustering losses or unrelated activity.

| Test legs | Legs | Installed ECAL D σ_eff [%] | Offline ECAL C σ_eff [%] |
|---|---:|---:|---:|
| All usable | 34,134 | 1.394 | 0.720 |
| Barrel | 27,435 | 1.293 | 0.699 |
| Endcap | 6,699 | 2.127 | 0.803 |
| Empty neutral window | 27,219 | 1.124 | 0.596 |
| At least one collected neutral | 6,915 | 2.939 | 1.389 |
| Installed correction active | 21,730 | 0.566 | 0.408 |
| Installed correction bypassed | 12,404 | 4.678 | 1.706 |

The depth plots show median energy bias in bins of the last pair's share
of H. In the 3–5% bin the barrel median moves from −2.31% for U to −0.07%
for C. The endcap moves from +1.86% to −0.58%. The remaining endcap bias
deserves further study. Points use the median horizontal coordinate. Error
bars span the 16th to 84th percentiles of 1,000 resamples by job. The plots
stop at 5% and omit 952 barrel and 210 endcap legs from the display only.

## Energy correction and measurement uncertainty

The offline combination uses a working fractional ECAL uncertainty. Begin
with the training width of the log residual in that group, limited to
0.15–18%. For 0.82 < H/A ≤ 1 use the following expression with C in GeV.

$$
s_C^2 = 0.0024^2\frac{45}{C} + \left[0.18\,\mathrm{clip}(0.978-H/C,0,0.35)\right]^2 .
$$

The main comparison freezes this uncertainty at its nominal per-leg value,
even when substituting U. The track combination then recomputes its pull
and can change how much weight it gives KF. This isolates the fitted
central energy while retaining the same uncertainty information.

Two checks give the same ordering. Recomputing the central-band uncertainty
with U gives 2.777 GeV before the correction. Using the simple fractional law
0.011/√E + 0.004 on the total ECAL estimate gives 3.039 GeV with U and
1.883 GeV with C. The extra gain from using the profile uncertainty with C
is 0.052 GeV. Only **57.3%** of usable legs lie within one assigned scale in
log energy. Treat these as working weights pending a coverage study.

## Which events need the other ingredients?

Each flag requires ≥1 GeV summed birth energy of that radiation type on
either electron. The two flags can come from different legs. All widths
below are full-spectrum recoil σ_eff in GeV.

| Category | Pairs | No response fit | No KF energy | No extra photon | Full |
|---|---:|---:|---:|---:|---:|
| Neither | 3,892 | 1.493 | 1.471 | 0.844 | 0.853 |
| eBrem only | 7,338 | 2.625 | 1.688 | 1.424 | 1.419 |
| FSR only | 2,165 | 3.709 | 2.988 | 3.760 | 2.974 |
| Both | 3,673 | 4.238 | 3.123 | 3.839 | 3.124 |

For eBrem only, the fitted ECAL response does most of the work. For neither,
the track combination matters about as much as the calibration. For FSR only,
recovering the extra photon is at least as important in this comparison.
The extra photon mainly helps the tails. Its effect on the fitted core
is small.

## Sample and interpretation

The 500 eeHX jobs at 240 GeV split into 300 for calibration, 50 for
development, 50 for confirmation and 100 reserved for this comparison.
Those 100 jobs contain 20,000 generated events, 19,705 selected pairs and
17,068 pairs with valid fits on both legs. The same simulation has been
used for earlier exploratory studies. This is an offline diagnostic on a
fixed sample. Testing the correction inside the BP likelihood would require
a separate paired refit and an uncertainty model accounting for shared input.

σ_eff is half the shortest interval containing at least 68% of finite
values, using the full distribution. No mass cut selects the sample. With
all eight variants restricted to the same 17,054 finite events, the primary
comparison gives 2.892 → 1.830 GeV. The quoted 95% intervals resample 100
whole jobs together 2,000 times at fixed coefficients. The recoil display
uses 0.1 GeV bins and 3.52 expected events per generated event at 10 ab⁻¹
from a 7.04 fb cross section. The energy and depth plots use unweighted legs.

## Reproduction and fit specification

See the [local calibration page](http://127.0.0.1:8000/eehx_ecal_calibration_breakdown_20261219/),
the [offline track combination](2026-12-19-offline-track-ecal-profile.md)
and the [installed BP correction](../Reconstruction/RecBreakpoint/docs/ecal-depth-calibration.md).
The two local analysis directories are under `TrackingPerformanceStudies/`.

- `eehx_track_ecal_profile_20261219/` contains the frozen inputs, the reconstructed bar geometry in `readout.py`, training in `calibrate.py`, the ordered basis and inference in `estimate.py` and the job split in `rebuild.py`. The SHA-256 of `calibration.json` is `8a28a8b55b91852591148d6700d51c036bbb9cb359ca632704c7fb27319ea97b`.
- `eehx_ecal_calibration_breakdown_20261219/` contains `REPRODUCE.md`, the new analysis, cached auxiliary inputs, uncertainty estimates and plots. Both studies' input and result manifests were checked. The data and scripts are local analysis artifacts outside Git.

Use the ECAL-only `higgs_eeHX_BP7D_SIMPLEX_ECAL_DEPTH_500jobs_200evt_20261219`
production. Match by job, event and input track, in positron then electron
order. For all 19,705 selected pairs, the charged input before the installed
correction and the neutral sum were checked directly against the flat files.
The saved charged energy and correction status agreed exactly with a second
cache. D uses `charged_calo_energy`. A uses `charged_ecal_input_energy`.
For both, add the energy of the unique collected neutral indices. The parent
study checked that neither leg reuses an assigned cluster ID.

### Response intervals

Each entry is training legs / fitted coefficients. Include the lower edge
and exclude the upper edge. The starting-energy branch uses A at exactly
r = 1. The barrel and endcap fits use 82,006 and 19,995 legs respectively.

| H/A | Barrel | Endcap |
|---|---:|---:|
| 0–0.70 | 174 / 2 | 390 / 9 |
| 0.70–0.80 | 1,260 / 36 | 1,191 / 36 |
| 0.80–0.85 | 1,891 / 36 | 883 / 36 |
| 0.85–0.90 | 4,062 / 36 | 1,173 / 36 |
| 0.90–0.925 | 4,133 / 36 | 940 / 36 |
| 0.925–0.95 | 7,325 / 36 | 1,969 / 36 |
| 0.95–0.96 | 6,251 / 36 | 1,706 / 36 |
| 0.96–0.97 | 10,454 / 36 | 4,140 / 36 |
| 0.97–0.975 | 6,827 / 36 | 5,804 / 36 |
| 0.975–0.98 | 32,630 / 36 | 501 / 20 |
| 0.98–0.986 | 2,144 / 36 | 146 / 2 |
| 0.986–1 | 1,016 / 36 | 146 / 2 |
| 1–1.05 | 1,111 / 36 | 213 / 9 |
| 1.05–1.30 | 1,073 / 36 | 280 / 9 |
| 1.30–∞ | 1,655 / 36 | 513 / 21 |

Each model uses the first n terms of the same ordered list. Require at least
90 training legs. Use 2 terms for 90–179 legs, 9 terms for 180–449 and
min(36, floor(N/24)) for 450 or more. The first terms are the intercept,
the last pair fraction capped at 0.085, clipped ratio, incidence angle,
depth centroid, penultimate pair fraction capped at 0.135, angle times
last-pair fraction, a second clipped last-pair term and the seventh pair
fraction. The later terms include the ratio of squared last-pair fraction
to penultimate fraction plus 0.002, both module coordinates, lateral tails
beyond 22, 60 and 100 mm, concentration, early fractions and the four
separate view fractions of the final two pairs. The angle proxy uses
absolute KF longitudinal momentum divided by energy in the barrel, and
one minus this quantity in the endcap.

For each group, start the coefficient vector at zero. Set the soft L1
scale t to max(0.0006, 0.18 σ_eff(y)). Reweight residuals e = y − Xβ
by 1 / √(1 + (e/t)²). Solve the weighted normal equations with 0.0005
added to every diagonal, including the intercept. Stop at 32 steps or
when the largest absolute coefficient change falls below 2 × 10⁻⁸.
Store the dimension, coefficients, working fractional scale, population
and median y. The initial scale estimate uses residuals before the
per-prediction clip. All 866 coefficients were reproduced within the
specified absolute and relative tolerances of 5 × 10⁻⁹. The restricted
fits use the same training jobs and refit the retained terms. They are
diagnostics after the original study, with no change to the frozen model.

### Matched controls

The eight combinations retain the same BP110 + FSR direction, track inputs,
profile uncertainties and eligible photon four-vectors. Substituting U
recomputes the track-to-energy pull. Removing the KF energy combination
uses U or C directly, including on the 390 legs where the nominal rule
protects K. The calorimeter region still uses KF geometry. Turning off
photon recovery drops only the separate isolated candidate (672 pairs).
The neutrals in A remain. No variant adds the fitted FSR four-vector again.

| ECAL input | KF energy | Extra photon | σ_eff [GeV] | Core σ [GeV] | 124–126 GeV |
|---|---|---|---:|---:|---:|
| U | Off | Off | 3.641 | 0.658 | 5,863 |
| C | Off | Off | 2.217 | 0.326 | 8,428 |
| U | On | Off | 3.081 | 0.475 | 7,415 |
| C | On | Off | 1.981 | 0.262 | 9,117 |
| U | Off | On | 3.464 | 0.661 | 6,003 |
| C | Off | On | 2.066 | 0.330 | 8,619 |
| U | On | On | 2.892 | 0.475 | 7,586 |
| C | On | On | 1.831 | 0.266 | 9,318 |

The 120–130 GeV core fits converged with covariance quality 3 and no flagged
boundary parameters. Replacing U by C with KF and extra photon enabled
moves the fitted mean from 125.220 to 125.033 GeV. The σ_eff of reconstructed
minus generator recoil mass falls from 1.418 to 0.709 GeV. If undefined
masses count as misses when finding the 68% interval, the absolute spectrum
widths are 2.903 and 1.837 GeV. Resampling includes each job's two-leg pairs
together. The intervals omit calibration and detector systematic uncertainty.
