"""Batch plumbing only: freeze cards, submit manifests, run and verify outputs.

The fitter is configured in run_breakpoint.py. No GSF algorithm is executed.
Prepare uses only the Python standard library; ROOT is loaded only by workers.
"""
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import warnings

# This helper is also loaded directly by path by frozen-job tooling.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from bp110_schema import HB, canonical_name, required_hypothesis_fields

ORDER = ('sim', 'trk', 'calodigi', 'rec', 'breakpoint')
SIM_CALO_COLLECTIONS = (
    'EcalBarrelCollection', 'EcalBarrelContributionCollection',
    'EcalEndcapsCollection', 'EcalEndcapsContributionCollection',
    'HcalBarrelCollection', 'HcalBarrelContributionCollection',
    'HcalEndcapsCollection', 'HcalEndcapsContributionCollection',
)
REC_DROP_COLLECTIONS = SIM_CALO_COLLECTIONS + (
    'ECALBarrelAssoCol', 'ECALEndcapsAssoCol',
    'HCALBarrelAssoCol', 'HCALEndcapsAssoCol',
)
SIM_BREMS_COLLECTIONS = ('GsfG4BremsPhotons', 'GsfG4BremsPhotonSteps')
OPTIONAL_COMPACT_TRUTH = ('GsfG4MaterialStepSpans', 'GsfG4FsrPhotons',
                          'GsfG4FsrPhotonSteps', 'GsfGeneratorFsrLinks')
BREAKPOINT_INPUT_COLLECTIONS = (
    'MCParticle', 'CompleteTracks', 'CompleteTracksParticleAssociation',
    'GsfG4BremsPhotons', 'GsfG4BremsPhotonSteps',
    'VXDTrackerHits', 'ITKBarrelTrackerHits', 'ITKEndcapTrackerHits',
    'TPCTrackerHits', 'OTKBarrelTrackerHits', 'OTKEndcapTrackerHits',
    'VXDTrackerHitAssociation', 'ITKBarrelTrackerHitAssociation',
    'ITKEndcapTrackerHitAssociation', 'TPCTrackerHitAss',
    'OTKBarrelTrackerHitAssociation', 'OTKEndcapTrackerHitAssociation',
    'GsfG4MaterialSteps', 'GsfSimTrackerHitG4StepLinks',
)
TRACKER_PASSTHROUGH = (
    'VXDCollection', 'ITKBarrelCollection', 'ITKEndcapCollection',
    'TPCCollection', 'OTKBarrelCollection', 'OTKEndcapCollection',
    'GsfG4MaterialSteps', 'GsfSimTrackerHitG4StepLinks',
    'GsfG4BremsPhotons', 'GsfG4BremsPhotonSteps',
    'VXDTrackerHits', 'ITKBarrelTrackerHits', 'ITKEndcapTrackerHits',
    'TPCTrackerHits', 'OTKBarrelTrackerHits', 'OTKEndcapTrackerHits',
    'VXDTrackerHitAssociation', 'ITKBarrelTrackerHitAssociation',
    'ITKEndcapTrackerHitAssociation', 'TPCTrackerHitAss',
    'OTKBarrelTrackerHitAssociation', 'OTKEndcapTrackerHitAssociation',
    'CompleteTracks', 'CompleteTracksParticleAssociation',
    'RecTofCollection', 'DndxTracks',
)
BP_CONTROLS = ('BP_INTERVALS', 'BP_INTERVAL_SELECTION_MODE', 'BP_LOSS_STATE_MODE', 'BP_TRUTH_OVERRIDE',
               'BP_SELECT_TRUTH_PRODUCTION_ELECTRONS', 'BP_KICK_SOLVER',
               'BP_LOCATION_SCAN_SETUPS',
               'BP_DIFFUSE_AUGMENTED_RTS',
               'BP_NEUTRAL_THETA_MRAD', 'BP_NEUTRAL_PHI_MRAD',
               'BP_NEUTRAL_STOCHASTIC', 'BP_NEUTRAL_CONSTANT',
               'BP_INCLUDE_HCAL', 'BP_HCAL_SCALE', 'BP_HCAL_STOCHASTIC', 'BP_HCAL_CONSTANT', 'BP_RUN_BOTH_CALO',
               'BP_MEAN_LOG_LOSS', 'BP_SIGMA_LOG_LOSS', 'BP_BACKWARD_SEED_SCALE',
               'BP_ORDINARY_BACKWARD_FILTER', 'BP_FREE_LOSS_BACKWARD_FILTER',
               'BP_TRUTH_BACKWARD_FILTER',
               'BP_FREE_LOSS_FIT', 'BP_FSR_LOSS', 'BP_CHARGED_ECAL_MEASUREMENT',
               'BP_ECAL_CONSTRAINT_INPUT', 'BP_CHARGED_ECAL_INPUT_CLUSTERS', 'BP_CHARGED_ECAL_ENERGY_MODE',
               'BP_NEUTRAL_ECAL_MEASUREMENT', 'BP_EXPERIMENTAL_DELAYED_NEUTRAL',
               'BP_CHARGED_ECAL_STOCHASTIC', 'BP_CHARGED_ECAL_CONSTANT',
               'BP_FREE_LOSS_MAX_LOG_LOSS', 'BP_FREE_LOSS_MAX_CALLS',
               'BP_FREE_LOSS_TOLERANCE',
               'BP_BEAM_SPOT_CONSTRAINT', 'BP_BEAM_SPOT_X', 'BP_BEAM_SPOT_Y',
               'BP_BEAM_SPOT_SIGMA_X', 'BP_BEAM_SPOT_SIGMA_Y',
               'BP_SEED_HIT_SELECTION',
               'BP_VERBOSE', 'BP_VERIFY_KF', 'BP_SELECTED')


def boolean(value):
    if value.lower() in ('1', 'true', 'yes', 'on'): return True
    if value.lower() in ('0', 'false', 'no', 'off'): return False
    raise ValueError('Expected a boolean, got ' + repr(value))


