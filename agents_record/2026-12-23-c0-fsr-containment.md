# What the electron ECAL energy measures when FSR falls outside

**Keep the installed C₀ energy, uncertainty and BP110 fit unchanged.**
When an associated photon deposits almost all of its detected light outside
the local ECAL bars, the measurement describes the electron after FSR well.
The recoil calculation still needs the detached photon once. Changing the
division of a fixed measured sum between the electron and FSR cannot supply
that energy.

The [four figures and selections](http://127.0.0.1:8000/bp110_c0_fsr_coverage_20261223/)
extend the [electron checkpoint](2026-12-22-electron-recoil-resume.md).
The [installed measurement](../Reconstruction/RecBreakpoint/docs/ecal-c0.md)
and [its original training split](2026-12-21-bp-c0-installation.md) remain
the reference. This offline analysis uses the December 22 ContinuousSimplex
production with floating FSR. The 100 test and 50 confirmation jobs are
disjoint from training and have appeared in earlier analyses.

## Same energy, two truth references

Start with each selected production electron or positron, including failed BP
fits. The target T is its generator energy after FSR plus the birth energies
of its tagged FSR photons once. Later tracker eBrem is already present in the
generator electron energy. Hard FSR means the sum for that leg exceeds 1 GeV.

| Per-electron check | Test | Confirmation |
|---|---:|---:|
| Generated events | 20,000 | 10,000 |
| Selected legs | 39,705 | 19,833 |
| Applied C₀ | 38,600 | 19,257 |
| Native assigned ECAL sum, relative σ_eff | 1.854% | 1.860% |
| Installed C₀, relative σ_eff | 0.620% | 0.607% |
| Within one quoted error of T | 67.7% | 67.8% |
| Hard FSR | 7,188 | 3,513 |
| Hard FSR with T − C₀ > 3σ | 1,969 | 957 |
| More than half the FSR signal outside among those deficits | 1,671 (84.9%) | 817 (85.4%) |

Use the saved generator photon index with origin status 1 and the matching
final electron index. Follow the MC parents of contributors to each digitized
ECAL end, stopping at the generator photon or the final electron. Normalize
the end's particle weights and count its energy once. Replay the local bar
assignment using reconstructed directions and the actual paired readouts.
All 57,857 local sums matched exactly. Replaying the stored C₀ inputs and
coefficients reproduced the energies and errors within 4 × 10⁻¹⁴ GeV.

The outside fraction divides FSR-attributed signal outside the leg's local
bars by the corresponding signal across the ECAL. This differs from a
photon birth energy denominator and from the 25/200 mrad cluster window.
The two truth references below use the same measured energies and the same
electrons, requiring at least 95% of the FSR signal outside. Relative σ_eff
is half the shortest interval containing at least 68% of (C₀ − reference)
divided by the reference, with no display cut.

| Reference | Test, 1,447 legs | Confirmation, 739 legs |
|---|---:|---:|
| T including associated FSR | 11.677% | 10.470% |
| Generator electron after FSR | 0.618% | 0.620% |
| One-error coverage for the electron alone | 68.3% | 67.4% |

This distinction requires truth. It diagnoses the measurement and gives
no reconstructible decision by itself.

## How much can the existing recovery retrieve?

Require both BP110 + FSR fits to be valid. Among 1,827 test electrons with
hard FSR and a deficit above three quoted errors, 1,530 have an unused
pre-reclustering cluster in the 1–90 GeV range carrying FSR-attributed
energy above half their deficit. Of those, 1,304 appear in the candidate
list, 1,052 pass shower cuts, 774 pass the Z compatibility threshold and 763
win the pair decision. The corresponding confirmation counts are 871,
734, 642, 515, 365 and 353. These counts use native projection weights,
which cannot certify physical purity. The half-deficit condition is applied
after recovery for diagnosis. It plays no role in selecting a cluster.

We reproduced the [existing offline recovery](http://127.0.0.1:8000/bp110_c0_recovery_20261222/)
decisions and four-vectors, then doubled both isolation limits on detached
candidates from 0.25 to 0.50. Charged electrons still contribute to isolation.
Only one unused cluster can win. For an overlap, replace the local sum by the
distinct assigned clusters before adding the candidate. Neither run uses C₁,
KF fallback or the final two-electron update.

| All valid pairs | Test, 17,898 pairs | Confirmation, 8,901 pairs |
|---|---:|---:|
| Installed recoil σ_eff | 2.0122 GeV | 2.0228 GeV |
| Add existing recovery | 1.6900 GeV | 1.7324 GeV |
| Looser isolation | 1.6887 GeV | 1.7239 GeV |
| Paired change, 95% interval | −9.9 to +6.6 MeV | −19.8 to +0.9 MeV |

The intervals use 1,500 whole-job resamples. The looser cuts removed 27
large test errors and introduced 16, counting absolute recoil errors of
at least 5 GeV and undefined masses. Keep the existing cuts. A useful next
comparison would test an independent shower-shape or position measurement
for an unused candidate while allowing partial overlap with the local bars.
The Z compatibility preference still needs off-shell and background checks.

The local study folder `TrackingPerformanceStudies/bp110_c0_fsr_coverage_20261223`
contains the compact electron and pair tables, job lists, plotting script
and `verify.py`. Those analysis artifacts are outside Git.
