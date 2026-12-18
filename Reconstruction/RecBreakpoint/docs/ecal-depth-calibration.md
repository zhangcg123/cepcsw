# Charged ECAL depth calibration

`BP_ECAL_DEPTH_CALIBRATION=1` is the default in the run card and batch helper.
The Gaudi property is `EcalDepthCalibration`. Use `0` for the previous input.
Regenerate frozen cards to steer the switch and load the digitized banks.

## What goes into BP

`collectChargedEnergy` identifies the charged PFO linked to the track.
For a single eligible pre-reclustering ECAL cluster, **T** is the energy
returned by `cluster.getEnergy()`, including CyberPFA's corrections.
Once the neutral window is known to be empty, BP estimates a residual
response from the shower depth and the agreement of the local deposit with T.
The [implementation](../src/EcalDepthCalibration.cpp) uses only reconstructed
quantities. The digitized energies enter two ratios and are never added to T.

BP divides T by that response **once per track** before building any
calorimeter observation. H₀, Hꜰ, Hβ and Hβꜰ use the same corrected energy.
The default uncertainty in GeV remains `0.011 sqrt(E) + 0.004 E` evaluated
at the energy used. The correction leaves the PFO, saved clusters, neutral
window, tracker-only fit and beam-only fit unchanged.

## Reconstructing the profile

The coefficients apply to the TDR crystal layout with nine crossed pairs.
Use the cluster centroid in mm, its transverse radius R and its absolute
longitudinal coordinate Z. The barrel requires R > 1770 and Z < 1.28 R.
The endcaps require Z ≥ 2930 and atan2(R, Z) < 36°. Use the endcap on the
same side of the IP as the cluster. The accepted input range is 20–80 GeV.

Sum the two consecutive readout ends with the same cell ID once per bar.
Start with the ray from the IP to the cluster center. In each view find
the highest-energy positive bar inside the seed window. Its precise
coordinate defines that component of a second ray. Sum positive bars
around this ray across all nine pairs. The windows are strict half-widths
in mm at the depth of each bar. The longer window accounts for the
coordinate represented by the bar center.

| Bank and measured coordinate | Seed, precise / long | Sum, precise / long |
|---|---:|---:|
| `ECALBarrel`, azimuthal arc | 90 / 230 | 150 / 252 |
| `ECALBarrel`, z | 100 / 245 | 150 / 280 |
| `ECALEndcaps`, x or y | 100 / 320 | 150 / 320 |

Let D be the sum over the local bars, and L the contribution of the
last crossed pair. Require both seeds, D ≥ 1 GeV and 0.90 ≤ D/T < 0.986.

\[
 r = D/T,\qquad f = \min(L/D,0.03),\qquad
 E_{\rm BP} = \frac{T}{1+a(r)+b(r)f}.
\]

Interpolate each region's response coefficients linearly at r = 0.90,
0.95 and 0.98. Hold the last values up to the upper acceptance edge.
Here b is a calibration coefficient independent of the fitted tracking loss.
The coefficients and cell-ID decoding live together in the implementation.
For the eeHX calibration sample, fitting procedure and measured performance,
see the [December 19 checks](../../../agents_record/2026-12-19-bp-ecal-depth-calibration.md).

## Reading the breakpoint tree

`charged_ecal_input_energy` stores the linked ECAL energy before the correction.
`free_loss_charged_ecal_energy` stores the ECAL energy given to the fits.
In ECAL-only mode it equals `charged_calo_energy`. The two profile fields
are `charged_ecal_patch_ratio` (D/T) and `charged_ecal_last_pair_fraction`
(L/D before the cap). Unavailable quantities are NaN.

| `charged_ecal_depth_status` | Action or reason |
|---:|---|
| 1 | Applied barrel response |
| 2 | Applied endcap response |
| 0 | Inactive, including disabled calibration, unselected track, final PFO or HCAL mode |
| −1 | No unique charged observation with exactly one usable ECAL cluster |
| −2 | Collected neutral, missing track reference or failed window evaluation |
| −3 | Energy or geometry outside the calibrated range |
| −4 | Missing or incompatible digitized bank, no two-view seed or insufficient local energy |
| −5 | Measured D/T outside the supported range |

Every nonpositive status preserves the original measurement and its uncertainty,
including an absent measurement. A resolved neutral can contribute to the
local patch and is already handled by BP's neutral collection. Such tracks
keep their existing charged and neutral observations.
