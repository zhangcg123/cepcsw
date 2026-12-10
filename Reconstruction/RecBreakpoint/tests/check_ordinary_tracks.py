"""Verify a standalone BP110 ECAL-only flat tuple and its matching test EDM output."""
import argparse
import math

import uproot


def check_fsr_tracks(flat_tree, edm_tree, prefix, collection):
    states = f'_{collection}_trackStates'
    begin = edm_tree[f'{collection}/{collection}.trackStates_begin'].array().to_list()
    fields = ('location', 'D0', 'phi', 'omega', 'Z0', 'tanLambda')
    saved = [edm_tree[f'{states}/{states}.{field}'].array().to_list() for field in fields]
    columns = ['event_index', prefix + 'rts_index', prefix + 'electron_ip_parameters']
    validity = prefix + 'score_valid' if prefix.startswith('bp110_') else prefix + 'status'
    used = set()
    for row in flat_tree.arrays([*columns, validity]).to_list():
        event, index, parameters = [row[name] for name in columns]
        valid = row[validity] if prefix.startswith('bp110_') else row[validity] == 2
        assert (index >= 0) == valid, (collection, event, row)
        if valid:
            assert (event, index) not in used, (collection, event, index)
            used.add((event, index))
            location, *edm_parameters = [column[event][begin[event][index]] for column in saved]
            assert location == 1 and edm_parameters == parameters, (collection, event, index)
    assert len(used) == sum(map(len, begin)), collection


def check(flat, edm):
    assert set(flat.keys(cycle=False)) == {'breakpoint', 'neutral_pfos'}
    tree = flat['breakpoint']
    h0 = 'bp110_no_ebrem_no_fsr_'
    ordinary = 'charged_ecal_ordinary_'
    fields = ['event_index', 'input_track_index', 'status', 'kf_pt', 'rts_pt',
              'rts_ip_parameters', 'rts_ip_covariance',
              h0 + 'score_valid', h0 + 'minus2_log_likelihood', h0 + 'electron_ip_parameters',
              h0 + 'electron_ip_covariance', ordinary + 'rts_ip_parameters', ordinary + 'rts_ip_covariance',
              ordinary + 'likelihood_nll2', ordinary + 'breakpoint_interval']
    rows = tree.arrays(fields, cut='production_electron_track_selected == 1').to_list()
    indices = edm['events/BreakpointOutputIndex'].array().to_list()
    valid = tracker_only = 0
    for row in rows:
        key = (row['event_index'], row['input_track_index'])
        event, track = key
        assert (indices[event][track] >= 0) == (row['status'] == 1), key
        if row['status'] == 1:
            tracker_only += 1
            assert math.isfinite(row['rts_pt']) and row['rts_pt'] > 0, key
            assert len(row['rts_ip_parameters']) == 5 and len(row['rts_ip_covariance']) == 21, key
        assert row[ordinary + 'breakpoint_interval'] == [], key
        if row[h0 + 'score_valid']:
            valid += 1
            for field in ('ip_parameters', 'ip_covariance'):
                assert row[ordinary + 'rts_' + field] == row[h0 + 'electron_' + field], (key, field)
            assert row[ordinary + 'likelihood_nll2'] == row[h0 + 'minus2_log_likelihood'], key
    assert valid > 0, 'Use a sample containing a valid H0 result'
    assert any(row['status'] == 1 and math.isfinite(row['kf_pt']) and row['kf_pt'] > 0 for row in rows), \
        'Use a sample with both a tracker-only 000 refit and a Baseline KF momentum'

    collections = set(edm['events'].keys(recursive=False))
    for name in ('BreakpointTracksRTS', 'BreakpointTracksBeamSpotRTS', 'BreakpointTracksChargedEcalRTS'):
        assert name in collections, name
    check_fsr_tracks(tree, edm['events'], 'bp110_fsr_only_', 'BreakpointTracksFsrOnlyRTS')
    check_fsr_tracks(tree, edm['events'], 'bp110_ebrem_and_fsr_',
                     'BreakpointTracksChargedEcalFreeLossFsrRTS')
    check_fsr_tracks(tree, edm['events'], 'neutral_ecal_free_loss_fsr_',
                     'BreakpointTracksNeutralEcalFreeLossFsrRTS')
    fields = set(tree.keys())
    assert 'free_loss_rts_ip_parameters' in fields
    assert 'bp110_ebrem_only_score_valid' in fields and 'bp110_ebrem_and_fsr_score_valid' in fields
    assert 'BreakpointTracksChargedEcalFreeLossRTS' in collections
    for collection in ('BreakpointTracksFreeLossRTS', 'BreakpointTracksBeamSpotFreeLossRTS'):
        assert not any(edm['events'][f'{collection}/{collection}.type'].array().to_list()), collection
    material = ['free_loss_enabled', 'free_loss_rts_index', 'free_loss_calls',
                'beam_spot_free_loss_rts_index', 'beam_spot_free_loss_optimizer_calls',
                'bp110_ebrem_only_optimizer_enabled', 'bp110_ebrem_only_score_valid',
                'bp110_ebrem_and_fsr_score_valid']
    for row in tree.arrays(material, cut='production_electron_track_selected == 1').to_list():
        assert not row['free_loss_enabled'] and row['free_loss_calls'] == 0
        assert row['free_loss_rts_index'] == -1
        assert row['beam_spot_free_loss_rts_index'] == -1
        assert row['beam_spot_free_loss_optimizer_calls'] == 0
        if not row['bp110_ebrem_only_optimizer_enabled']:
            assert not row['bp110_ebrem_only_score_valid'] and not row['bp110_ebrem_and_fsr_score_valid']
    print(f'{len(rows)} selected tracks, {tracker_only} successful 000 refits, '
          f'{valid} identical ordinary/H0 endpoints and scores, '
          'zero upstream material fits')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('flat')
    parser.add_argument('edm')
    args = parser.parse_args()
    with uproot.open(args.flat, handler=uproot.source.file.MemmapSource) as flat, \
            uproot.open(args.edm, handler=uproot.source.file.MemmapSource) as edm:
        check(flat, edm)
