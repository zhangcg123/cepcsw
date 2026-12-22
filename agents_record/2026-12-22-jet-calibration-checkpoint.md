# Dijet calibration checkpoint, 22 December 2026

**For the TDR study, start with the seven fixed weights on each existing
jet.** On 2,925 previously unused eeHX events the visible dijet mass
resolution went from 6.16% to 4.42%. The relative reduction was 28.1%
(95% statistical interval 23.2–33.5%). The median error moved from
+1.70% to −0.10%. The same jet directions, constituents and event list
were used throughout this direct comparison.

The [plots and detailed procedure](http://127.0.0.1:8000/eehx_fixed_jet_calibration_20261222/)
are in `TrackingPerformanceStudies/eehx_fixed_jet_calibration_20261222`.
This is offline work. No CEPCSW reconstruction, run card, installation,
electron C₀ coefficient or uncertainty changed. The active topic is again
[electron ECAL calibration](../Reconstruction/RecBreakpoint/docs/ecal-c0.md).
Resume from the [electron comparison](2026-12-22-electron-recoil-resume.md).

## What enters the calibration

Use the 240 GeV sample
`higgs_eeHX_ISRFSRON_REC_ECALTRUTH_500jobs_200evt_20261112`.
For this evaluation select direct Higgs decays to quarks or gluons.
Use finite final CyberPFOs with positive energy and nonzero momentum.
Choose the opposite-charge reconstructed electron pair closest to
91.1876 GeV within 70–110 GeV, with at least 15 GeV per electron.
Remove the pair and neutral PFOs within 100 mrad of either electron's
momentum. Require at least four remaining charged particles. Form two
exclusive Durham jets with four-vector addition.

Exclude readout within 100 mrad of the selected electrons' ECAL directions.
Assign each remaining ECAL bar and HCAL cell once to the closest retained
particle in angle. Prefer its linked centroid in that calorimeter, then
the other calorimeter, track entrance or IP momentum. Sum over the
actual constituents of each jet. No additional track cleanup is applied
in the direct comparison.

| Input in GeV | Meaning | Weight |
|---|---|---:|
| P | Original jet energy | 0.173064501 |
| E | Digitized ECAL energy, both ends of each bar summed | 0.820740411 |
| E_low | Part of E from bars at or below 4 MeV | 2.876445390 |
| H | Four times the digitized HCAL energy | 0.453239209 |
| H_low | Part of H from cells at or below 10 MeV before scaling | 1.265613695 |
| S | PFO energy from muons or charged particles with pT below 0.8 GeV, each once | 0.371146820 |
| F | Part of E + H from cells with absolute cos θ above 0.96 | 0.168202554 |

For each jet multiply its original four-vector by
`clip(sum(weight_i × input_i) / P, 0, 3)`. The limit was inactive on
all 5,850 jets in the new check. The subset terms modify the weights of
small deposits and forward cells. All seven coefficients were fitted
jointly. The five-weight control refitted the model without E_low and
H_low. Including them narrowed the response by another 18.2% relative to
that control (95% interval 15.1–21.2%). No other jet, beam energy, recoil
mass, missing-energy constraint or event-level fit enters the scale.

## What the numbers measure

Use stable Higgs descendants excluding neutrinos as the visible truth
system. Match the two reconstructed and visible truth jets by maximizing
the sum of their direction cosines. The two relative errors are
`100 × (m_reco / m_visible − 1)` and `100 × (E_reco / E_visible − 1)`.
Each width is half the shortest interval containing at least 68% of all
entries before any plot limits. The measured mass spectrum also contains
the physical spread from invisible energy. Quote its width in GeV separately.

| Same 2,925 events | Mass error | Jet energy error | Measured mass width | Absolute mass error >20% |
|---|---:|---:|---:|---:|
| Native CyberPFA | 6.16% | 7.52% | 12.00 GeV | 248 |
| One overall factor of 0.9762 | 6.01% | 7.34% | 11.71 GeV | 216 |
| Five weights per jet | 5.41% | 6.89% | 10.69 GeV | 107 |
| **Seven weights per jet** | **4.42%** | **5.68%** | **10.35 GeV** | **90** |
| Uniform scaling of local groups without cleanup | 4.40% | 5.62% | 10.14 GeV | 92 |
| Track cleanup alone | 4.84% | 6.49% | 9.80 GeV | 82 |
| Cleanup and seven weights per jet | 4.02% | 5.26% | 9.39 GeV | 64 |
| Cleanup and seven local weights | 3.68% | 5.01% | 9.05 GeV | 62 |
| Earlier 37-term detector correction with cleanup | 3.50% | 4.72% | 8.60 GeV | 57 |

Cleanup suppresses likely charged remnants of the Z and suspect short
tracks. The local method groups particles around calorimeter seeds at
least 280 mrad apart, keeps fully retained charged tracks above or at
0.8 GeV in pT, adjusts the remaining energy and reclusters the jets.
It has its own coefficients. On the same cleaned inputs, local calibration
narrowed the mass error from 4.84% to 3.68%, a relative reduction of
23.9% (95% interval 18.8–27.9%).

## Reproduction and outstanding checks

Fit the coefficients on 2,866 events from 25 jobs using matched visible
jet energies with a robust 3 GeV transition scale and a quadratic penalty.
Use 2,807 events in a disjoint 25 jobs for development. The fit never
uses the dijet mass as its target. Freeze the coefficients before testing.
The 25 new REC jobs in `tdr_holdout` were
`29 38 62 90 105 146 153 160 198 230 248 265 293 303 304 309 317 323 383 398 426 436 438 479 500`.
The 95% intervals use 2,000 paired resamples of entire jobs.

| Disjoint comparison sets | Events | Native | Seven weights per jet | Cleaned local method |
|---|---:|---:|---:|---:|
| tdr_holdout | 2,925 | 6.16% | 4.42% | 3.68% |
| unused | 5,773 | 6.31% | 4.34% | 3.69% |
| confirm | 5,687 | 6.10% | 4.38% | 3.69% |
| fresh | 3,458 | 6.38% | 4.37% | 3.76% |
| All four | 17,843 | 6.24% | 4.38% | 3.71% |

The combined response depends on jet energy and flavour. The median
jet energy error runs from +1.76% below 40 GeV to −1.22% above 90 GeV.
An exploratory slope correction trained on the development sample
reduces the absolute median to below 0.4% in each 40–90 GeV bin of the
combined sample. It widens the new-sample mass error from 4.42% to 4.63%.
For 15,005 bb̄ events the direct scale gave 6.23% → 4.54% and for
2,158 gg events 5.90% → 3.41%. Before TDR adoption, check transfer
to independent hadronic processes, jet energies and readout thresholds.

The local study's `locked.json` preserves all job lists and coefficients.
Run `calibration.py` on the saved training arrays and `results.py` on the
saved jet vectors. Use `linearity.py` and `render.py` for the slope test
and plots. `check_rec.py` reads reconstructed branches directly. Jobs 29
and 3 reproduced the saved jet four-vectors for 225 events to within
5 × 10⁻¹⁴ GeV. Keep these analysis artifacts outside Git.

## Earlier studies to distinguish

- [Frozen electron C₀ applied to jet particles](2026-12-22-c0-dijets.md)
  broadened the response when replacing charged energies. The weights
  above were derived for jets independently of electron C₀.
- On 5,687 events the [earlier whole-jet correction](http://127.0.0.1:8000/eehx_jet_energy_20261222/)
  gave 4.02% with cleanup. A [local shower correction](http://127.0.0.1:8000/eehx_jet_shower_recalibration_20261222/)
  gave 3.64% on those same events.
- On 5,773 events the [track-preserving comparison](http://127.0.0.1:8000/eehx_track_neutral_jets_20261222/)
  gave 3.47% from detector information. The 2.63% result additionally used
  collision balance. The 1.98 GeV width was for a joint parent estimate
  including invisible energy. Exclude both event-level estimates from the
  TDR calibration comparison.