def fsr_loss_enabled(controls):
    old_key = 'BP_BEAM_SPOT_FSR_LOSS'
    enabled = boolean(controls.get('BP_FSR_LOSS', controls.get(old_key, '1')))
    if old_key in controls:
        if boolean(controls[old_key]) != enabled:
            raise ValueError('Conflicting BP_FSR_LOSS and BP_BEAM_SPOT_FSR_LOSS')
        warnings.warn(old_key + ' was renamed to BP_FSR_LOSS', FutureWarning)
    return enabled


def integer(name, minimum):
    value = os.environ[name]
    if not re.fullmatch(r'[0-9]+', value) or int(value) < minimum:
        raise ValueError(name + ' must be an integer >= ' + str(minimum))
    return int(value)


def directory(repo, value):
    if not value.strip(): raise ValueError('Tuple paths must not be empty')
    path = Path(value).expanduser()
    return (path if path.is_absolute() else repo / path).resolve()


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError('Card template changed; expected exactly one ' + repr(old))
    return text.replace(old, new, 1)


def rec_output_policy(text):
    # Preserve reconstructed cluster hits and direct MC links; omit only raw calo truth.
    commands = ['keep *'] + ['drop ' + name for name in REC_DROP_COLLECTIONS]
    return replace_once(text, 'out.outputCommands = ["keep *"]',
                        'out.outputCommands = ' + repr(commands))


def pass_through(text, reader, collections):
    """Extend only this worker's frozen card; shared GSF templates stay intact."""
    addition = (f'for _collection in {collections!r}:\n'
                f'    if _collection not in {reader}.collections:\n'
                f'        {reader}.collections.append(_collection)\n\n')
    # Companion truth is optional in old SIM/REC files, but must pass through new ones.
    addition += ('import ROOT\n'
                 '_truth_file = ROOT.TFile.Open(k4DataSvc("EventDataSvc").input)\n'
                 'if not _truth_file or _truth_file.IsZombie():\n'
                 '    raise RuntimeError("Cannot inspect input truth collections")\n'
                 '_truth_names = {b.GetName().split("/")[0] for b in _truth_file.Get("events").GetListOfBranches()}\n'
                 f'for _collection in {OPTIONAL_COMPACT_TRUTH!r}:\n'
                 f'    if _collection in _truth_names and _collection not in {reader}.collections:\n'
                 f'        {reader}.collections.append(_collection)\n'
                 '_truth_file.Close()\n\n')
    anchor = ('# ApplicationMgr\n' if reader == 'podioinput'
              else 'from Configurables import ApplicationMgr\n')
    addition = ('if not globals().get("_in_memory_chain", False):\n' +
                ''.join('    ' + line if line.strip() else line for line in addition.splitlines(True)))
    return replace_once(text, anchor, addition + anchor)


def create(path, text):
    with path.open('x') as stream: stream.write(text)


