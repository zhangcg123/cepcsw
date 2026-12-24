# Six base slopes per C₀ response group

The reference at `8085ac6` used [regional facing edges](2026-12-24-c0-facing-imbalance.md)
for both sharing and imbalance. This revision keeps that geometry and
removes two less interpretable terms. The measured price is a small
increase in the single-electron energy width, concentrated in endcap
groups. The [calibration reference](../Reconstruction/RecBreakpoint/docs/ecal-c0.md)
describes the inputs, the mixed-shower interpolation and the KF observation.

## What changed

* Remove x₅, which subtracted half of the inward neighbor-row light from
  the sharing across all rows at equal depth. The fixed subtraction had
  no independent detector calibration.
* Remove endcap x₇, which compared pooled edge sharing with its
  same-depth overlap. Its two sides could include unrelated gaps.
* Keep x₁ leakage, x₂ log(L/C), x₃ facing-edge sharing, x₄ facing-edge
  imbalance and x₆ late edge light. The sixth base slope multiplies
  x₉, the original layer deficit D, in barrel groups and x₈, the shifted
  mean pair index, in endcap groups. L/C still selects the group.
  The two mixed-shower coefficients still modify only x₃.
* Keep the nine doubles in `ecal_c0_inputs`. On applied measurements
  zero-based slots 4 and 6 are reserved zeros. All other slots retain
  their definitions. The bar loop keeps only outermost rows for later
  edge calculations. All accepted bars still supply L, layer energies
  and segment rankings.

Use the [new parameter table](../Reconstruction/RecBreakpoint/src/EcalC0Parameters.h)
as a unit. Setting two coefficients in the previous table to zero would
miss the refitted slopes, intercepts, transitions and uncertainty scales.
The run card, window, BP110 hypotheses, KF/RTS and solver are unchanged.

## Extraction

