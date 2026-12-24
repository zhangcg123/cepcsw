# CEPCSW GSF Development

## 1. Introduction and global status

This project develops an electron Gaussian Sum Filter (GSF) refit for CEPCSW.
Its goal is to model tracker-material bremsstrahlung and recover the electron
state at the interaction point more accurately than the standard
`CompleteTracks` result.

The intended physics chain is:

```text
Geant4 pre/post-material-step truth
  -> CEPC step-t/X0-conditioned Bethe-Heitler mixture
  -> multi-component filtering and smoothing
  -> validated interaction-point track parameters
```

`RecGsfTracking` builds, installs, and reads `CompleteTracks`. Smoother and
reverse runs write three row-aligned endpoint views: BestBranch to
`GSFTracksBestBranch`, the moment-matched endpoint to
`GSFTracksWeightedMean`, and the maximum of the complete five-dimensional IP
mixture density to `GSFTracksFullMixtureMode`. FullMixtureMode is
automatic/default-on, has a persisted optimization-status collection and
flat-tuple fields, and is mechanically available but not physics-validated.
Its definition and gates are in
`agents_record/2026-08-24-full-mixture-mode-endpoint.md`; historical CMS-like
extensions remain in dated records only.

RecGsfFlatTuple now saves every published GSF AtIP endpoint in per-track
`*_track_input_index`, `*_track_valid`, five-parameter and pT vectors for all
five endpoint views. These identify both selected electrons independently,
including one-surviving-fit events. Legacy scalar fields retain collection-0
semantics. Old flat files still lack the other track's direction. The schema
and direct native-state checker are documented in
`Reconstruction/RecGsfTracking/README.md`.

Positive-weight final components and complete component lineage are persisted
automatically for smoother and reverse. The `final_mixture_component_*`,
`lineage_node_*`, and `lineage_edge_*` flat vectors retain the final mixture
and every evaluated seed, BH child, measurement result, KL output, cutoff, and
merge. Reverse additionally records same-surface two-filter products
`B_smoothed[i] = F_updated[i] x B_predicted[i]` only at interior surfaces.
Each product is formed inside its reverse-surface step from buffered
`B_predicted[i]` candidates, immediately before the same buffered measurement
results are committed to live `B_updated[i]`.
Direct product candidates persist their pair prior, five-dimensional overlap
chi-square/log-determinant, log weight, normalized pre-pruning posterior,
backward-predicted state, and explicitly named smoothed state.
They also persist signed F/B curvature and pT differences, their approximate
zero-cross-covariance variances, and a passive direction-signed
five-dimensional compatibility score. Its magnitude is the chi-square CDF of
the full F/B state difference and its direction is the signed pT difference.
The score is meaningful on the exact identity pair only; it is not a
calibrated physical posterior and never steers the fit.
They also persist the signed forward/backward differences
`B_predicted-F_updated` in kappa and transverse momentum, with passive
independence-approximation variances; the exact schema contract is in
`agents_record/2026-09-01-forward-backward-delta-diagnostics.md`.
The boundaries reuse live mixtures: `B_smoothed[0] = B_updated[0]` and
`B_smoothed[N-1] = F_updated[N-1]`. Interior product states never propagate or
publish. The compiled/default `InwardWeightMode=LocalMeasurement` also leaves
their weights diagnostic-only. Experimental `SmoothedMarginal` instead sums
the normalized unreduced direct-pair weights over all forward partners for
each backward candidate and attaches that marginal to the corresponding live
`B_updated[i]` state before cutoff, reduction, and further inward propagation.
It deliberately reuses overlapping forward evidence at successive surfaces
and is not a calibrated Bayesian posterior. Its active contract is in
`agents_record/2026-08-31-smoothed-marginal-inward-weighting.md`; the original
passive contracts are in
`agents_record/2026-08-25-final-mixture-component-flat-tuple.md`,
`agents_record/2026-08-25-component-lineage-dag-flat-tuple.md`, and
`agents_record/2026-08-29-smoothed-diagnostic-only-publication.md`; the
explicit boundary correction and focused gate are in
`agents_record/2026-08-29-smoothed-boundary-state-contract.md`, and the inline
construction regression is in
`agents_record/2026-08-29-inline-smoothed-surface-construction.md`; the
surface-local evidence schema is in
`agents_record/2026-08-29-smoothed-surface-local-evidence.md`.

