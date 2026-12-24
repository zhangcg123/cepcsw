#ifndef RECBREAKPOINT_ECALC0CALIBRATION_H
#define RECBREAKPOINT_ECALC0CALIBRATION_H

#include "ChargedEnergyCandidate.h"
#include "NeutralLossCandidate.h"
#include "edm4hep/CalorimeterHitCollection.h"
#include <array>
#include <limits>

namespace breakpoint {

/// One energy and one error for the whole shower. The charged and neutral
/// cluster collections remain unchanged and are still available for diagnostics.
struct EcalC0 {
  enum Status {
    Inactive = 0,
    Applied = 1,
    NoObservation = -1,
    MissingBanks = -2,
    InvalidReadout = -3,
    MissingDirection = -4,
    InsufficientLight = -5
  };
  static constexpr double missing = std::numeric_limits<double>::quiet_NaN();
  int status = Inactive, group = -1;
  double assigned = missing, local = missing, earlyHcal = missing;
  double mixedWeight = missing;
  double energy = missing, nominalSigma = missing, sigma = missing;
  std::array<double, 9> inputs{}; // x5 and x7 stay zero. x8 is endcap-only and x9 is barrel-only.
};

struct C0Shower {
  edm4hep::Track track;
  const ChargedEnergyCandidate& charged;
  const NeutralLossCandidate& neutral;
  EcalC0& result;
};

/// Assign each digitized crystal once among the tracks being refitted.
/// No fitted BP parameters, likelihoods or truth inputs enter the correction.
void calibrateEcalC0(const std::vector<C0Shower>& showers, const edm4hep::CalorimeterHitCollection* barrel,
                     const edm4hep::CalorimeterHitCollection* endcap,
                     const edm4hep::ReconstructedParticleCollection& pfos,
                     const edm4hep::ClusterCollection& ecal, const edm4hep::ClusterCollection* hcal);

} // namespace breakpoint
#endif