The 300 training jobs supply 102,001 selected electrons. Form
T from the post-FSR generator electron plus its tagged generator FSR
energy once. The electron already includes the later tracker eBrem.
Apply the [previous robust regression](2026-12-24-c0-facing-imbalance.md#extracting-the-response-and-uncertainty)
to log(T/L), retaining only the six active columns and the intercept in
each group. Constrain β₂ to [−1, 0] and β₁, β₃ and barrel β₉ to be
nonnegative. The other active coefficients are free.

During this base fit use the archived first-pass x₃, with pooled
outermost rows for mixed showers. Freeze the base coefficients.
Recompute x₃ from regional facing edges, then use the 6,046 mixed
training rows for the two nonnegative transition coefficients in
each group. Apply the clipped log correction to L and recalculate
the 16 training quantiles of |C₀ − T| / σ₀ by group and neutral tag.
The definition of σ₀ is unchanged.

The local analysis folder is
`TrackingPerformanceStudies/calo_recalib/charged_reference/six_slopes/`.
Its `REPRODUCE.txt` describes how to repeat the fit from the frozen
arrays. These files are local analysis products.

| Artifact under charged_reference | SHA-256 |
|---|---|
| facing_x4/training.npz | `530f1b47c5a8f07741f9e5e3f52f1807b84114ddfc9750e317384784d5be0eb8` |
| facing_x4/input_checks/compare.npz | `ebad688965aceeb4c000d8585a3ca86891e9414be28db33b2f7f2fbfb99148c1` |
| facing_x4/input_checks/native.npz | `e6d8cb112fe0d34e4bd0cd73e9525b1a2856f80a4753a6424ae44d104f4e10d8` |
| six_slopes/parameters.json | `870f8199d0961095831d02dc078efbffb32cc6b0ac5242094cbda3ed1521a9f3` |

## Paired performance

Use the same 150 jobs in both columns. They were excluded from fitting
and used during model selection. All widths are half the shortest interval
covering at least 68% of the sample before any mass cut. For a single
electron the residual is (C₀ − T)/T. Group assignment uses the majority
of local light, with equal shares going to the endcap. Mixed showers
are a subset of those groups.

| Sample | Electrons | Previous width | Six-slope width | Within new ±σ |
|---|---:|---:|---:|---:|
| All | 57,857 | 0.5937% | 0.6059% | 67.39% |
| Barrel groups | 45,866 | 0.5936% | 0.6002% | 67.36% |
| Endcap groups | 11,991 | 0.5932% | 0.6296% | 67.53% |
| Mixed showers | 3,404 | 0.7416% | 0.7231% | 64.63% |

The number of absolute residuals above 5% increased from 4,130 to
4,153. The overall width increased by 0.0123 percentage points.
The 95% paired bootstrap interval for that change is +0.0069 to +0.0167
percentage points. The comparison uses 1,000 resamples of jobs within
the test and confirmation subsets, with the same draws for both fits.

For 27,890 common pairs, set each massless electron's energy to C₀
and keep its Baseline KF direction fixed at the IP. At 240 GeV the
recoil width increased from 2.2339 to 2.2611 GeV. The change is
+27.2 MeV with a paired 95% interval of +13.0 to +42.3 MeV.
This tests the calorimeter energy alone. The comparison does not
propagate the new measurement or error through the BP110 track fit.
It cannot establish the change in BP110 recoil resolution.

Refitting without x₉ increased the barrel width from 0.6002% to 0.6349%.
Omitting x₆ increased it to 0.6043%. In endcap groups omitting x₆
increased the width from 0.6296% to 0.6363%. Omitting x₈ gave 0.6151%,
but the 95% paired interval for the change included zero in 400 job
resamples. The installed model retains all three inputs in their
applicable groups.

## Verification

The local reproduction regenerated identical parameter, diagnostic and
width-interval files. Evaluating the numbers read back from the C++ header
on all 57,857 comparison rows matched the offline energies and errors
within 3.6 × 10⁻¹⁴ GeV. This check uses stored shower inputs.

For a separate check, replay the compiled C₀ calculation on the original
REC files in `higgs_eeHX_ISRFSRON_REC_ECALTRUTH_500jobs_200evt_20261112`.
Use jobs 2, 111, 13, 113, 428 and 465. The last three include the largest
old x₅, x₇, x₉ and largest fractional energy shift in the comparison.
The 1,200 events supplied 2,380 selected electron tracks. The same 77
tracks lacked a usable observation in both builds. For the other 2,303
tracks all 16 group and neutral combinations were represented, including
132 mixed showers. Status, local light, early HCAL, charged energy,
neutral count, group, mixed weight and every retained input matched
the previous C++ replay exactly. Maximum absolute differences from the
offline fit were 2.85 × 10⁻¹⁴ GeV for energy and 3.38 × 10⁻¹⁴ GeV for
the error.

The full ECAL-only BP110 checks used ContinuousSimplex and floating FSR
with verbose filtering and smoothing. Run job 2 events 12, 11, 16, 17,
63 and 174, job 111 event 18 and job 13 event 3. All 16 selected tracks
had valid scores with mask 3 under all four hypotheses before and after
the change. Their new measured energies and errors matched the offline
fit exactly. The 88 selected control branches and all 127 neutral PFO
branches matched the previous build byte for byte. With
`BP_C0_CALIBRATION=0`, the six job 2 events matched across all 988
breakpoint branches and 127 neutral PFO branches.

All 20 package tests passed before and after the RecBreakpoint-only
installation. The mixed-shower fixture covers two interpolations inside
the response bounds and a third at the upper clipping limit. The build,
staged library and default installation have SHA-256
`9ef4ca6634b215e8e1e8207dc9c6077509f1590d35bdc34a032f38e926dc0bb3`.
Rerunning job 2 events 12, 63 and 174 through the default installation
reproduced the staged build byte for byte in all 988 breakpoint and
127 neutral PFO branches.