def prepare():
    repo = Path(os.environ['CEPCSW_BREAKPOINT_DIR']).resolve()
    source = directory(repo, os.environ['INPUT_TUPLEPATH'])
    output = directory(repo, os.environ['OUTPUT_TUPLEPATH'])
    if source == output: raise ValueError('Input and output directories must differ')
    requested = os.environ['STAGES'].split(',')
    if len(set(requested)) != len(requested) or any(s not in ORDER for s in requested):
        raise ValueError('STAGES must be a nonempty, nonduplicated subset of sim,trk,calodigi,rec,breakpoint')
    stages = [s for s in ORDER if s in requested]
    nevt, first, last = integer('NEVT', 1), integer('SEED_FIRST', 0), integer('SEED_LAST', 0)
    memory = integer('MEMORY_MB', 1)
    walltime = os.environ.get('WALLTIME_FLAVOUR', 'default')
    if walltime not in ('default', 'test', 'short', 'mid', 'long', 'special'):
        raise ValueError('Invalid WALLTIME_FLAVOUR')
    if first > last: raise ValueError('SEED_FIRST exceeds SEED_LAST')
    dry = boolean(os.environ['DRY_RUN'])
    sample_region = os.environ.get('SAMPLE_REGION', '').strip()
    if sample_region and sample_region not in ('barrel', 'endcap', 'higgs'):
        raise ValueError('SAMPLE_REGION must be barrel, endcap, higgs, or empty for legacy names')
    if sample_region and any(len(os.environ[key].split(',')) != 1
                             for key in ('PARTICLES', 'THETAS', 'TRANSVERSE_MOMENTA')):
        raise ValueError('Region-and-seed filenames require one particle and one legacy scan label per campaign')
    worker = repo / 'dump_breakpoint.sh'
    if not worker.is_file() or not os.access(worker, os.X_OK):
        raise ValueError('Worker missing/not executable: ' + str(worker))
    if not dry and not shutil.which('hep_sub'): raise ValueError('hep_sub is unavailable; use DRY_RUN=1 to prepare locally')

    # Refuse stale iteration requests instead of silently preparing a different fit.
    for retired in ('BP_MAX_ITERATIONS', 'BP_ITERATION_TOLERANCE'):
        if retired in os.environ:
            raise ValueError(retired + ' was removed; RecBreakpoint is one-pass only')
    if 'BP_LOSS_PRIOR_MODE' in os.environ:
        raise ValueError('BP_LOSS_PRIOR_MODE/LossPriorMode was removed; material fits condition on physical kick parameters')
    if os.environ.get('BP_LOSS_STATE_MODE', 'SingleKick7D') != 'SingleKick7D':
        raise ValueError('BP_LOSS_STATE_MODE only accepts SingleKick7D; LocalMarginal was removed and Persistent6D is retired')
    for retired in ('BP_ABSOLUTE_NEUTRAL_RTS', 'BP_ABSOLUTE_NEUTRAL_DIFFUSE_REFERENCE',
                    'BP_ABSOLUTE_NEUTRAL_REFERENCE_SOURCE', 'BP_ECAL_LOSS_REFERENCE_MODE',
                    'BP_FREE_LOSS_ECAL'):
        if retired in os.environ:
            raise ValueError(retired + ' was removed with neutral-cluster-constrained breakpoint fits')
    for retired, replacement in (('BP_FREE_LOSS_CHARGED_ECAL_MEASUREMENT', 'BP_CHARGED_ECAL_MEASUREMENT'),
                                 ('BP_FREE_LOSS_NEUTRAL_ECAL_MEASUREMENT', 'BP_NEUTRAL_ECAL_MEASUREMENT')):
        if retired in os.environ:
            raise ValueError(retired + ' was renamed to ' + replacement)
    for retired in ('BP_FREE_LOSS_BEAM_SPOT_OBJECTIVE', 'BP_BEAM_FREE_LOSS_BACKWARD_FILTER'):
        if retired in os.environ:
            raise ValueError(retired + ' was removed; use BP_BEAM_SPOT_CONSTRAINT')
    if 'BP_RESOLVED_ECAL_ENERGY_MODE' in os.environ:
        raise ValueError('BP_RESOLVED_ECAL_ENERGY_MODE was removed; use BP_CHARGED_ECAL_ENERGY_MODE')
    if os.environ.get('BP_INTERVAL_SELECTION_MODE') == 'HitScan' or 'BP_HIT_SCAN_MIN_NLL_GAIN' in os.environ:
        raise ValueError('HitScan and BP_HIT_SCAN_MIN_NLL_GAIN were removed; use HitScanAll')
    # Freeze fit environment and card content now, not when a queued job starts.
    controls = {key: os.environ[key] for key in BP_CONTROLS if key in os.environ}
    controls['BP_FSR_LOSS'] = str(int(fsr_loss_enabled(os.environ)))
    for key, value in (('BP_SELECT_TRUTH_PRODUCTION_ELECTRONS','1'),
                       ('BP_FREE_LOSS_FIT','1'), ('BP_BEAM_SPOT_CONSTRAINT','1'),
                       ('BP_CHARGED_ECAL_MEASUREMENT','1'), ('BP_NEUTRAL_ECAL_MEASUREMENT','0'),
                       ('BP_LOCATION_SCAN_SETUPS','')):
        controls.setdefault(key, value)
    diagnostic_locations = (controls.get('BP_INTERVAL_SELECTION_MODE', 'Truth') != 'Truth'
                            or controls.get('BP_INTERVALS') or controls.get('BP_LOCATION_SCAN_SETUPS'))
    controls.setdefault('BP_KICK_SOLVER', 'FixedSite' if diagnostic_locations else 'ThreeFamilies')
    if controls['BP_KICK_SOLVER'] not in ('ThreeFamilies', 'FixedSite', 'DiscreteScan', 'ContinuousSimplex', 'Iterated7D'):
        raise ValueError('Invalid BP_KICK_SOLVER')
    if controls['BP_KICK_SOLVER'] == 'ThreeFamilies' and diagnostic_locations:
        raise ValueError('ThreeFamilies requires Truth intervals and disabled location scans')
    if controls['BP_KICK_SOLVER'] != 'FixedSite' and (controls.get('BP_INTERVALS') or
            controls.get('BP_INTERVAL_SELECTION_MODE') == 'HitScanAll'):
        raise ValueError('BP_INTERVALS and HitScanAll require FixedSite')
    controls.setdefault('BP_ECAL_CONSTRAINT_INPUT', 'PreReclustering')
    controls.setdefault('BP_CHARGED_ECAL_ENERGY_MODE', 'ElectronPhoton')
    controls.setdefault('BP_NEUTRAL_THETA_MRAD', '25')
    controls.setdefault('BP_NEUTRAL_PHI_MRAD', '200')
    controls.setdefault('BP_RUN_BOTH_CALO', '0')
    controls.setdefault('BP_INCLUDE_HCAL', controls['BP_RUN_BOTH_CALO'])
    controls.setdefault('BP_HCAL_SCALE', '4.0')
    controls.setdefault('BP_HCAL_STOCHASTIC', '0.30')
    controls.setdefault('BP_HCAL_CONSTANT', '0.07')
    for key in ('BP_SELECT_TRUTH_PRODUCTION_ELECTRONS',
                'BP_TRUTH_OVERRIDE', 'BP_VERBOSE', 'BP_VERIFY_KF', 'BP_FREE_LOSS_FIT',
                'BP_INCLUDE_HCAL', 'BP_RUN_BOTH_CALO',
                'BP_CHARGED_ECAL_MEASUREMENT',
                'BP_NEUTRAL_ECAL_MEASUREMENT', 'BP_EXPERIMENTAL_DELAYED_NEUTRAL',
                'BP_DIFFUSE_AUGMENTED_RTS',
                'BP_BEAM_SPOT_CONSTRAINT', 'BP_ORDINARY_BACKWARD_FILTER',
                'BP_FREE_LOSS_BACKWARD_FILTER',
                'BP_TRUTH_BACKWARD_FILTER'):
        if key in controls: controls[key] = str(int(boolean(controls[key])))
    if controls.get('BP_DIFFUSE_AUGMENTED_RTS') == '1':
        raise ValueError('BP_DIFFUSE_AUGMENTED_RTS=1 is retired in SingleKick7D')
    if controls.get('BP_ECAL_CONSTRAINT_INPUT', 'PreReclustering') not in ('PreReclustering', 'FinalPFO'):
        raise ValueError('BP_ECAL_CONSTRAINT_INPUT must be PreReclustering or FinalPFO')
    if controls['BP_INCLUDE_HCAL'] == '1' and controls['BP_ECAL_CONSTRAINT_INPUT'] != 'PreReclustering':
        raise ValueError('BP_INCLUDE_HCAL requires PreReclustering')
    if controls['BP_RUN_BOTH_CALO'] == '1' and controls['BP_INCLUDE_HCAL'] != '1':
        raise ValueError('BP_RUN_BOTH_CALO requires BP_INCLUDE_HCAL=1')
    if controls['BP_RUN_BOTH_CALO'] == '1' and (controls.get('BP_LOCATION_SCAN_SETUPS') or controls.get('BP_INTERVAL_SELECTION_MODE') == 'HitScanAll'):
        raise ValueError('BP_RUN_BOTH_CALO requires location scans disabled')
    hcal = [float(controls[k]) for k in ('BP_HCAL_SCALE', 'BP_HCAL_STOCHASTIC', 'BP_HCAL_CONSTANT')]
    if any(not math.isfinite(v) for v in hcal) or hcal[0] <= 0 or min(hcal[1:]) < 0 or sum(hcal[1:]) <= 0:
        raise ValueError('Invalid HCAL calibration/resolution')
    charged_mode = controls['BP_CHARGED_ECAL_ENERGY_MODE']
    if charged_mode not in ('ElectronOnly', 'ElectronPhoton'):
        raise ValueError('BP_CHARGED_ECAL_ENERGY_MODE must be ElectronOnly or ElectronPhoton')
    if 'BP_LOCATION_SCAN_SETUPS' in controls:
        setups = [int(value) for value in controls['BP_LOCATION_SCAN_SETUPS'].split(',') if value.strip()]
        if len(setups) != len(set(setups)) or any(value not in (0,100,110,111) for value in setups):
            raise ValueError('BP_LOCATION_SCAN_SETUPS accepts unique 0,100,110,111 values')
        if setups and (controls.get('BP_INTERVAL_SELECTION_MODE', 'Truth') != 'Truth' or
                       controls.get('BP_FREE_LOSS_FIT', '1') != '1'):
            raise ValueError('BP_LOCATION_SCAN_SETUPS requires Truth and FreeLossFit=True')
        for setup in setups:
            for limit, key in ((100,'BP_BEAM_SPOT_CONSTRAINT'), (110,'BP_CHARGED_ECAL_MEASUREMENT'),
                               (111,'BP_NEUTRAL_ECAL_MEASUREMENT')):
                if setup >= limit and controls.get(key, '0') != '1':
                    raise ValueError('BP_LOCATION_SCAN_SETUPS requires '+key+'=1')
        controls['BP_LOCATION_SCAN_SETUPS'] = ','.join(map(str, sorted(setups)))
    if (controls.get('BP_INTERVAL_SELECTION_MODE', 'Truth') == 'HitScanAll' and
            controls['BP_FSR_LOSS'] == '1'):
        raise ValueError('HitScanAll requires BP_FSR_LOSS=0; FSR supports Truth or Manual')
    templates = {}
    paths = {'sim': repo/'DumpGsfTrks/sim.py.bk', 'trk': repo/'DumpGsfTrks/trk.py.bk',
             'calodigi': repo/'DumpGsfTrks/calodigi.py.bk',
             'rec': repo/'DumpGsfTrks/rec.py.bk',
             'breakpoint': repo/'Reconstruction/RecBreakpoint/options/run_breakpoint.py'}
    for stage in stages: templates[stage] = paths[stage].read_text()
    if set(ORDER[:4]) <= set(stages):
        templates['full_chain'] = (repo/'DumpGsfTrks/full_chain.py.bk').read_text()
    jobs = []
    skipped = 0
    for particle in os.environ['PARTICLES'].split(','):
        for theta in os.environ['THETAS'].split(','):
            for pt in os.environ['TRANSVERSE_MOMENTA'].split(','):
                for value in (particle, theta, pt):
                    if not re.fullmatch(r'[A-Za-z0-9.+-]+', value):
                        raise ValueError('Unsafe/empty sample label: ' + repr(value))
                for seed in range(first, last + 1):
                    sample = f'{sample_region}-{seed}' if sample_region else f'{particle}-{pt}-{theta}-{seed}'
                    carddir = output/'runcards'/sample
                    files = {s: str((output if s in stages else source)/f'{s}-{sample}.root')
                             for s in ('sim', 'trk', 'calodigi', 'rec')}
                    files['breakpoint'] = str(output/f'breakpoint_flat-{sample}.root')
                    missing_inputs = []
                    for stage, predecessor in [('trk','sim'), ('calodigi','trk'),
                                               ('rec','calodigi'), ('breakpoint','rec')]:
                        if stage in stages and predecessor not in stages:
                            path = Path(files[predecessor])
                            if not path.is_file() or path.stat().st_size == 0:
                                missing_inputs.append(str(path))
                    if missing_inputs:
                        skipped += 1
                        print(f'Skipping {sample}: missing or empty external input: '
                              + ', '.join(missing_inputs), flush=True)
                        continue
                    for path in [carddir, output/'outlog'/f'{sample}.out', output/'outlog'/f'{sample}.err'] + [Path(files[s]) for s in stages]:
                        if path.exists(): raise ValueError('Refusing to overwrite ' + str(path))
                    job = dict(repo=str(repo), sample=sample, sample_region=sample_region,
                               seed=seed, nevt=nevt,
                               stages=stages, files=files, cards={}, checksums={}, controls=controls, memory_mb=memory, walltime_flavour=walltime)
                    if 'rec' in stages: job['rec_drop_collections'] = list(REC_DROP_COLLECTIONS)
                    cards = {}
                    for stage in stages:
                        text = templates[stage]
                        if stage in ('sim', 'trk', 'calodigi', 'rec'):
                            text = replace_once(text, 'tuplepath = ""', 'tuplepath = ' + repr(str(output)))
                            text = replace_once(text, 'inputseed = 12340', f'inputseed = {seed}')
                            text = replace_once(text, 'evtmax = 12340', f'evtmax = {nevt}')
                            if stage == 'sim':
                                text = replace_once(text, "particlename = 'mu-'", 'particlename = ' + repr(particle))
                                if sample_region:
                                    text = replace_once(text, 'region = "barrel"', 'region = ' + repr(sample_region))
                                text = replace_once(text, '"sim_v01.root"', repr(files['sim']))
                            elif stage == 'trk':
                                text = replace_once(text, '"sim_v01.root"', repr(files['sim']))
                                text = replace_once(text, '"rec_v01.root"', repr(files['trk']))
                                text = replace_once(text, '"Digi_MUON.root"', repr(f'Digi_MUON-{sample}.root'))
                                # The tracker output is the calodigi input.
                                # Preserve simulated calorimeter hits and
                                # primary eBrem-photon provenance through it.
                                text = pass_through(text, 'podioinput',
                                                    SIM_CALO_COLLECTIONS + SIM_BREMS_COLLECTIONS
                                                    if 'calodigi' in stages else ())
                            elif stage == 'calodigi':
                                text = replace_once(text, 'digitizationseed = 12340', f'digitizationseed = {seed}')
                                text = replace_once(text, '"trk.root"', repr(files['trk']))
                                text = replace_once(text, '"calodigi.root"', repr(files['calodigi']))
                                text = replace_once(text, '"Digi_ECAL.root"', repr(f'Digi_ECAL-{sample}.root'))
                                text = replace_once(text, '"Digi_HCAL.root"', repr(f'Digi_HCAL-{sample}.root'))
                                # Keep tracker inputs and G4 provenance for rec and breakpoint.
                                text = pass_through(text, 'podioinput', TRACKER_PASSTHROUGH)
                            else:  # rec
                                text = replace_once(text, '"calodigi.root"', repr(files['calodigi']))
                                text = replace_once(text, '"rec.root"', repr(files['rec']))
                                text = replace_once(text, '"RecAnaTuple_TDR_o1_v01.root"',
                                                    repr(f'RecAnaTuple-{sample}.root'))
                                text = replace_once(text, '"Jets_TDR_o1_v01.root"',
                                                    repr(f'Jets-{sample}.root'))
                                text = pass_through(text, 'inp', TRACKER_PASSTHROUGH)
                                text = rec_output_policy(text)
                        else:
                            env = dict(controls, BP_INPUT=files['rec'], BP_OUTPUT=files['breakpoint'], BP_EVENTS=str(nevt))
                            # Clear worker ambient BP_* so batch nodes cannot silently
                            # change physics or resurrect old selected-event controls.
                            text = ('import os\n'
                                    'for _key in list(os.environ):\n'
                                    '    if _key.startswith("BP_"): del os.environ[_key]\n'
                                    f'os.environ.update({env!r})\n\n' + text)
                        compile(text, str(carddir/f'{stage}.py'), 'exec')
                        cards[stage] = text
                        job['cards'][stage] = str(carddir/f'{stage}.py')
                        job['checksums'][stage] = hashlib.sha256(text.encode()).hexdigest()
                    if 'full_chain' in templates:
                        text = replace_once(templates['full_chain'], 'stage_cards = {}',
                                            'stage_cards = ' + repr(cards))
                        compile(text, str(carddir/'full_chain.py'), 'exec')
                        cards['full_chain'] = text
                        job['cards']['full_chain'] = str(carddir/'full_chain.py')
                        job['checksums']['full_chain'] = hashlib.sha256(text.encode()).hexdigest()
                    jobs.append((carddir, job, cards))
    if not jobs:
        raise ValueError(f'No eligible jobs: skipped {skipped} samples with missing or empty external inputs')
    if len({str(d) for d, _, _ in jobs}) != len(jobs): raise ValueError('Duplicate sample labels')
    # Validate the entire campaign before creating files or submitting any job.
    (output/'outlog').mkdir(parents=True, exist_ok=True)
    for carddir, job, cards in jobs:
        carddir.mkdir(parents=True, exist_ok=False)
        for stage, text in cards.items(): create(Path(job['cards'][stage]), text)
        create(carddir/'job.json', json.dumps(job, indent=2)+'\n')
    print(f'Prepared {len(jobs)} jobs: {",".join(stages)}; output={output}', flush=True)
    print(f'Skipped {skipped} samples with missing or empty external inputs.', flush=True)
    print('Fit steering is frozen from run_breakpoint.py and explicit BP_* overrides.', flush=True)
    print('Interval selection follows the frozen card (Truth by default; Auto not implemented).', flush=True)
    print('Sample naming: ' + (sample_region + '-<seed>' if sample_region else 'legacy particle-pT-theta-seed'), flush=True)
    print('If simulation runs here, its gun energy stays in sim.py.bk and its theta range follows SAMPLE_REGION.', flush=True)
    submit_jobs([(carddir, job) for carddir, job, _ in jobs], dry)


