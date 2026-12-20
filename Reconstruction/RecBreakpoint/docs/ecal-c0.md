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

* **A** is the sum of the linked charged ECAL energy and the selected
  neutral ECAL energies before reclustering. It uses CyberPFA's cluster
  energies, with their native corrections. A valid charged observation is
  required even when neutral energy is present.
* **L** sums both readout ends of each accepted local digitized ECAL bar.
  A bar belongs to the closest candidate within 405 mrad of any of its
  IP track, ECAL entry or charged centroid directions. Ties go to the
  earlier input track. For each bar, project the IP direction and the
  centroid direction to that radius (barrel) or z (endcap). A missing or
  ambiguous centroid falls back to the track entrance, then the IP direction.
  Accept the span between these projections plus 150 mm in the measured
  coordinate. In the other coordinate use 260 mm for barrel bars measuring
  azimuthal displacement, 290 mm for those measuring z, or 320 mm in the endcap.
  This window is independent of the neutral-cluster window.
* **H** uses the pre-HCAL clusters linked by CyberPFA to the same charged
  and selected neutral PFOs. Sum hit energies in layers 1–6 within 60 mrad
  of an ECAL centroid of that PFO. Count a linked HCAL cluster once per
  shower and scale the accepted sum by four once. Only H/L enters the fit.

A and L observe much of the same energy. Their ratio indicates how well
the cluster assignment agrees with the local readout. **Never add A to L,
H to C₀, or the collected neutral energy to C₀.** The original clusters,
track, and hit collections remain unchanged.

## Crystal-edge response

Each electron enters one of eight groups. Use barrel if more than half of
L is in the barrel. The ratio boundaries are 0.95, 0.975 and 1.0, with
equality assigned to the upper bin. The fit has six slopes in each barrel
group and eight in each endcap group, plus one intercept per group.

For one electron the response is

```text
g  = beta[0] + sum_j beta[j] x[j]
C₀ = L exp(clip(g, center − 0.15, center + 0.15))
```

The training target is `log(T/L)`. T is the generator electron energy
after generator FSR plus its associated generator FSR photons once. That
electron already carries the energy it will radiate as tracker eBrem.
The response fit minimizes the robust residual in log energy jointly for
all slopes and the intercept in each group. The center is the group's median
training target. Truth enters the offline training and evaluation. Event
processing uses only reconstructed inputs for the energy and its error.

The [implementation](../src/EcalC0Calibration.cpp) computes the following
dimensionless inputs from 18 layers in nine crossed pairs. In each bar
orientation, compare the leading segment by deposited energy to all other
segments. The outermost crystal row is the edge, and the next row is its
inward neighbor. Normalize light fractions by L.

| Input | Meaning |
|---|---|
| x1 | Last crossed pair fraction capped at 0.085, plus H/L capped at 0.06. Both indicate leakage. |
| x2 | log(L/A), sensitive to energy collected differently by CyberPFA and the local window. |
| x3 | Sum of geometric means of the opposing edge fractions in each orientation. In the barrel convert this sum G to −½ log(1 − min(0.99,2G)) and add the depth-local light deficit where both sides are lit. |
| x4 | Excess one-sided edge light, the sum of squared differences of the square roots of the two edge fractions. |
| x5 | Sharing across segments at equal depth summed over all rows, less half the light in the inward neighbor row. |
| x6 | Edge light in the final three crossed pairs. |
| x7 | Endcap only. Opposing edge light shared across all depths minus the part coincident at the same depth. |
| x8 | Endcap only. 0.03 times the energy-weighted mean pair index (0–8) minus 0.12. |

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

| Group | Region | L/A | k without neutral | k with neutral |
|---:|---|---|---:|---:|
| 0 | Endcap | < 0.95 | 1.377 | 1.682 |
| 1 | Barrel | < 0.95 | 1.254 | 2.140 |
| 2 | Endcap | [0.95, 0.975) | 1.032 | 1.286 |
| 3 | Barrel | [0.95, 0.975) | 1.291 | 2.002 |
| 4 | Endcap | [0.975, 1) | 3.247 | 4.783 |
| 5 | Barrel | [0.975, 1) | 1.031 | 1.435 |
| 6 | Endcap | ≥ 1 | 8.682 | 6.922 |
| 7 | Barrel | ≥ 1 | 14.261 | 11.364 |

For example, C₀ = 50 GeV and L = 48.5 GeV give σ₀ = 0.137 GeV.
In barrel group 3 (for example A = 50.5 GeV), BP uses 0.177 GeV without a
neutral or 0.275 GeV with one. The error changes the statistical weight,
leaving the central C₀ value unchanged.

The [frozen parameters](../src/EcalC0Parameters.h) include the complete
coefficients, error factors and TDR_o1_v01 endcap crystal extents. They
are specific to this geometry, readout, selection and simulation.
A central 68% interval about C₀ does not establish a Gaussian response,
a calibrated track covariance or a recoil-mass improvement. The track
direction helps select the shower, so independence is approximate.
See the [installation and validation record](../../../agents_record/2026-12-21-bp-c0-installation.md).

## Flat tuple

All fields have prefix `ecal_c0_`. Use the energy and errors only for status 1.

| Field | Contents |
|---|---|
| `status` | 1 applied, 0 inactive, −1 no usable observation, −2 missing banks, −3 invalid readout, −4 no IP direction, −5 local energy ≤ 1 GeV |
| `group` | Index in the table, or −1 |
| `assigned_energy`, `local_energy`, `early_hcal_energy` | A, L and H in GeV |
| `inputs[8]` | x1 through x8, with zeros in unused barrel columns |
| `energy` | C₀ in GeV |
| `nominal_energy_error`, `energy_error` | σ₀ and σ_used in GeV |

The existing charged and collected neutral fields retain their native
values. A negative status leaves the original observation routing in place.
A missing charged observation still invokes the normal earlier-stage
fallback. The response never creates a measurement from neutral energy alone.
