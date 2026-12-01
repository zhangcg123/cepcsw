#include "Null110Reference.h"
#include "BreakpointFitter.h"
#include <cmath>
#include <limits>

namespace breakpoint {

std::optional<PairedFitResult> Null110Reference::run(const BreakpointFitter& fitter,
    const std::vector<edm4hep::TrackerHit>& hits, const FitSettings& observations, double bz) {
  reset();
  // Keep the original singleton metadata for readers of the no-kick reference.
  status=pointCount=1;
  point={0}; kind={0}; hit={-1}; system={-1}; layer={-1}; setup={110};
  minuitStatus={-99}; attemptMinuitStatus={-99}; sourceSetup={-1};
  actualMask={0}; resolvedEcalSum={0}; measurementDimensions={0};
  fitStatus={-2}; attemptStatus={0}; error={""};
  const double nan=std::numeric_limits<double>::quiet_NaN();
  nll2={nan}; chi2={nan}; logDeterminant={nan}; pt={nan}; ptError={nan};
  sMm={nan}; priorCenter={nan}; fittedLoss={nan}; fittedVariance={nan};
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

    auto pair=fitter.fit(hits,settings,false);
    auto& fit=pair.rts;
    fit.resolvedEcalSum=sum;
    const auto score=evaluateFitLikelihood(fit);
    fittedLoss={0.}; fittedVariance={0.};
    if (!std::isfinite(score.nll2) || !std::isfinite(fit.ip.omega) || fit.ip.omega==0)
      throw std::runtime_error("Nonfinite location fit");
    nll2={score.nll2}; chi2={score.quadratic}; logDeterminant={score.logDeterminant};
    measurementDimensions={score.measurementDimensions};
    pt={std::abs(bz*2.99792458e-4/fit.ip.omega)};
    ptError={transverseMomentumError(fit.ip,bz)};
    appendIP(&fit.ip);
    resolvedEcalSum={sum};
    actualMask={(fit.beamSpot ? 1 : 0) | (fit.chargedEcalStep ? 2 : 0) | (fit.neutralEcal ? 4 : 0)};
    fitStatus={2}; attemptStatus={2}; sourceSetup={110};
    return pair;
  } catch (const std::exception& failure) {
    error.front()=failure.what();
    attemptStatus={-2};
    appendIP(nullptr);
    return std::nullopt;
  }
}
} // namespace breakpoint
