"""Check matched one- and two-kick ECAL-only ContinuousSimplex tuples."""
import sys

import numpy as np
import uproot


MATERIAL = {'bp110_ebrem_only_': 'rts_fitted_log_loss',
            'bp110_ebrem_and_fsr_': 'fitted_log_loss'}
SHARED = ('bp110_no_ebrem_no_fsr_', 'bp110_fsr_only_')
KEY = ('event_index', 'input_track_index', 'truth_mc_index')


def read(path):
    fields = [*KEY, 'production_electron_track_selected', 'kick_solver', 'continuous_kick_count']
    for prefix, loss_field in MATERIAL.items():
        fields.extend(prefix + field for field in (
            'score_valid', 'minus2_log_likelihood', 'constraint_mask', 'breakpoint_interval',
            'breakpoint_path_length_mm', 'ebrem_path_length_mm', 'ebrem_log_loss', loss_field))
    for prefix in SHARED:
        fields.extend(prefix + field for field in ('score_valid', 'minus2_log_likelihood', 'electron_ip_parameters'))
    with uproot.open(path, handler=uproot.source.file.MemmapSource) as root:
        rows = root['breakpoint'].arrays(fields)
    return {tuple(row[key] for key in KEY): row
            for row in rows[rows['production_electron_track_selected'] == 1].to_list()}


def main():
    assert len(sys.argv) >= 3 and len(sys.argv) % 2 == 1
    nonzero = dict.fromkeys(MATERIAL, 0)
    checked = dict.fromkeys(MATERIAL, 0)
    for single_file, multi_file in zip(sys.argv[1::2], sys.argv[2::2]):
        single, multi = read(single_file), read(multi_file)
        assert single.keys() == multi.keys() and single
        for key, row in multi.items():
            ref = single[key]
            assert ref['kick_solver'] == row['kick_solver'] == 'ContinuousSimplex'
            assert ref['continuous_kick_count'] == 1 and row['continuous_kick_count'] == 2
            for prefix in SHARED:
                for field in ('score_valid', 'minus2_log_likelihood', 'electron_ip_parameters'):
                    np.testing.assert_array_equal(ref[prefix + field], row[prefix + field])
            for prefix, field in MATERIAL.items():
                if not row[prefix + 'score_valid']:
                    continue
                assert row[prefix + 'constraint_mask'] == 3, key
                paths = np.asarray(row[prefix + 'breakpoint_path_length_mm'])
                sites = np.asarray(row[prefix + 'breakpoint_interval'])
                losses = np.asarray(row[prefix + field])
                assert len(paths) == len(sites) == len(losses) == 2, key
                assert np.all(np.isfinite(paths) & (paths > 0.)) and np.all(np.diff(paths) >= 0.), key
                assert np.all(sites >= 0) and np.all(np.diff(sites) >= 0), key
                assert np.all(np.isfinite(losses) & (losses >= 0.)), key
                assert np.isnan(row[prefix + 'ebrem_path_length_mm']), key
                np.testing.assert_allclose(losses.sum(), row[prefix + 'ebrem_log_loss'], atol=1.e-12)
                if ref[prefix + 'score_valid']:
                    assert row[prefix + 'minus2_log_likelihood'] <= ref[prefix + 'minus2_log_likelihood'] + 1.e-6, key
                checked[prefix] += 1
                nonzero[prefix] += int(np.all(losses > 1.e-4) and paths[1] > paths[0])
    assert all(checked.values()) and all(nonzero.values()), (checked, nonzero)
    print(f'Valid two-slot results {checked}. Two distinct nonzero kicks {nonzero}.')


if __name__ == '__main__':
    main()
