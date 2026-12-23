# Separate C₀ depth inputs in the source and flat tuple

The [calibration](../Reconstruction/RecBreakpoint/docs/ecal-c0.md#flat-tuple)
now reserves one position per depth observable. In the previous
[split fit](2026-12-24-c0-separate-gap-depth.md), barrel D occupied the
same slot as the endcap mismatch. They answer different questions.

| Input | Zero-based array index | Meaning | Active groups |
|---|---:|---|---|
| x₇ | 6 | How much edge sharing disappears when the two sides must coincide in depth? | Endcap |
| x₈ | 7 | Where is the energy-weighted mean depth relative to pair 4? | Endcap |
| x₉ | 8 | How far does a layer dip below its neighbors, weighted by edge light on both sides? | Barrel |

Barrel groups require more than half of L in the barrel. This also decides
which inputs are active for mixed showers. Inactive inputs and slopes are
zero. The barrel D coefficients move from β₇ to β₉ with their values
unchanged. There are still seven barrel and eight endcap slopes per group.
The [edge rule for G](2026-12-24-c0-endcap-facing-edges.md), uncertainty
scales and BP110 fit are unchanged. The trial interpolation for mixed
showers remains offline.

The ROOT leaf `ecal_c0_inputs` now has nine doubles. Size buffers for the
actual file before binding a branch. A December 22 production check on
job 2 found eight positions, with both final positions zero on all 294
applied barrel rows. That production used the earlier combined x₃.
In contrast, `d78137b` through `af46feb` wrote barrel D in position 6.
Existing files and the December 21 default installation were left untouched.

## Checks against af46feb

- The isolated C++ test covered nonzero D, nonzero endcap mismatch, the
  shifted mean depth, mixed showers and an exact 16 GeV per region tie.
- A coefficient replay on 57,863 previously computed C₀ rows from 150
  jobs found identical log corrections in all eight groups.
- A fresh C++ replay from REC jobs 2, 281, 400 and 431 covered 800 events
  and 1,591 selected tracks. All 1,541 applied energies and both errors
  matched exactly. The other 50 still lacked a usable observation. Every
  input matched after reindexing.
- Full ECAL-only ContinuousSimplex and RTS checks covered job 13 event
  158, job 2 events 11, 16 and 17, job 111 event 71 and job 281 events
  111, 127 and 149. Both builds passed 48 beam and 32 ECAL transport
  checks. Across the 16 selected electrons, all four hypotheses kept
  the same validity and results. The two floating-FSR fits for job 13,
  event 158, track 27 still failed the affine versus full energy check.
  The only change across 987 track and 127 neutral PFO branches was the
  layout of `ecal_c0_inputs`. All other branch data and offsets agreed
  byte for byte. Repeating job 2 events 11, 16 and 17 with
  `BP_C0_CALIBRATION=0` gave the same result with nine zero inputs.

The local extraction in
`TrackingPerformanceStudies/calo_recalib/charged_reference/split_g_d`
still fits only the active barrel terms on the same 82,007 electrons.
It expands the fitted and frozen coefficient rows to the common order
at export. Running `OPENBLAS_NUM_THREADS=1 python3 refit.py` reproduced
the updated JSON byte for byte. The files remain outside Git.

| Local file | SHA-256 |
|---|---|
| `refit.py` | `b3c7fc3da0c99025a049e13ca44270dfc82002f2b1c82f5494a604ec52910dcb` |
| `c0_charged_parameters.json` | `c7c1a6f57697abecfc4239ee9fd0c4934aef091fd843ea292d5d0b2a54716cc8` |
| `barrel_training.npz` | `00527ed8566a5a0f72c7c4fae612014160c6d3a54809c0c0a0ce347182f5c6b5` |
