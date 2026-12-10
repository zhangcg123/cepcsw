# Reconstructed hit-path reuse in the breakpoint fit

Commit `4ee8f6a` builds the cumulative hit-chord distances on the first material trial for each selected track. All material trials on that track reuse the table. Each trial still performs its own helix propagation, filtering and smoothing.

## 100-event comparison

The previous build (`483d4f0`) and the changed build ran in isolated installations on ailogin002. Both processed event indices 0–99 of `higgs_eeHX_ISRFSRON_REC_ECALTRUTH_500jobs_200evt_20261112/rec-higgs-71.root` with one-kick ContinuousSimplex, ECAL-only BP110, production-electron selection, floating FSR on, truth override off and verbose dumps off. The jobs overlapped on the shared host.

| Build | Wall seconds | User CPU seconds | System CPU seconds |
|---|---:|---:|---:|
| Previous | 1909.27 | 1880.62 | 9.96 |
| Cached path | 1931.21 | 1911.00 | 4.18 |

All 965 breakpoint fields across 3,136 rows and all 127 neutral-PFO fields across 100 events agreed exactly, including validity flags and optimizer trial histories. All 199 selected tracks had a successful tracker-only 000 refit. Valid BP110 score counts were 187 for H₀, 182 for Hꜰ, 187 for Hβ and 183 for Hβꜰ. Both builds recorded 51,565 eBrem-only optimizer calls.

The independent comparison with file 71 of the December 3 full-tracker 500-job production paired all 199 selected tracks by event and input-track index. All four hypotheses agreed exactly in score validity, score and IP parameters. The fitted FSR energies, electron four-momenta, and Hβꜰ material loss and location also agreed wherever applicable.

The 100-event timing pair showed no overall speedup. The cached build took 21.94 seconds longer (1.15%). A single pair on a shared host does not resolve a small systematic timing difference.

## Focused regression

For events 11, 16 and 17 of the same REC file, all flat-tuple fields and 426 EDM fields agreed for the one- and two-kick BP110 runs and the FixedSite tracker-only truth-override control. All six selected tracks retained their 000 endpoints. All 19 RecBreakpoint package tests passed.
