#ifndef RECBREAKPOINT_SEVENDIMENSIONALFIT_H
#define RECBREAKPOINT_SEVENDIMENSIONALFIT_H

#include "FreeLossFitter.h"
#include <functional>

namespace breakpoint {
enum class KickSolver { FixedSite, DiscreteScan, ContinuousSimplex, Iterated7D };
KickSolver parseKickSolver(const std::string& value);

struct KickFitResult {
  std::optional<PairedFitResult> fitted;
  TrackLikelihoodResult likelihood;
  double sMm = std::numeric_limits<double>::quiet_NaN(), b = sMm;
  int status = -2, calls = 0, iterations = 0, attempts = 0, converged = 0;
  int minuitStatus = -99;
  std::vector<FreeLossTrial> trials;
  bool locationActive = false;
  std::string error;

  PairedFitResult evaluateTrial(double b, double sMm, FreeLossTrialPhase phase,
      bool backward, const std::function<PairedFitResult()>& fit);
};

// A supplied s fixes the physical location in any method, including truth controls.
// Only the returned conditional trajectory and five-stochastic-coordinate score are published.
KickFitResult fitMaterialKick(const BreakpointFitter& fitter,
    const std::vector<edm4hep::TrackerHit>& hits, const FitSettings& observations,
    const FreeLossSettings& controls, KickSolver solver,
    std::optional<double> fixedSMm = std::nullopt, bool runBackward = false);

// The solver accepts a conditional fit provider so geometry-free regressions can
// exercise exactly the same filtering, optimization and failure paths.
class MaterialKickPath;
using ConditionalKickFit = std::function<PairedFitResult(double, double, bool)>;
KickFitResult solveMaterialKick(const MaterialKickPath& path, const ConditionalKickFit& fit,
    const FreeLossSettings& controls, KickSolver solver, std::optional<double> fixedSMm,
    bool runBackward);
}
#endif
