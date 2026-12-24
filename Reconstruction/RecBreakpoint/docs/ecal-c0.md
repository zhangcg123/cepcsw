# C₀ energy and its uncertainty in BP110

C₀ estimates the total electromagnetic energy associated with one electron.
A single KF measurement supplies that energy and an absolute error in GeV.
All four BP110 hypotheses see the **same measured value and error**.
For material loss `b` and fitted FSR energy `F`, the predicted total is
`p_ECAL exp(b) + F`. H₀ fixes both to zero, Hꜰ fixes `b=0`, and Hβ fixes
`F=0`. The KF uses the squared measurement error as its measurement variance.
The propagated track covariance enters the innovation variance separately.

## Steering

`BP_C0_CALIBRATION=1` is the run-card and batch default. The Gaudi property
is `C0Calibration`. It applies with a charged observation, pre-reclustering
clusters, `ElectronPhoton`, `BP_INCLUDE_HCAL=0` and
`BP_NEUTRAL_ECAL_MEASUREMENT=0`. The usual 25/200 mrad θ/φ half-window
still collects neutral clusters. The last switch controls a **separate**
neutral observation. The dedicated 111 and explicit ECAL+HCAL modes keep
their native measurements.

Set `BP_C0_CALIBRATION=0` for the native cluster observation and its
per-cluster error. The December 19 depth correction has been removed.
Reprepare cards that requested it. The 000 and 100 fits use no calorimeter
energy in either setting.

## Which energy is being measured?

* **C** is the charged reference. Follow the track to its unique charged
  pre-reclustering CyberPFA object. Sum the native energies of its distinct
  linked ECAL clusters with hits and finite positive energy. A valid C is
  required. C determines the response group and enters the fit through L/C.
* **L** is the energy to correct. Sum both digitized readout ends of each
  accepted local ECAL bar. The bar window can include light from multiple
  clusters, including photons.
* **N** is the neutral ECAL energy collected around the Baseline KF
  calorimeter entrance. The presence of at least one such cluster selects
  an uncertainty scale. The tuple keeps the native sum A = C + N for
  diagnostics.
* **H** uses the pre-HCAL clusters linked by CyberPFA to the same charged
  and selected neutral PFOs. Sum hit energies in layers 1–6 within 60 mrad
  of an ECAL centroid of that PFO. Count a linked HCAL cluster once per
  shower and scale the accepted sum by four once. Only H/L enters the fit.

**C₀ = L times the fitted correction factor.** C, N and H are never
added to that estimate. The original clusters,
track, and hit collections remain unchanged.

## Which bars contribute to L?

Project the Baseline KF momentum direction at the IP (P) and the ray from
the IP to the unique charged ECAL centroid onto each bar's surface.
Use P for both corners if the centroid is missing or ambiguous. If the
two directions have negative dot product, use the centroid ray for both
corners to avoid spanning opposite hemispheres. A missing IP direction
disables C₀.

In the barrel project at the bar radius, using the shorter azimuthal arc
and z. In an endcap project at the bar's z, using x and y. A ray must point
towards that endcap. One valid ray gives a point window and zero valid rays
exclude the bar. Expand the rectangle between the projections on both sides.

| Bar measures | Margin along measured coordinate | Margin along bar |
|---|---:|---:|
| Barrel azimuthal distance | 150 mm | 260 mm |
| Barrel z | 150 mm | 290 mm |
| Endcap x or y | 150 mm | 320 mm |

Divide each absolute displacement from the rectangle centre by its
expanded half-width and use the larger ratio as the distance. Assign the
bar once to the track with the smallest distance strictly below one.
An exact tie keeps the earlier input track. There is no angular preselection.
The KF calorimeter entrance still defines the separate neutral window.

## Crystal-edge response

Each electron enters one of eight groups. Use barrel if more than half of
L is in the barrel. The L/C boundaries are 0.95, 0.975 and 1.0, with
equality assigned to the upper bin. This rule also selects the group for
mixed showers. Exactly half barrel light selects an endcap group.
The nine numbered inputs have seven active slopes in each barrel group
(x1–x6 and x9) and eight in each endcap group (x1–x8), plus one intercept
per group. Inactive inputs and their coefficients are zero. Each group also
has a transition slope a and offset bₘ for light shared between regions.

