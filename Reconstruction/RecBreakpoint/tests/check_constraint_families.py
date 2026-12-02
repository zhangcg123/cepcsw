"""Check OFF NaNs, accumulated measurement masks, and unchanged baseline results."""
import argparse
import math
from check_shared_ecal_outputs import rows, equal, canonical_name

KINDS = ("beam_spot", "charged_ecal", "neutral_ecal")
BASE_PREFIXES = ("rts_", "ordinary_likelihood_", "truth_override_", "backward_")


def index(path):
    result = {}
    for row in rows(path):
        key = row["event_index"], row["input_track_index"]
        assert key not in result, key
        result[key] = row
    assert result, "Empty test input"
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tuple")
    parser.add_argument("--enabled", default="", help="Comma-separated beam_spot,charged_ecal,neutral_ecal")
    parser.add_argument("--baseline", help="Same events with all switches OFF")
    parser.add_argument("--compare", help="Same events with equivalent selected stages")
    parser.add_argument("--stages", default="", help="Stages to compare, e.g. beam_spot,charged_ecal")
    args = parser.parse_args()
    enabled = set(filter(None, args.enabled.split(",")))
    assert enabled <= set(KINDS)
    data = index(args.tuple)
    compared = 0
    for key, row in data.items():
        if row.get("production_electron_track_selected") == -1:
            continue
        requested = 0
        previous_ordinary = 0
        for kind in KINDS:
            upstream_ordinary = previous_ordinary
            bit = 1 << KINDS.index(kind)
            if kind in enabled:
                requested |= bit
            for method in ("ordinary", "free_loss"):
                legacy_prefix = f"{kind}_{method}_"
                prefix = canonical_name(legacy_prefix)
                assert not any(k.startswith(prefix + "backward_") for k in row)
                if method == "free_loss":
                    assert not any(k.startswith(prefix + "likelihood_") for k in row), (key, prefix)
                    for suffix in ("status", "nll2", "quadratic", "logdet", "objective_nll2"):
                        assert canonical_name(legacy_prefix + "optimizer_" + suffix) in row, (key, prefix, suffix)
                    if row[prefix + "optimizer_status"] == 2:
                        assert math.isfinite(row[canonical_name(legacy_prefix + "optimizer_nll2")]), (key, prefix)
                        assert math.isclose(row[canonical_name(legacy_prefix + "optimizer_nll2")],
                                            row[prefix + "optimizer_objective_nll2"], abs_tol=1e-8)
                status = row[prefix + "constraint_status"]
                active = kind in enabled and (method == "ordinary" or row[prefix + "optimizer_enabled"])
                if not active:
                    assert status == 0 and row[prefix + "rts_index"] == -1, (key, prefix)
                    assert row[prefix + "constraint_mask"] == 0
                    assert row[prefix + "constraint_requested_mask"] == 0
                    for name in ("pt", "pt_error", "calo_pt", "calo_pt_error"):
                        assert math.isnan(row[prefix + "rts_" + name]), (key, prefix, name)
                    assert row[canonical_name(legacy_prefix + "rts_ip_parameters")] == []
                    assert row[canonical_name(legacy_prefix + "rts_ip_covariance")] == []
                else:
                    assert status in (1, 2, -1), (key, prefix, status)
                    assert row[prefix + "constraint_requested_mask"] == requested
                    expected = requested if method == "free_loss" and status == 2 else upstream_ordinary
                    if method == "ordinary" and status == 2:
                        expected |= bit
                    assert row[prefix + "constraint_mask"] == expected, (key, prefix, expected)
                    if method == "ordinary":
                        previous_ordinary = expected
                    assert row[prefix + "rts_index"] >= 0, (key, prefix)
                    assert math.isfinite(row[prefix + "rts_pt"]), (key, prefix)
                if method == "ordinary" and row[prefix + "likelihood_status"] == 1:
                    expected = (row[prefix + "likelihood_quadratic"]
                                + row[prefix + "likelihood_logdet"]
                                + row[prefix + "likelihood_measurement_dimensions"] * math.log(2*math.pi))
                    assert math.isclose(expected, row[prefix + "likelihood_nll2"], abs_tol=1e-8)
                    base = "ordinary_likelihood_"
                    if row[base + "status"] == 1:
                        added = bin(row[prefix + "constraint_mask"]).count("1")
                        assert row[prefix + "likelihood_measurement_dimensions"] == (
                            row[base + "measurement_dimensions"] + added), (key, prefix, "measurement count")
    for path, prefixes in ((args.baseline, BASE_PREFIXES),
                           (args.compare, tuple(f"{kind}_" for kind in args.stages.split(",") if kind))):
        if not path:
            continue
        assert prefixes, "Specify --stages for --compare"
        if "charged_ecal_" in prefixes:
            prefixes += ("bp110_ebrem_",)
        other = index(path)
        common = data.keys() & other.keys()
        assert common, "No paired events"
        for key in common:
            for field, value in data[key].items():
                if field.startswith(prefixes):
                    assert field in other[key] and equal(value, other[key][field]), (key, field)
                    compared += 1
    print(f"PASS: {len(data)} tracks; OFF/ON contracts; {compared} exact paired field checks")


if __name__ == "__main__":
    main()