def submit_jobs(jobs, dry):
    group = os.environ.get('SUBMIT_GROUP', 'cms')
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_.-]*', group):
        raise ValueError('SUBMIT_GROUP must be a nonempty group name (e.g. cms or higgs)')
    failures = 0
    for carddir, job in jobs:
        repo = Path(job['repo'])
        output = carddir.parent.parent
        worker = repo/'dump_breakpoint.sh'
        memory = job['memory_mb']
        command = ['hep_sub', str(worker), '-g', group, '-mem', str(memory),
                   '-o', str(output/'outlog'/f'{job["sample"]}.out'),
                   '-e', str(output/'outlog'/f'{job["sample"]}.err'), '-argu', str(carddir/'job.json')]
        if job.get('walltime_flavour', 'default') != 'default':
            command += ['-wt', job['walltime_flavour']]
        print(shlex.join(command), flush=True)
        if not dry:
            result = subprocess.run(command, cwd=repo, capture_output=True, text=True)
            print(result.stdout, end='', flush=True)
            print(result.stderr, end='', file=sys.stderr, flush=True)
            if result.returncode: failures += 1
            else:
                create(carddir/'submitted.json', json.dumps({'command':command, 'stdout':result.stdout,
                                                            'stderr':result.stderr},indent=2)+'\n')
    if failures: raise RuntimeError(f'{failures} submissions failed; manifests retained, inspect before resubmitting')


