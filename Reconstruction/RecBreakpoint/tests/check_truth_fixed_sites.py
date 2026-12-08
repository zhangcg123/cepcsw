"""Check paired Single and Multiple truth FixedSite BP110 output files."""
import argparse

import numpy as np
import uproot

KEY = ('event_index', 'input_track_index', 'truth_mc_index')
FAMILIES = {
    'bp110_ebrem_only_': 'rts_fitted_log_loss',
    'bp110_ebrem_and_fsr_': 'fitted_log_loss',
}
SHARED = ('bp110_no_ebrem_no_fsr_', 'bp110_fsr_only_')
SCORE_FIELDS = ('score_valid', 'constraint_mask', 'minus2_log_likelihood', 'electron_ip_parameters')
FIELDS = [
    *KEY, 'production_electron_track_selected', 'truth_kick_mode',
    'selected_breakpoint_interval', 'truth_ebrem_breakpoint_status',
    'truth_ebrem_breakpoint_hit', 'truth_ebrem_momentum_loss',
    *(prefix + key for prefix in (*FAMILIES, *SHARED) for key in SCORE_FIELDS),
    *(prefix + key for prefix, fitted_loss in FAMILIES.items()
      for key in ('breakpoint_interval', fitted_loss, 'ebrem_log_loss', 'ebrem_path_length_mm')),
]


def load(file):
    with uproot.open(file, handler=uproot.source.file.MemmapSource) as root:
        rows = root['breakpoint'].arrays(FIELDS)
    return {tuple(row[k] for k in KEY): row
            for row in rows[rows['production_electron_track_selected'] == 1].to_list()}


def check(single_file, multiple_file):
    single, multiple = load(single_file), load(multiple_file)
    assert single.keys() == multiple.keys() and single
    fitted_multiple = dict.fromkeys(FAMILIES, 0)
    ordinary = 0
    for key, newer in multiple.items():
        older = single[key]
        assert newer['truth_kick_mode'] == 'Multiple' and older['truth_kick_mode'] == 'Single'
        grouped = {}
        for status, hit, loss in zip(newer['truth_ebrem_breakpoint_status'],
                                     newer['truth_ebrem_breakpoint_hit'], newer['truth_ebrem_momentum_loss']):
            if status == 1:
                grouped[hit] = grouped.get(hit, 0.) + loss
        sites = sorted(hit for hit, loss in grouped.items() if loss > 0.)
        assert newer['selected_breakpoint_interval'] == sites, key
        largest = [max(sites, key=grouped.__getitem__)] if sites else []
        assert older['selected_breakpoint_interval'] == largest, key
        identical = list(SHARED)
        if len(sites) < 2:
            identical.extend(FAMILIES)
            ordinary += 1
        for prefix in identical:
            for field in SCORE_FIELDS:
                np.testing.assert_array_equal(older[prefix + field], newer[prefix + field],
                                              err_msg=f'{key} {prefix + field}')
        if len(sites) < 2:
            continue
        for prefix, field in FAMILIES.items():
            if not newer[prefix + 'score_valid']:
                continue
            assert newer[prefix + 'constraint_mask'] == 3
            assert newer[prefix + 'breakpoint_interval'] == sites
            losses = np.asarray(newer[prefix + field])
            assert len(losses) == len(sites) and np.all(np.isfinite(losses) & (losses >= 0.))
            np.testing.assert_allclose(losses.sum(), newer[prefix + 'ebrem_log_loss'], atol=1.e-12)
            assert np.isnan(newer[prefix + 'ebrem_path_length_mm'])
            fitted_multiple[prefix] += 1
    return ordinary, fitted_multiple


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', nargs='+', help='Pairwise Single and Multiple output paths')
    args = parser.parse_args()
    assert len(args.files) % 2 == 0
    checked = [check(a, b) for a, b in zip(args.files[::2], args.files[1::2])]
    ordinary = sum(item[0] for item in checked)
    successful = {prefix: sum(result[prefix] for _, result in checked) for prefix in FAMILIES}
    assert ordinary > 0 and all(successful.values())
    print(f'{ordinary} zero/one-site controls agree. Valid multiple-site fits {successful}.')


if __name__ == '__main__':
    main()
