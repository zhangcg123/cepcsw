# Default breakpoint-7d installation and eeHX pilot

The earlier default installation was replaced with the RecBreakpoint
package from `breakpoint-7d` at `d40799b`. The focused configured build
and package install ran from the workspace root.

```bash
source setup.sh
cmake --build build.105.0.0.x86_64-el9-gcc11-opt --target RecBreakpoint -j4
cmake -P build.105.0.0.x86_64-el9-gcc11-opt/Reconstruction/RecBreakpoint/cmake_install.cmake
```

The runtime check resolved both the Gaudi configuration and
`libRecBreakpoint.so` under `InstallArea/x86_64-el9-gcc11-opt`.
The installed library SHA-256 is
`11318b76643c8c9bdbf8ca7a49f3763b67252a873b51814b8b5e2ed756a2b79d`.
The installed configuration exposes the new calorimeter controls and
floating-FSR EDM writers.

A separate ECAL-only smoke run used the installed runtime and REC event 3
from input 1. It selected two electrons. The readback matched their
ordinary BP110 and H₀ parameters, covariance, and likelihood, checked
the floating-FSR EDM indices, and verified zero upstream material calls.

The unsubmitted `higgs_eeHX_BP7D_PILOT_3jobs_20evt_20261202` campaign has
three 20-event REC-only jobs using inputs 1 through 3 of the eeHX
ECAL-truth REC campaign. It requests 4000 MB per job and uses the scheduler
default walltime. The cards freeze ThreeFamilies, ECAL-only,
PreReclustering, ElectronPhoton, floating FSR, and the production-electron
selector. The separate truth-loss override is disabled. FixedSite still uses
its truth interval. The manifests and card checksums were checked.
`dump_breakpoint.sh` sources this workspace's `setup.sh`.

Submit the prepared manifests from the workspace root with

```bash
SAMPLE_REGION=higgs DRY_RUN=0 bash ./subbreakpointjobs.sh submit \
  higgs_eeHX_BP7D_PILOT_3jobs_20evt_20261202
```
