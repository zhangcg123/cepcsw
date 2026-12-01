"""Names and track-row access for canonical and historical BP110 flat files."""

import math

H0 = 'bp110_no_ebrem_no_fsr_'
HF = 'bp110_fsr_only_'
HB = 'bp110_ebrem_only_'
HBF = 'bp110_ebrem_and_fsr_'
FSR_FIELDS = {
    'nll2': 'minus2_log_likelihood', 'energy': 'fsr_photon_energy_gev',
    'energy_variance': 'fsr_photon_energy_variance_gev2',
    **{axis: 'fsr_photon_' + axis + '_gev' for axis in ('px', 'py', 'pz')},
}
# Match the joint family before its shorter material-only prefix.
FAMILIES = (
    ('charged_ecal_free_loss_fsr_', HBF, {
        **FSR_FIELDS, 'kick_s_mm': 'ebrem_path_length_mm', 'material_b': 'ebrem_log_loss'}),
    ('charged_ecal_free_loss_', HB, {
        'optimizer_nll2': 'minus2_log_likelihood', 'optimizer_b': 'ebrem_log_loss',
        'optimizer_s_mm': 'ebrem_path_length_mm', 'rts_ip_parameters': 'electron_ip_parameters',
        'rts_ip_covariance': 'electron_ip_covariance'}),
    ('fsr_only_110_', HF, {**FSR_FIELDS, 'kick_s_mm': None, 'material_b': None}),
    ('null_110_', H0, {
        'nll2': 'minus2_log_likelihood', 'actual_constraint_mask': 'constraint_mask',
        'ip_parameters': 'electron_ip_parameters', 'ip_covariance': 'electron_ip_covariance'}),
)


def canonical_name(name):
    """Translate a legacy field; return None for retired inactive FSR-only kick fields."""
    base = 'ecal_only_' if name.startswith('ecal_only_') else ''
    branch = name[len(base):]
    for old, new, renames in FAMILIES:
        if branch.startswith(old):
            suffix = branch[len(old):]
            suffix = renames.get(suffix, suffix)
            return base + new + suffix if suffix is not None else None
    return name


def required_hypothesis_fields(base, shared, fsr):
    """Core fields physically published in this tree and calorimeter view."""
    families = [HB]
    if shared:
        families.append(H0)
    if fsr:
        families.append(HBF)
        if shared:
            families.append(HF)
    for family in families:
        fields = ['minus2_log_likelihood', 'score_valid', 'electron_ip_parameters', 'constraint_mask']
        if family in (HB, HBF):
            fields.extend(('ebrem_log_loss', 'ebrem_path_length_mm'))
        if family in (HF, HBF):
            fields.extend(('fsr_photon_energy_gev', 'fsr_photon_energy_variance_gev2',
                           'fsr_photon_px_gev', 'fsr_photon_py_gev', 'fsr_photon_pz_gev',
                           'electron_p4', 'joint_ip_energy_covariance', 'joint_p4_covariance'))
        else:
            fields.append('electron_ip_covariance')
        for field in fields:
            yield base + family + field


def _legacy_joint_material_search(row, prefix):
    free = row.get('free_loss_enabled') == 1
    if row.get('loss_state_mode') == 'Persistent6D':
        # The archived fitter optimized here exactly when free loss was enabled
        # and its (single) selected interval existed. It never saved b or s for HβF.
        intervals = row.get('selected_breakpoint_interval', ())
        return free and len(intervals) == 1
    solver = row.get('kick_solver')
    searched = (solver in ('DiscreteScan', 'ContinuousSimplex', 'Iterated7D')
                or (solver == 'FixedSite' and free))
    site = row.get(prefix + 'ebrem_path_length_mm')
    return searched and site is not None and math.isfinite(site)


def canonical_row(row):
    """Read one track dict (e.g. uproot's tree.arrays().to_list()) in canonical names.

    Supply a complete row to infer validity for legacy outputs. Missing evidence
    of a fitted material kick leaves a legacy score ineligible. Values and
    score_valid written in the canonical schema are returned verbatim.
    """
    if any(k.startswith(('bp110_', 'ecal_only_bp110_')) for k in row):
        return row
    out = {}
    for old, value in row.items():
        field = canonical_name(old)
        if field is None:
            continue
        if old.endswith(('null_110_nll2', 'null_110_actual_constraint_mask')):
            missing = float('nan') if old.endswith('nll2') else 0
            value = value[0] if len(value) == 1 else missing
        out[field] = value

    for base in ('', 'ecal_only_'):
        for family in (H0, HF, HB, HBF):
            prefix = base + family
            score_key = prefix + 'minus2_log_likelihood'
            if score_key not in out:
                continue
            def get(field):
                return out.get(prefix + field)
            if family == H0:
                fitted = get('fit_status') == [2]
            elif family == HB:
                fitted = (get('optimizer_status') == 2
                          and get('constraint_status') == 2 and get('result_status') == 2)
            else:
                fitted = get('status') == 2
                if family == HBF:
                    fitted = fitted and _legacy_joint_material_search(out, prefix)
            out[prefix + 'score_valid'] = bool(
                fitted and get('constraint_mask') == 3 and math.isfinite(out[score_key]))
    return out
