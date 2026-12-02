# Floating-FSR electron track collections

The primary fit publishes the shared FSR-only BP110 electron in
`BreakpointTracksFsrOnlyRTS`. Each solver can publish a joint eBrem+FSR
electron in `BreakpointTracksChargedEcalFreeLossFsrRTS` for 110 or
`BreakpointTracksNeutralEcalFreeLossFsrRTS` for 111, according to the
final configured stage. Companion names carry their solver suffix.

The matching flat families save a per-event `rts_index`. A missing fit or
a joint row reusing the no-site FSR-only result retains index `-1`. An
accepted fit at zero FSR energy still publishes the electron. The EDM IP
state comes from the fitted electron; the existing flat fields carry the
photon and joint covariance. The secondary calorimeter view remains
flat-only. The direct card writes the flat tree by default.

The ECAL-only ThreeFamilies check used eeHX REC events 3, 11, 16 and 17.
The eight selected electrons gave seven shared FSR-only tracks and 3, 7,
and 7 joint tracks for FixedSite, ContinuousSimplex, and Iterated7D.
Each saved index pointed to the exact IP parameters in its flat row.
All 47 valid BP110 fits reproduced their score and saved physics values
from `fd508b0`.

The ECAL-only FixedSite check found one native 111 joint track in event 3
and an empty upstream 110 joint collection. For the same event with
`BP_FSR_LOSS=0`, all three FSR collections were empty and their index
branches were absent. The C++ FSR-family tuple check and all 85 Python
tests passed.
