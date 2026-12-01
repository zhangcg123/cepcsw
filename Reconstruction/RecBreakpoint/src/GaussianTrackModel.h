#ifndef RECBREAKPOINT_GAUSSIANTRACKMODEL_H
#define RECBREAKPOINT_GAUSSIANTRACKMODEL_H

#include "TMatrixD.h"
#include <vector>

namespace breakpoint {

/// Native hit projection frozen at the forward prediction, not at the truth.
struct GaussianHitModel {
  TMatrixD derivative; // H: measurement derivative at the predicted state
  TMatrixD noise;      // V: native measurement covariance
  TMatrixD residual;   // measured hit - h(native predicted state)
};

/// Transition for deviations from the native forward prediction at each hit:
/// delta_i = F * (delta_(i-1) + sourceShift) + w, with w ~ N(0,Q).
struct GaussianTransitionModel {
  TMatrixD transport; // F along the trajectory at the supplied material kick
  TMatrixD noise;     // native process covariance Q, possibly singular
  TMatrixD sourceShift; // native predicted_(i-1) - native updated_(i-1)
};

/// Affine model conditional on the trial loss and location.
/// The initial deviation about the seed has mean zero.
struct GaussianTrackModel {
  TMatrixD seedCovariance;
  std::vector<GaussianHitModel> hits;
  std::vector<GaussianTransitionModel> transitions; // receiving hits 1..N-1
};

} // namespace breakpoint
#endif
