# RecBreakpoint C₀ with the charged ECAL reference

The [source calibration](../Reconstruction/RecBreakpoint/docs/ecal-c0.md)
uses the local digitized ECAL sum L as its starting energy. The unique
charged pre-reclustering PFO supplies the ECAL reference C for the response
group and ln(L/C). The first input is the uncapped last-pair fraction plus
H/L. Early linked HCAL light H remains a leakage indicator. The original
neutral window still selects the error scale and contributes eligible PFO
links for H. The diagnostic `ecal_c0_assigned_energy` retains C + N.

The projection of the Baseline KF momentum at the IP and the charged
centroid ray define one rectangle at each bar. A negative dot product
collapses it to the centroid. A missing or ambiguous centroid reduces it
to the IP projection. Overlap goes to the smallest normalized distance.
The neutral window still uses the track entrance.

## Frozen calibration

Use the [December 23 fit](2026-12-23-c0-uncapped-leakage.md) including
associated generator FSR in the truth target. Keep the 64 fitted
coefficients, eight median log responses and 16 error scales fixed when
changing the bar window. The training sample had 102,001 electrons from
300 jobs. The local parameter file is
`TrackingPerformanceStudies/calo_recalib/charged_reference/uncapped/c0_charged_parameters.json`
with SHA-256 `a9246cdd19aae1169d305c1d0b6c3ef064069ceb398815893a8523c3bd27d4e7`.
The [C++ header](../Reconstruction/RecBreakpoint/src/EcalC0Parameters.h)
contains the full parameter values and the original endcap geometry.

## Checks

The isolated ECAL-only build used the configured EL9 compiler and project
link command. The default installation and build libraries retained their
original SHA-256 `eac1caa9721aa0bfe99730b646faa12327877f489f9f563baa35b980a9593379`.
The C++ test covers the barrel and endcap reference values, neutral tagging,
leakage above the old caps, a wide span, the azimuthal seam, opposite rays,
ambiguous centroids, endcap direction, strict boundaries and ownership ties.

Replay the original REC events selected by the test and confirmation jobs
of `higgs_eeHX_BP7D_SIMPLEX_C0_500jobs_200evt_20261222`. Use the selected
input track indices for both legs in input order. Rebuild charged and
neutral candidates directly from the pre-reclustering PFO and cluster
collections, then run `calibrateEcalC0` once per event on both digitized
banks. Match by job, event and input track. The 150 jobs were excluded
from fitting and have been used for earlier comparisons.

Across 30,000 events the replay processed 59,538 selected tracks. All
57,857 previously eligible tracks remained eligible. Six additional
tracks passed the 1 GeV minimum for L. The remaining 1,675 had no usable
observation. On the common tracks L, C, the neutral tag and group agreed
exactly with the offline rectangle. Maximum absolute differences were
2.85 × 10⁻¹⁴ GeV or less for C₀ and 3.02 × 10⁻¹⁴ GeV or less for its
error. The eight inputs agreed within 5 × 10⁻¹⁶. A fresh Python readout
checked the 31 common tracks with changed bars and the six new entries.

| Same eligible tracks | Count | Relative σ_eff | Within ±σ | Absolute error above 5% |
|---|---:|---:|---:|---:|
| All | 57,857 | 0.6120% | 67.42% | 4,151 |
| No collected neutral | 45,950 | 0.5175% | 67.61% | 2,715 |
| Collected neutral | 11,907 | 1.1510% | 66.71% | 1,436 |

Relative σ_eff is half the shortest interval containing at least 68% of
the single-electron residuals (C₀ − T)/T, including failed BP fits.

For the focused KF/RTS check use `ContinuousSimplex`, floating FSR,
the default ECAL-only measurement and verbose output. The ten events were
job 2 events 11, 16, 17, 20, 60 and 122, job 431 events 48 and 120,
job 481 event 136 and job 53 event 137. The 20 C₀ measurements and
uncertainties agreed with the independent calibration replay. Each of the
four hypotheses had 19 valid scores with the beam and ECAL constraints.
Job 431 event 120 track 4 fails
the beam-to-first-hit update in both the installed and revised builds.
On the three job 2 controls 11, 16 and 17 with `BP_C0_CALIBRATION=0`,
the two builds produced identical branch data and offsets across all
987 breakpoint and 127 neutral-PFO branches.

These are checks of the energy, its uncertainty and fit integration. A
matched recoil-mass comparison with the revised BP110 fit is still open.
The [Calo recalib page](http://127.0.0.1:8000/calo_recalib/) and
[bar and edge geometry](http://127.0.0.1:8000/calo_recalib_x3/) describe
the source method. The default installation remains the
[December 21 version](2026-12-21-bp-c0-installation.md).
