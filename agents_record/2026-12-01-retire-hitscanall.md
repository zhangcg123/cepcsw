# Retiring HitScanAll on breakpoint-7d

`BP_KICK_SOLVER=DiscreteScan` searches for a material kick by profiling the
loss `b` at each eligible reconstructed site. The retired `HitScanAll`
diagnostic called the same fixed-site minimizer with the same conditional
trajectory and normalized likelihood. A comparison requires the same
observations and hypothesis. An old row labelled 110 could inherit an earlier
setup if the ECAL observation failed. A successful ordinary BP110 row with
source setup 110 and actual constraint mask 3 used both beam and ECAL.

The diagnostic also recorded the earlier setups, per-site IP states and
covariances, a null point, and sometimes an extra truth-owned point.
Its run-card mode and `location_scan_*` table were retired. The historical
layout is available at `db4515c:Reconstruction/RecBreakpoint/README.md`.
FixedSite still takes a Truth or Manual interval. H₀ has a dedicated native
5D evaluation, independent of interval selection. Hꜰ remains the separate
zero-material, floating-FSR reference.

## ECAL-only comparison

In event 3 of the first eeHX REC file, the old table and DiscreteScan gave
identical optimized loss and normalized score at all 19 reconstructed sites
of the two selected electrons. Every comparison used a successful ordinary
BP110 fit with both observations.

| Input track | Eligible sites | Winning location | Fitted b | Minimum −2 log L |
| --- | ---: | --- | ---: | ---: |
| 5 | 10 | All ten sites tied at zero loss | 0 | −107.8454185526 |
| 25 | 9 | Hit 8, s = 876.7020 mm | 0.20528478 | −104.1369540307 |

The isolated library built from this change reproduced all retained flat and
native track data checked against the preceding branch revision. The grouped
run on events 3, 11, 16 and 17 compared eight selected electrons across all
three solver trees. Across the four trees, all 2,274 surviving branches
matched, including invalid results and H₀ and Hꜰ.
A separate DiscreteScan run on event 3 reproduced all 1,186 surviving
branches. Both runs lost exactly the 35 `location_scan_*` branches from the
primary track tree. Tests used the ECAL-only measurement and an isolated
build. The production installation was not refreshed.
