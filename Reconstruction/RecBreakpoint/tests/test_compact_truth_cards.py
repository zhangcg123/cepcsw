"""Optional truth collections survive frozen cards, including legacy inputs."""
import importlib.util
from pathlib import Path
import sys
import types
import textwrap
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location(
    'batch', Path(__file__).resolve().parents[1]/'options/batch_breakpoint.py')
batch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(batch)


class CompactTruthCardsTest(unittest.TestCase):
    def test_maintained_tracker_and_gsf_cards(self):
        repo=Path(__file__).resolve().parents[3]
        for name in ('DumpGsfTrks/trk.py.bk','DumpGsfTrks/gsf.py.bk'):
            text=(repo/name).read_text().split('# Companion truth is absent in legacy full-step files.\n')[1]
            text=text.split('_truth_input.Close()')[0]+'_truth_input.Close()'
            text=textwrap.dedent(text)
            expected=list(batch.OPTIONAL_COMPACT_TRUTH) if name.endswith('trk.py.bk') else ['GsfG4MaterialStepSpans']
            for present in ((),batch.OPTIONAL_COMPACT_TRUTH):
                branches=[types.SimpleNamespace(GetName=lambda name=n: name) for n in present]
                tree=types.SimpleNamespace(GetListOfBranches=lambda: branches)
                file=types.SimpleNamespace(IsZombie=lambda:False,Get=lambda _:tree,Close=lambda:None)
                root=types.SimpleNamespace(TFile=types.SimpleNamespace(Open=lambda *_:file))
                reader=types.SimpleNamespace(collections=[])
                context={'podioinput':reader,'input_file':'input.root','inputfilename':'input.root',
                         'dsvc':types.SimpleNamespace(input='input.root')}
                with patch.dict(sys.modules,ROOT=root):exec(text,context)
                self.assertEqual(reader.collections,expected if present else [])

    def test_floating_kick_reader_accepts_rec_without_simulation_truth(self):
        import ast
        repo = Path(__file__).resolve().parents[3]
        card = ast.parse((repo/'Reconstruction/RecBreakpoint/options/run_breakpoint.py').read_text())
        block = next(node for node in card.body if isinstance(node, ast.If)
                     and 'solver_mode !=' in ast.unparse(node.test)
                     and '_in_memory_chain' in ast.unparse(node.test))
        inputs = ['CompleteTracks', 'GsfG4MaterialSteps', 'GsfG4BremsPhotons', 'MCParticle']
        for solver in ('DiscreteScan', 'ContinuousSimplex', 'Iterated7D'):
            for truth in (set(), {'GsfG4MaterialSteps'}):
                with self.subTest(solver=solver, truth=truth):
                    reader = types.SimpleNamespace(collections=inputs.copy())
                    context = {'reader': reader, 'solver_mode': solver,
                               '_input_branches': {'CompleteTracks'} | truth}
                    exec(compile(ast.Module(body=[block], type_ignores=[]), '<card>', 'exec'), context)
                    self.assertEqual(set(reader.collections), {'CompleteTracks'} | truth)

    def test_c0_calibration_only_reads_available_digitized_banks(self):
        import ast
        card = ast.parse((Path(__file__).resolve().parents[1]/'options/run_breakpoint.py').read_text())
        block = next(node for node in ast.walk(card) if isinstance(node, ast.If)
                     and 'fit.C0Calibration' in ast.unparse(node.test))
        code = compile(ast.Module(body=[block], type_ignores=[]), '<card>', 'exec')
        banks = ['ECALBarrel', 'ECALEndcaps']
        for enabled, present, in_memory in ((False, banks, False), (True, [], False),
                                            (True, banks[:1], False), (True, banks, False),
                                            (True, [], True)):
            reader = types.SimpleNamespace(collections=[])
            fit = types.SimpleNamespace(C0Calibration=enabled, ChargedEcalMeasurement=True,
                                        IncludeHcalEnergy=False, NeutralEcalMeasurement=False,
                                        CaloEnergyMode="ElectronPhoton")
            ctx = dict(reader=reader, fit=fit, _in_memory_chain=in_memory)
            if not in_memory:
                ctx['_input_branches'] = set(present)
            exec(code, ctx)
            self.assertEqual(reader.collections, banks if in_memory else present if enabled else [])

    def test_optional_collections_for_each_reader(self):
        for reader in ('podioinput', 'inp'):
            for present in ((), batch.OPTIONAL_COMPACT_TRUTH):
                with self.subTest(reader=reader, present=present):
                    anchor = ('# ApplicationMgr\n' if reader == 'podioinput'
                              else 'from Configurables import ApplicationMgr\n')
                    text = batch.pass_through(anchor, reader, ())
                    # Execute only the inserted block, independently of Gaudi.
                    text = text.removesuffix(anchor)
                    branches = [types.SimpleNamespace(GetName=lambda name=n: name) for n in present]
                    tree = types.SimpleNamespace(GetListOfBranches=lambda: branches)
                    file = types.SimpleNamespace(IsZombie=lambda: False,
                                                 Get=lambda _: tree, Close=lambda: None)
                    root = types.SimpleNamespace(TFile=types.SimpleNamespace(Open=lambda _: file))
                    value = types.SimpleNamespace(collections=['CompleteTracks'])
                    context = {reader: value, 'k4DataSvc': lambda _: types.SimpleNamespace(input='input.root')}
                    with patch.dict(sys.modules, ROOT=root):
                        exec(text, context)
                    self.assertEqual(value.collections, ['CompleteTracks']+list(present))


if __name__ == '__main__':
    unittest.main()
