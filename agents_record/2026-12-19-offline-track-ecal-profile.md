# December 19, 2026 · Combining Baseline KF and the ECAL shower profile

**Resume here for the offline energy estimator.** It estimates the total
energy of an electron and its associated radiation. It uses Baseline KF
momentum and one calibrated ECAL observation. The nominal result retains
the BP110 + FSR four-vector direction and uses a BP likelihood difference
as evidence for radiation. It replaces the fitted BP energy. The installed
BP110 fit and its [charged-cluster correction](2026-12-19-bp-ecal-depth-calibration.md)
remain unchanged.

The [earlier two ECAL checks](2026-12-19-bp110-ecal-energy-consistency.md)
are a separate comparison. Their output never enters this estimator.

The [offline ECAL calibration study](2026-12-19-offline-ecal-profile-calibration.md)
records the response fit, the training intervals and all eight combinations
of ECAL correction, tracker energy and extra photon recovery. With the
other two steps enabled, the fitted response reduces recoil σ_eff from
2.892 to 1.831 GeV on the same 17,068 pairs.

## What is measured on each leg

- **K** is the Baseline KF energy at the IP, computed from CompleteTracks.
- **A** is the CyberPFA pre-reclustering charged cluster energy before the
  BP depth correction plus the neutral ECAL energies collected around the
  KF entry. The half-widths are 25 mrad in θ and 200 mrad in φ.
- **H** is the local digitized ECAL bar energy. Sum both ends once per bar.
  At each depth, span the projections of the KF IP direction and the ray
  from the IP to the charged centroid. Extend the measured coordinate by
  150 mm and allow for the crystal length in the other coordinate.
  Assign each bar to just one leg using proximity to its IP direction,
  KF entry or charged centroid.
- **C** is one response-corrected energy. Start with U = A if H ≤ A,
  otherwise U = H / 0.974. The two sums share deposits. Never add H to A.
  Fit the response log(U / E_ref) and multiply U by the exponential of
  the negative fitted response. E_ref is the post-FSR generator electron
  energy plus its linked generator FSR energy. The electron already
  carries the energy later lost to material eBrem.

The empirical calibration uses nine crossed readout pairs, the late
energy fraction, shower depth, angle, lateral spread and module boundaries.
There are 15 H/A intervals per detector region, with 2–36 fitted coefficients
per interval and 866 in total. The 300 calibration jobs supplied 102,001
usable legs. The fit uses a robust soft L1 loss. Truth enters sample
selection, calibration and performance checks. The estimator itself reads
reconstructed quantities. There is no explicit electron–photon shower split.

## How tracking and the profile are combined

Let E be the desired energy. The model allows a nonnegative deficit ℓ
in the tracker measurement. A clean track can have exactly zero deficit.
Positive ℓ can absorb eBrem, FSR or track bias. It does not identify a
photon or measure the material kick b at a particular location.

$$
\log K = \log E - \ell + \epsilon_K,\qquad
\log C = \log E + \epsilon_C,\qquad \ell \geq 0 .
$$

Use fractional working scales $s_K$ and $s_C$. Set $s_K$ to 1.6 times
the KF relative pT error, clipped to 0.0016–0.007, or 0.0024 if unavailable.
Start $s_C$ at the fitted response interval's residual σ_eff clipped to
0.0015–0.18. For $0.82 < H/A \leq 1$, replace it by the following scale
with C in GeV.

$$
s_C^2 = (0.0024)^2\,45/C +
  [0.18\,\operatorname{clip}(0.978-H/C,0,0.35)]^2 .
$$

Define $d=\log(C/K)$, $S^2=s_K^2+s_C^2$ and $z=d/S$.
This approximation neglects correlations from track-guided cluster selection.
Compare zero loss with 96 positive hypotheses spaced uniformly in log ℓ
from ℓ = 0.002 to 1.75. The implementation caps |z| at 20 in the zero-loss
exponential to avoid underflow.

$$
w_0=e^{-\min(|z|,20)^2/2},\qquad
w_j=a\,\Delta\log\ell\,e^{-(d-\ell_j)^2/(2S^2)},\qquad
\bar\ell=\frac{\sum_j \ell_j w_j}{w_0+\sum_j w_j}.
$$

Q is the saved −2 log likelihood for FSR only minus that for eBrem + FSR.
Use $a=0.65$ when the collected neutral energy is positive or Q ≥ 10.
Otherwise use $a=0.10\,\operatorname{clip}(0.004/s_C,0.25,1)$.
This coefficient sets the positive-loss weight per unit log ℓ.

$$
\log(E/K)=\frac{s_K^2\,d+s_C^2\,\bar\ell}{s_K^2+s_C^2}.
$$

The central calculation is an inverse-variance weighted mean of log C
and the corrected tracker estimate log K + mean ℓ. The following explicit
decisions also matter. Counts refer to 34,136 legs from successful pairs.

| Final decision in precedence order | Legs |
|---|---:|
| Missing usable A or H ≤ 1 GeV. Use K if H ≤ 1, otherwise max(K, H / 0.974) | 2 |
| Q < 10, 1 < H/A < 1.30 and abs(log(A/K)) < 0.055. Protect K | 390 |
| z < −3. Use K | 387 |
| z > 7. Use C | 10,066 |
| Otherwise use the weighted log-energy estimate above | 23,291 |

