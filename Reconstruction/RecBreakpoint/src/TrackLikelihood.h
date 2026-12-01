#ifndef RECBREAKPOINT_TRACKLIKELIHOOD_H
#define RECBREAKPOINT_TRACKLIKELIHOOD_H

#include "GaussianTrackModel.h"

namespace breakpoint {

struct TrackLikelihoodResult {
  double nll2 = 0; // normalized -2 log L; a continuous-density value can be negative
  double quadratic = 0; // supplied complete RTS score or evaluated marginal/innovation quadratic
  double logDeterminant = 0; // log det of the joint measurement covariance S_all
  int measurementDimensions = 0;
  int latentDimensions = 0;
};

// Sequential square-root factorization of the same captured affine measurement
// covariance as the dense QR reference, with bounded workspace per observation.
TrackLikelihoodResult conditionalLikelihood(const GaussianTrackModel& model);

/// Marginalize the Gaussian seed/process variables for the frozen native
/// model. QR computes the normalized full-track likelihood.
TrackLikelihoodResult evaluateTrackLikelihood(const GaussianTrackModel& model);

/// Normalize the complete RTS measurement + process + seed chi2 using the
/// same trial's joint measurement covariance, adding log det S_all and M log(2*pi).
TrackLikelihoodResult evaluateSmoothedTrackLikelihood(
    const GaussianTrackModel& model, double completeSmoothedChi2);

} // namespace breakpoint
#endif
