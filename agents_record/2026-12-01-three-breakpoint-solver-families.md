# Three breakpoint solver families per selected electron

The normal electron card and newly prepared BP batches on `breakpoint-7d`
use `BP_KICK_SOLVER=ThreeFamilies`. The primary Gaudi instance uses
`FixedSite` with truth interval selection. Two companions reconstruct the
location independently using `ContinuousSimplex` and `Iterated7D`. All
three read the same input event in one Gaudi loop. An explicit single
solver still runs alone. `DiscreteScan` is available on request. The
normalized conditional likelihood and the physics fits retain their
previous definitions.

One ROOT file contains `breakpoint`, `breakpoint_ContinuousSimplex` and
`breakpoint_Iterated7D`. Join by `(event_index, input_track_index)` within
the file and check `production_electron_track_selected`. Each tree records
its material endpoints and fit statuses, including fallback and actual
constraint masks. The primary writer also records the shared H₀ and Hꜰ
references, the input diagnostics and the separate event-level `neutral_pfos` tree.
The companions omit per-hit histories, per-trial arrays and duplicate
oracle results. Live EDM collection names use the same solver suffixes.
Floating-FSR and paired ECAL-only endpoints follow the existing flat-tuple
publication convention.

## Real-event check

An isolated build read `rec-higgs-1.root` from the eeHX ECAL-truth REC
campaign. The grouped run and three independent single-solver controls
used event indices 3, 11, 16, 17 and 28, with the production-electron
selector, both calorimeter calibrations, floating FSR and the separate
neutral observation enabled. There were 136 input track rows and ten
selected electrons. The standard batch verifier checked the exact ordered
event, track, selection flag and solver label in all three trees.

| Primary calorimeter result, ten selected electrons | Truth-interval FixedSite | ContinuousSimplex | Iterated7D |
| --- | ---: | ---: | ---: |
| BP110 endpoint with beam and calorimeter applied (mask 3) | 7 | 9 | 9 |
| Endpoint falling back to beam only (mask 1) | 1 | 1 | 1 |
| No material-family endpoint | 2 | 0 | 0 |
| Successful BP110 floating-FSR fit | 7 | 9 | 9 |

FixedSite could not identify a usable truth interval for event 17, track 6
or event 28, track 11. Both reconstructed-location solvers returned
endpoints on each. The grouped material fits and shared references were
compared against separate runs, including native EDM indices, AtIP helix
parameters, covariance and source hits. The underlying standalone fits
also reproduced the pre-change controls on all 1,520 track branches, 127
event branches and 466 EDM leaves for each solver. Each compact tree matched
its standalone result on all 815 comparable branches. All 28 published
BP110 endpoints, including the beam-only fallbacks, agreed with their native
EDM IP states and retained the source-track hits.

In a second check, a temporary REC copy physically omitted
`GsfG4MaterialSteps`, `GsfG4MaterialStepSpans` and
`GsfSimTrackerHitG4StepLinks`. On event 3 the selector still identified
tracks 5 and 25. FixedSite flagged both intervals unavailable. Both
reconstructed solvers produced BP110 and BP110+FSR for each track, and
the primary writer saved valid H₀ and Hꜰ references for both.

This check covers grouping, publication and failure handling. Population
momentum resolution, location resolution and production resource sizing
require a larger sample. The branch was exercised in an isolated runtime.

## ECAL-only scores and independent truth for event 3, track 25

The maintained 7D card and new batch manifests now default to ECAL-only.
The earlier grouped validation explicitly enabled paired calorimetry.
In that file the ECAL-only scores have the `ecal_only_` prefix.
With both calorimeter switches unset, a new three-solver run on event 3
reproduced the paired ECAL-only scores, masks and fitted four-vectors
exactly for selected tracks 5 and 25, including the unavailable
fixed-site material score on track 5.

| Solver | H₀ | Hꜰ | Hβ | Hβꜰ | Hβ score minus Hβꜰ score |
| --- | ---: | ---: | ---: | ---: | ---: |
| Truth-interval FixedSite | 2452.38384 | 1504.32021 | −104.13695 | −104.28885 | 0.15189 |
| ContinuousSimplex | 2452.38384 | 1504.32021 | −104.83644 | −104.84248 | 0.00604 |
| Iterated7D | 2452.38384 | 1504.32021 | −104.83629 | −104.84234 | 0.00605 |

These fits use the same hits, beam spot and 31.211 GeV summed ECAL
observation. As a normalization cross-check, evaluating Hβ at zero
material loss reproduced H₀ within 0.000012 in −2 log L. The original
REC identifies the emitter as MCParticle index 7, Geant4 track ID 3.
Four tracker eBrem photons carried 5.93891 GeV at birth. The event had
zero generator-FSR links. Hꜰ alone assigned 5.266 GeV to FSR, while
Hβꜰ with ContinuousSimplex assigned 0.0203 GeV after fitting the material
kick. A minimum-score tag would incorrectly label this electron as both.