Reverse consumes one `SharedForwardFilterResult` and publishes the terminal
inward mixture `B_updated[0] = measurement[0] x B_predicted[0]`. A positive
`InwardSeedCovarianceScale` copies and scales the final forward population; a
finite value at or below zero builds one fresh standard-KF-style seed, updates
the outermost hit, and first revisits hit `N-2`. The common initializer uses a
direction-local two-dimensional-hit prefit: the three innermost hits outward
and the three outermost hits inward, followed by the loose `FullLDCTracking`
covariance and an explicit boundary-hit MarlinTrk update.
`ForwardSeed=1` and `BackwardSeed=1` independently select the complete
FullLDCTracking-style loose diagonal covariance for the direction-local
prefits. Every finite positive value uniformly scales all five seed variances;
zero and negative values are invalid. `BackwardSeed` is inert when a positive
`InwardSeedCovarianceScale` selects a copied/scaled forward mixture. The
implementation gates and retired curvature-only controls are in
`agents_record/2026-08-28-standard-kf-gsf-initializer.md` and
`agents_record/2026-08-29-fresh-inward-standard-kf-initialization.md`, with
the current scaling contract in
`agents_record/2026-09-06-directional-seed-covariance-scales.md`.

The former CMS-like compatibility alias and `CmsGsfSmoothing` property are
retired because they had become exactly equivalent to reverse while publishing
no distinct endpoint. Historical tuples, source codes 3/4, and dated evidence
remain interpretable; the migration and exact reverse regression gate are in
`agents_record/2026-08-29-cms-like-workflow-retirement.md`. Forward filtering,
an independent reverse multi-component refit, and a KL reduction-aware
experimental smoother remain mechanically operational.
A default-off ECAL component-re-ranking prototype is also mechanically
operational. It preserves `GSFTracksBestBranch` and writes its paired result separately;
its focused evidence is promising only for retained bimodal alternatives and
is not population-validated.
A separate default-off truth BH-loss oracle can replace existing BH-call
responses on explicitly selected tracks while leaving the downstream GSF
workflow unchanged. It is a mechanism diagnostic only and never production
steering.
The normal simulation event can now optionally embed exact
`SimTrackerHit -> Geant4-step` provenance in two PODIO collections. The
default-off oracle's current batch source follows the standard reconstructed-
hit truth associations into those collections, so the maintained workflow no
longer requires or supports a side material tuple or prejoined CSV input.
The active `dump_gsftrk.sh` worker accepts one `STAGES` subset of `sim`, `trk`,
and `gsf` (default `trk,gsf`) and executes selected stages in physical order.
Each stage consumes a predecessor produced in the same job or, when that
predecessor is omitted, the corresponding existing tuple from the input tuple
path. The maintained GSF card writes only the flat tuple; its GSF collections
pass directly in memory to `RecGsfFlatTuple` and are not serialized through
`PodioOutput`. After verifying the flat tuple, the worker removes any tracker
tuple produced by its own `trk` stage; a `gsf`-only job retains its external
tracker input. Calorimeter digitization/reconstruction and `EcalCluster` are
not part of this worker while the ECAL prototype is paused.
A passive interval recorder now persists, in the final
GSF EDM and flat tuple, fractionally integrated Geant4 t/X0/eBrem truth,
DD4hep t/X0 between the same exact truth hooks, and summaries of the actual
forward/reverse component paths. These values never steer the GSF. The
compiled, active reverse-template, and maintained-card default is off. When
enabled it covers every track processed by GSF. The optional truth oracle also
follows processed tracks automatically, with no separate track-index property.