def submit_prepared(value):
    repo = Path(os.environ['CEPCSW_BREAKPOINT_DIR']).resolve()
    output = directory(repo, value)
    dry = boolean(os.environ['DRY_RUN'])
    sample_region = os.environ.get('SAMPLE_REGION', '').strip()
    if sample_region and sample_region not in ('barrel', 'endcap', 'higgs'):
        raise ValueError('SAMPLE_REGION must be barrel, endcap, higgs, or empty for legacy names')
    if not dry and not shutil.which('hep_sub'): raise ValueError('hep_sub is unavailable')
    jobs = []
    for manifest in sorted((output/'runcards').glob('*/job.json')):
        job = json.loads(manifest.read_text())
        # Historical momentum/theta cards may share this output directory.
        # Select only the campaign naming mode requested by this invocation.
        if job.get('sample_region', '') != sample_region: continue
        if Path(job['repo']) != repo: raise ValueError('Manifest belongs to another worktree')
        if 'breakpoint_ecal_only' in job['files']: raise ValueError('Retired two-file calorimeter manifest; regenerate this campaign')
        if (manifest.parent/'submitted.json').exists(): raise ValueError('Job already submitted: ' + str(manifest))
        if (manifest.parent/'started.json').exists(): raise ValueError('Job already started: ' + str(manifest))
        for path in [Path(job['files'][stage]) for stage in job['stages']]:
            if path.exists(): raise ValueError('Output already exists: ' + str(path))
        for stage, card in job['cards'].items():
            if hashlib.sha256(Path(card).read_bytes()).hexdigest() != job['checksums'][stage]:
                raise ValueError('Frozen card changed: ' + card)
        for suffix in ('out','err'):
            if (output/'outlog'/f'{job["sample"]}.{suffix}').exists():
                raise ValueError('Existing scheduler log: inspect job state before resubmission')
        jobs.append((manifest.parent,job))
    if not jobs: raise ValueError(f'No prepared {sample_region or "legacy"} job manifests under {output}')
    submit_jobs(jobs,dry)


