# The 1.338 GeV eeHX recoil result

**Use this result as the reference for the step-by-step discussion.** Start with
the calorimeter inputs and the correction for energy lost near crystal edges.
After that, return to how tracking and calorimetry are combined. Use job 2,
event index 122, input tracks 4 and 22 throughout.

Keep the calorimeter recalibration plots in the standalone
[Calo recalib gallery](http://127.0.0.1:8000/calo_recalib/)
under `TrackingPerformanceStudies/calo_recalib/`. The user requested a
permanent home for this study outside the daily reviews.

The [full study](2026-12-20-track-guided-recoil.md) gives the physics checks,
uncertainties and controls. The [gallery](http://127.0.0.1:8000/eehx_track_guided_recoil_20261220/)
shows the spectra. The 1.944 GeV result in the [five-ratio comparison](http://127.0.0.1:8000/eehx_five_ratio_recalibration_20261220/)
uses a simpler energy correction and an earlier recovery procedure. It is a
separate comparison. It does not supply the energy for the 1.338 GeV result.

## What the number measures

At 240 GeV, the archived `guided.evaluate(d, legacy(), pars)["new"]` gives
**1.337771605 GeV** for half the shortest interval containing at least 68% of
finite reconstructed recoil masses, before any plotting window. Use
`test_scores.npz`, array `new`, mask `valid`. This measures the spread of the
mass spectrum. The corresponding width of the reconstruction error is
0.464 GeV and the fitted peak core is about 0.248 GeV.

The source campaign is `higgs_eeHX_BP7D_SIMPLEX_ECAL_DEPTH_500jobs_200evt_20261219`.
It uses the installed single-kick ContinuousSimplex BP110 fit with floating
FSR and an ECAL-only observation. Everything below runs offline on the saved
BP and REC data. The production-electron selection uses truth. Calibration
uses simulated electrons including their associated generator FSR once.
The estimator uses reconstructed inputs and the Z mass. It never selects a
solution by the Higgs mass, the recoil mass or a test-event truth energy.

Of 20,000 generated events in 100 test jobs, 19,705 have a selected pair and
17,068 have two valid BP110 + FSR scores. The final spectrum has 17,067 finite
masses. Use the same pair selection for the controls. The other jobs supply
300 calibration jobs, 50 development jobs and 50 confirmation jobs. The
confirmation width is 1.350258161 GeV on 8,465 pairs. Both samples have
been used for earlier studies. The soft Z assumption requires separate
checks on off-shell events and on backgrounds before deployment.

## Follow the calculation in order

1. **Identify the measurements.** A is the charged pre-reclustering ECAL
   cluster energy before the BP depth correction plus the ECAL clusters of
   collected neutrals. The BP half-windows are 25 mrad in θ and 200 mrad in φ.
   L sums both ends of local digitized ECAL bars. The bar selection uses
   the KF direction, its ECAL entrance and the charged cluster centre.
   A and L see much of the same shower. Never add them. For the standard
   response, H uses only linked HCAL hits in layers 1–6 within 60 mrad of
   an ECAL centroid on the same pre-reclustering PFO. Multiply their energy
   by four once. H/L helps predict leakage. The method does not add H to A.
2. **Estimate calorimeter energy.** The [earlier crystal-edge method](2026-12-20-shower-edge-recoil.md)
   first gives C₀ from L, depth, linked HCAL and light shared across edges.
   Use C₀ to normalize the fitted photon fractions. Project the electron from
   the KF entrance, the eBrem from the fitted ECAL impact, and the FSR along
   the KF IP direction at 18 sampling depths. These are approximations to
   the paths. Their fractions weight the predicted exposure to inactive
   material and sum to one. They add no energy. Compare that exposure to
   measured light. The full calibration predicts C = L × exp(correction)
   using 30 terms including the intercept, in eight region and L/A groups.
   The uncertainty uses C and the light deficit. For missing inputs the
   code retains a separate fallback. See `geometry.py`, `detector.py` and
   `guided.py` functions `trajectory` and `response`.
3. **Combine a track with C.** Start with Baseline KF and allow both zero
   and positive radiation loss in the energy comparison. The likelihood
   difference Q = score(Hꜰ) − score(HβF) and collected neutrals affect the
   relative weights. When the forward beam-constrained trajectory and BP
   support a significant bend, repeat the combination with an inner
   momentum estimate. This applies to 2,944 of 34,136 test electrons.
   Rescale the saved BP electron plus fitted FSR four-vector to the inferred
   energy. The IP electron already includes tracker eBrem. Do not add
   either fitted photon again.
4. **Consider unused clusters.** Exclude the matched and collected clusters
   from both legs. At most one change wins per pair. A detached candidate
   adds a photon four-vector. For an overlap, replace the local energy by A
   before adding the candidate. A separate check can restore Baseline KF
   on one leg. The choices already use compatibility with the Z mass.
   The respective counts are 930, 348 and 236. The other 15,554 pairs
   retain both local estimates. See the earlier study's `recover.py`.
5. **Use the two legs together.** For untouched pairs only, use the trained
   response table with 41 quantiles in each of 288 bins. Weight combinations
   by 1 / [(mₑₑ − 91.19 GeV)² + (1.5 GeV)²]. Integrate over the partner's
   possibilities and use the median for each eligible electron. This
   allows an off-shell Z. The eligibility checks accept 17,545 legs in
   12,576 pairs. See `guided.py` functions `cell` and `infer_energy`.
6. **Compute recoil.** Subtract the two final four-vectors from the
   initial (240, 0, 0, 0) GeV four-vector and take the invariant mass.

## One pair to revisit

Job 2, event index 122 is the first valid test pair in archive order with
two usable showers, two eligible final updates and an inner-track choice
on a leg with both collected neutral energy and linked early HCAL. This
example was chosen using reconstructed quantities alone. Values are in GeV
except for Q and the relative uncertainty.

| Quantity | Track 4 | Track 22 |
|---|---:|---:|
| Baseline KF energy | 49.99401 | 23.89873 |
| Charged ECAL | 48.81210 | 23.91908 |
| Collected neutral ECAL | 26.93227 | 3.52092 |
| A | 75.74437 | 27.44000 |
| L | 73.64322 | 26.45574 |
| H, already scaled | 0.26633 | 0.00597 |
| Earlier estimate C₀ | 75.53140 | 27.33322 |
| Track-guided calorimeter C | 75.53666 | 27.22166 |
| Relative uncertainty on C | 0.206% | 0.347% |
| Q | 4.54 | 550.66 |
| Inner momentum used | No | Yes, 27.11681 |
| After local combination, no extra cluster accepted | 75.53666 | 27.22168 |
| Final energy after the two-leg update | 75.57241 | 27.32458 |

The final dielectron mass is 90.00310 GeV and the recoil mass is
127.71061 GeV. One event illustrates the operations. The resolution
requires the full distribution.

## Reproduction checks

On December 21 the saved calibrations were refitted from the archived
inputs. All three JSON files matched byte for byte. Recomputing the test
and confirmation results reproduced both summary files and all 59 arrays
in each score file. Rebuilding job 2 from BP and REC reproduced the final
four-vectors exactly for all 199 selected pairs and checked 1,598 candidate
clusters. Use the track IDs in `records/test.npz`. The field `track` in
`test_scores.npz` instead holds a comparison mass.

| Saved comparison on the same selected pairs | Test σ_eff (GeV) | Confirmation σ_eff (GeV) |
|---|---:|---:|
| Stored BP110 + FSR, `bp` | 3.62511 | 3.66988 |
| Earlier crystal-edge estimator with recovery, `reference` | 1.47828 | 1.52024 |
| Track-guided calibration with recovery, `path` | 1.38257 | 1.38785 |
| Also allow the inner momentum, `prefix` | 1.37859 | 1.38316 |
| Use the unweighted response median, `new_flat` | 1.36936 | 1.36662 |
| Use the Z-weighted median, `new` | **1.33777** | **1.35026** |

These rows compare alternatives. The weighted median replaces the
unweighted median. The calculation starts from the saved measurements
for each alternative. Retain the local analysis directory and its sibling
studies listed in `REPRODUCE.md`. The Git record contains the method and
results. Analysis code, calibration tables and data remain local.

```bash
cd TrackingPerformanceStudies/eehx_track_guided_recoil_20261220
set -eu
unset PYTHONPATH STUDIES AUX
export RECORDS="$PWD/records" RESULTS="$(mktemp -d)"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
sha256sum --quiet -c freeze.sha256 inputs.sha256 records.sha256 results.sha256
(cd ../eehx_shower_edges_recoil_20261220 && sha256sum --quiet -c freeze.sha256)
python3 fit.py
cmp bp.json "$RESULTS/bp.json"
python3 measure.py test confirm
cmp test_results.json "$RESULTS/test_results.json"
cmp confirm_results.json "$RESULTS/confirm_results.json"
python3 replay.py 2
```