For one electron the response is

```text
M  = 2 sqrt((L_barrel/L) (1 − L_barrel/L))
g₃ = (1 − M) beta[3] x₃ + M (a x₃ + bₘ)
g  = beta[0] + sum(j=1..9, j ≠ 3) beta[j] xⱼ + g₃
C₀ = L exp(clip(g, center − 0.15, center + 0.15))
```

The training target is `log(T/L)`. T is the generator electron energy
after generator FSR plus its associated generator FSR photons once. That
electron already carries the energy it will radiate as tracker eBrem.
The response fit minimizes the robust residual in log energy jointly for
all slopes and the intercept in each group. The center is the group's median
training target. Fit the base coefficients on 102,001 electrons from 300
training jobs. Both fitting stages use the regional facing edges for x₄.
For x₃ the first fit uses the common logarithm, facing edges for pure
showers and the historical pooled outermost rows for mixed showers.
Freeze the base fit, recompute x₃ with regional facing edges, then use
the 6,046 mixed training electrons to fit the transition in each group.
Subtract the fixed terms and (1 − M) beta[3] x₃ from log(T/L). Regress
that residual on M x₃ and M jointly, with both coefficients nonnegative.
Refit the existing error scales after the interpolation.
Truth enters the offline training and evaluation. Event processing
uses only reconstructed inputs for the energy and its error.

The [implementation](../src/EcalC0Calibration.cpp) computes the following
dimensionless inputs from 18 layers in nine crossed pairs. Rank modules and
staves separately using all accepted bars across all layers. Each ranking
defines a leading index. Each subassembly has two outermost crystal rows
per layer. The next row towards the interior is the inward neighbor.
Normalize light fractions by L.

| Input | Meaning |
|---|---|
| x1 | (E₁₆ + E₁₇ + H) / L, with no cap on either the last crossed pair or early HCAL fraction. |
| x2 | ln(L/C), sensitive to differences between the local bar sum and charged cluster assignment. |
| x3 | Both regions use F(G_local) = −½ log(1 − min(0.99,2G_local)). |
| x4 | Imbalance of the two facing-edge energies used by x3, evaluated separately per region and view. |
| x5 | Sharing across segments at equal depth summed over all rows, less half the light in the inward neighbor row. |
| x6 | Edge light in the final three crossed pairs. |
| x7 | Endcap groups only. Depth mismatch between the edge-light profiles on the two sides. |
| x8 | Endcap groups only. 0.03 times the energy-weighted mean pair index (0–8) minus 0.12. |
| x9 | Barrel groups only. Edge-weighted depth deficit D. |

### Which edges enter G?

For x3 and x4, determine the leading indices independently in the barrel and
each endcap. Every shower uses the same facing-edge rule. Light in a
barrel row cannot supply the opposite side of an endcap gap.

Find each leading index independently by summing all selected bars with
that index, over both views and all depths. The lower index wins a tie.
For each leading segment, include both edges wherever an active neighbor
exists. Each immediate neighbor contributes only its edge facing the
leading segment. Exclude its far edge and more distant segments from both inputs.
**Count each selected bar once even when the opposite row is dark or
outside the window.**

| Orientation | Leading segment | Neighboring rows that count |
|---|---|---|
| Barrel view 0, z | Stave s, across modules | Last row of s−1 and first row of s+1. Staves 0 and 14 have one neighbor each. |
| Barrel view 1, azimuth | Module m, across staves | Last row of m−1 and first row of m+1. Modules 31 and 0 touch. |
| Endcap view 0, x | Stave s, across parts | High-x edge of s−1 and low-x edge of s+1, with overlapping y spans. |
| Endcap view 1, y | Part p, across staves | High-y edge of p−1 and low-y edge of p+1, with overlapping x spans. |

For each endcap pair, the stored crystal spans define the low and high
edge rows. Step one index across the edge in the measured coordinate.
Search all indices in the perpendicular coordinate for an active segment
with positive span overlap. The endcaps have no wrap. Near the central
opening a neighboring segment can be offset by one transverse index.
Requiring equal transverse indices would discard eight valid faces.
The [endcap check](../../../agents_record/2026-12-24-c0-endcap-facing-edges.md)
compares both geometries and records the limits of the span approximation.

