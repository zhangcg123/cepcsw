# How we recalibrate one electron using ECAL and HCAL

**We keep CyberPFA’s calibrated cluster energies and estimate one further correction for each electron.** In the barrel example below, the ECAL clusters sum to 59.944 GeV. The linked HCAL signal is 0.432 GeV after scaling. The joint fit gives **60.098 GeV**. Why does it add only 0.154 GeV to the ECAL sum?

The last ECAL layers and the first HCAL layers can both tell us about the same escaping shower. A deposit in HCAL can also come from a different particle. For a given pattern in both detectors, we ask **how high or low the ECAL sum tends to be**. Simulated electrons let us measure that bias.

## 1. What we read from one electron

| Symbol | Measurement | Barrel example |
|---|---|---:|
| **A** | Charged ECAL cluster and selected neutral ECAL clusters before reclustering | 59.944 GeV |
| **L** | Local digitized ECAL crystal bars, summed over both views | 58.570 GeV |
| **H** | Energy of the associated HCAL clusters, scaled by four | 0.432 GeV |

**A is the starting energy.** In job 285, event 44, track 24, the charged cluster gives 52.313 GeV and the neutral clusters give 7.631 GeV. We read the ECAL cluster energies at the input to BP, before BP applies its own depth correction. CyberPFA’s native corrections are already included. The BP window extends 25 mrad on either side in θ and 200 mrad on either side in φ.

**L describes the shower in the crystal readout.** For each bar we sum its two readout ends. We associate the bar with the closer electron using the track direction, ECAL entry and charged cluster centre. We then keep bars near the region between the projected track direction and the charged cluster, allowing for the length of the bar. Many of these deposits already contribute to A. Adding L to A would count them twice.

**H comes from the same particle-flow objects (PFOs).** We follow the charged and selected neutral PFOs to their HCAL clusters, count each cluster once and multiply their raw energy sum of 0.108 GeV by four. We never add the PFO’s own energy. The factor of four sets the scale of the HCAL input. The fit determines how this signal changes the answer.

## 2. What the shower tells us

We group the ECAL readout into nine pairs of crossed layers. The last pair measures deposits in two perpendicular views, u and v. Three ratios help explain the procedure.

$$
f_9=\frac{E_{9,u}+E_{9,v}}{L},\qquad r=\frac{L}{A},\qquad h=\frac{H}{A}
$$

- **f₉ measures how much of the shower is still visible at the back.** Here the last pair contains 0.43184 GeV, or 0.737% of L. A large fraction suggests that the shower may continue into HCAL.
- **r compares nearby deposits with assigned clusters.** Here r is 0.9771. It can exceed one when the local bars contain more energy than the assigned clusters. The local and clustered measurements cover different areas.
- **h measures the size of the HCAL signal relative to the ECAL sum.** Here h is 0.721%. The scaled HCAL signal of 0.43209 GeV happens to be close to the last ECAL pair’s energy. They are separate measurements.

The fit also uses where that energy appears. Of the 0.432 GeV in HCAL, **0.322 GeV lies in layers 1–3** and **0.248 GeV lies within 30 mrad** of the nearest ECAL cluster on the same PFO. The angle is measured between rays from the interaction point. A hit can satisfy both conditions. These overlapping measurements describe the pattern and are never summed as independent energies.

## 3. How we determine the calibration

### Learn the response from simulation

For a training electron, **E_ref** is the generator electron energy after FSR plus the birth energies of its associated FSR photons. The electron still has its full energy before traversing the tracker. Adding its tracker eBrem photons again would double count their energy. We estimate the total energy of the electron and its radiation without assigning each hit to a particular photon.

For each training electron i, we know the measured ECAL sum Aᵢ and the reference energy. Their ratio is the calorimeter response. We fit its logarithm so the correction is multiplicative. A 1% deficit has the same meaning at 30 and 70 GeV.

$$
y_i=\ln\!\left(\frac{A_i}{E_{{\rm ref},i}}\right),\qquad g_i=\beta_0+\sum_{j=1}^{p}\beta_j x_{ij}
$$

**i selects one electron. j selects one quantity measured or calculated for that electron.** Imagine a spreadsheet with one electron per row. Moving across a row changes j. Moving down a column changes i. The symbol ∑ means “add the terms across this row.” The number p counts the input columns. A single layer can contribute to several columns, and a single column can combine several layers.

