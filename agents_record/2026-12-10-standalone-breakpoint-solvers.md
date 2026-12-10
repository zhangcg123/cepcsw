# Standalone breakpoint solvers

The run card and the batch helper accept one explicit `BP_KICK_SOLVER` per
run. The four choices are `FixedSite`, `DiscreteScan`, `ContinuousSimplex`
and `Iterated7D`. Both named eeHX launchers default to `ContinuousSimplex`.
Regenerate frozen cards that used `ThreeFamilies` or set the former Gaudi
property `SolverResultTree`.

Each job writes one `breakpoint` track tree with the selected solver name,
ordinary fits, material fit and the configured BP110 hypothesis scores.
`neutral_pfos` remains the event tree. The EDM collections retain the
standalone names. The [December 1 record](2026-12-01-three-breakpoint-solver-families.md)
describes the retired grouped format for reading older files.

## Regression

The mechanical comparison used ECAL-only BP110, floating FSR on, truth
override off and `rec-higgs-71.root` from the 500-file ECAL-truth REC campaign.
Events 11, 16 and 17 contain six selected electrons and 84 input track rows.
The comparison checks the complete branch lists, entry counts and decoded
branch contents against the preceding standalone implementation. For each of
the four solvers all 1,081 track branches and all 127 event branches agreed.

The rebuilt package passed 19 CTest cases. The Python card and batch checks
passed 80 tests with the HCAL-specific test excluded. An additional EDM
readback on event 11 checked the ordinary/H₀ identity and the floating-FSR
track indices against the published collections. The tested installation was
isolated under `/tmp`.
