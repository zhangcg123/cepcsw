# BP110 material prior and resolved neutral pilot, 22 December 2026

**Decision.** Keep the installed BP110 fit, C₀ and its measurement error unchanged.
A DD4hep density prior increased the number of hard emissions reconstructed
within 20 mm from 5 to 17 out of 62. It also drove more fits to maximum
loss. In the test on 35 tracks, a distinct neutral helped some electron
momenta and had little effect on recoil resolution.

With integrated FSR and a weighted combination of material and no-kink
fits, the final width narrowed by 75 MeV in the first 112 pairs and
95 MeV in 96 additional pairs. The direct changes were just 11 and
24 MeV. The paired resampling intervals include zero. Neither sample
validates a 1.33 GeV resolution.

The [gallery](http://127.0.0.1:8000/bp110_material_prior_20261222/) shows
the location comparison, two examples, electron and FSR energy exchange,
the likelihood scan and the paired changes on two disjoint samples. The [BP110 reference](../Reconstruction/RecBreakpoint/docs/c0-bp110-discussion.md)
defines the current fit, the previous FSR integration and the downstream
estimator. The [1.338 GeV reference](2026-12-21-recoil-1338-reference.md)
includes a separate offline C₁ stage.

## Comparison on 112 development pairs

The same 112 previously examined eeHX pairs at 240 GeV were available in
the December 21 C₀ reruns. Jobs 2, 17, 26 and 31 supplied 5, 27, 40 and 40
pairs. The ten legs in the focused job include event indices 0, 11, 16, 17
and 122. The input was
`higgs_eeHX_ISRFSRON_REC_ECALTRUTH_500jobs_200evt_20261112`.
The original truth selection identified the reconstructed Z electrons.
Keys are job, zero-based event and input track index. No truth site or
photon energy steered the reconstruction. Labels used for training or
evaluation came from saved generator and Geant4 records.

Private probes reran the native conditional BP110 KF and RTS inside
ContinuousSimplex. The package source, production options and installation
were unchanged. All 224 ordinary Hꜰ and all 224 original Hβꜰ control rows
matched the archived free-FSR answers in their first 22 fields. Each
variant used the same calibrated pre-reclustering ECAL observation and
error. C₀ can use linked HCAL light as a feature. No HCAL energy was
added. No C₁ energy was supplied to any fit.

The recoil definition includes the fitted FSR four-vector once in the
IP electron direction. The fitted IP electron already includes its
material loss. For each event, subtract both fitted electron systems from
the initial four-vector. Report half the shortest interval containing at
least 68% of finite reconstructed masses before a mass cut, here 77 of 112.
The pT quantity uses the signed relative error against the bare generator
electron, in percent. Its width uses the same shortest interval. A large mass error means an absolute error of at least 5 GeV
against the recoil of the truth electron pair including associated FSR,
or an invalid result. All 112 final masses were finite in the primary tests.

### Freely fitted FSR

The three widths are in GeV. The first uses BP110 directly. The second
also recovers eligible unused energy, and the third applies the December 21
soft Z update using the same fixed response table. The pT width is for the
electron from the local fit. The last column counts tracks out of 224.

| Treatment | Direct | Recovery | Soft Z | pT width | Absolute pT error ≥ 5% |
|---|---:|---:|---:|---:|---:|
| Hꜰ with no material kick | 1.7154 | 1.5178 | 1.4616 | 0.8268% | 38 |
| BP110, same seven starts | 1.7504 | 1.5529 | 1.4615 | 0.6143% | 24 |
| BP110 with path-normalized material prior | 1.7426 | 1.5452 | 1.4613 | 0.6444% | 27 |
| Prior with a no-kink alternative | 1.7426 | 1.5468 | 1.4613 | 0.6575% | 28 |
| BP110 with resolved-shower score alone | 1.7505 | 1.5524 | 1.4615 | 0.6112% | 22 |

The primary comparison had six large mass errors before recovery and
three after it in each arm. The width of the direct mass **error** rose
from 0.4333 to 0.4430 GeV while the direct spectrum narrowed by 0.0079 GeV.
Across 2,000 paired event bootstraps with seed 20261222, the central 95%
range of the change in spectrum width was −0.0745 to +0.0696 GeV directly
and −0.0274 to +0.0577 GeV after the soft Z update. Both tracks stayed
together in each resample. Four input jobs and a reused sample limit the
interpretation of these ranges.

## The continuous material term

Use accumulated three-dimensional chords between ordered reconstructed
hits, starting at hit zero. The active domain D runs from 0.01 mm to
0.01 mm before the last hit. W is its length. DD4hep
`MaterialManager::materialsBetween` supplies length and radiation length
on each chord. Split segments into pieces no longer than 5 mm. For piece
j use its midpoint uⱼ and mass mⱼ = Δℓⱼ/X₀ⱼ. For a normalized Gaussian
kernel K with a 20 mm standard deviation, define

```text
g(s) = Σⱼ mⱼ K(s − uⱼ)
p(s) = 0.10 / W + 0.90 g(s) / ∫ᴅ g(t) dt
Q(s,b) = −2 log L(KF, beam spot, C₀ | s,b) − 2 log[W p(s)]
```

The trial reruns the native fit at its actual position and loss.
Only its score receives the new term. The 20 mm smoothing and 10%
uniform fraction are provisional. The normalized shape contains no
probability of having a hard emission. It gives no evidence by itself
that a track should have a kink.

* A separate midpoint integration with spacing about 0.5 mm checked
  each normalization to 0.00001. For a DD4hep trace that missed part of a chord,
  the probe retried just inside the boundary and checked the prefix.
  Two outer gaps still failed the coverage test in both directions,
  job 26 event 17 track 1 and job 31 event 10 track 12. Reintegrating
  with `materialAt` and halving the step until successive sums agreed
  within max(0.00002, 0.005 × t/X₀) gave 0.00982245 and 0.01070470.
  The final steps were 0.00025 and 0.001 mm. Both tracks were retained.
* Normalizing each kernel separately over D put 166 of 224 prior peaks
  within 10 mm of the last hit. Normalizing the full mixture gave 41.
  This counts density maxima. The last hit gap can be much longer than
  10 mm, so the two boundary diagnostics differ.
* Using the first normalization and only the five stock searches gave
  16 unavailable prior fits. Returning to Hꜰ on those tracks gave a
  direct width of 1.7532 GeV. The main comparison added the original
  free-fit solution and a material-density peak with b = 0.05 as common
  starts to the three interior searches and two fixed endpoint searches.
  Both arms used the same added candidates, using the original peak seed
  even for the revised normalization. All 224 converged in each arm.
  No fitted prior score exceeded the score at the control point by
  more than 0.001. This check cannot prove a global minimum.
* To compare to Hꜰ with a physically inactive location, subtract the
  minimum location penalty from the penalized material score. Require
  b > 1e−8 and an improvement over Hꜰ exceeding 0.001. This removes
  the automatic advantage of a density peak at zero loss. This
  threshold is a numerical safeguard. Its probability interpretation
  has not been calibrated.

### Location and energy

For evaluation, project the Geant4 birth point of the most energetic
photon from the emitting primary onto the same measured path. Extend
the first and last chords for this check, so a birth before hit zero
cannot be made eligible by clipping. The largest transverse miss in the
62 eligible projections was below 1.73 mm. Eighty tracks had an individual
photon above 1 GeV. Ten leading emissions were earlier than the search,
eight later. A cut on the sum of all eBrem energies would select 84 tracks.
These are different definitions.

| Hard emission in range | Tracks | Within 20 mm without prior | With prior |
|---|---:|---:|---:|
| One hard photon | 45 | 5 | 12 |
| Several hard photons, leading one | 17 | 0 | 5 |
| Total | 62 | 5 | 17 |

A fit with b ≤ 0.01 counted as a miss. Fifteen gained and three lost the
20 mm match. At 100 mm the counts were 21 and 24. Picking only the peak of
the material density, without using any hit residuals, already gave 14
matches at 20 mm. The small test cannot separate 17 from 14 reliably.

On the 15 tracks newly located within 20 mm, the median absolute pT error
fell from 0.714% to 0.319%. Twelve of these tracks moved by less than
10 MeV in the electron plus FSR energy sum. The median absolute error
of the sum stayed at 0.132 GeV. This subset is selected by observing the
improvement in location. Across all 62 in-range tracks, 14 improved and
19 worsened in absolute pT error by over 0.1 percentage point.

On 54 tracks with zero tagged eBrem the number at the upper loss limit
increased from four to 15.

| Job / event / track | Geant4 s | BP110 s | With prior s | IP electron energy change | FSR energy change |
|---|---:|---:|---:|---:|---:|
| 2 / 122 / 22 | 1055.6 mm | 1108.6 mm | 1059.6 mm | +0.146 GeV | −0.146 GeV |
| 31 / 21 / 1 | 59.6 mm | 58.6 mm | 1801.1 mm | −8.167 GeV | +8.167 GeV |

When the fit assigns positive FSR energy, the approximate relation is
F ≈ C₀ − p_e(ECAL) × exp(b). Much of a change in the IP
electron therefore appears with opposite sign in F. Both fits assigned
positive F on 136 tracks. The electron energy moved by over 100 MeV on 37
of them, but the largest change of the sum in all 136 was 3.28 MeV or less.
Across all 224 tracks, only six sums moved by over 100 MeV. Four of these
had F = 0 in both fits, and two changed between zero and positive F.
The median absolute recoil movement was 0.74 MeV. Eleven pairs moved by
more than 100 MeV. Directions and the nonnegative F boundary still matter.

### Why b reached its upper limit

The number at b = 1 rose from 24 to 50. Of the 50, 48 had exactly one
subsequent hit. The median fitted photon energy, evaluated with the native
upstream smoothed momentum times 1 − exp(−b), was 31.59 GeV. The median
of the summed Geant4 eBrem birth energies on those tracks was 0.055 GeV.
A large fitted loss alone is a poor photon tag.

We reran the KF and smoother at each selected s, holding C₀ and its
error fixed. At b = 0 the data score differed from the no-site fit by at most
0.00292, with a 95th percentile below 0.000002. All 448 fitted optima
reproduced the fitted energy vectors. Of 3,344 requested points in the
wider stress test, 3,017 succeeded, 321 failed the affine versus full
ECAL closure test, three failed a KalTest update and three failed to
reach ECAL. None of those failures occurred on the 50 upper-limit profiles
used here. A second native pass reproduced their 1,050 scores and split
each score into the tracker plus beam spot and the ECAL terms.

* All 50 minima on the 21-point grid b = 0, 0.05, …, 1 were at 1.
  In 30 cases the full score range was below one unit.
* The tracker plus beam spot favored b = 1 over zero in 49 of 50 cases.
  ECAL favored it in two. The median respective score gains were
  +0.663 and −0.00135. The median total gain was +0.613. Component
  medians need not sum to the median total. At fixed s the prior cancels.
* On 42 tracks the electron plus FSR energy varied by less than
  10 MeV over the full scan. Substituting Hꜰ on the 48 last-gap cases
  changed the direct recoil width from 1.7426 to 1.7425 GeV. Both
  versions had 27 tracks with absolute pT errors of at least 5%.

## Resolved neutral test

Use exactly one charged cluster and one collected neutral above 1 GeV
with unique ownership, a valid C₀ and the pre-reclustering snapshot.
There were 35 such legs in 30 pairs. The inputs are the charge-oriented
Δφ, Δθ and log of the neutral to charged cluster energy ratio.

For each trial project the smoothed electron to the calorimeter and
project a tangent photon from the proposed material point. Approximate
FSR by the IP electron direction. Predict the log sharing using
log[Eγ/(E_IP + F − Eγ)]. The material share uses E_IP × (1 − exp(−b))
as a proxy. The FSR share uses F. No extra photon four-vector is added.

Separate barrel and endcap calibrations used 5,865 rows from 120 other
jobs, with 1,036 rows from 20 further jobs reserved for checking. All 140
jobs were disjoint from the four pilot jobs. The training categories use
a single hard material photon reaching ECAL with soft FSR, hard FSR with
soft eBrem, or a broad alternative for other configurations. They are
event-history categories. A neutral cluster need not contain the
corresponding photon.

Fit a four-variable Student distribution with four degrees of freedom
to the three residuals and the C₀ pull for each photon case. Divide by the
marginal pull density. At evaluation use the trial value
(C₀ − E_IP − F)/σC in the conditional density. Use a separate broad
three-dimensional density in the measured variables. With class
frequencies w and densities p, the added score is

```text
−2 log[1 + (wB pB + wF pF) / (wOther pOther)]
```

The calibrated conditional density matched the joint divided by its
marginal. The cross-check of all 105 native endpoints reproduced the
measured contrasts and trial scores. This first test reorders the
material trials while keeping each trial's original KF and profiled F.
The conditioning handles measured correlations empirically. It does
not propagate a complete track and cluster covariance or refit F jointly.

Of the 35 tracks, four left the 5% pT tail and two entered it. Nine
improved and 12 worsened in absolute pT error by over 0.1 percentage
point. On 17 of the 19 legs whose electron energy moved by over
100 MeV the sum shifted by less than 10 MeV. On the 30 affected pairs
the direct width moved from 1.7656 to 1.7636 GeV. A separate cross-check
adding the shower term to the individually normalized prior gave 1.7433
GeV versus 1.7426 GeV without that term. The combined version did not
test the revised global normalization.

The largest native attributed component was electron, material or FSR
in 11, 11 and 13 cases. Of the 11 material-dominated clusters the
model most favored the broad, material and FSR classes in 2, 3 and 6
cases. The [ECAL weight audit](2026-11-15-ecal-truth-weight-audit.md)
explains why this cannot validate spatial purity.

## Cross-check using the December 21 FSR probabilities

The existing experimental estimator integrates over positive FSR
energies and zero and updates the KF and covariance using the first two
moments. Reuse its fixed prior and the same C₀. The two extra starts in
this comparison use the original integrated solution and the peak of
the globally normalized location prior. The location prior is the only
change to the material trial score. The comparison to no kink uses the
same minimum-subtracted location penalty in the full likelihood gain.
The tracker gain uses only the tracker and beam spot. The soft blend and
additional boundary and broad-error safeguards are defined in the
[BP110 reference](../Reconstruction/RecBreakpoint/docs/c0-bp110-discussion.md#10-decisions-made-outside-the-tracker-fit).

All three fits succeeded on all 224 legs. Keep the table and its tracker
gain index fixed across the arms. The historical five-start cross-check
reproduced the previous final widths of 1.470765, 1.293615 and 1.296926
GeV for the material, blended and guarded versions. Adding two starts
improved the control likelihood by over 0.001 for 24 legs. The following
table compares the seven-start implementations. Widths are in GeV.
Large errors are counted out of 112 pairs. On these pairs, Baseline KF
alone had a direct width of 7.6565 GeV and 52 large mass errors. Its
electron pT width was 0.8994%.

| Model | Direct | Recovery | Soft Z | pT width | Large errors direct | Large errors final |
|---|---:|---:|---:|---:|---:|---:|
| No kick, integrated FSR | 1.5591 | 1.3091 | 1.2893 | 0.8109% | 7 | 3 |
| Material candidate | 1.8957 | 1.5443 | 1.4709 | 0.5297% | 8 | 5 |
| Material with prior | 1.8220 | 1.4637 | 1.4301 | 0.5288% | 7 | 4 |
| Blend with no kink | 1.5945 | 1.3528 | 1.2942 | 0.4555% | 8 | 5 |
| Blend with prior | 1.5832 | 1.2424 | 1.2195 | 0.3951% | 7 | 4 |
| Blend with safeguards | 1.5515 | 1.3131 | 1.2942 | 0.3994% | 6 | 3 |
| Blend with prior and safeguards | 1.5832 | 1.3331 | 1.2513 | 0.3823% | 6 | 3 |

With the prior, the material candidate improved its 20 mm match count from 6 to
21 out of 62. The number of all tracks at b = 1 rose from 12 to 27.
The electron plus FSR energy now moved by over 100 MeV on 28 tracks,
compared with six when FSR could freely absorb a positive excess.

On the blended estimate, the final width changed by −0.0746 GeV. The
paired 95% resampling range was −0.2272 to +0.1810 GeV. Omitting one
pair at a time kept the direction in all 112 cases. Omitting an entire
job reversed it once. The change was −0.0317, −0.0870, −0.0792 and
+0.0701 GeV when excluding jobs 2, 17, 26 and 31 respectively.
Five events improved in absolute mass error by over 100 MeV and five
worsened by that amount. Each version had 64 entries between 124 and
126 GeV. Both endpoints of the shortest interval in the control came
from job 31. The apparent precision of the width is misleading.

The recovery choice changed on just one pair. Recomputing the soft Z
response index with each arm's own tracker gain left the reported
widths unchanged. Retaining the prior in the search but removing its
relative penalty from the blend gave 1.2419 GeV. The guarded version
widened the direct spectrum from 1.5515 to 1.5832 GeV even though its
final width narrowed. The apparent gain depends on the full estimator.

The no-kink control matters. Relative to using Hꜰ alone, the blend
with the prior made the direct width 0.0241 GeV larger and the final
width 0.0698 GeV smaller. The paired resampling range for the final
difference was −0.2164 to +0.2215 GeV. The local electron momentum
width improved much more clearly in the table than the pair mass.

## Fixed comparison on a second set of 96 pairs

We fixed the event selection, two fits, blend and fallback rules before
reading the new performance. From the 50-job confirmation split, pick
12 jobs without replacement and eight distinct BP-valid, C₀-eligible
pairs per job. PCG64 seed 20261222 selected jobs 11, 13, 128, 215,
221, 231, 306, 371, 376, 441, 451 and 465. No mass or truth-energy
requirement applied. They are separate from the four development jobs.
The confirmation data have been used in earlier studies.

The private driver now obtains the best unpenalized five-start solution
on the fly. It uses that result and the material-density maximum as the
two additional starting points in both arms. We first repeated all
three fits on the five job 2 events. All 30 endpoints, C₀ inputs,
material profiles and starts reproduced the original check.

The primary comparison uses the integrated-FSR blend, with and without
the material prior. All three stages keep the same pairs. The
denominator for the width is the uncut sample, with 66 of 96 masses
required in the shortest interval. The local estimate uses the
available fit if one of the no-kink and material fits fails. If both
fail, Baseline KF replaces just that leg. The soft Z response bins use
the same control tracker gain in both arms. The reference table was
held fixed.

The first three numerical columns show recoil widths in GeV. Large errors are
counts out of 96 pairs. Baseline KF alone gave a direct width of
5.0168 GeV, a pT width of 0.5557% and 31 large mass errors.

| Model | Direct | Recovery | Soft Z | pT width | Large errors direct | Large errors final |
|---|---:|---:|---:|---:|---:|---:|
| No kick, integrated FSR | 1.4084 | 1.1184 | 1.1400 | 0.5090% | 7 | 6 |
| Material candidate | 1.7217 | 1.3987 | 1.3723 | 0.5038% | 7 | 5 |
| Material with prior | 1.6985 | 1.3289 | 1.3202 | 0.5210% | 7 | 6 |
| Blend with no kink | 1.4408 | 1.1317 | 1.1540 | 0.4412% | 7 | 5 |
| Blend with prior | 1.4170 | 1.1035 | 1.0591 | 0.4407% | 7 | 6 |

### Did a better location help the pair?

The material prior improved the hard-photon location count within
20 mm from 10 to 17 of 50. Six were found by both, 11 newly matched
and four were lost. The material maximum alone gave 15. The respective
counts for the two fits at 100 mm were 19 and 25. Of 63 tracks with hard radiation,
13 had their leading photon outside the search range.
The largest miss between the eligible birth point and its projection
onto the track path was 1.25 mm. We counted all 192 tracks.
The number of returned fits with b = 1 increased from 15 to 22,
including a change from six to eight on the 52 tracks with no recorded
eBrem. A failed search cannot contribute a match or a saturated fit.

The comparison below uses the blend of no-kink and material candidates.
Negative changes mean a narrower spectrum after adding the prior.
Intervals use 2,000 paired event bootstraps. The last column gives the
extremes after omitting one entire job at a time. Values are in MeV.

| Stage | Change | Central 95% of resamples | Range omitting one job |
|---|---:|---:|---:|
| Direct | −23.7 | −159.7 to +8.4 | −55.5 to +4.0 |
| After recovery | −28.3 | −182.0 to +91.7 | −127.6 to +6.4 |
| After soft Z | −94.8 | −170.1 to +92.2 | −144.7 to −33.7 |

The final width decreased in all 12 job exclusions. The paired
resampling range still includes zero. Relative to the no-kink fit
alone the width increased by 8.7 MeV directly and decreased by 80.9 MeV
after the soft Z update. The 95% resampling range for the latter was
−151.8 to +117.2 MeV. The no-kink fit had a smaller final width of the
mass error against truth, 0.292 GeV versus 0.320 GeV for the blend
with the prior. These error widths and the spread of the reconstructed
spectrum measure different things.

The fitted electron energy moved by over 100 MeV on 23 tracks in the
blend. Only six changed the energy sum by that much. No recovery choice
changed. The final absolute recoil error improved by more than 100 MeV
in eight pairs and worsened by more than 100 MeV in two. Large errors
rose from five to six and counts between 124 and 126 GeV fell from 62
to 61. Recomputing the soft Z bin separately in each fit left the
widths unchanged. Restricting the comparison to the 92 pairs with all
three fits valid gave a final change of −132.8 MeV. The primary
comparison retains all four affected pairs.

### Fit completeness

All 12 jobs terminated successfully. Each of the 576 fit requests has
exactly one successful result or recorded failure. The no-kink fit
succeeded on 189 of 192 tracks, the material control on 190 and the
material fit with the prior on 189. The largest differences from the
saved C₀ measurement and its standard deviation were below 2 × 10⁻¹⁴
GeV on successful fits.

| Job / event / track | What failed | Result used in the blend |
|---|---|---|
| 13 / 9 / 30 | The prior search hit the call limit or failed the boundary test at every start | No kink for the prior arm |
| 215 / 96 / 30 | All three fits failed the ECAL linearization check | Baseline KF in both arms |
| 306 / 7 / 14 | All three fits failed the ECAL linearization check | Baseline KF in both arms |
| 376 / 83 / 32 | Only the no-kink fit failed the ECAL linearization check | The corresponding material estimate in each arm |

The closure check compares the full calorimeter projection after the
update with the value obtained by linearizing at the prediction. The
private fit rejects a difference over max(0.005 GeV, 0.0001 × C₀).
On the two tracks where both material searches failed, no initial
candidate passed and the diagnostic reported this closure error. A
failure here does not establish that the track was reconstructed poorly.

### Why a small sample can cross 1.33 GeV by chance

As a check on sample size, take the *previous* C₁ final masses without
changing the estimator. Draw 12,000 samples of the corresponding sizes
and job counts from each historical set, using PCG64 seed 20261223.
Jobs and pairs within a draw are sampled without replacement. Different
draws can reuse the same jobs and pairs. All widths are in GeV.

| Historical sample | Full finite sample | Width on the exact subset | Central 95% of random widths | At or below 1.33 |
|---|---:|---:|---:|---:|
| Test, 17,067 finite, 112 selected | 1.338 | 1.183 | 0.799 to 2.004 | 58.5% |
| Confirmation, 8,465 finite, 96 selected | 1.350 | 1.045 | 0.762 to 2.136 | 56.6% |

This calculation quantifies fluctuations of a fixed historical
estimator. It gives no probability that the new fit reaches the goal.
Use paired changes on the same events to compare versions.

## Interpretation and next test

A location density helps identify a plausible emission point. It also
assigns peaks to tracks that contain no measurable radiation. A single
hit downstream and an energy sum can allow very different loss values.
Treat such tracks as poorly measured. Do not equate b at its upper
limit with evidence for a high-energy material photon.

The next test should constrain F and b jointly with the independent
part of the resolved-cluster residual. Keep the existing C₀ measurement
once, with its correlations to energy sharing, position and direction.
Include an unrelated neutral and the no-kink solution. Check that the
reconstructed electron plus FSR energy or its direction improves on
unseen pairs. For partially merged showers, measure the separation
uncertainty and retain unresolved cases before using a split as data.

A comparison to 1.33 GeV needs the 17,068 common BP-valid pairs, an
independent sample, failure counts, and background and off-shell Z
checks. The 1.338 GeV reference includes offline C₁ and the C₀-only
1.427 GeV result used a fixed-location replay. Neither serves as the
control for these native searches.

## Reproduction

These are untracked analysis products under `TrackingPerformanceStudies/`.
The study page, its five plots and their descriptions are in
`bp110_material_prior_20261222/`. The compressed record of the private
probes, row-level fit outputs, detector geometry samples, frozen analysis
inputs and all eleven checked summaries lives beside the December 21
inputs. The following commands run from the project root and write to
a new temporary directory.

```bash
bundle=TrackingPerformanceStudies/eehx_track_guided_recoil_20261220/inputs/bp110_material_prior_20261222.tar.gz
trial=$(mktemp -d /tmp/bp110-pilot.XXXXXXXX)
tar -xzf "$bundle" -C "$trial"
bash "$trial/pilot/replay.sh" > "$trial/replay.log"
grep Reproduced "$trial/replay.log"
```

The replay uses stored native results. It checks the input manifest,
the shower calibration, the likelihood decomposition, paired comparisons
and plots. Repeating the native KF fits themselves also requires the
CEPCSW build and original REC files. Job 31 of the FSR cross-check was
continued at event index 29 after a worker stopped. The fresh output
matched all overlapping bytes including the interrupted density row.
The combined density matched the earlier DD4hep run. Job 13 in the
second sample was restarted from the beginning with the same inputs.
The earlier rows of all five numerical output and diagnostic files
agreed byte for byte, including the rejected material fit. Only the complete rerun was counted.

The local archive has SHA-256
`7027881af7f83327e6f474824d792da63108fceb3322f12901b8db9e30cd814d`.
A fresh extraction reproduced the eleven JSON summaries within
absolute tolerance 10⁻⁷ or relative tolerance 10⁻⁹. All five PNG files
matched byte for byte. Only this record is in Git. The archive is local
to the study workspace.
