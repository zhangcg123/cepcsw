# Material solvers run at the final measurement stage

The final configured stage selects the material fit. The default is BP110.
With the separate neutral stage enabled, material and material+FSR use that
stage only. Charged-only, beam-only, and tracker-only steering select 010,
100, and 000 respectively. A missing measurement does not trigger an
upstream material solve. The ordinary endpoints still accumulate, and H₀
and Hꜰ remain shared BP110 references. The optional truth-loss diagnostic
retains its independent tracker-only behavior.

Earlier material EDM collections are empty. Their flat fields are retained
with inactive statuses and index `-1`. In particular, `free_loss_enabled`
describes the tracker-only material optimizer. For BP110, inspect
`bp110_ebrem_only_optimizer_enabled` and the hypothesis validity flags.

## ECAL-only verification

An isolated ThreeFamilies run on eeHX REC events 3, 11, 16 and 17 selected
eight electrons across 94 input track rows. The previous output came from
`1d79339`. The canonical BP110 validity flags and all 47 valid fitted
payloads agreed exactly. Seven ordinary 110 endpoints matched the shared
H₀ in state, covariance, and likelihood. The eighth retained the ECAL
transport failure.

| Solver | Previous 000 calls | Previous 100 calls | 110 calls before and after |
| --- | ---: | ---: | ---: |
| FixedSite | 131 | 139 | 108 |
| ContinuousSimplex | 2,050 | 1,996 | 1,933 |
| Iterated7D | 1,569 | 1,646 | 1,043 |

The new files recorded zero calls and empty EDM track collections for the
000 and 100 material families. FixedSite event 3, track 25 also exercised
000, 100, 010, and 111 as the final stage in separate ECAL-only runs. Each
made calls only at its final stage. Track 5 in the 111 run had no separate
neutral observation and made no material calls. With free-loss fitting off,
both event 3 electrons retained H₀ and all material score flags were false.

The broader Python suite passed 84 of 85 tests. The remaining writer-count
assertion asks for 24 and counts 21 in both the previous commit and the
current source. The production installation and paired calorimeter runs
were outside this check.