def verify_solver_families(root_file, controls):
    keys = ('event_index', 'input_track_index', 'production_electron_track_selected')
    required = {'kick_solver', 'status', 'rts_pt', 'rts_kick_s_mm', 'free_loss_likelihood_nll2', *keys}
    bases = ('', 'ecal_only_') if controls.get('BP_RUN_BOTH_CALO') == '1' else ('',)
    fsr = fsr_loss_enabled(controls)
    for prefix in bases:
        for family in ('charged_ecal_ordinary_', 'charged_ecal_free_loss_'):
            required.update(prefix + family + field for field in ('result_status', 'rts_ip_parameters'))
        if fsr:
            required.update(prefix + 'charged_ecal_free_loss_fsr_' + field
                            for field in ('status', 'energy', 'electron_p4'))

    primary_rows = None
    canonical = False
    for solver in ('FixedSite', 'ContinuousSimplex', 'Iterated7D'):
        name = 'breakpoint' if solver == 'FixedSite' else 'breakpoint_' + solver
        tree = root_file.Get(name)
        if not tree:
            raise RuntimeError('Missing solver tree: ' + name)
        if primary_rows is None:
            canonical = bool(tree.GetBranch(HB + 'result_status'))
        tree_required = required
        if canonical:
            tree_required = {canonical_name(branch) for branch in required}
            for base in bases:
                tree_required.update(required_hypothesis_fields(base, solver == 'FixedSite', fsr))
        for branch in sorted(tree_required):
            if not tree.GetBranch(branch):
                raise RuntimeError(f'Missing {name}.{branch}')
        tree.SetBranchStatus('*', 0)
        try:
            for branch in (*keys, 'kick_solver'):
                tree.SetBranchStatus(branch, 1)
            rows = []
            for entry in tree:
                if str(entry.kick_solver) != solver:
                    raise RuntimeError(f'Wrong kick_solver in {name}: {entry.kick_solver}')
                rows.append((int(entry.event_index), int(entry.input_track_index),
                             int(entry.production_electron_track_selected)))
        finally:
            tree.SetBranchStatus('*', 1)
        if primary_rows is None:
            if len({(event, track) for event, track, selected in rows}) != len(rows):
                raise RuntimeError('Duplicate event/track in primary breakpoint tree')
            primary_rows = rows
        elif rows != primary_rows:
            raise RuntimeError(f'Event, track or electron selection differs in {name}')
    print(f'Three solver families verified: {len(primary_rows)} aligned track rows', flush=True)


