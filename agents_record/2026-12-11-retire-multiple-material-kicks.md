# RecBreakpoint single material kick

The package fits zero or one tracker eBrem kick per electron. FixedSite
with truth selection uses the eligible hit interval with the largest assigned
loss. DiscreteScan, ContinuousSimplex and Iterated7D find one site using
reconstructed hits. Floating FSR remains an independent energy parameter in
the calorimeter observation. All recorded truth emissions remain available.

The stock double-kick fit and an isolated split-seeded double-kick prototype
were compared on 60 additional eeHX electrons with at least two truth eBrem
photons above 1 GeV each. Of 50 tracks with valid ECAL-only BP110 material
and floating-FSR fits, the median absolute pT residual was 3.07% for one kick,
2.98% for the stock two-kick search and 3.12% for split seeding. Each method
put 32 of 44 common two-electron events in the 120–130 GeV recoil window.

The joint optimizer and both multiple-site steering properties were removed.
New flat tuples omit `continuous_kick_count` and `truth_kick_mode`. Legacy
run cards and manifests requesting a single kick remain usable. Requesting
multiple kicks fails configuration. The default installation already predates
the multi-kick implementation.

The before/after comparison used the parent single-kick runtime and the
rebuilt plugin on eeHX REC file 211. ContinuousSimplex and truth FixedSite
ran events 4, 11, 16 and 17 (eight selected electron tracks per solver).
FixedSite also enabled the truth-loss override. Iterated7D ran event 4 and
DiscreteScan ran event 13 (two selected electrons each). All 963 retained
track branches and 127 event branches agreed exactly for these comparisons,
including fit validity, endpoints, likelihood scores and photon truth.
All 16 ECAL-only native checks and 65 batch-planning tests passed.
