"""Configurable names for solver output collections."""
import re
import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[3]

class PairTest(unittest.TestCase):
    def test_all_18_writers_have_configurable_names(self):
        base=ROOT/'Reconstruction/RecBreakpoint/src'
        header=(base/'RecBreakpoint.h').read_text();source=(base/'RecBreakpoint.cpp').read_text()
        writers=set(re.findall(r'DataHandle<[^;]+?>\s+(m_\w+)\{[^;]+?Gaudi::DataHandle::Writer',header))
        registered=set(re.findall(r'declareProperty\("Output\w+",\s*(m_\w+)',source))
        self.assertIn('m_constraintOutputs',writers)
        writers.remove('m_constraintOutputs')
        self.assertEqual(len(writers)+6,18)
        self.assertTrue(writers<=registered,(writers-registered))
        self.assertIn('m_constraintOutputs[i]',source)

if __name__=='__main__':unittest.main()