def verify(path, stage, ecal_constraint_input=None, hit_scan=False,
           forbidden_collections=(), family_controls=None):
    import ROOT
    file = ROOT.TFile.Open(str(path))
    if not file or file.IsZombie() or file.TestBit(ROOT.TFile.kRecovered):
        raise RuntimeError('Invalid ROOT output: ' + str(path))
    tree = file.Get('breakpoint' if stage == 'breakpoint' else 'events')
    if not tree or tree.GetEntries() == 0: raise RuntimeError('Empty output tree: ' + str(path))
    present = [name for name in forbidden_collections if tree.GetBranch(name)]
    if present:
        file.Close()
        raise RuntimeError('REC output retained omitted calorimeter collections: ' + ', '.join(present))
    cleanup_ready = True
    if stage == 'calodigi':
        for name in BREAKPOINT_INPUT_COLLECTIONS + (
                'ECALBarrel', 'ECALEndcaps', 'HCALBarrel', 'HCALEndcaps',
                'GsfG4BremsPhotons', 'GsfG4BremsPhotonSteps'):
            if not tree.GetBranch(name): raise RuntimeError('Missing calodigi collection: ' + name)
        print(f'calodigi events={tree.GetEntries()}', flush=True)
    elif stage == 'rec':
        for name in BREAKPOINT_INPUT_COLLECTIONS + (
                'EcalCluster', 'CyberPFO', 'CyberPFOPID',
                'GsfG4BremsPhotons', 'GsfG4BremsPhotonSteps'):
            if not tree.GetBranch(name): raise RuntimeError('Missing rec collection: ' + name)
        if ecal_constraint_input == 'PreReclustering':
            for name in ('CyberPFOPreReclustering', 'EcalClusterPreReclustering',
                         'EcalHitsPreReclustering', 'HcalClusterPreReclustering',
                         'HcalHitsPreReclustering'):
                if not tree.GetBranch(name):
                    raise RuntimeError('Missing pre-reclustering collection: ' + name +
                                       '; install the PFA snapshot exporter and rerun rec')
        print(f'rec events={tree.GetEntries()}', flush=True)
    elif stage == 'breakpoint':
        if hit_scan in ('HitScanAll', 'TruthWithLocationScan'):
            for name in ('location_scan_status','location_scan_point','location_scan_kind',
                         'location_scan_hit','location_scan_setup','location_scan_actual_constraint_mask',
                         'location_scan_fit_status','location_scan_nll2','location_scan_pt',
                         'location_scan_pt_error','location_scan_ip_parameters','location_scan_ip_covariance',
                         'location_scan_ip_reference_point','location_scan_ip_time','location_scan_ip_location',
                         'location_scan_resolved_ecal_sum_applied',
                         'location_scan_truth_status','location_scan_truth_point'):
                if not tree.GetBranch(name):
                    raise RuntimeError(('Missing scan-only branch: ' if hit_scan=='HitScanAll'
                                        else 'Missing location-scan branch: ')+name)
        elif hit_scan:
            raise ValueError('Unsupported location-scan verification mode: ' + repr(hit_scan))
        for name in ('rts_pt','backward_pt','truth_override_rts_pt','truth_override_backward_pt',
                     'truth_override_result_status', 'beam_spot_constraint_enabled',
                     'ordinary_beam_spot_applied', 'free_loss_beam_spot_applied',
                     'free_loss_neutral_ecal_measurement_status', 'free_loss_likelihood_nll2'):
            if not tree.GetBranch(name): raise RuntimeError('Missing flat branch: ' + name)
        for name in ('truth_pt', 'truth_match_status', 'truth_match_purity',
                     'charged_pfo_count', 'charged_ecal_cluster_count',
                     'truth_ecal_entry_status', 'truth_ecal_entry_g4_track_id',
                     'truth_ecal_entry_step_number', 'truth_ecal_entry_x',
                     'truth_ecal_entry_y', 'truth_ecal_entry_z',
                     'truth_ecal_entry_px', 'truth_ecal_entry_py', 'truth_ecal_entry_pz'):
            if not tree.GetBranch(name): raise RuntimeError('Missing matched flat branch: ' + name)
        canonical = bool(tree.GetBranch(HB + 'result_status'))
        for constraint in ('beam_spot', 'charged_ecal', 'neutral_ecal'):
            for method in ('ordinary', 'free_loss'):
                prefix = constraint + '_' + method + '_'
                for suffix in ('rts_pt', 'rts_pt_error', 'rts_calo_pt',
                               'rts_calo_pt_error', 'constraint_status', 'rts_index',
                               'constraint_mask', 'constraint_requested_mask','rts_resolved_ecal_sum_applied'):
                    name = canonical_name(prefix + suffix) if canonical else prefix + suffix
                    if not tree.GetBranch(name):
                        raise RuntimeError('Missing cumulative constraint branch: ' + name)
        if canonical and family_controls is None:
            fsr = bool(tree.GetBranch('bp110_fsr_only_status') or tree.GetBranch('bp110_ebrem_and_fsr_status'))
            for name in required_hypothesis_fields('', True, fsr):
                if not tree.GetBranch(name):
                    raise RuntimeError('Missing BP110 hypothesis branch: ' + name)
        neutral = file.Get('neutral_pfos')
        if not neutral or not all(neutral.GetBranch(name) for name in (
                'neutral_ecal_cluster_energy', 'ebrem_photon_ecal_entry_status',
                'ebrem_photon_last_step_status', 'ebrem_photon_last_step_process_subtype',
                'ebrem_photon_last_step_track_status', 'ebrem_photon_last_step_post_energy')):
            raise RuntimeError('Missing neutral-PFO event tree: ' + str(path))
        good = int(tree.GetEntries('status==1'))
        invalid_truth = int(tree.GetEntries('truth_override_result_status<0'))
        print(f'Flat rows={tree.GetEntries()}, ordinary success={good}, invalid oracle={invalid_truth}', flush=True)
        if family_controls is not None:
            verify_solver_families(file, family_controls)
        if hit_scan=='HitScanAll':
            print(f'Scan-only rows={tree.GetEntries("status==2")}; no online breakpoint selection',flush=True)
        # Job completion/output integrity, not per-track fit success, permits
        # cleanup. Failed ordinary/oracle rows remain tagged in the flat tuple.
    else: print(f'{stage} events={tree.GetEntries()}', flush=True)
    file.Close()
    return cleanup_ready


def file_identity(path):
    stat = path.stat()
    return stat.st_dev, stat.st_ino, stat.st_size, stat.st_mtime_ns


def cleanup_intermediate(job, manifest, stage, produced_identity, cleanup_ready):
    """Delete only this job's unchanged intermediate after its consumer verifies."""
    consumer = {'trk': 'calodigi', 'calodigi': 'rec'}[stage]
    if stage not in job['stages']:
        return {'status':'retained_external'}
    if consumer not in job['stages']:
        return {'status':'retained_no_downstream'}
    if not cleanup_ready:
        print(f'Retaining {stage} output: {consumer} output has not passed verification.', flush=True)
        return {'status':'retained_unverified_output'}
    output_dir = manifest.parent.parent.parent
    expected = output_dir / f'{stage}-{job["sample"]}.root'
    intermediate = Path(job['files'][stage])
    if intermediate != expected or intermediate.is_symlink() or not intermediate.is_file():
        raise RuntimeError('Refusing cleanup of unexpected/nonregular intermediate: ' + str(intermediate))
    if produced_identity is None or file_identity(intermediate) != produced_identity:
        raise RuntimeError('Intermediate changed since production; refusing cleanup: ' + str(intermediate))
    intermediate.unlink()
    print('Removed verified intermediate ' + stage + ' output: ' + str(intermediate), flush=True)
    return {'status':'removed', 'path':str(intermediate)}


def verify_job_output(job, stage):
    ready = verify(Path(job['files'][stage]), stage,
                  job.get('controls', {}).get('BP_ECAL_CONSTRAINT_INPUT'),
                  hit_scan='TruthWithLocationScan' if job.get('controls', {}).get('BP_LOCATION_SCAN_SETUPS')
                  else job.get('controls', {}).get('BP_INTERVAL_SELECTION_MODE')
                  if job.get('controls', {}).get('BP_INTERVAL_SELECTION_MODE') == 'HitScanAll' else False,
                  forbidden_collections=job.get('rec_drop_collections', ()) if stage == 'rec' else (),
                  family_controls=job['controls'] if stage == 'breakpoint' and
                  job.get('controls', {}).get('BP_KICK_SOLVER') == 'ThreeFamilies' else None)
    if stage == 'breakpoint' and job.get('controls',{}).get('BP_RUN_BOTH_CALO') == '1':
        verify_calo_comparison(job)
    return ready


