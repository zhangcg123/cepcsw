# Single material-kick 7D branch

The user authorized creating `breakpoint-7d` from local `breakpoint-delayed-neutral` at
`7c2dbb3`, retaining H₀ and Hꜰ and using the normalized likelihood conditional
on the actual physical (s,b). Branch selection kept the existing workspace
edits. The default installation was not refreshed and no production job was
submitted. Default library SHA-256 at verification:
`7e833d9868c72638f3b591e1c73be16f17064f7000d98ae0b40f40196c727fe6`.

## Model and steering

[Package contract](../Reconstruction/RecBreakpoint/docs/single-kick-7d.md).
The 5 helix coordinates are stochastic conditional on the supplied loss and
path location. All solvers use the same normalized observation score and
return the conditional fitted trajectory. Discrete and continuous searches use
the same physical bounds. The iterated solver uses a native augmented filter
and RTS proposal and checks the full score including its covariance-dependent
normalization. H₀ and Hꜰ use no material location. The truth/manual fixed-site
control remains the card default. Changing the production installation would
require compatibility checks on frozen cards that explicitly select Persistent6D.

## Mechanical evidence

1. A geometry-independent test checks a known continuous optimum, fixed-s
   agreement, a determinant-dependent optimum, the null limit, correlated 2D
   measurements, call budgets and invalid trajectories. The package's existing
   geometry, likelihood, calorimeter, truth and serialization checks ran with
   an isolated plugin. The photon ray finite-difference regression also covers
   a 120 mm displaced emission. Batch steering, optional truth card and
   full-chain preparation tests were run independently.
2. On ten selected tracks in REC file 1 events 0/3/11/16/17, independent dense
   QR agreed with the square-root sequential normalized score within
   9.10e-7 in −2 log L on 172 successful fixed trials. Fourteen other trials
   could not reach ECAL and twelve crossed zero curvature. At b=0, moving s
   changed the score by at most 1.82e-12 and gave identical saved IP curvature.
   The forward–inverse displaced map closed within 8.71e-9 in the tested helix
   coordinates. This compares two evaluations of the same frozen linearized
   statistical model.
3. An extension gate on the same events exercised the summed ECAL,
   delayed neutral and floating-FSR observations. Seventy of 96 conditional
   fits succeeded. Sixteen failed native ECAL transport, eight failed FSR
   nonlinear closure and two failed delayed-neutral process support.
4. The installed control module and the isolated branch module read the same
   REC events 0/11/16/17 with paired ECAL and ECAL+HCAL observations. Across
   eight selected tracks, 110 of 114 common H₀/Hꜰ fields agreed exactly.
   In the other four fields (two calorimeter families), a successful H₀ now
   reports its physically fixed loss and conditional variance as zero, replacing
   the old missing-value sentinel. H₀/Hꜰ momenta, covariances, scores and
   success/failure states agreed.
5. The three reconstructed solvers ran through the normal Gaudi card on REC
   file 1, events 29–34 with ECAL-only calibration and FSR enabled. Each
   produced 11 tracker+beam fits and ten full BP110 fits for 12 selected
   electrons. All ten had valid BP110 floating-FSR results as well. Each
   solver passed 76 normalized-score decompositions and 54 endpoint covariance
   checks. On event 33, track 31, the signed BP110 IP pT residual was
   +7.056% (scan), +6.767% (SIMPLEX), and +6.766% (iterated).
   One track had no eligible reconstructed site. On event 30, track 29,
   the charged ECAL measurement was missing: scan/SIMPLEX accepted a
   beam-plus-neutral fit (mask 5), while iterated 7D failed and retained its
   beam-only endpoint (mask 1). A retained endpoint must not be counted as a
   fully constrained 111 fit. Across the accepted stages one iterated result
   scored 0.1234 higher than a visited trial. The local convergence criteria
   do not establish global optimality.

