# Breakpoint backward refilter retirement

RecBreakpoint runs an outward hit filter and uses its stored transitions in the RTS smoother. The ordinary, material free-loss and truth-override independent inward hit refilters have been retired. Each fitter call returns one smoothed result. FixedSite, DiscreteScan, ContinuousSimplex and Iterated7D remain available. RecBreakpointIdentification retains its separate baseline-KF direction diagnostics.

New flat tuples omit the 64 backward-specific track branches. The three backward EDM track collections and their three index maps are retired. Regenerate frozen cards that set the removed properties. The card and batch helper reject the retired switches and seed scale.

## Local ECAL-only regression

The reference used commit `4d01e73`. The candidate used an isolated installation. Both processed entries 11, 16 and 17 of `rec-higgs-71.root` from the 500-job eeHX ECAL-truth REC production of November 12. Each configuration recorded 84 input track rows, including six selected production electrons.

| Configuration | Retained track fields compared | Result |
|---|---:|---|
| ContinuousSimplex BP110 with floating FSR | 1,017 | All values equal, including per-hit vectors, IP states, covariance, hypothesis scores and validity |
| FixedSite tracker-only with truth override enabled | 893 | All values equal, including two applied truth overrides and four ordinary copies on selected tracks |

All 127 event-level fields matched in both runs. The tracker-only PODIO readback matched 426 retained EDM data fields, including fitted track states, indices and hit references. The only removed logical collections were the three backward track collections and their index maps. All 19 package CTests passed with the candidate library on the runtime path, and 79 ECAL-only Python tests passed. The project default installation was not refreshed.