The active production candidate remains the reverse multi-component refit. It
starts from the complete final forward mixture, scales each full covariance by
`InwardSeedCovarianceScale` (default 100), repeats measurement updates inward,
and publishes the selected branch, moment-matched mixture, and full
joint-density mode in separate row-aligned collections. It has demonstrated
interaction-point momentum recovery in many
hard-bremsstrahlung events and favorable central light/hard performance, but
it also creates clean-track degradation and extreme tails. The KL smoother is
largely LCIO-like and forfeits much of the hard-loss recovery.
The maintained comparison card now deliberately selects
`InwardSeedCovarianceScale=-1` for the fresh-inward-seed campaign. This is
campaign steering only; it does not change the compiled or active-template
default 100. Its reverse branch selects the compiled and active-template
`InwardWeightMode=LocalMeasurement` control; `SmoothedMarginal` remains a
default-off experiment.
Directional BH child creation is independently configurable. The compiled and
inherited active reverse-template defaults are
`ForwardBHSplitting=false, InwardBHSplitting=false`, so an unsteered fit
creates no BH children in either direction. The maintained double-off
diagnostic is historical; the maintained live beam-boundary campaign now
explicitly enables both gates. These gates do not disable
material-path evaluation, passive interval recording, deterministic energy
loss, multiple scattering, propagation, or measurement updates.

A default-off reverse-only live beam-boundary experiment is implemented inside
`RecGsfTracking`, outside the MarlinTrk classes. The forward three-hit prefit
is moved to the beam pivot and constrained before optional beam-to-hit-0 BH
splitting and the first real-hit update. After the ordinary reverse recursion
updates hit 0, the same canonical boundary t/X0 may split again in the inward
direction; each child propagates to the beam, receives the transverse `drho`
likelihood, and enters the ordinary cutoff/KL and endpoint publication. Its
nominal comparison widths are 0.0145 mm horizontally and 3.6e-5 mm vertically.
The exact contract and focused mechanical gate are recorded in
`agents_record/2026-09-07-live-beam-boundary-gsf.md`; the superseded endpoint-
copy prototype remains documented in the earlier dated handoff record.

The active defaults are `MaterialPathMode=DD4hepBetweenSurfaces`,
`ForwardSeed=1` and `BackwardSeed=1` (the complete FullLDCTracking-style
loose covariance for both direction-local prefits), `MaxComponents=10`,
`ComponentWeightCutoff=1e-4`, `SymmetricKL` reduction ranking,
identity-lineage protection enabled, `ForwardBHSplitting=false`,
`InwardBHSplitting=false`, and `CEPCRuntimeCategoryAligned9Clear`. Despite the
retained selector name, this BH model now has one effective identity plus nine
globally fitted radiative Gaussians. Preserve 12 and 24 components and
`CurrentSurface` as explicit comparison settings. `ActsAtlas` is the only
alternative BH model. Neither model is validated for production physics.

Geant4 pre/post-step data is the authoritative energy-loss truth.
SimTrackerHit momentum is only a detector-level cross-check. Existing Geant4
studies establish a real electron loss tail and bounded fractional-loss
transfer compatibility over the tested 2--10 GeV and theta 85--20 degree
samples. None of the available Bethe-Heitler models is validated for general
CEPC tracker steps.

Population studies show real central recovery, especially for losses at
transitions 5--11, but also new extreme tails. Losses at transitions 0--4 are
predominantly information-limited. Forced-electron-hypothesis muon controls do
not show a universal momentum inflation, but do show clean-core broadening and
outliers. This is a research implementation, not a validated production
algorithm. Broad performance claims and mainline integration require clean
track preservation, reproducible tail control, and independent held-out
validation.

RecBreakpoint now independently attempts a genuine 5D no-breakpoint110
reference for each processed track, before truth-location matching and
regardless of scans or floating FSR. The 7D branch writes it under `bp110_no_ebrem_no_fsr_` with the
configured beam and ECAL observations, no loss/FSR coordinate,
and an explicit score-validity flag. The original fit gate is documented in
`agents_record/2026-11-13-always-null110-reference.md`.

