#include "FreeLossFitter.h"
#include "MaterialKickPath.h"
#include "SevenDimensionalFit.h"

namespace breakpoint {
FreeLossFitResult FreeLossFitter::fit(const std::vector<edm4hep::TrackerHit>& hits,
    const FitSettings& ordinary, const FreeLossSettings& controls, bool runBackward) const {
  FreeLossFitResult result;
  auto& diagnostic = result.diagnostics;
  diagnostic.solver = controls.kickSolver;
  try {
    const auto solver = parseKickSolver(controls.kickSolver);
    if (ordinary.intervals.size() > 1) {
      diagnostic.status = FreeLossStatus::Unsupported;
      diagnostic.error = "The material hypothesis has one kick";
      return result;
    }
    std::optional<double> fixedS;
    if (solver == KickSolver::FixedSite) {
      if (ordinary.intervals.empty()) {
        diagnostic.status = FreeLossStatus::NoInterval;
        return result;
      }
      fixedS = MaterialKickPath(hits).atHit(ordinary.intervals.front());
    }
    auto settings = ordinary;
    settings.intervalMeanLogLoss.clear();
    settings.chargedEcalEnergy = controls.chargedEcalEnergy;
    settings.chargedEcalEnergyMode = controls.chargedEcalEnergyMode;
    settings.neutralEcalEnergy = controls.neutralEcalEnergy;
    settings.beamSpot = controls.beamSpot;
    auto best = fitMaterialKick(m_fitter, hits, settings, controls, solver, fixedS, runBackward);
    diagnostic.attempts = best.attempts;
    diagnostic.converged = best.converged;
    diagnostic.calls = best.calls;
    diagnostic.iterations = best.iterations;
    diagnostic.trials = std::move(best.trials);
    diagnostic.minuitStatus = best.minuitStatus;
    if (best.status != 2 || !best.fitted) {
      diagnostic.status = FreeLossStatus::Failed;
      diagnostic.error = best.error;
      return result;
    }
    const auto& endpoint = best.fitted->rts;
    if (!std::isfinite(best.b) || !std::isfinite(best.likelihood.nll2) ||
        !std::isfinite(endpoint.ip.omega) || endpoint.ip.omega == 0)
      throw std::runtime_error("Invalid accepted material solution");
    diagnostic.interval = MaterialKickPath(hits).owner(best.sMm);
    diagnostic.b = best.b;
    diagnostic.sMm = best.sMm;
    diagnostic.locationActive = best.locationActive;
    diagnostic.lowerBound = best.b == 0.;
    diagnostic.upperBound = best.b == controls.maxLogLoss;
    diagnostic.likelihood = best.likelihood;
    diagnostic.objectiveNll2 = best.likelihood.nll2;
    diagnostic.neutralEcal = endpoint.neutralEcal;
    if (settings.chargedEcalEnergy) {
      diagnostic.chargedEcalPredictedEnergy = endpoint.chargedEcalPredictedEnergy;
      diagnostic.chargedEcalResidual = endpoint.chargedEcalResidual;
      diagnostic.chargedEcalInnovationVariance = endpoint.chargedEcalInnovationVariance;
      diagnostic.chargedEcalChi2 = endpoint.chargedEcalChi2;
    }
    result.fitted = std::move(best.fitted);
    diagnostic.status = FreeLossStatus::Applied;
  } catch (const std::exception& error) {
    diagnostic.status = FreeLossStatus::Failed;
    diagnostic.error = error.what();
  }
  return result;
}
} // namespace breakpoint
