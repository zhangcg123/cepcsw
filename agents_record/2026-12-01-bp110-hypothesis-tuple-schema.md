# Per-track BP110 likelihoods in the flat tuple

On `breakpoint-7d`, the four hypothesis prefixes are
`bp110_no_ebrem_no_fsr_`, `bp110_fsr_only_`, `bp110_ebrem_only_` and
`bp110_ebrem_and_fsr_`. Each publishes a scalar `minus2_log_likelihood`,
a `score_valid` flag, the actual `constraint_mask`, and the fitted
`electron_ip_parameters`. An analysis can compare the valid scores on the
same track and calorimeter observations and choose its own penalty. The
[schema reference](../Reconstruction/RecBreakpoint/docs/single-kick-7d.md)
lists the fit parameters, covariance layouts and tree locations.

## Same-event migration check

The isolated pre- and post-rename 7D writers used the same eeHX REC
input for event indices 3, 11, 16, 17 and 28. The comparison covered
136 input-track rows, including ten selected electrons, for FixedSite,
ContinuousSimplex and Iterated7D. It checked both the ECAL-only and
ECAL+HCAL measurements. All 763 renamed branch instances agreed with
their predecessors, including scores, helix parameters, covariances and
optimizer diagnostics. The comparison found identical values for 2,512
other branch instances and 1,433 native EDM leaves, including NaNs.
An independent check of the previous 7D output reproduced all 2,176
per-row validity flags in the new writer.

| ECAL-only fit | Valid eBrem-only scores / selected tracks | Valid eBrem+FSR scores / selected tracks |
| --- | ---: | ---: |
| FixedSite at the truth interval | 4/10 | 4/10 |
| ContinuousSimplex | 9/10 | 9/10 |
| Iterated7D | 8/10 | 9/10 |

The shared no-eBrem/no-FSR and FSR-only fits each produced nine valid
scores. The eBrem-only and joint fits are evaluated independently. For
FixedSite, event 3, input track 5 retained a finite FSR result copied
when no material site was available. Its eBrem+FSR score is ineligible.
Event 16, input track 2 converged to zero material loss and remained
eligible. A separate fixed-loss control with `b=0.1` and free-loss
optimization disabled also produced finite joint diagnostics with
`score_valid=false`. Disabling floating FSR omitted the FSR families.

The C++ tuple tests exercised scalar branch types, reset behavior and
invalid mask and nonfinite-score cases. The batch verifier accepted the
frozen previous 7D file and all three renamed output files. Builds and
event reruns used an isolated runtime under `/tmp`. This regression
compares the published data layout and eligibility on the same fits.

## Archived 6D data

The November 17 paired-calorimeter production predates the fitted path-length
branch. For its `Persistent6D` rows, the reader checks the saved free-loss
switch and selected material interval together with the joint fit status,
mask and finite score. In job 1, of 399 selected tracks, 175 had an eligible
eBrem+FSR score with ECAL+HCAL and 166 with ECAL-only. A successful no-kick
copy accounted for 178 and 176 tracks respectively. The other 46 and 57
fits failed. The reader leaves the unsaved joint loss and path length absent.