For each region r and view v, sum the leading segment's eligible edge
energies Aᵣᵥ and its neighbors' facing edge energies Bᵣᵥ in GeV. These
sums pool both neighboring gaps and all nine depths. The subscripted Aᵣᵥ
denotes edge light. The tuple variable A = C + N denotes the full cluster
sum. Individual deposits need no partner at the same gap or depth.

```text
G_local = Σᵣᵥ √(Aᵣᵥ Bᵣᵥ) / L
x3      = −½ log(1 − min(0.99, 2 G_local))
x4      = Σᵣᵥ (√Aᵣᵥ − √Bᵣᵥ)² / L
```

Equal light on both sides gives the largest sharing for fixed edge
energy and zero imbalance. When only one side lights up, that region
and view contribute zero to G_local and their full edge energy divided
by L to x4. Opposite imbalances in separate regions or views cannot
cancel. The identity `2 G_local + x4 = Σᵣᵥ (Aᵣᵥ + Bᵣᵥ) / L` holds
before applying the logarithm. L includes every selected local bar.

M measures the balance of **all** local barrel and endcap light. It is
zero for a pure shower and one at an equal split. The transition can
change the slope of the gap correction and supply a nonzero offset even
when no internal gap has light on both sides. The interpolation replaces
the base x3 term once. The x4 contribution remains β₄ x4 in every
group, with its own fitted slope. Neither adds a KF measurement.

The segment and depth inputs x5–x7 and x9 keep their original definitions
and shower-wide leading index. The [barrel comparison](../../../agents_record/2026-12-24-c0-gap-geometry.md)
records the checks with the original D.

### Endcap depth mismatch (x7)

For each orientation and pair j, sum the outermost-row energies separately
for the leading segment and all remaining segments. Divide each sum by L
to obtain aⱼ and bⱼ, respectively. Compare the sharing obtained by pooling
all depths with the sharing obtained by matching depths first.

```text
x7 = Σ_views max(0, √((Σⱼ aⱼ)(Σⱼ bⱼ)) − Σⱼ √(aⱼ bⱼ))
```

Proportional depth profiles give zero. If light on the two sides peaks at
different depths, the same-depth overlap decreases and x7 grows. This
calculation uses no comparison with the neighboring layers.

### Barrel depth deficit D (x9)

G pools edge light across depths. D measures a dip within a single layer
and then sums over the 18 layers. Let pᵢ be all selected light in layer i
divided by L. Let aᵢ and bᵢ be the outermost-row light in the leading and
remaining segments of that layer's view, each divided by L. Include the
far edges here. At either end of the stack, repeat the end layer for
the missing neighbor.

```text
dipᵢ = max(0, (pᵢ₋₁ + pᵢ₊₁)/2 − pᵢ)
D    = Σᵢ dipᵢ (aᵢ + bᵢ) 2√(aᵢ bᵢ) / max(pᵢ, 10⁻⁶)²
```

In a pure barrel shower, x3 and x9 contribute **β₃ F(G_local) + β₉ D** to g. Fit these
two nonnegative slopes jointly with the other inputs in each group.
The same edge light can inform both terms. BP110 still receives one
energy and one error per shower. The [refit and checks](../../../agents_record/2026-12-24-c0-separate-gap-depth.md)
compare this with forcing the two slopes to be equal.

## How large is the error after C₀?

First estimate an error for this shower from the energy and the inferred
missing fraction. Use energies in GeV and define clip as limiting a value
to the given range.

```text
u       = clip(0.978 − L/C₀, 0, 0.35)
r       = hypot(0.0026 sqrt(45 / clip(C₀, 10, 85)), 0.15 u)
σ₀      = C₀ clip(r, 0.001, 0.04)
σ_used  = k × σ₀
```

The first term decreases with energy. The second grows when the response
correction has to supply more missing energy. The nominal error σ₀
underestimated the spread, especially for showers with a collected neutral.
For each group, split the training electrons by the presence of a neutral
and take `k = quantile₀.₆₈(|C₀ − T| / σ₀)`. The 16 factors are fixed
before running BP. Only the nominal relative error has a 4% cap. A large
factor allows BP to give a poorly assigned shower less weight.

