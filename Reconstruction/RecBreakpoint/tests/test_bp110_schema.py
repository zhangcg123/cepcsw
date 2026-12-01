"""Historical hypotheses are eligible only when their saved evidence permits it."""
import math
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'options'))
from bp110_schema import H0, HF, HB, HBF, canonical_row


class HypothesisSchemaTest(unittest.TestCase):
    def test_no_kick_singleton_and_paired_calorimeter(self):
        for values, mask, status, valid in [([-4.2], [3], [2], True),
                                            ([-4.2], [1], [2], False), ([], [], [], False)]:
            with self.subTest(mask=mask):
                row = canonical_row({'ecal_only_null_110_nll2': values,
                                     'ecal_only_null_110_actual_constraint_mask': mask,
                                     'ecal_only_null_110_fit_status': status,
                                     'ecal_only_null_110_ip_parameters': [0.] * 5})
                prefix = 'ecal_only_' + H0
                self.assertEqual(row[prefix + 'score_valid'], valid)
                self.assertEqual(row[prefix + 'constraint_mask'], mask[0] if mask else 0)
                self.assertEqual(len(row[prefix + 'electron_ip_parameters']), 5)
                score = row[prefix + 'minus2_log_likelihood']
                self.assertTrue(score == -4.2 if values else math.isnan(score))

    def test_material_score_requires_fit_and_same_observations(self):
        prefix = 'charged_ecal_free_loss_'
        fields = {'optimizer_nll2': -12., 'constraint_mask': 3, 'optimizer_status': 2,
                  'constraint_status': 2, 'result_status': 2, 'rts_ip_parameters': list(range(5)),
                  'optimizer_s_mm': 12., 'optimizer_b': 0.}
        for changes, valid in [({}, True), ({'result_status': 1}, False),
                               ({'constraint_mask': 2}, False), ({'optimizer_status': 0}, False)]:
            row = canonical_row({prefix + k: v for k, v in {**fields, **changes}.items()})
            self.assertEqual(row[HB + 'score_valid'], valid)
            self.assertEqual(row[HB + 'electron_ip_parameters'], list(range(5)))
            self.assertEqual(row[HB + 'ebrem_log_loss'], 0)

    def test_floating_fsr_distinguishes_material_search_and_copy(self):
        joint = 'charged_ecal_free_loss_fsr_'
        fsr = {'nll2': -8., 'constraint_mask': 3, 'status': 2, 'energy': 2.,
               'px': 1., 'material_b': 0.}
        for solver, free, site, valid in [('FixedSite', 1, 11., True),
                                           ('FixedSite', 1, math.nan, False),
                                           ('FixedSite', 0, 11., False),
                                           ('ContinuousSimplex', 0, 11., True),
                                           (None, 1, 11., False)]:
            with self.subTest(solver=solver, free=free, site=site):
                raw = {prefix + key: value for prefix in ('fsr_only_110_', joint)
                       for key, value in fsr.items()}
                raw.update({joint + 'kick_s_mm': site, 'free_loss_enabled': free,
                            'kick_solver': solver})
                row = canonical_row(raw)
                self.assertEqual(row[HBF + 'score_valid'], valid)
                self.assertTrue(row[HF + 'score_valid'])
                self.assertNotIn(HF + 'material_b', row)
                self.assertEqual(row[HF + 'fsr_photon_energy_gev'], 2.)
                self.assertEqual(row[HBF + 'fsr_photon_px_gev'], 1.)

    def test_persistent_6d_joint_fit_uses_saved_free_loss_and_interval(self):
        for base in ('', 'ecal_only_'):
            for mode, free, intervals, valid in [
                    ('Persistent6D', True, [3], True), ('Persistent6D', False, [3], False),
                    ('Persistent6D', True, [], False), (None, True, [3], False)]:
                prefix = base + 'charged_ecal_free_loss_fsr_'
                row = canonical_row({prefix + 'status': 2, prefix + 'constraint_mask': 3,
                                     prefix + 'nll2': -2., 'loss_state_mode': mode,
                                     'free_loss_enabled': free, 'selected_breakpoint_interval': intervals})
                self.assertEqual(row[base + HBF + 'score_valid'], valid)
                self.assertNotIn(base + HBF + 'ebrem_path_length_mm', row)

    def test_canonical_validity_is_verbatim(self):
        row = {HBF + 'minus2_log_likelihood': -8., HBF + 'score_valid': False}
        self.assertIs(canonical_row(row), row)
