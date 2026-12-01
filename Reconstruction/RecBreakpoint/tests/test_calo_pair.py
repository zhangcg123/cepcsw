"""Calorimeter comparison steering and solver writer registration."""
import ast,re,unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[3]

class PairTest(unittest.TestCase):
    def test_card_shares_the_calo_comparison_within_each_solver(self):
        import os,types
        from unittest.mock import patch
        path=ROOT/'Reconstruction/RecBreakpoint/options/run_breakpoint.py'
        tree=ast.parse(path.read_text())
        nodes=[n for n in tree.body if isinstance(n,ast.Assign) and any(
            isinstance(t,ast.Attribute) and isinstance(t.value,ast.Name) and
            t.value.id=='fit' and t.attr in ('RunBothCalo','IncludeHcalEnergy') for t in n.targets)]
        self.assertEqual(len(nodes),2)
        for options, expected in (({}, (False, False)),
                                  ({'BP_INCLUDE_HCAL': '1'}, (False, True)),
                                  ({'BP_RUN_BOTH_CALO': '1'}, (True, True))):
            fit=types.SimpleNamespace()
            with patch.dict(os.environ, options, clear=True):
                exec(compile(ast.Module(body=nodes,type_ignores=[]),str(path),'exec'),{'fit':fit,'os':os})
            self.assertEqual((fit.RunBothCalo, fit.IncludeHcalEnergy), expected)
        apps=[n for n in ast.walk(tree) if isinstance(n,ast.Call) and isinstance(n.func,ast.Name) and n.func.id=='ApplicationMgr']
        self.assertEqual(len(apps),1)
        top=next(k.value for k in apps[0].keywords if k.arg=='TopAlg')
        self.assertEqual(ast.unparse(top),'[reader, *fits]')
        grouped = next(n for n in tree.body if isinstance(n, ast.If) and
                       ast.unparse(n.test) == "solver_mode == 'ThreeFamilies'")
        self.assertNotIn('RunBothCalo', ast.unparse(grouped))
        self.assertNotIn('IncludeHcalEnergy', ast.unparse(grouped))

    def test_all_24_writers_have_configurable_names(self):
        base=ROOT/'Reconstruction/RecBreakpoint/src'
        header=(base/'RecBreakpoint.h').read_text();source=(base/'RecBreakpoint.cpp').read_text()
        writers=set(re.findall(r'DataHandle<[^;]+?>\s+(m_\w+)\{[^;]+?Gaudi::DataHandle::Writer',header))
        registered=set(re.findall(r'declareProperty\("Output\w+",\s*(m_\w+)',source))
        self.assertIn('m_constraintOutputs',writers)
        writers.remove('m_constraintOutputs')
        self.assertEqual(len(writers)+6,24)
        self.assertTrue(writers<=registered,(writers-registered))
        self.assertIn('m_constraintOutputs[i]',source)

if __name__=='__main__':unittest.main()
