# Where to resume the electron study on December 22

The electron discussion is paused for a photon test of the frozen C₀
calibration. Keep the installed BP110 tracker, C₀ and its uncertainty
unchanged. The goal remains a recoil σ_eff of 1.33 GeV or less.

**The best full-sample result is 1.386 GeV offline.** The installed
BP110 + floating FSR gives 2.028 GeV. The simpler analysis the user
asked to examine last reaches 1.522 GeV without C₁ or the final two-electron
update. All three numbers use the same event selection.

## What to compare

Use `higgs_eeHX_BP7D_SIMPLEX_C0_500jobs_200evt_20261222`, 500 jobs
of 200 events. The production-electron selection gives 98,437 pairs.
Require both BP110 + FSR fits to be valid for this comparison, leaving
89,383 pairs. Of their 178,766 legs, 178,756 have an applied C₀ correction.
The ten others use the native BP observation and keep Baseline KF for
the simpler offline combinations. Never add fitted eBrem to an IP electron.
Include fitted FSR once when building the fitted system. C₀ already covers
collected neutral energy. Early linked HCAL light indicates leakage.

The metric is half the shortest interval containing at least 68% of all
finite recoil masses before the display cut. The displayed 10 ab⁻¹
normalization uses 0.704 per generated event. The installed and simple
estimates have four undefined masses each, the full estimate three.

| Same pairs, 240 GeV | Recoil σ_eff [GeV] |
|---|---:|
| Baseline KF | 7.426 |
| Direct inverse-variance mean of KF and C₀ | 6.892 |
| C₀ with the KF direction | 2.299 |
| Installed BP110 + FSR | 2.028 |
| Installed BP110 + recovered clusters, then KF fallback | 1.654 |
| KF and C₀ allowing for radiation loss | 1.879 |
| Previous row plus extra cluster recovery | 1.545 |
| Previous row plus KF fallback | 1.522 |
| Full offline combination | **1.386** |

## Simpler method under discussion

The [weighting comparison](http://127.0.0.1:8000/bp110_c0_sigma_weighting_20261222/)
stores the three last-stage alternatives in `comparison.npz` as `loss`,
`recovery` and `fallback`. The fitted BP direction and scores enter the
loss estimate. Weight log energies using the calibrated C₀ error and a
KF relative error multiplied by 1.6 and bounded to 0.16–0.70%. Check
possible overlaps and very large discrepancies first. For intermediate
discrepancies compare zero loss and 96 positive losses using the BP score
difference and collected neutrals. Ordinary inverse-variance weighting
strongly favors the measured track even if a photon took energy away.

The next step excludes clusters used by either electron. It adds one
detached photon in 4,863 pairs. For 1,911 overlaps, first replace the
local energy estimate with the assigned distinct cluster sum and then add
the extra photon. A further 1,208 pairs revert to KF on one leg. No change
is made in the remaining 81,401. Both decisions already use compatibility
with the Z mass. Check the FSR-only and both-radiation subsets when
revisiting fallback, which slightly worsened their widths.

## Best full method to preserve

Start from the [full offline replay](http://127.0.0.1:8000/bp110_c0_full_offline_20261222/)
and the [original derivation](2026-12-21-recoil-1338-reference.md).
The local study directory under `TrackingPerformanceStudies` contains
`combination.npz`, `fold_responses.json` and `summary.json`.

| Step | Array | σ_eff [GeV] |
|---|---|---:|
| Recalculate the shower energy with track and photon trajectories, then combine C₁ with KF allowing radiation | `original_track` | 1.777 |
| Substitute supported pre-kink momentum on 15,798 legs | `original_inner` | 1.769 |
| Recover one unused cluster in 4,804 detached and 1,843 overlapping cases | `original_clusters` | 1.451 |
| Allow KF fallback in 1,325 more pairs | `original_recovery` | 1.426 |
| Use the joint response and soft Z weight on eligible legs in 66,224 untouched pairs | `full_original` | 1.38554 |

C₁ replaces the energy estimate. Adding C₀ to C₁ would count the shower
twice. The full method uses the earlier auxiliary C₀ to normalize photon
fractions. Using the installed C₀ there gives 1.38565 GeV in `final`.
The joint update uses the two conditional energy distributions, weights
by 1 / [(m_ee − 91.19 GeV)² + (1.5 GeV)²] and takes the marginal median
for each eligible leg. With equal weights the width was 1.416 GeV.

Five groups of 100 jobs hold out each group from the offline response fit.
The installed C₀ training overlaps part of the full sample. Frozen test
and confirmation groups give 1.365 and 1.368 GeV. The historical 1.338 GeV
used 17,068 valid December 19 pairs. On 17,037 test pairs common to both
productions, the corresponding frozen December 22 value is 1.340 GeV.
The 1.059 GeV pilot covered only 96 selected pairs. Validate on independent
data, backgrounds and off-shell Z events before deployment.
