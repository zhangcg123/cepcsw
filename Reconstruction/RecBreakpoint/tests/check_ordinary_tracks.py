"""Verify a ThreeFamilies ECAL-only flat tuple and its matching test EDM output."""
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
    primary = flat['breakpoint']
    h0 = 'bp110_no_ebrem_no_fsr_'
    ordinary = 'charged_ecal_ordinary_'
    fields = ['event_index', 'input_track_index', 'rts_kick_s_mm', 'fitted_log_loss',
              h0 + 'score_valid', h0 + 'minus2_log_likelihood', h0 + 'electron_ip_parameters',
              h0 + 'electron_ip_covariance', ordinary + 'rts_ip_parameters', ordinary + 'rts_ip_covariance',
              ordinary + 'likelihood_nll2', ordinary + 'breakpoint_interval']
    rows = primary.arrays(fields, cut='production_electron_track_selected == 1').to_list()
    valid = 0
    for row in rows:
        key = (row['event_index'], row['input_track_index'])
        assert math.isnan(row['rts_kick_s_mm']) and row['fitted_log_loss'] == [], key
        assert row[ordinary + 'breakpoint_interval'] == [], key
        if row[h0 + 'score_valid']:
            valid += 1
            for field in ('ip_parameters', 'ip_covariance'):
                assert row[ordinary + 'rts_' + field] == row[h0 + 'electron_' + field], (key, field)
            assert row[ordinary + 'likelihood_nll2'] == row[h0 + 'minus2_log_likelihood'], key
    assert valid > 0, 'Use a grouped sample containing a valid H0 result'

    collections = set(edm['events'].keys(recursive=False))
    for name in ('BreakpointTracksRTS', 'BreakpointTracksBeamSpotRTS', 'BreakpointTracksChargedEcalRTS'):
        assert name in collections, name
    ids = ('event_index', 'input_track_index', 'production_electron_track_selected')
    primary_ids = primary.arrays(ids).to_list()
    check_fsr_tracks(primary, edm['events'], 'bp110_fsr_only_', 'BreakpointTracksFsrOnlyRTS')
    for suffix in ('', '_ContinuousSimplex', '_Iterated7D'):
        tree = flat['breakpoint' + suffix]
        check_fsr_tracks(tree, edm['events'], 'bp110_ebrem_and_fsr_',
                         'BreakpointTracksChargedEcalFreeLossFsrRTS' + suffix)
        check_fsr_tracks(tree, edm['events'], 'neutral_ecal_free_loss_fsr_',
                         'BreakpointTracksNeutralEcalFreeLossFsrRTS' + suffix)
        assert tree.arrays(ids).to_list() == primary_ids, suffix
        fields = set(tree.keys())
        assert 'free_loss_rts_ip_parameters' in fields
        assert 'bp110_ebrem_only_score_valid' in fields and 'bp110_ebrem_and_fsr_score_valid' in fields
        assert 'BreakpointTracksChargedEcalFreeLossRTS' + suffix in collections
        for base in ('BreakpointTracksFreeLossRTS', 'BreakpointTracksBeamSpotFreeLossRTS'):
            collection = base + suffix
            assert not any(edm['events'][f'{collection}/{collection}.type'].array().to_list()), collection
        material = ['free_loss_enabled', 'free_loss_rts_index', 'free_loss_calls',
                    'beam_spot_free_loss_rts_index', 'beam_spot_free_loss_optimizer_calls',
                    'bp110_ebrem_only_optimizer_enabled', 'bp110_ebrem_only_score_valid',
                    'bp110_ebrem_and_fsr_score_valid']
        for row in tree.arrays(material, cut='production_electron_track_selected == 1').to_list():
            assert not row['free_loss_enabled'] and row['free_loss_calls'] == 0, suffix
            assert row['free_loss_rts_index'] == -1, suffix
            assert row['beam_spot_free_loss_rts_index'] == -1, suffix
            assert row['beam_spot_free_loss_optimizer_calls'] == 0, suffix
            if not row['bp110_ebrem_only_optimizer_enabled']:
                assert not row['bp110_ebrem_only_score_valid'] and not row['bp110_ebrem_and_fsr_score_valid']
        if suffix:
            assert not {'rts_index', 'rts_pt', 'rts_ip_parameters', 'fitted_log_loss'} & fields, suffix
            assert not any('ordinary_' in name or name.startswith((h0, 'bp110_fsr_only_'))
                           for name in fields), suffix
            assert not any(name.startswith('BreakpointTracks') and name.endswith(suffix)
                           and 'FreeLoss' not in name for name in collections), suffix
    print(f'{len(rows)} selected tracks, {valid} identical ordinary/H0 endpoints and scores, '
          'two material-only companion trees and EDM families, zero upstream material fits')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('flat')
    parser.add_argument('edm')
    args = parser.parse_args()
    with uproot.open(args.flat, handler=uproot.source.file.MemmapSource) as flat, \
            uproot.open(args.edm, handler=uproot.source.file.MemmapSource) as edm:
        check(flat, edm)