Native ECAL cluster MC weights inherit 1D crystal-bar/U–V projection fractions
through energy splitting. They are not independently validated spatial 3D
photon-energy purity. The reported 6.6% single-photon threshold fraction and
isolation/identification results describe this native map; physical purity
claims remain provisional. Shared detector response can be genuinely mixed;
inheritance alone does not demonstrate erroneous weights. See
`agents_record/2026-11-15-ecal-truth-weight-audit.md` for evidence and limits.

The near-unity full-angle ECAL photon response uses energy-corrected
pre-reclustering clusters. “Raw” there means before study energy caps, not
uncalibrated deposits. It is not photon-count efficiency or proof that soft
radiation was retained; corrections/response tails can mask losses in aggregate.
Soft-response filtering exists upstream of the snapshot. See
`agents_record/2026-11-15-calibrated-response-vs-soft-loss.md`.

Historical evidence, resolved incidents, exact experiment tables, runbooks,
and superseded decisions live under `agents_record/`. Load historical records
only for regression evidence, design rationale, experiment comparison, or
explicit provenance. Historical detail does not override this live status.

### Project laws and work scope

- Use ECAL-only for breakpoint tests, including regression checks and
  real-event comparisons. Test ECAL+HCAL or paired calorimetry only when
  the user explicitly requests it.
- In plots, call the `CompleteTracks` result **Baseline KF**. Do not draw
  generator recoil mass unless the user explicitly requests it. Generator
  momentum remains the reference for pT-resolution residuals.
- The user has difficulty distinguishing red and blue. Use high-contrast
  palettes with distinct markers, line styles or hatches and direct labels;
  never make plot interpretation depend on colour alone.
- For neutral-cluster isolation, always include charged electron ECAL clusters
  when they lie inside the cone. Exclude only the candidate itself; do not use
  or display electron-excluded isolation variants.
- Keep implementation changes inside `Reconstruction/RecGsfTracking` unless
  the user explicitly authorizes broader scope for a concrete reason.
  Current explicit exception: develop `Reconstruction/RecBreakpoint` and its
  dedicated card/build registration. Keep existing GSF and shared KF sources
  and maintained workflow cards unchanged for this experiment.
  Current additional user-authorized scope: fix only our August-added TPC
  truth-provenance bookkeeping in `Simulation/DetSimSD`, with new focused tests.
  Preserve all pre-existing simulation hit-building, tracking and PFA code.
  Additional 2026-11-12 exception: persist native pre-reclustering ECAL
  cluster MC weights through our passive `RecPFACyber` snapshot exporter and
  output registration, with focused tests. Do not alter original PFA algorithms.
  Report any necessary change to those older parts before editing them.
- Do not modify KalTest, TrackSystemSvc, MarlinTrk, DDKalTest, or other shared
  CEPCSW packages to compensate for a GSF-specific state-management problem
  unless the user explicitly authorizes a narrow shared interface change.
- Do not hand-code a parallel Kalman measurement update when the baseline
  MarlinTrk interface can provide the required operation.
- Treat Geant4 pre/post-step records as material-energy-loss truth. Do not
  present SimTrackerHit momentum as an exact material transition.
- Do not claim Bethe-Heitler or GSF validation from successful execution,
  finite output, improved chi-square, or selected-sample improvement alone.
  Validation requires interaction-point momentum recovery against generator
  truth in categorized hard-loss events, clean-track safety, and held-out
  population checks.
- Preserve unrelated working-tree changes. Keep source/documentation changes
  separate from generated ROOT files, logs, plots, tables, notebooks, and
  batch cards.
- Every production campaign must use the current default installation selected
  by this workspace's setup.sh and InstallArea. Do not override it with a private
  development installation. Any production exception requires explicit user
  authorization; isolated regression controls are not production campaigns.
- Use `dev` as the active development branch. Do not switch, create, rename,
  delete, merge, or rebase branches unless the user explicitly requests the
  specific branch operation.
  The user-authorized breakpoint experiment is on `breakpoint` (renamed from
  `test_breakpoint`), branched from `dev`. The user authorized publishing this
  branch to origin; other remote branch changes require a separate request.
  The user authorized local development of the unified material model on
  `breakpoint-7d`, branched from `breakpoint-delayed-neutral` at `7c2dbb3`.