6. Two extra matched events, 3 and 28, had both charged and neutral ECAL
   measurements. Event 3/track 25 accepted the full 111 material fit
   (mask 7) for all three solvers; scan and SIMPLEX also accepted 111 with
   floating FSR. Iterated 7D explicitly failed that FSR fit. On 28/38,
   scan and iterated 7D accepted the full material fit; SIMPLEX retained 110.
   The FSR closure check rejected the 111 floating-FSR variant for all three.
   A separate final run on event 179/track 10 did converge in iterated 7D
   with the full floating-FSR 111 model (status 2, actual mask 7, fitted
   collected FSR energy 25.018 GeV). This confirms that the rejection on
   3/25 depends on the track; it does not establish a population success rate.

## Test environment

The workspace passed 72 batch-helper, five full-chain preparation and three
optional-truth-card tests; 17 targeted native test executables and the solver
regression passed. The two standalone CTest targets also passed. As an
additional clean-index check, 64 of 66 batch tests passed using the versioned
cards plus the required local calorimeter templates. The two generator-to-REC
wrapper cases failed with the same missing `region = "barrel"` template anchor
on the parent commit (63 of 65 passed there). The prepared-REC workflow and the
new solver steering passed in both the working tree and the isolated index test.

## Reproduction

Use this source branch and the normal CEPCSW environment with a runtime built
from it. For the six-event gate set `BP_INPUT` to
`higgs_eeHX_ISRFSRON_REC_ECALTRUTH_500jobs_200evt_20261112/rec-higgs-1.root`
(absolute path), `BP_EVENTS=35`, `BP_SELECTED=29,30,31,32,33,34`,
`BP_INCLUDE_HCAL=0`, `BP_RUN_BOTH_CALO=0`, `BP_BEAM_SPOT_FSR_LOSS=1`,
`BP_NEUTRAL_ECAL_MEASUREMENT=1`, and the desired `BP_KICK_SOLVER`.
Use a separate `BP_OUTPUT` for each call to the maintained
`Reconstruction/RecBreakpoint/options/run_breakpoint.py` card.

Development artifacts on ailogin002:
`/tmp/cepc-bp7d-branch-56sA7g/` (module, configuration, CI checks and Gaudi files),
`/tmp/cepc-bp7d-conditional-check-zal2n9hn/` (independent fixed-pair parity),
`/tmp/cepc-dec01-material-solvers/` (analytical solver regression). These
temporary artifacts can expire. This gate establishes implementation and
small-sample behavior; a population resolution/covariance-coverage study is
still outstanding.

The previous status and active project laws are preserved verbatim in
[the pre-change snapshot](2026-12-01-agents-before-single-kick-7d.md).
The two AGENTS headings are retained. The new focus replaces the prior GSF
campaign focus, which remains in that snapshot.

## Removal of the loss width and diffuse fit

The branch removed the Gaussian loss-width property, diffuse recursion,
build target for its test, EDM collections and flat diagnostics. New primary
trees save the ordinary RTS IP state using the same `rts_ip_parameters` and
`rts_ip_covariance` names as the companion trees.

A before/after ECAL-only run used REC file 1, events 3, 11, 16 and 17,
with all three solver families, floating FSR on and the truth-loss control
enabled. All 752 raw BP110 scores and 752 validity flags across 94 input
tracks matched, including failures and NaNs. Eight tracks were selected
electrons. The surviving flat data and native track parameters and
covariances also matched exactly. A separate `BP_LOCATION_SCAN_SETUPS=110`
check reproduced all 21 scan entries for the two selected tracks in event 3.
The build and runs used an isolated runtime under
`/tmp/bp7d-retirement-fSzJNI5q`.

## Removal of the optional post-fit scan

The per-site diagnostic is now a separate `HitScanAll` run. Normal solver
runs retain empty `location_scan_*` vectors and their independent no-kick
references. The retired post-fit setup list has no role in the discrete or
continuous location solvers.

On ECAL-only REC file 1, events 3, 11, 16 and 17, the before/after grouped
outputs agreed in every flat branch across eight selected electrons and
94 input-track rows. For event 3 alone the standalone `HitScanAll` diagnostic
reproduced all 63 entries, and `DiscreteScan` reproduced the selected hit
indices 0 and 8 for the two electrons. Their native track outputs agreed
as well. The isolated runtime and comparison logs were under
`/tmp/bp7d-postscan-gate-SF4cdQdJ`.