### Read one row of the calibration

For the barrel example, p = 50. The first electron’s prediction is

$$
g_1=\beta_0+\beta_1 x_{1,1}+\beta_2 x_{1,2}+\cdots+\beta_{50}x_{1,50}
$$

The constant β₀ enters once. Each column has its own coefficient βⱼ, shared by all electrons in the same calibration group. **xᵢⱼ comes from this electron’s measurements. βⱼ comes from the calibration sample.** The sum predicts the log response gᵢ. The measured log response yᵢ involves truth and is available in simulation.

Here are six columns for two simulated barrel electrons from different test events. Both have 0.975 ≤ r < 0.980. Their ECAL sums are 59.944 and 60.017 GeV, and their scaled HCAL signals are 0.432 and 0.431 GeV. We picked the second example for its similar measured A, H and r. The table gives dimensionless inputs. The caps on these six columns leave both examples unchanged.

| Electron i | j = 1 | j = 2 | j = 5 | j = 37 | j = 39 | j = 44 |
|---|---:|---:|---:|---:|---:|---:|
| Input | Last pair | r − 0.95 | Previous pair | H/A | Joint pattern | Nearby HCAL / A |
| 1 · job 285, event 44, track 24 | 0.007373 | 0.027079 | 0.012296 | 0.007208 | 0.002126 | 0.004134 |
| 2 · job 111, event 91, track 4 | 0.010345 | 0.026995 | 0.025554 | 0.007177 | 0.002970 | 0.003596 |
| **Shared βⱼ** | +0.000220 | −0.723019 | +0.034259 | +0.044770 | −0.051983 | −0.185099 |

**Read across row 1.** The last ECAL pair accounts for 0.7373% of the local bar energy L. Column 2 uses the centred value 0.977079 − 0.95. The two numbers describe different aspects of the same shower.

**Read down column 44.** The scaled HCAL energy within 30 mrad of a linked ECAL cluster is 0.4134% of A for electron 1 and 0.3596% for electron 2. Both values multiply the same coefficient, −0.185099. Section 4 works through that multiplication.

Using all 50 inputs, we predict corrections of **+154 MeV and +227 MeV**. The two showers differ in depth, angle and lateral spread. The difference between their corrections reflects the full pattern. The full numerical example is in `TrackingPerformanceStudies/eehx_joint_ecal_hcal_20261219/INPUTS.md`.

### Why the shower shape carries information about missing energy