- Use Git frequently during development: inspect status and diffs, and create
  focused checkpoint commits after coherent, proportionately verified core
  implementation or project-knowledge changes. Track, commit, and push all
  C/C++ implementation and header changes across the repository, together
  with documentation, `AGENTS.md`, `.agents/` maintenance content, and durable
  `agents_record/` status/history records. This Git rule does not broaden the
  separate implementation-scope law: edits outside
  `Reconstruction/RecGsfTracking` still require explicit authorization. Also
  track the specifically maintained workflow card `DumpGsfTrks/gsf.py.bk`,
  whose complete property steering is part of the documentation contract
  including explicit `RecordTruthMaterialIntervals=false` steering.
  Keep other run cards/options, analysis scripts, build files, generated ROOT
  files, logs, plots, tables, notebooks, batch cards, and experiment outputs
  uncommitted unless the user explicitly authorizes a specific exception. Do
  not change branches unless the user explicitly requests it.
  Explicit breakpoint publication exception: also track its dedicated
  run_breakpoint.py, subbreakpointjobs.sh, dump_breakpoint.sh, batch helper,
  package build files/registration and the required DumpGsfTrks/trk.py.bk.
  Never stage or commit generated ROOT files for this publication.
- Keep `AGENTS.md` limited to global status, active laws, essential commands,
  and the current focus. Before replacing or removing unique detail, preserve
  it in a dated `agents_record/` entry; replace rather than append focus.
- Whenever a `RecGsfTracking` configurable property is added, removed,
  renamed, or its default/allowed values change, assign a dedicated sub-agent
  to audit the complete option surface. In the same change, synchronize the
  authoritative property reference in
  `Reconstruction/RecGsfTracking/README.md` and the explicit effective
  steering in `DumpGsfTrks/gsf.py.bk`; document intentional historical-card
  differences in `DumpGsfTrks/README.md`.
- Validate every implementation step with comprehensive verbose component
  dumps on a focused event. Once mechanically stable, repeat on hard-loss
  events 11, 16, and 17 before population validation. Build success, finite
  output, or lower chi-square is not a sufficient gate.
- Exclude the stable 133-event secondary-tracker-activity set from
  single-track optimization counts and representative selection, but always
  report it separately as a topology/control population.
- Use same-code direct A/B reruns for final-selection claims; stored outputs
  can drift as the implementation changes.

### Compile and run

Run commands from the repository root. For a complete configured build:

```bash
source setup.sh
./build.sh
```

For the normal focused EL9/LCG 105 development cycle:

```bash
source setup.sh
cmake --build build.105.0.0.x86_64-el9-gcc11-opt \
  --target RecGsfTracking RecGsfFlatTuple -j4
cmake --install build.105.0.0.x86_64-el9-gcc11-opt
```

Run Gaudi options through that environment:

```bash
source setup.sh
build.105.0.0.x86_64-el9-gcc11-opt/run \
  gaudirun.py path/to/options.py
```

Use a small `SelectedEventIndices` list for component diagnostics. Generated
ROOT files and logs are outputs, not status records.

