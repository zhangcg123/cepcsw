#ifndef RECBREAKPOINT_NULL110REFERENCE_H
#define RECBREAKPOINT_NULL110REFERENCE_H

#include <optional>
#include <string>
#include <vector>

class TTree;
namespace edm4hep { class TrackerHit; class TrackState; }
namespace breakpoint {
class BreakpointFitter;
struct FitSettings;
struct PairedFitResult;
// The no-material, no-FSR BP110 hypothesis. Keep the published vector schema:
// one entry for each attempted track and empty vectors for unprocessed tracks.
struct Null110Reference {
  int status=0, pointCount=0, truthStatus=0, truthHit=-1, truthPoint=-1;
  std::string truthError;
  std::vector<int> point, kind, hit, system, layer, setup, actualMask;
  std::vector<int> resolvedEcalSum;
  std::vector<int> fitStatus, attemptStatus, minuitStatus, attemptMinuitStatus;
  std::vector<int> sourceSetup, measurementDimensions;
  std::vector<double> nll2, chi2, logDeterminant, pt, ptError;
  // Fixed strides per fitted track: 5 helix parameters, 21 EDM covariances, 3 reference coordinates.
  std::vector<double> ipParameters, ipCovariance, ipReferencePoint, ipTime;
  std::vector<int> ipLocation;
  std::vector<double> sMm, priorCenter, fittedLoss, fittedVariance;
  std::vector<std::string> error;

  void reset() { *this=Null110Reference{}; }
  void book(TTree& tree, const std::string& prefix);
  void appendIP(const edm4hep::TrackState* state);
  std::optional<PairedFitResult> run(const BreakpointFitter& fitter,
      const std::vector<edm4hep::TrackerHit>& hits, const FitSettings& observations, double bz);
};
} // namespace breakpoint
#endif