An energetic electron radiates photons, which can convert into electron–positron pairs. Successive generations carry less energy per particle. Energy deposition rises to a maximum and then falls as ionization takes over. The starting point and depth of maximum fluctuate. Two showers with the same incident energy can leave different amounts of energy beyond a calorimeter of fixed thickness. See the [PDG review of electromagnetic cascades, section 34.5](https://pdg.lbl.gov/2024/reviews/rpp2024-rev-passage-particles-matter.pdf#page=27).

**What is happening at the back of ECAL?** The last pair measures how much energy is still being deposited. The preceding pair tells us how quickly this activity is falling. A shower that is still active near the exit can deposit energy in the first HCAL layers. A signal far from that direction or deep in HCAL gives weaker evidence for this interpretation. Another particle in the event can also contribute.

**Why combine two measurements in one column?** Column 39 asks whether a sizable HCAL signal coincides with a shower that is still active at the back of ECAL.

$$
x_{i,39}=\underbrace{\min(h_i,0.06)}_{\text{HCAL fraction}}\;\underbrace{\min(40\,f_{i,9},1)}_{\text{late ECAL activity}}
$$

For electron 1 the factors are 0.007208 and 0.295. For electron 2 they are 0.007177 and 0.414. The HCAL fractions are almost identical, yet the product is about 40% larger for electron 2. Multiplying by β₃₉ gives contributions of −0.000111 and −0.000154 to g. This term alone explains only a small part of the difference between the two predictions.

The factor 40 makes the second factor reach its maximum at f₉ = 2.5%. We chose this cap to limit the influence of unusually large last-layer signals. The correction changes continuously across the cap. The fit never has to decide whether a particular hit came from the electron or a nearby photon.

**Why include the lateral shape and angle?** At oblique incidence a particle can traverse more material in a layer, so the same layer index can correspond to a different shower depth. A broad shower can spread across a module boundary or beyond the assigned clusters. Comparing L with A tests whether the local readout and the selected clusters agree. The two transverse views help distinguish a compact deposit from a wide one. These measurements can flag a residual bias after CyberPFA calibration. They cannot determine which particle supplied every hit.

### How the ECAL deficit changes with depth

We checked **4,858 test electrons** in this same barrel group with 50 ≤ A < 70 GeV. We grouped them using the measured fraction f₉ alone within that selection. The energy error is 100 × (estimate / E_ref − 1). Each percentage below is a median over electrons.

| Last ECAL pair, f₉ | Electrons | Scaled HCAL, H/A | ECAL error before this fit | Error after joint fit |
|---|---:|---:|---:|---:|
| Below 0.5% | 2,540 | 0.229% | −0.246% | +0.015% |
| 0.5% to below 1% | 1,571 | 0.613% | −0.475% | −0.009% |
| 1% or more | 747 | 1.177% | −0.949% | +0.005% |

As the last pair’s share grows, we see more linked HCAL energy and a larger deficit in the ECAL sum. This supports using depth as a leakage indicator. The median error after calibration is close to zero in all three groups. Individual showers can still have large errors. Section 7 checks the spread and tails separately.

### Where the model comes from

There is experimental precedent for using the energy distribution across layers and the impact position. [ATLAS, section 5.1](https://arxiv.org/pdf/1407.5063#page=8) uses a shower depth weighted by the energy in each layer and measured in radiation lengths. Here we use the CEPC crystal pair index and the fractions in individual views. We chose the particular input functions, angular windows and caps for this offline CEPC study.

We use **robust linear regression**. The response is linear in the fitted coefficients. Products and capped inputs allow it to vary nonlinearly with the measured energies. Simulation supplies a target for each training electron, so this is a supervised calibration. We choose the physical inputs explicitly and fit their coefficients together. The joint fit refits the ECAL coefficients when we add HCAL.

We fit **102,001 electrons from 300 jobs** in 30 groups defined by two detector regions and 15 ranges of r. This lets the response depend on detector geometry and on how closely the cluster sum agrees with the local readout. Each electron uses **one group**. The groups have 3 to 52 coefficients each, including the constant, for 1,238 in total. Groups with less data use fewer terms. A further 50 jobs select which HCAL inputs to retain using single-electron energy errors. The fit uses no Z or recoil mass information.

### Why unusually large errors have less influence

We first estimate the coefficients and then repeatedly reduce the weight of examples that lie far from the predicted response. For electron i, we use the following weight in the next fit.

$$
w_i=\frac{1}{\sqrt{1+\left((y_i-g_i)/s\right)^2}}
$$

The scale s is fixed separately in each training group. A residual of zero receives weight 1. A residual of 5s receives about 0.20. The next weighted fit therefore follows the central response even when a few showers have very large errors. This weighting is only for fitting the coefficients. It does not reject events from the plots.

### Apply the correction to a new electron

We measure A, the ECAL profile and the linked HCAL activity. We select the coefficient set using the region and r, multiply each input by its weight and add the terms to get g. The simulation reference is no longer needed.

$$
\widehat R=\exp(g),\qquad E_{\rm cal}=\frac{A}{\widehat R}=A\,\exp(-g)
$$

If the predicted response is 0.99, the ECAL sum is expected to be 1% low and we divide it by 0.99. A response above one lowers the estimate. **A positive HCAL deposit can accompany either sign of the final correction.**

## 4. Follow the arithmetic for two electrons

### One term in the barrel fit

Return to electron 1 and **column 44**. We label this input **x_near** below. The barrel electron has r = 0.9771, in the range 0.975 ≤ r < 0.980. The calibration for this range used 32,630 other barrel electrons. Divide the scaled HCAL energy within 30 mrad of the ECAL cluster by A. The result is below this column’s cap of 0.04.

$$
x_{\rm near}=\frac{0.247832}{59.943907}=0.0041344
$$

The fitted coefficient in this group is −0.185099. Multiplying gives one contribution to the predicted log response.

$$
\beta_{\rm near}\,x_{\rm near}=(-0.185099)\,(0.0041344)=-0.0007653
$$

This term is dimensionless. Its negative sign lowers the predicted response, so by itself it would increase the corrected energy. Other terms can offset it. The coefficient cannot be interpreted as an independently measured fraction of leakage.

### Sum all the terms

Now compare barrel electron 1 with an **endcap** example from job 474, event 106, track 19. This endcap electron has no collected neutral ECAL cluster. We chose it for typical measured shower properties, without using its truth energy. Its r of 0.9685 selects the range 0.960 ≤ r < 0.970, calibrated on 4,140 other endcap electrons.

| Joint fit contribution to g | Barrel | Endcap |
|---|---:|---:|
| Constant and ECAL terms | −0.0005521 | +0.0062494 |
| HCAL energy fraction at three scales | −0.0002830 | −0.0000686 |
| HCAL depth | +0.0003237 | +0.0002533 |
| HCAL angular proximity | −0.0017990 | −0.0032207 |
| Late ECAL activity combined with HCAL | −0.0000912 | −0.0000638 |
| Charged PFO share, hit count and concentration | −0.0001676 | +0.0007251 |
| **Total g** | **−0.0025692** | **+0.0038745** |
| **Predicted response** | **0.997434** | **1.003882** |

These two fits each have 36 ECAL terms including the constant and 15 additional terms involving HCAL. The 30 mrad term above is part of the angular proximity row. Rounding can change the last displayed digit.

For the barrel electron the fit predicts a response slightly below one.

$$
E_{\rm cal}=\frac{59.94391}{\exp(-0.00256918)}=\frac{59.94391}{0.997434}=60.098\ {\rm GeV}
$$

For the endcap electron the fit expects an overestimate. Dividing 52.680 GeV by 1.003882 gives **52.476 GeV**. Simply adding the scaled HCAL signal would give 53.076 GeV.

| Energy in GeV | Barrel | Endcap |
|---|---:|---:|
| Starting ECAL sum A | 59.944 | 52.680 |
| Local bar energy L | 58.570 | 51.019 |
| Scaled HCAL signal H | 0.432 | 0.396 |
| Direct sum A + H | 60.376 | 53.076 |
| ECAL profile fit alone | 60.054 | 52.441 |
| **Joint ECAL + HCAL fit** | **60.098** | **52.476** |
| Generator reference for comparison | 60.140 | 52.408 |

**Why +154 MeV in one comparison and +44 MeV in another?** The barrel fit adds 154 MeV relative to the original cluster sum. The ECAL profile alone already accounts for 110 MeV. Including HCAL changes the estimate by a further 44 MeV relative to that separate fit. This is the difference between two predictions, with no universal fraction of H added back.

For the endcap example, the joint correction lowers A by 204 MeV. The ECAL-only estimate happens to be closer to truth for this electron. We judge the benefit on the full test sample.

## 5. How the endcap bias changes

The table gives the **median of (estimated energy − reference energy) / reference energy** before combining with track momentum. We keep the same test electrons in each column.

| Energy estimate | Barrel, 25,885 electrons | Endcap, 8,249 electrons |
|---|---:|---:|
| Pre ECAL | −0.375% | +0.429% |
| Direct sum A + H | +0.213% | +1.150% |
| ECAL profile fit | +0.008% | −0.007% |
| **Joint fit** | **+0.009%** | **+0.007%** |

The **ECAL profile fit already corrects most of the endcap bias**. HCAL helps mainly by reducing the spread. The endcap energy width falls from 0.929% to 0.856%. Resampling whole jobs gives a 95% interval of −0.004% to +0.018% for the joint median, consistent with zero. The median describes the centre and does not guarantee accuracy in every angular bin or in the tails.

**The two region definitions serve different purposes.** We use the barrel coefficients when more than half of L is in the barrel and the endcap coefficients otherwise. The reporting table uses the Baseline KF polar angle, with |cos θ| ≥ 0.8 for the endcap. Of those 8,249 tracks, 6,699 use the endcap response coefficients. The other 1,550 have more local bar energy in the barrel and use the barrel coefficients.

## 6. Where the calorimeter estimate enters the recoil plot

**The tallest black peak uses tracking as well as calorimetry.** The single-electron panel tests the calibrated energy before combining it with track momentum. The four recoil curves use the same downstream procedure.

1. Compare the calorimeter energy with the Baseline KF momentum using their estimated uncertainties. The offline combination allows both a track with no missing energy and a track with a positive energy deficit. We hold the error prescription fixed across curves. Changing the measured energy can still change the weight given to the track.
2. Keep the direction of the fitted BP110 electron plus its floating FSR contribution. Rescale that four-vector to the combined energy. The in-window neutrals and fitted FSR have already been accounted for and are never added a second time.
3. Allow at most one additional isolated photon outside both electrons’ assigned regions. Form the recoil against the two reconstructed electrons and any recovered photon at 240 GeV.

With the joint calibration, the recoil width is **2.188 GeV** using only the calorimeter energy on the BP direction. With the track combination and isolated photon recovery it becomes **1.851 GeV**. All calculations here are offline. The original BP110 Kalman fit and CyberPFA reconstruction are unchanged.

## 7. Energy and recoil results on the same test sample

| Calorimeter input | Electron σ_eff | Median error | Absolute error above 5% | Recoil σ_eff [GeV] |
|---|---:|---:|---:|---:|
| Pre ECAL | 1.624% | −0.240% | 15.31% | 3.320 |
| Pre ECAL + HCAL, direct sum | 1.628% | +0.382% | 16.26% | 3.934 |
| ECAL profile | 0.737% | +0.005% | 7.06% | 1.887 |
| ECAL profile followed by full HCAL addition | 1.120% | +0.603% | 10.97% | 2.698 |
| ECAL profile with HCAL total as one predictor | 0.708% | +0.008% | 6.83% | 1.871 |
| **Joint ECAL + HCAL fit** | **0.685%** | **+0.009%** | **6.73%** | **1.851** |

The widths use the full distributions. The recoil plot shows only the 120–130 GeV region. The four plotted curves correspond to Pre ECAL, direct addition, the ECAL profile and the joint fit. The other two rows are diagnostic comparisons.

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

The earlier offline estimate substituted a local crystal-bar estimate on 1,564 of 34,134 electrons. Here both main fits start from CyberPFA's cluster sum on every usable electron. Keeping the earlier substitution as a separate control, HCAL changed the electron width from 0.720% to 0.669% and recoil from 1.831 to 1.788 GeV on the test jobs. Compare 1.851 GeV with 1.887 GeV to isolate the effect of HCAL when every estimate starts from the cluster sum.

### How to read the plots

We used 300 jobs to fit the calibration, 50 to choose the HCAL inputs and 150 to evaluate the frozen choice. Plots show the 100 test jobs. σ_eff is half the shortest interval containing 68% of all finite entries, including those outside the displayed range. Twelve recoil masses are undefined for each main calibration. The 10 ab⁻¹ weight is 7.04 fb × 10,000 fb⁻¹ divided by all 20,000 generated test events. Tables use unweighted counts.

A barrel or endcap pair has both electrons in that region. The inclusive sample also includes mixed pairs. Intervals resample 200-event jobs together 2,000 times with the calibration fixed.

## Fit details for reproducing the calculation

- **Eligible inputs.** The cluster sum must be positive and finite, and the local bar sum must exceed 1 GeV. In both regions, the r intervals start at 0, 0.70, 0.80, 0.85, 0.90, 0.925, 0.95, 0.96, 0.97, 0.975, 0.98, 0.986, 1.00, 1.05 and 1.30. Each lower edge belongs to its interval. The last interval has no upper limit.
- **Profile terms.** We use at most 36 ECAL terms, with fewer terms for smaller training groups. For r ≥ 1 we add ln(r). We represent h at three scales by taking the smaller of h and each of 0.012, 0.06 and 0.25. This lets the fitted slope change with the size of the HCAL signal. Groups with fewer than 450 training electrons use just the HCAL fraction capped at 0.06 alongside the ECAL terms.
- **Robust fit.** The weight scale s is 0.18 times the half-width of the narrowest 68% interval of the training log responses in the group, with a minimum of 0.0006. The weighted least-squares solve uses a diagonal regularization of 0.0005. It stops after at most 32 iterations or when the largest coefficient change falls below 0.00000002.
- **Bound on the correction.** We limit the fitted log response to within 0.12 of its training centre. For r > 1 the centre retains the earlier adjustment ln(0.974/r) to express the bound relative to A. Neither worked example reaches that bound.
- **Energy uncertainty.** The four main curves use the same per-electron uncertainty from the previous ECAL study. For 0.82 < r ≤ 1, it combines an energy-dependent term with a term based on the deficit of local bar energy relative to the previous ECAL estimate. Elsewhere it uses the fitted spread in the training group. The two examples have assigned fractional uncertainties of 0.213% and 0.241%. These are inputs to the offline track combination, separate from the measured population widths above.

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
