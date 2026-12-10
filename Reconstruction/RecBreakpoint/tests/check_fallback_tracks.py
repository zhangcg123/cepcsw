"""Check status-3 tracks in a BP flat tuple against CompleteTracks in the matching EDM output.

The EDM output must keep CompleteTracks and Breakpoint* for the same event sequence.
"""
import argparse

import numpy as np
import uproot


COLLECTIONS = {
    'free_loss': 'BreakpointTracksFreeLossRTS',
    'beam_spot_ordinary': 'BreakpointTracksBeamSpotRTS',
    'beam_spot_free_loss': 'BreakpointTracksBeamSpotFreeLossRTS',
    'charged_ecal_ordinary': 'BreakpointTracksChargedEcalRTS',
    'bp110_ebrem_only': 'BreakpointTracksChargedEcalFreeLossRTS',
    'neutral_ecal_ordinary': 'BreakpointTracksNeutralEcalRTS',
    'neutral_ecal_free_loss': 'BreakpointTracksNeutralEcalFreeLossRTS',
}


def track_contents(events, collection, event, index):
    """Resolve the PODIO offsets so two tracks in different collections can be compared."""
    assert index >= 0, (event, collection, index)
    entry = dict(entry_start=event, entry_stop=event + 1)
    data = events[collection].arrays(**entry)
    fields = {name.removeprefix(collection + '.'): data[name][0, index].item()
              for name in data.fields}
    contents = {}
    for field, value in fields.items():
        if field.endswith('_end'):
            continue
        if not field.endswith('_begin'):
            contents[field] = value
            continue
        relation = field.removesuffix('_begin')
        end = fields[relation + '_end']
        branch_name = f'_{collection}_{relation}'
        branch = events[branch_name]
        contents[relation] = {}
        for child in branch.keys() or [None]:
            leaf = branch[child] if child else branch
            values = leaf.array(**entry)[0]
            assert 0 <= value <= end <= len(values), (event, collection, index, relation)
            key = child.removeprefix(branch_name + '.') if child else relation
            contents[relation][key] = values[value:end].to_list()
    return contents


def check(flat, edm):
    tree = flat['breakpoint']
    checked = 0
    for prefix, collection in COLLECTIONS.items():
        index_field = prefix + '_rts_index'
        rows = tree.arrays(['event_index', 'input_track_index', index_field],
                           cut=prefix + '_result_status == 3')
        for row in rows.to_list():
            event, source, output = row['event_index'], row['input_track_index'], row[index_field]
            expected = track_contents(edm['events'], 'CompleteTracks', event, source)
            actual = track_contents(edm['events'], collection, event, output)
            np.testing.assert_equal(actual, expected, err_msg=f'event {event}, track {source}, {collection}[{output}]')
            checked += 1
    assert checked, 'Use an event with at least one Baseline KF fallback'
    print(f'{checked} published fallback tracks match CompleteTracks')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('flat')
    parser.add_argument('edm')
    args = parser.parse_args()
    with uproot.open(args.flat, handler=uproot.source.file.MemmapSource) as flat, \
            uproot.open(args.edm, handler=uproot.source.file.MemmapSource) as edm:
        check(flat, edm)
