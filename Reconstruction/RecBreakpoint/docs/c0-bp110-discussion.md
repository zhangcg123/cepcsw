# How C₀ and BP110 work together

This discussion and its numerical example follow the December 21 installation.
The [current C₀ installation](ecal-c0.md) uses the charged reference, uncapped
leakage and a single bar window. Sharing and imbalance now use the same
facing edges. All groups use five common inputs. Barrel groups also use
the layer deficit D in the [sixth slot](ecal-c0.md#flat-tuple). The KF and RTS
equations below still apply.

**Reading guide.** Sections 1–5 describe the December 21 fit. Sections 6–7
explain the experimental FSR treatment. Sections 8–9 follow two electrons
from the same event. Sections 10–12 separate the later analysis, measured
performance and next tests. All energies and momenta use GeV with c = 1.

**One electron supplies one calorimeter energy and one error.** BP110
compares that observation with many possible trajectories. The same
total can describe very different shares of electron, tracker radiation
(eBrem) and production radiation (FSR). The example in §9 shows a 23.6 GeV
change in the electron energy with only a 2 MeV change in the sum.

## 1. The complete workflow

For each selected electron, the detector observations enter in this order.

```text
Pre-reclustering clusters + local ECAL bars + early HCAL light
                 |
                 v
         C₀ and its error, calculated once
                 |
Tracker hits + beam spot + one energy observation
                 |
          +------+------+
          |             |
       No kink     One kink (s,b)
          |             |
          +------+------+
                 |
       IP electron and fitted FSR
                 |
       Offline choice or combination of solutions
                 |
       Optional unused cluster or track fallback
                 |
       Optional two-electron update and recoil mass
```

The interaction point (IP) electron already carries the energy later
radiated in the tracker. Add fitted FSR once, along the IP electron
direction in this study. Adding the fitted eBrem photon again would count
it twice. A neutral already included in C₀ also cannot be added again.

The four installed BP110 hypotheses share the same beam and ECAL data.

| Hypothesis | Tracker kink | FSR energy F |
|---|---|---|
| H₀ | None | Zero |
| Hꜰ | None | Free, F ≥ 0 |
| Hβ | One fitted kink | Zero |
| Hβꜰ | One fitted kink | Free, F ≥ 0 |

The offline integrated-FSR trial in §6 compares the two possible material
models. Each already includes the possibility of negligible FSR.

## 2. What C₀ supplies

**A** is the CyberPFA pre-reclustering charged ECAL cluster energy plus
eligible neutral ECAL energies in the BP window. The half-widths are
25 mrad in θ and 200 mrad in φ. A linked charged observation is required.

**L** sums both readout ends of accepted local digitized ECAL bars. This
uses a separate geometrical selection. The IP direction, track entrance
and charged centroid help assign bars to an electron. The IP direction
and centroid are projected to the bar radius or endcap z. The accepted
span extends 150 mm in the measured coordinate, with allowances of
260 or 290 mm in the other barrel coordinate and 320 mm in the endcap.

**H** uses CyberPFA-linked HCAL hits in layers 1–6 within 60 mrad of an
associated ECAL centroid. Each linked HCAL cluster is counted once per
shower and the accepted sum is scaled by four once. H/L indicates leakage.
There is no extra HCAL energy term in the observation.

A and L measure much of the same shower. L sets the initial energy.
A enters through the response group and log(L/A). Each electron belongs
to one of eight groups. Barrel requires more than half the local light
in the barrel. Within barrel and endcap the L/A boundaries are 0.95,
0.975 and 1.0, with equality assigned to the upper group.

```text
g    = β₀ + sum over j of βⱼ xⱼ
C₀   = L exp(clip(g, center − 0.15, center + 0.15))
u    = clip(0.978 − L/C₀, 0, 0.35)
r²   = 0.0026² × 45 / clip(C₀, 10, 85) + (0.15u)²
σnom = C₀ clip(sqrt(r²), 0.001, 0.04)
σC   = k σnom
```

The six barrel inputs measure leakage, collection mismatch, light across
a seam, one-sided edge activity, sharing at equal depth and late edge
light. Endcap adds depth mismatch at edges and mean shower depth. Each
xⱼ is evaluated for this electron. Each group has its own intercept and
jointly fitted slopes. The training target is log(T/L), where T includes
the generator electron after FSR and its associated FSR photons once.
Tracker eBrem is already included in the electron energy at production.
The center is the group median of the training target.

The 16 values of k are the training 68th percentiles of |C₀ − T|/σnom
in each group with and without a collected neutral. The nominal 4% cap
precedes k. The final error can exceed 4%. Reconstruction uses frozen
coefficients. C₀ and σC remain fixed for every trial on the same electron.

In the default 110 setup, disabling the separate neutral measurement
still permits collected neutral energy in the sum. Check ecal_c0_status
equal to 1 before using C₀. An unavailable correction leaves the native
observation routing in place. Tracker-only 000 and beam-constrained 100
use no calorimeter energy.

## 3. What BP110 predicts

The outer fit supplies the location s and the logarithmic loss b.
The inner tracking state has five helix coordinates at fixed (s,b).

```text
b        = ln(p_before / p_after)
p_after  = p_before exp(−b)
κ_after  = κ_before exp(b)
p_ECAL   = sqrt(1 + tan²λ) / |κ|
h        = p_ECAL exp(b)
E_model  = h + F
```

At the kink the outgoing electron retains the incoming tangent and
changes curvature. Multiplying the downstream momentum by exp(b)
restores the pre-loss momentum in the ideal single-kink case. The ECAL
model therefore attributes p_ECAL [exp(b) − 1] to material radiation.
Other losses between the kink and ECAL make this an approximation.
The saved photon ray uses the upstream state at emission. Its impact
position supplies no extra measurement to the installed sum constraint.

The location s affects h through the trajectory. Changing s changes which
hits constrain each curvature and how their errors propagate. There is
no direct measurement of s in C₀.

## 4. How the energy changes the track

At a fixed trial let x = (dρ, φ₀, κ, dz, t) with t = tan λ. The derivative
of h at the predicted ECAL state is a row with five entries.

```text
J   = [0, 0, −h/κ, 0, h t/(1 + t²)]
D   = C₀ − h
V   = J P_E Jᵀ
S   = V + σC²
K_i = Cov(x_i, x_E) Jᵀ / S
```

P_E is the predicted track covariance at ECAL. V and σC² are the track
and measurement contributions to the innovation variance S. The sum
assumes independent errors. Shower selection uses a track direction,
so the independence assumption needs checking.

For a specified F, the local linearized update at any node i is

```text
x_i,new = x_i + K_i (D − F)
P_i,new = P_i − K_i S K_iᵀ
```

In the floating-FSR path the algorithm first fits the tracker and beam
without the ECAL observation. The Rauch–Tung–Striebel (RTS) smoother
provides the correlations between states. Propagating the terminal
cross-covariance back through the RTS gains supplies Cov(x_i, x_E),
including at the IP. The ECAL is then used once. The conditional
covariance above assumes fixed s, b and F.

## 5. Why floating FSR can absorb the entire discrepancy

The installed single-observation likelihood at fixed (s,b) gives

```text
Q_ECAL = (D − F)² / S + ln(2πS)
F_best = max(D, 0)
```

| C₀ | h | F_best | D − F_best |
|---:|---:|---:|---:|
| 50 | 49 | 1 | 0 |
| 50 | 40 | 10 | 0 |
| 50 | 30 | 20 | 0 |
| 50 | 51 | 0 | −1 |

With a positive discrepancy the fitted photon absorbs it. At fixed
(s,b) the electron receives zero mean shift and the active constraint
does not shrink its covariance. The score still includes ln(2πS), which
can vary across trials. With a negative discrepancy, F reaches its lower
bound and the calorimeter pulls the track down. With F fixed at zero the
track responds to discrepancies of either sign.

This asymmetry explains why improving the precision of C₀ alone cannot
guarantee improved electron momentum.

## 6. The experimental FSR probability model

The offline trial replaces the best free F at each material trial with
an integral over physically possible values of F. It uses the same C₀
and σC. No C₁ energy regression enters this procedure.

### Training the photon probabilities

The training sample contains 102,001 usable showers from 300 eeHX jobs.
For each shower define f as associated generator FSR energy divided by T
from §2. The lowest category f ≤ 0.002 is represented by F = 0.

| Window | Prior probability in the lowest category |
|---|---:|
| No collected neutral | 77.72% |
| At least one collected neutral | 46.14% |

The percentages include soft radiation. They do not measure the frequency
of exactly zero generator photons. The eleven positive intervals have
boundaries in percent at 0.2, 0.5, 1, 2, 5, 10, 20, 40, 60, 80, 95 and 99.
The highest bin pools the overflow for training. Each of the twelve
probabilities is (bin count + 0.5)/(sample count + 6).

At fixed h, convert the boundaries using F = h f/(1 − f). Within each
positive interval the assumed density is uniform in F. The two tables
are simulation dependent. Individual test-event truth never chooses F.

### Scoring the trial

Write N(D | F,S) for the Gaussian density of D with mean F and variance S.
Let Φ be the cumulative standard normal distribution. For a positive
interval [a,c] with probability w, the integral has a closed form.

```text
Z_zero = w_zero N(D | 0,S)
Z_bin  = w [Φ((c − D)/sqrt(S)) − Φ((a − D)/sqrt(S))] / (c − a)
Z      = Z_zero + sum of Z_bin
Q      = Q_tracker+beam − 2 ln Z
```

The Gaussian normalization is inside Z. Adding another log determinant
for this observation would count it twice.

### Updating the trajectory

Weight the prior by N(D | F,S), then divide by Z. Compute the mean Fm
and variance Vf of this posterior using the first two Gaussian moments.
For the linearized conditional model, averaging the fixed-F solutions
gives

```text
x_i,new       = x_i + K_i (D − Fm)
P_i,new       = P_i − K_i S K_iᵀ + K_i Vf K_iᵀ
Cov(x_i,F)    = −K_i Vf
h_new + Fm    ≈ h + Fm + (V/S)(D − Fm)
```

The positive covariance term restores uncertainty about the assignment.
The negative cross-covariance expresses the trade between the electron
and photon. The final line is the projected energy at ECAL. V/S is a
scalar gain for h, whereas the IP uses its own five-component gain.

## 7. What ContinuousSimplex changes

For each track, s starts at the first measured hit. Distances along
the reconstructed hit sequence are cumulative three-dimensional chord
lengths. Inside an interval, the conditional fit follows the incoming
helix by the corresponding local arc length before applying the kick.
The normal bounds are 0.01 mm after the first hit to 0.01 mm before
the last hit, with 0 ≤ b ≤ 1. The IP lies outside this search.

1. Calculate the observation C₀ and σC once.
2. Start bounded Nelder–Mead searches at 10%, 50% and 90% of the path.
   Also examine both location boundaries.
3. For each new (s,b), propagate and update against hits and the beam
   constraint, smooth, then predict the ECAL state and covariance.
4. Evaluate the installed free F (§5) or the experimental integral (§6).
   Use that same model for the trajectory update and the score.
5. Return the normalized score to the optimizer. A smaller score wins
   within a model. Repeated score queries can reuse a cached value.
6. Check local changes in s and b and repeat the accepted conditional
   fit to verify the score before publication.

The KF updates the five helix coordinates inside a trial. The outer
search moves s and b between trials. It can move both even though C₀
never changes. When b = 0, the location has no physical meaning.
Neither the installed fit nor the December 21 trial used a DD4hep
location prior. Tracker propagation already includes material effects.

## 8. Worked example · job 2, event 122, track 22

This barrel shower has one collected neutral contribution.

| Measured quantity | GeV |
|---|---:|
| Charged ECAL | 23.919 |
| Collected neutral ECAL | 3.521 |
| A | 27.440 |
| L | 26.456 |
| H | 0.006 |
| C₀ | 27.254 |
| Nominal error | 0.096 |
| Calibrated error | 0.192 |

L/A = 0.96413 selects barrel group 3. The log correction is 0.0297155
and the error multiplier is 2.00193. At the original kink the fit gives

```text
s = 1108.637 mm          b = 0.135149
p_ECAL = 23.65815        h = 27.08165
C₀ = 27.25368            D = 0.17203
sqrt(V) = 0.03631        sqrt(S) = 0.19517
D/sqrt(S) = 0.881        V/S = 0.03461
```

The installed free-F solution assigns all 0.17203 GeV to FSR. With the
integral, the probability of negligible FSR changes from 46.14% before
the observation to 84.92% afterwards. The photon mean is 0.03209 GeV
with a 0.09081 GeV standard deviation. The residual available to the
electron is 0.13994 GeV. The precise track accepts only about 4.84 MeV.

| Quantity | Free F | Integral, same kink | Integral, new kink |
|---|---:|---:|---:|
| s in mm | 1108.64 | 1108.64 | 1101.89 |
| b | 0.13515 | 0.13515 | 0.13784 |
| IP electron | 27.082 | 27.086 | 27.157 |
| FSR | 0.172 | 0.032 | 0.020 |
| Electron + FSR | 27.254 | 27.119 | 27.177 |

Both columns below use the integrated-FSR objective. Only the kink
changes between the columns.

| Contribution to −2 log likelihood | Original kink | New kink |
|---|---:|---:|
| Tracker and beam | −403.523 | −403.363 |
| Calorimeter | 0.567 | 0.146 |
| Total | −402.957 | −403.217 |

The tracker score worsens by 0.161, the calorimeter score improves by
0.421 and the total improves by 0.260. This is how C₀ moves the kink.

## 9. The other electron · job 2, event 122, track 4

Compare the material candidates before making any branch decision.

| Quantity | Free F | Integrated F |
|---|---:|---:|
| C₀ | 75.530 | 75.530 |
| s in mm | 552.313 | 0.010 |
| b | 0.0386 | 0.4125 |
| IP electron | 51.912 | 75.519 |
| FSR | 23.618 | 0.010 |
| Electron + FSR | 75.5303 | 75.5282 |

The bare electron changes by 23.606 GeV. The sum changes by 0.0021 GeV.
The truth check gives a 75.472 GeV electron, zero FSR and 27.037 GeV
of tracker eBrem. Only the second material candidate gets the electron
energy close to truth. Yet the location is at the lower boundary, and
the tracker and beam alone favor the no-kink solution by 0.749 score
units. The boundary safeguard in §10 rejects this material candidate.
It can discard a good individual energy as well as prevent mistakes.

For the pair the direct recoil mass is 127.823 GeV with free F and
127.881 GeV with the two integrated material candidates. After the
boundary safeguard the local mass is 127.878 GeV. Neither electron
needs an unused cluster in this example. The soft Z step gives
127.821 GeV. One pair illustrates energy sharing, not a resolution.

## 10. Decisions made outside the tracker fit

These choices affect the published study widths. They remain offline.

### Combining the two material hypotheses

Define q as the tracker and beam score without a kink minus that with
a kink. Define g as the same difference in the complete scores. Let z
be D/sqrt(S) for the no-kink case, and sigmoid(x) = 1/(1 + exp(−x)).

```text
w₁ = sigmoid(q − 8)
w₂ = sigmoid(2(g − 4)) sigmoid(z − 2.5) a
w  = max(w₁, w₂)
P  = (1 − w) P_no_kink + w P_material
```

The factor a is normally 1. For a collected neutral it is 0.15 if
the bending-signed azimuthal projection is below −0.004 or the absolute
polar projection exceeds 0.004. These are projections of the neutral
unit vector onto local directions perpendicular to the beam-constrained
electron direction. The sign uses the direction of the bend to ECAL.
The thresholds and blending rule are empirical. The weight is not a
calibrated probability for the presence of a kink.

If one fit fails, the surviving fit is used. If both fail, the fallback
is Baseline KF. When the no-kink fit is valid, the beam-constrained
track before ECAL, with energy k, can replace the combined result if
either condition is met.

* q < 10, 1 < L/A < 1.3 and |ln(A/k)| < 0.055.
* z < −4 and w < 0.5.

The direct boundary test sets w to zero at s = 0.01 mm for b > 0.01
and q < 10. Its broad-error safeguard restores the free-F solution
if σC/C₀ exceeds 4%. These choices were examined on the same 112 pairs.

### Unused cluster recovery

The offline analysis can recover at most one unused cluster or use a
track fallback. It checks the geometry, possible overlap and compatibility
with the dielectron system. If the local bar sum may already include the
energy, it can replace the estimate using the assigned energy and the
extra cluster. Adding every neighboring cluster on top of C₀ would risk
double counting.

### Two-electron update

The simulation supplies 41 response quantiles per leg. The categories
use the relative C₀ error, track discrepancy, neutral energy, material
score gain and unused light. For eligible legs, test the 41 × 41 pairs
of energy scales with the soft weight

```text
weight = 1 / [(M_ee − 91.19)² + 1.5²]
```

Marginalize over the partner and use the median correction for each
eligible electron. Recovery decisions restrict eligibility. This permits
a finite Z width. No target Higgs mass enters the calculation. The
recoil four-vector is (240,0,0,0) minus the two final electron systems.

## 11. How much each step contributed

Here σ_eff is half the shortest interval containing at least 68% of
finite entries before a mass cut. Recoil widths are in GeV. The pT
column uses the bare electron relative to generator momentum. Local
means the sum of the two fitted IP electron systems including FSR once.

### Full location and loss searches on 112 pairs

Both searches used the same C₀ and error. All 224 tracks fitted.
The final column of widths includes recovery and the soft Z step with
one common response table. A large error is at least 5 GeV or invalid.

| Method | Local | Final | pT width | Large errors |
|---|---:|---:|---:|---:|
| C₀, free F | 1.750 | 1.461 | 0.611% | 3 |
| Integrated F, material only | 1.896 | 1.471 | 0.530% | 5 |
| Include no-kink candidate | 1.595 | 1.294 | 0.456% | 5 |
| Add boundary and error safeguards | 1.551 | 1.297 | 0.395% | 3 |
| Historical C₁ estimator | 1.364 | 1.183 | — | — |

The integral alone improved the electron pT width while worsening the
local recoil width. Allowing the no-kink candidate changed the outcome.
Of 168 tracks with b > 0.01 in either fit, 41 hit the lower bound in
the integrated fit. In the FSR-only subset 17 of 30 hit that bound.
On these 30 tracks the safeguards reduced the number with an absolute
pT error above 5% from 12 to zero. The sample is small and was used
to design the safeguard.

### Replay on the 17,068 common BP-valid pairs

| Method | Local | Recovered | Final | pT width |
|---|---:|---:|---:|---:|
| C₀, free F | 2.048 | 1.664 | 1.602 | 0.656% |
| FSR probabilities and branch choice | 1.833 | 1.479 | 1.460 | 0.529% |
| Smooth branch choice | 1.827 | 1.473 | 1.447 | 0.476% |
| Also vary b | 1.812 | 1.456 | 1.427 | 0.438% |
| Historical offline C₁ combination | 1.711 | 1.379 | 1.338 | 0.436% |

The replay holds s at saved December 19 sites and removes the old ECAL
information approximately. It estimates track covariance and the local
likelihood curvature in b. The proposal scales the uncertainty of the
loss displacement by 1.5, leaving σC unchanged. It keeps an improving
physical proposal only. Two legs without usable C₀ use Baseline KF.
Each large-sample recipe has a response table trained on the same
300 calibration jobs. The 1.427 and 1.338 rows have two and one invalid
recoil masses respectively. On 8,465 confirmation pairs the corresponding
widths are 1.485 and 1.350 GeV. The confirmation set has been inspected.

The paired difference on the reference sample is 0.090 GeV before
rounding the displayed widths, with a 95% interval of 0.061–0.120 GeV
from 2,000 job resamples. This interval omits model and training choices.
A native fixed-site check on 1,367 overlapping pairs gives 1.519 before
and 1.263 after the change. The historical estimator gives 1.187 there.
Neither subset is an independent demonstration of the target.

## 12. Development priorities and the test of success

**Goal as of December 22, 2026.** Reach recoil σ_eff ≤ 1.33 GeV with
improved BP110. Keep C₀ and its calibrated uncertainty fixed. Preserve
the KF/RTS fit and continuous (s,b) optimization. The 1.338 GeV result
uses the earlier C₁ estimator. It is a reference, not the new method.

1. **Material location.** Extract DD4hep radiation length along each
   reconstructed path. Test a continuous prior on s with the same
   tracking and calorimeter observations. Keep a no-kink alternative.
2. **Resolved showers.** Evaluate measured positions, separations and
   energy fractions against the trial electron and photon predictions
   inside Simplex. Carry the covariance with C₀ and the track projection.
3. **Partly merged showers.** Fit the one- and two-shower alternatives.
   Estimate separation and its uncertainty. Allow an unresolved result
   when the fit has insufficient information.
4. **FSR probabilities.** Use the additional calorimeter information
   conditionally. Evidence already used in a shower likelihood cannot
   be multiplied in again as an independent photon probability.

Keep the pair selection, 240 GeV initial state and width definition fixed.
Compare like-for-like searches with and without each change, recording
local, recovered and final results separately. Report failures, tails,
clean electrons and hard-radiation categories. A claim of improvement
needs a fresh independent sample and checks for off-shell Z production
and backgrounds.

### Where to check the details

The installed calibration is documented in ecal-c0.md beside this file.
The material solver and FSR update are in SevenDimensionalFit.cpp and
BeamSpotFsrFitter.cpp under Reconstruction/RecBreakpoint/src.

The December 21 study is under
TrackingPerformanceStudies/eehx_track_guided_recoil_20261220.
See bp_c0_only_20261221.txt, bp_c0_only_20261221.json and
inputs/bp_c0_only_20261221.tar.gz. The archive's trial/README.txt
describes the replay. The archived analysis.py, implementation/gate/mix.h
and transform.py distinguish offline choices from the installed fit.
The earlier estimator is documented in
agents_record/2026-12-21-recoil-1338-reference.md.
