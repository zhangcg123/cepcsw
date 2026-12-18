#ifndef RECBREAKPOINT_ECALDEPTHCALIBRATION_H
#define RECBREAKPOINT_ECALDEPTHCALIBRATION_H

#include "ChargedEnergyCandidate.h"
#include "edm4hep/CalorimeterHitCollection.h"
#include <limits>

namespace breakpoint {

/// Additional response correction to one pre-reclustering charged cluster.
/// The digitized bars supply shower depth, never an extra energy deposit.
struct EcalDepthCalibration {
  enum Status {
    Inactive = 0, Barrel = 1, Endcap = 2,
    NotSingle = -1, NoEmptyWindow = -2, OutsideAcceptance = -3,
    MissingProfile = -4, OutsideRatio = -5
  };
  int status = Inactive;
  double patchRatio = std::numeric_limits<double>::quiet_NaN();
  double lastPairFraction = std::numeric_limits<double>::quiet_NaN();
  double response = 1.;
};

EcalDepthCalibration ecalDepthCalibration(
    const ChargedEnergyCandidate& charged, bool emptyNeutralWindow,
    const edm4hep::CalorimeterHitCollection* barrel,
    const edm4hep::CalorimeterHitCollection* endcaps);

} // namespace breakpoint
#endif
