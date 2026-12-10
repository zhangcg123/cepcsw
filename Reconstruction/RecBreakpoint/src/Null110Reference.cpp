#include "Null110Reference.h"
#include "BreakpointFitter.h"
#include <cmath>
#include <limits>

namespace breakpoint {

std::optional<FitResult> Null110Reference::run(const BreakpointFitter& fitter,
    const std::vector<edm4hep::TrackerHit>& hits, const FitSettings& observations, double bz) {
  reset();
  status=1;
  actualMask={0}; resolvedEcalSum={0}; measurementDimensions={0};
  fitStatus={-2}; attemptStatus={0}; error={""};
  const double nan=std::numeric_limits<double>::quiet_NaN();
  nll2={nan}; chi2={nan}; logDeterminant={nan}; pt={nan}; ptError={nan};
  if (!observations.beamSpot || !observations.chargedEcalEnergy) {
    error.front()="110 reference requires beam and charged ECAL observations";
    appendIP(nullptr);
    return std::nullopt;
  }
  try {
    auto settings=observations;
    settings.intervals.clear();
    settings.intervalMeanLogLoss.clear();
    settings.captureGaussianModel=true;
    settings.beamSpotFsrLoss=false;
    settings.delayedNeutral=false;
    settings.resolvedEcalSum=settings.chargedEcalEnergyMode==ChargedEnergyMode::ElectronPhoton
        && settings.neutralEcalEnergy.has_value();
    const bool sum=combineResolvedEcalMeasurements(settings,true);
    settings.neutralEcalEnergy.reset();
    settings.resolvedEcalSum=false;
    settings.chargedEcalEnergyMode=ChargedEnergyMode::ElectronOnly;

    auto fit=fitter.fit(hits,settings);
    fit.resolvedEcalSum=sum;
    const auto score=evaluateFitLikelihood(fit);
    if (!std::isfinite(score.nll2) || !std::isfinite(fit.ip.omega) || fit.ip.omega==0)
      throw std::runtime_error("Nonfinite BP110 no-kick fit");
    nll2={score.nll2}; chi2={score.quadratic}; logDeterminant={score.logDeterminant};
    measurementDimensions={score.measurementDimensions};
    pt={std::abs(bz*2.99792458e-4/fit.ip.omega)};
    ptError={transverseMomentumError(fit.ip,bz)};
    appendIP(&fit.ip);
    resolvedEcalSum={sum};
    actualMask={(fit.beamSpot ? 1 : 0) | (fit.chargedEcalStep ? 2 : 0) | (fit.neutralEcal ? 4 : 0)};
    fitStatus={2}; attemptStatus={2};
    return fit;
  } catch (const std::exception& failure) {
    error.front()=failure.what();
    attemptStatus={-2};
    appendIP(nullptr);
    return std::nullopt;
  }
}
} // namespace breakpoint