For browser plots, use the user's dedicated localhost port 8000 and the
gallery server by default: `source ~/.bashrc; plotweb_start /absolute/plot/dir`.
Its home page shows all PNG previews together; `plotweb_status` and
`plotweb_stop` manage it. Stop the current server before launching a different
plot directory. The maintained personal implementation is the `plot-gallery`
skill at `~/.agents/skills/plot-gallery/`; its launcher and server are independent
of CEPCSW. The former `TrackingPerformanceStudies/plot_gallery_server.py` remains
available as a historical project copy. Do not start a plain
directory-listing HTTP server for future plot requests. Delegate the complete
plot-server request to one dedicated sub-agent: inspect the requested directory
and analysis notes; author/update its `gallery.json` with `schema_version: 1`,
`title`, `intro`, and ordered `sections` (`title`, `description`, `patterns`);
verify every PNG appears in exactly one meaningful category; safely stop the
previous plot server and launch the requested directory on localhost port 8000;
verify the gallery page and a PNG response; then report the URL and server PID
to the main agent. The main agent relays the verified result to the user. Keep
category semantics out of the generic server; it displays uncategorized new
plots separately until the manifest is updated. Treat each per-analysis
manifest as an uncommitted analysis artifact.
Within each study subdirectory, show its descriptions and plot previews on
the same page. Inline its exact `plots/` child without a redundant folder
click, preserving image URLs and genuine study/category subdirectories.
Keep the server root as a directory index of studies.
For daily review, offer newest-first day links; each day page must contain all
current plots and their study descriptions together, with full notes available
on that page. Keep the daily catalog updated when adding plots or studies; use
recorded study dates, not metadata-edit or file modification times.
Publish each new study as a new section on its corresponding day page, with
its description and plots together. Create a day entry when that date is new;
preserve existing study sections and their order unless the user requests a change.
An explicit user-requested review placement may override the original study
date; retain that original date in the caption/catalog provenance.
For retired study pages, boolean `show_previews: false` in `gallery.json`
suppresses automatic previews on that page and descendants while preserving
notes, files and direct PNG URLs. Preserve this flag during gallery upkeep.

## 2. Current focus

**Improve BP110 on `breakpoint-7d` to eeHX recoil σ_eff ≤ 1.33 GeV (December 22, 2026).**
Keep the installed C₀ calibration and uncertainty, the BP110 KF/RTS and
continuous location and loss optimization. The [discussion reference](Reconstruction/RecBreakpoint/docs/c0-bp110-discussion.md)
separates the installed fit from offline studies and follows one real pair.
Work in this order.

1. Test a DD4hep radiation-length prior on eBrem location inside each
   continuous (s,b) search. Retain a no-kink alternative and check the
   first and last hit boundaries.
2. For resolved ECAL showers, constrain trial predictions with measured
   positions, separations and energy fractions.
3. For partially merged showers, extract separation and uncertainty
   from the two-shower profile fit, allowing unresolved cases.
4. Refine the FSR probability model using the remaining calorimeter
   information. Condition on existing measurements or use their joint
   covariance throughout so shared energy and geometry enter only once.

