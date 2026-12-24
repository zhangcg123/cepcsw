# C₀ input numbering after the six-slope refit

The [six-slope fit at `5da32a1`](2026-12-24-c0-six-slopes.md) left
two zeros in each input and coefficient array. This revision removes
those two slots. The [calibration](../Reconstruction/RecBreakpoint/docs/ecal-c0.md)
uses five common inputs and one regional input per group. The response,
transition parameters and 16 uncertainty scales keep their fitted values.

| Quantity | At `5da32a1` | Now | New ROOT index |
|---|---|---|---:|
| Last crossed pair and early HCAL leakage | x₁ | x₁ | 0 |
| Log of local light over charged ECAL energy | x₂ | x₂ | 1 |
| Facing-edge sharing | x₃ | x₃ | 2 |
| Facing-edge imbalance | x₄ | x₄ | 3 |
| Late edge light | x₆ | x₅ | 4 |
| Shifted mean pair depth, endcap groups | x₈ | x₆ | 5 |
| Layer deficit D, barrel groups | x₉ | x₇ | 6 |

The ROOT writer derives the leaf length from the C++ array. New files
have `ecal_c0_inputs[7]/D`. The regional slot outside its applicable
group stays zero. Check `ecal_c0_status == 1` before using the values.

For tuples produced by `5da32a1`, select old zero-based columns
`[0, 1, 2, 3, 5, 7, 8]`. For its coefficient table keep columns
`[0, 1, 2, 3, 4, 6, 8, 9]`, including the intercept. Older tuples can
have other definitions even if their array length matches. Consult the
[layout history](../Reconstruction/RecBreakpoint/docs/ecal-c0.md#reading-older-tuples)
before combining files. Existing ROOT files are unchanged.

The local extraction scripts under
`TrackingPerformanceStudies/calo_recalib/charged_reference/six_slopes/`
select the seven columns from the frozen snapshots when loading them.
They retain the previous floating-point sum order for the mixed-shower
fit. The compact parameter JSON has SHA-256
`adc396ab47f4b4302903ce42d56ed2e7c87489d2a28e267368ce9e44adfbb7c4`.
All 57,857 comparison energies, nominal and calibrated uncertainties,
and residuals from each of the seven individual omission checks were
identical after mapping the columns.

## Verification

The compiled calibration replay used 1,200 REC events from jobs
2, 111, 13, 113, 428 and 465 of the November 12 eeHX ECAL truth campaign.
After removing the two empty columns the previous and current replays
matched bit for bit across all 2,380 selected electron rows. The same
2,303 observations were usable, including 132 mixed showers. The other
77 had no usable charged observation.

The ECAL-only ContinuousSimplex and floating-FSR check used the same
eight events as the preceding fit (job 2 events 11, 12, 16, 17, 63 and
174, job 111 event 18 and job 13 event 3). The new ROOT writer saved all
seven retained inputs in the expected order for every row. The other
987 breakpoint branches and all 127 neutral PFO branches matched byte
for byte. All 16 selected tracks kept all four valid hypothesis scores
with beam and ECAL mask 3. Repeating the six job 2 events with C₀ off
also changed only the input array layout.

All 20 package tests passed before and after the RecBreakpoint-only
installation. Job 2 event 12 reproduced the staged build in all 988
breakpoint and 127 neutral PFO branches using the default installation.
The installed library has SHA-256
`e14595a8d65f6f1365ca2a3a961621a0efe1da2658c16dbe3355868003833cb0`.
