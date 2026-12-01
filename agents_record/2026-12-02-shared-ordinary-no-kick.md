# Ordinary tracks and material solver outputs

On `breakpoint-7d`, the ordinary track has no explicit material kick or
active emission location. The primary instance runs the native no-site
KF/RTS for each enabled observation setup. The canonical BP110 H₀ and
the charged ordinary EDM track use the same fitted endpoint. Hꜰ is a
separate shared no-site fit with a floating FSR energy.

The four kick solvers operate on free material loss. With `ThreeFamilies`,
the primary publishes the FixedSite material results. The two companion
trees publish ContinuousSimplex and Iterated7D material results. Join
the shared references from `breakpoint` by event and input track index.
The old companion `rts_*` endpoints could contain optimized material
kicks. Read the `free_loss_rts_*` fields for those endpoints in new files.

## ECAL-only regression

An isolated build read events 3, 11, 16 and 17 of the eeHX ECAL-truth
campaign's `rec-higgs-1.root`. There were 94 input track rows and eight
selected electrons. The prior 7D source was commit `2942f3a`.

| Published BP110 hypothesis | Valid selected tracks |
| --- | ---: |
| Shared H₀ | 7 |
| Shared Hꜰ | 7 |
| FixedSite Hβ / Hβꜰ | 3 / 3 |
| ContinuousSimplex Hβ / Hβꜰ | 7 / 7 |
| Iterated7D Hβ / Hβꜰ | 6 / 7 |

All 64 per-track validity decisions agreed with the previous output.
For the 47 valid results, the fitted track parameters, scores, and the
available material and FSR quantities agreed exactly. All seven valid
charged ordinary IP states, covariance matrices and likelihoods matched
H₀ exactly. Event 11, track 12 retained its ECAL transport failure.

The batch verifier checked the three aligned trees. The native EDM and
flat-tree readback checked the absence of companion ordinary tracks and
branches. A standalone DiscreteScan also produced both ordinary and fitted
material results for event 3. Disabling free loss or supplying an invalid
manual material site preserved H₀ and Hꜰ on both electrons in that event.
Disabling the beam spot with an empty manual site produced the tracker +
ECAL ordinary endpoint with mask 2 and no valid BP110 score.

Use the [readback check](../Reconstruction/RecBreakpoint/tests/check_ordinary_tracks.py)
with a grouped ECAL-only flat file and a matching test PodioOutput file.