The [December 22 electron checkpoint](agents_record/2026-12-22-electron-recoil-resume.md)
records the same 89,383 current pairs for installed BP110 + FSR (2.028 GeV),
the simpler KF and C₀ combination with recovery (1.522 GeV), and the best
full offline method (1.386 GeV). Those results use the
[December 21 installation](agents_record/2026-12-21-bp-c0-installation.md).
The [photon transfer check](agents_record/2026-12-22-c0-mumuhgg.md) and
[jet calibration study](agents_record/2026-12-22-jet-calibration-checkpoint.md)
are separate offline studies. Neither changed the BP110 measurement.
The [historical 1.338 GeV result](agents_record/2026-12-21-recoil-1338-reference.md)
includes the offline C₁ correction, additional recovery and a two-electron
update. The C₀-only offline replay gave 1.427 GeV after its downstream
updates. Compare the 17,068 common BP-valid pairs with the same half-width
of the shortest 68% interval before a mass cut. Report the BP result alone
and each downstream step separately, including failures and tails. Confirm
on independent data and check backgrounds and off-shell Z events before
deployment. The [previous focus](agents_record/2026-12-22-agents-before-material-prior.md#2-current-focus)
preserves the earlier calibration review.

**BP110 inputs to the offline study.**
The model uses five electron helix coordinates, physical material loss
`b=log(p_before/p_after)`, and reconstructed path location `s` in mm.
The discrete scan, continuous SIMPLEX, and iterated joint 7D solver compare the
same normalized likelihood conditional on actual `(s,b)`. H₀ and Hꜰ retain
zero material loss and inactive location. `BP_FSR_LOSS` steers the floating
FSR energy in the calorimeter observation. Hypothesis selection takes
place in analysis using the saved per-track scores. The breakpoint card and
generic batch helper require an explicit `BP_KICK_SOLVER`. The named eeHX
launchers default to `ContinuousSimplex`. Each job runs one of `FixedSite`,
`DiscreteScan`, `ContinuousSimplex` or `Iterated7D`. Each material fit allows one
tracker eBrem kick. The [single-kick regression](agents_record/2026-12-11-retire-multiple-material-kicks.md)
records the comparison with the previous single-kick output. Its `breakpoint` track tree
contains the selected solver's material results, the ordinary no-site fits
and the enabled floating-FSR results. The BP110 ordinary track is H₀.
The breakpoint track fits use outward filtering and RTS smoothing. The three
independent backward refilters were retired in December 2026.
Floating-FSR fits publish the fitted electron in
dedicated EDM collections, with a per-event track index in the flat tuple.
See the [FSR EDM readback check](agents_record/2026-12-02-floating-fsr-edm-tracks.md).
Kick solvers operate only on the final configured
measurement setup (110 by default). Earlier material EDM collections and
flat endpoint fields are inactive. Ordinary fits remain cumulative.
See the [final-stage regression](agents_record/2026-12-02-final-stage-material-solves.md).
The [ordinary-track regression](agents_record/2026-12-02-shared-ordinary-no-kick.md)
records the branch migration and the matched eeHX checks.
Manual `FixedSite` steering requires exactly one explicit hit index. Standalone
reconstructed solvers require an unset interval mode and find their own
sites. For a discrete location search, `BP_KICK_SOLVER=DiscreteScan`
fits the material loss at each eligible reconstructed site and publishes the winner.
The normal run uses ECAL-only. `BP_CALO_CONSTRAINT_INPUT` selects the
linked cluster snapshot and `BP_CALO_ENERGY_MODE` selects the energy model.
`BP_INCLUDE_HCAL` selects one calorimeter measurement per run.
The [standalone solver record](agents_record/2026-12-10-standalone-breakpoint-solvers.md)
documents the current output layout and its regression checks. The
[BP110 tuple migration check](agents_record/2026-12-01-bp110-hypothesis-tuple-schema.md)
documents the four named hypothesis scores and their per-track validity.
The default installation selected by `setup.sh` includes the December 24
[charged ECAL reference](agents_record/2026-12-24-bp-c0-charged-reference.md),
uncapped leakage and a single projected bar window. C₀ sharing x₃ and
imbalance x₄ use the [same regional facing edges](agents_record/2026-12-24-c0-facing-imbalance.md).
Only x₃ has a mixed-shower interpolation. The [six-slope fit](agents_record/2026-12-24-c0-six-slopes.md)
uses [seven consecutive inputs](agents_record/2026-12-24-c0-compact-indices.md).
The common inputs end with late edge light x₅. Endcap groups add mean
depth x₆ and barrel groups add depth deficit x₇. All BP110 hypotheses use
the same [C₀ shower energy and calibrated error](Reconstruction/RecBreakpoint/docs/ecal-c0.md)
for eligible pre-reclustering ECAL observations.
Early linked HCAL light indicates leakage. No HCAL energy is added.
The card and batch helper default to `BP_C0_CALIBRATION=1`. Set it to
`0` for the native cluster observation. The [installation record](agents_record/2026-12-21-bp-c0-installation.md)
preserves the retired December 19 configuration and the matching checks.
The December 13 ray campaign predates this correction and retains fitted
material photon origins, directions, energies and ECAL entrances.
The [December 2 installation record](agents_record/2026-12-02-default-breakpoint-7d-install.md)
preserves the earlier `d40799b` pilot configuration.
Read [solver steering and tuple semantics](Reconstruction/RecBreakpoint/docs/single-kick-7d.md)
and [the mechanical validation and current limits](agents_record/2026-12-01-single-kick-7d.md)
before interpreting endpoint uncertainty or performance. The [December 19 focus](agents_record/2026-12-21-agents-before-recoil-review.md#2-current-focus)
preserves the original plan for the earlier depth correction.

The [complete preceding status](agents_record/2026-12-01-agents-before-single-kick-7d.md)
preserves the GSF production workflow and prior evidence.