def verify_calo_comparison(job):
    import ROOT
    path=job['files']['breakpoint']
    frame=ROOT.RDataFrame('breakpoint',path)
    required={'run_both_calo','include_hcal_energy'}
    fsr=fsr_loss_enabled(job.get('controls',{}))
    for prefix in ('','ecal_only_'):
        required.update(prefix+'null_110_'+suffix for suffix in ('fit_status','nll2','ip_parameters'))
        for family in ('charged_ecal_ordinary_','charged_ecal_free_loss_',
                       'neutral_ecal_ordinary_','neutral_ecal_free_loss_'):
            required.update(prefix+family+suffix for suffix in ('result_status','rts_ip_parameters','constraint_mask'))
        if fsr:
            for family in ('fsr_only_110_','charged_ecal_free_loss_fsr_','neutral_ecal_free_loss_fsr_'):
                required.update(prefix+family+suffix for suffix in ('status','energy','electron_p4'))
    columns=set(map(str,frame.GetColumnNames()))
    if HB+'result_status' in columns:
        required={canonical_name(name) for name in required}
        for base in ('','ecal_only_'):
            required.update(required_hypothesis_fields(base, True, fsr))
    missing=required-columns
    if missing: raise RuntimeError('Missing same-file calorimeter results: '+', '.join(sorted(missing)))
    flags=frame.AsNumpy(['run_both_calo','include_hcal_energy'])
    if not flags['run_both_calo'].all() or not flags['include_hcal_energy'].all():
        raise RuntimeError('Incorrect same-file calorimeter mode flags')
    selected={int(v) for v in job.get('controls',{}).get('BP_SELECTED','').split(',') if v.strip()}
    expected=[i for i in range(job['nevt']) if not selected or i in selected]
    events=ROOT.RDataFrame('neutral_pfos',path).AsNumpy(['event_index'])['event_index'].tolist()
    if events != expected: raise RuntimeError('Incomplete same-file calorimeter output')
    print(f'Same-file calorimeter results verified: {len(expected)} events, {len(flags["run_both_calo"])} shared track rows',flush=True)


def run(manifest):
    job = json.loads(manifest.read_text())
    if 'breakpoint_ecal_only' in job['files']: raise ValueError('Retired two-file calorimeter manifest; regenerate this campaign')
    repo = Path(job['repo'])
    if Path.cwd().resolve() != repo: raise ValueError('Manifest belongs to a different worktree')
    # dump_breakpoint.sh sources the project's installed runtime via setup.sh.
    runner = shutil.which('gaudirun.py')
    if not runner: raise ValueError('gaudirun.py is unavailable; source project setup.sh first')
    for stage, path in job['cards'].items():
        card = Path(path)
        if hashlib.sha256(card.read_bytes()).hexdigest() != job['checksums'][stage]:
            raise ValueError('Frozen card changed: ' + str(card))
    for path in [Path(job['files'][stage]) for stage in job['stages']]:
        if path.exists(): raise ValueError('Output already exists: ' + str(path))
    # Exclusive marker prevents two workers using the same outputs concurrently.
    create(manifest.parent/'started.json', json.dumps({'pid':os.getpid(), 'host':os.uname().nodename})+'\n')
    produced = {}
    cleanup = {stage: {'status': 'retained_external' if stage not in job['stages']
                       else 'retained_no_downstream'} for stage in ('trk', 'calodigi')}
    if 'full_chain' in job['cards']:
        print('Running in-memory full chain: ' + job['cards']['full_chain'], flush=True)
        subprocess.run([runner, job['cards']['full_chain']], cwd=repo, check=True)
        for stage in ('rec', 'breakpoint'):
            if stage in job['stages'] and not verify_job_output(job, stage):
                raise RuntimeError('Full-chain output verification failed: ' + stage)
        cleanup = {stage: {'status': 'not_written_in_memory'} for stage in ('sim', 'trk', 'calodigi')}
        final_outputs = {stage: job['files'][stage] for stage in ('rec', 'breakpoint') if stage in job['stages']}
        create(manifest.parent/'completed.json', json.dumps({
            'outputs': final_outputs,
            'stages': job['stages'], 'intermediate_cleanup': cleanup}, indent=2)+'\n')
        print('Completed. REC/flat outputs retained; no intermediate files were written.', flush=True)
        return
    for stage in job['stages']:
        print('Running ' + stage + ': ' + job['cards'][stage], flush=True)
        subprocess.run([runner, job['cards'][stage]], cwd=repo, check=True)
        ready = verify_job_output(job, stage)
        if stage in ('trk', 'calodigi'):
            produced[stage] = file_identity(Path(job['files'][stage]))
        if stage == 'calodigi':
            cleanup['trk'] = cleanup_intermediate(job, manifest, 'trk', produced.get('trk'), ready)
        elif stage == 'rec':
            cleanup['calodigi'] = cleanup_intermediate(job, manifest, 'calodigi',
                                                        produced.get('calodigi'), ready)
    create(manifest.parent/'completed.json', json.dumps({'outputs':job['files'], 'stages':job['stages'],
                                                        'intermediate_cleanup':cleanup}, indent=2)+'\n')
    print('Completed. Simulation, rec, and external inputs retained; no GSF workflow was run.', flush=True)


if __name__ == '__main__':
    try:
        if sys.argv[1:] == ['prepare']: prepare()
        elif len(sys.argv) == 3 and sys.argv[1] == 'submit': submit_prepared(sys.argv[2])
        elif len(sys.argv) == 3 and sys.argv[1] == 'run': run(Path(sys.argv[2]).resolve())
        else: raise ValueError('Usage: batch_breakpoint.py prepare | submit OUTPUT_DIR | run JOB.json')
    except Exception as error:
        print('Breakpoint batch error: ' + str(error), file=sys.stderr)
        sys.exit(1)