| Group | Region | L/C | k without neutral | k with neutral |
|---:|---|---|---:|---:|
| 0 | Endcap | < 0.95 | 1.337 | 1.605 |
| 1 | Barrel | < 0.95 | 1.200 | 2.015 |
| 2 | Endcap | [0.95, 0.975) | 1.023 | 1.719 |
| 3 | Barrel | [0.95, 0.975) | 1.242 | 2.854 |
| 4 | Endcap | [0.975, 1) | 3.489 | 2.768 |
| 5 | Barrel | [0.975, 1) | 1.024 | 3.664 |
| 6 | Endcap | ≥ 1 | 9.379 | 1.694 |
| 7 | Barrel | ≥ 1 | 13.270 | 1.944 |

On the 57,857 comparison electrons the effective width of (C₀ − T)/T
was 0.5937%, with 67.43% within ±σ_used. For the 3,404 mixed showers
the width was 0.7416% and coverage was 62.98%. The error scale is still
conditional on group and neutral presence only. Mixed showers remain
undercovered. These samples informed the choice of response model.
The [facing-edge refit](../../../agents_record/2026-12-24-c0-facing-imbalance.md)
records the training snapshot, comparison and checks.

The [frozen parameters](../src/EcalC0Parameters.h) include the complete
coefficients, error factors and TDR_o1_v01 endcap crystal extents. They
are specific to this geometry, readout, selection and simulation.
A central 68% interval about C₀ does not establish a Gaussian response,
a calibrated track covariance or a recoil-mass improvement. The track
direction helps select the shower, so independence is approximate.
See the [offline fit](../../../agents_record/2026-12-23-c0-uncapped-leakage.md)
and [C++ comparison](../../../agents_record/2026-12-24-bp-c0-charged-reference.md).

## Flat tuple

All fields have prefix `ecal_c0_`. Use the energy and errors only for status 1.

| Field | Contents |
|---|---|
| `status` | 1 applied, 0 inactive, −1 no usable observation, −2 missing banks, −3 invalid readout, −4 no IP direction, −5 local energy ≤ 1 GeV |
| `group` | Index in the table, or −1 |
| `assigned_energy`, `local_energy`, `early_hcal_energy` | A, L and H in GeV |
| `inputs[9]` | Nine doubles, x1 through x9. Slots [2] and [3] contain F(G_local) and facing-edge imbalance. Slots [6], [7] and [8] contain endcap depth mismatch, endcap shifted mean depth and barrel D, respectively. |
| `mixed_weight` | M in the x3 interpolation. Zero for a pure shower, one at an equal split, NaN if C₀ was unavailable. |
| `energy` | C₀ in GeV |
| `nominal_energy_error`, `energy_error` | σ₀ and σ_used in GeV |

Use `charged_ecal_input_energy` for C. The original `ecal_c0_assigned_energy`
field continues to contain A. Check both the array length and production
revision before reading older tuples.

| Revision | Length | Input definitions |
|---|---:|---|
| Through `98c7e46` | 8 | x3 held F(G) + D and x7 was zero. D cannot be recovered separately from that sum. |
| `d78137b` through `af46feb` | 8 | x3 held F(G). For barrel groups only, move the saved x7 to x9 and zero x7 when converting to the nine-input layout. |
| `3825ad4` | 9 | Barrel x3 held F(G) and endcap x3 held G. Mixed showers used pooled outermost rows. |
| `e46e0fc` | 9 | Both regions use F(G_local). The separate mixed weight is needed to reconstruct g₃. The x4 term still used all outermost rows. |
| After `e46e0fc` | 9 | x3 and x4 share the regional facing edges. Recompute x4 from the bars before using the refitted coefficients. |

Endcap groups keep x7 and x8 in both layouts. Pad their old arrays with a
zero x9. The [December 21 installation](../../../agents_record/2026-12-21-bp-c0-installation.md)
used L/A. Through `d78137b`, pure endcap x3 included all outermost rows.
Reindexing an old array cannot reproduce changes to the calibration itself.

A negative status leaves the original observation routing in place.
A missing charged observation still invokes the normal earlier-stage
fallback. The response never creates a measurement from neutral energy alone.