### Two tracks from the discussion

The identifiers are job, zero-based event and input track. Energies are in
GeV. Neither leg had tagged FSR or received an extra isolated photon.

| Track | K | A | H | C | z | Estimated E | Truth energy |
|---|---:|---:|---:|---:|---:|---:|---:|
| 251 / 174 / 12 | 45.057 | 45.175 | 43.277 | 45.260 | 0.89 | 45.125 | 45.081 |
| 285 / 44 / 24 | 44.990 | 59.944 | 58.570 | 60.054 | 98.70 | 60.054 | 60.140 |

The first track uses the weighted calculation. The second has 16.080 GeV
of truth eBrem and 7.631 GeV of collected neutral energy. It takes C
directly through the z > 7 rule. Its agreement with truth therefore tests
the calorimeter response and the upper threshold. The loss integration
does not enter its final energy.

## Constructing the recoil

Scale the saved BP110 electron plus fitted FSR four-vector by E divided by
its energy. Use the KF direction when the BP fit is missing. Do not append
the fitted FSR, an eBrem photon or any in-window neutral a second time.

The last step permits one additional neutral per pair. Require a pre-ECAL
cluster with hits and no PFO track, outside both legs' assigned IDs and
projected regions. Require 3 < energy < 90 GeV and an opening angle below
0.6 rad to the nearer IP track. For upper angle boundaries of 0.12, 0.17,
0.22, 0.35 and 0.60 rad, use isolation radii of 0.04, 0.08, 0.12, 0.18
and 0.25 rad. Require all other cluster energy in the cone, including charged
clusters, to be below 5% of the candidate energy. Add the nearest passing
candidate as a massless four-vector along its own IP-to-centroid direction.
Neither the Z mass nor the recoil mass enters this nominal selection.

## Paired evidence and discussion points

Use the December 19 ECAL-only ContinuousSimplex production
`higgs_eeHX_BP7D_SIMPLEX_ECAL_DEPTH_500jobs_200evt_20261219`.
Of 500 jobs, 300 set the calibration and 50 guided development. With the
calculation frozen, the next 50 gave 1.789 GeV. The final 100 jobs have
20,000 generated events, 19,705 selected pairs and 17,068 with valid
Baseline KF and BP110 + FSR on both legs. The following comparison uses
those same 17,068 pairs across barrel, endcap and mixed events.

| Estimate | Recoil σ_eff [GeV] | Fitted core σ [GeV] | Raw events at 124–126 GeV |
|---|---:|---:|---:|
| Baseline KF | 7.247 | — | 3,760 |
| BP110 + FSR | 3.625 | 0.420 | 7,319 |
| Earlier ECAL checks | 2.699 | 0.393 | 8,082 |
| Calibrated shower energy | 2.217 | 0.326 | 8,428 |
| Track + profile | 1.981 | 0.262 | 9,117 |
| Track + profile + isolated photon recovery | 1.831 | 0.266 | 9,318 |
| Same recovery with KF direction and Q set to zero | 1.851 | 0.265 | 9,268 |

σ_eff is half the shortest span covering at least 68% of finite recoil
masses. The core fit uses a double-sided Crystal Ball over 120–130 GeV.
The last row tests dependence on the two explicit BP inputs. It still uses
the BP sample and cluster collection. A separate reconstruction without
the BP package has not been tested.

Discuss these limitations before changing the native fit.

1. **Energy scale.** The fitted peak moved from 124.986 to 125.033 GeV
   relative to the earlier checks. The new peak's statistical fit error
   is about 6 MeV. Raising the ECAL scale by 0.1% moved it down by 87 MeV
   with fixed BP scores and photon selection.
2. **Clean tracks.** Of 3,633 zero-tagged-radiation tracks, 74 missed
   truth by more than 2%, versus three for Baseline KF. Fifty were already
   outliers before the extra photon. The extra neutral moved 375 pairs
   into 120–130 GeV and 77 out. Check contamination before accepting it.
3. **Uncertainty.** Only 57.3% of usable test legs fall within one
   assigned ECAL scale of truth in log energy. Feeding the combined
   result back as an independent BP hit would reuse track and ECAL
   information. A native treatment would need calibrated uncertainties
   and a joint treatment of these observations.

## Reproduction

The [local study and plots](http://127.0.0.1:8000/eehx_track_ecal_profile_20261219/)
are under `TrackingPerformanceStudies/eehx_track_ecal_profile_20261219/`.
The analysis scripts, coefficients and data are local artifacts, outside Git.
See METHOD.md and REPRODUCE.md there. The readout is in readout.py, the
calibration and combination in estimate.py and the four-vectors in predict.py.
Both supplied checksum manifests passed. The raw input replay covered every
reserved job and the 4,917 matched gun electrons. The original KF, BP and
earlier-check four-vectors matched exactly on all 19,705 selected pairs.

From the local study directory, the following verifies the saved files and
recomputes the widths in memory without rewriting the plots.

```bash
sha256sum --quiet -c frozen.sha256
sha256sum --quiet -c results.sha256
PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 python3 - <<'PY'
from evaluate import load, verify, width
data = load()
verify(*data)
keep = data[0]['both_valid']
for key in ('kf', 'bp', 'saved', 'profile', 'local', 'final', 'no_kink'):
    print(key, width(data[-1][key][keep]))
PY
```
