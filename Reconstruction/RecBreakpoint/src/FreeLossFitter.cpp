#include "FreeLossFitter.h"
#include "MaterialKickPath.h"
#include "SevenDimensionalFit.h"
#include "Math/Functor.h"
#include "Minuit2/Minuit2Minimizer.h"
#include <algorithm>
#include <numeric>

namespace breakpoint {
namespace {
KickFitResult fitMultipleKicks(const BreakpointFitter& fitter,
    const std::vector<edm4hep::TrackerHit>& hits, FitSettings settings,
    const FreeLossSettings& controls, bool moving, bool runBackward) {
  KickFitResult result;
  const auto sites=settings.intervals;
  const auto size=moving ? controls.continuousKickCount : sites.size();
  const auto range=moving ? MaterialKickPath(hits).searchRange() : MaterialSearchRange{};
  const auto dimensions=moving ? 2*size : size;
  for (int site : sites) settings.intervalMeanLogLoss.emplace(site,0.);
  auto evaluate=[&](const double* values, FreeLossTrialPhase phase,bool backward) {
    FreeLossTrial trial;
    trial.b=std::accumulate(values,values+size,0.);
    trial.phase=phase;
    ++result.calls;
    try {
      if (moving) {
        settings.conditionalKicks.clear();
        for (std::size_t i=0;i<size;++i)
          settings.conditionalKicks.push_back({range.at(values[size+i]),values[i]});
        std::stable_sort(settings.conditionalKicks.begin(),settings.conditionalKicks.end(),
                         [](const auto& a,const auto& b) {return a.sMm<b.sMm;});
      } else {
        for (std::size_t i=0;i<size;++i) settings.intervalMeanLogLoss.at(sites[i])=values[i];
      }
      auto refit=fitter.fit(hits,settings,backward);
      if (!std::isfinite(refit.rts.ip.omega) || refit.rts.ip.omega==0 ||
          (backward && (!refit.backward || !std::isfinite(refit.backward->ip.omega) ||
                        refit.backward->ip.omega==0)))
        throw std::runtime_error("Invalid conditional multiple-kick endpoint");
      trial.likelihood=evaluateFitLikelihood(refit.rts);
      trial.objectiveNll2=trial.likelihood.nll2;
      if (!std::isfinite(trial.objectiveNll2)) throw std::runtime_error("Nonfinite multiple-kick likelihood");
      trial.valid=true;
      if (refit.rts.chargedEcalStep) {
        trial.chargedEcalPredictedEnergy=refit.rts.chargedEcalPredictedEnergy;
        trial.chargedEcalResidual=refit.rts.chargedEcalResidual;
        trial.chargedEcalInnovationVariance=refit.rts.chargedEcalInnovationVariance;
        trial.chargedEcalChi2=refit.rts.chargedEcalChi2;
      }
      result.trials.push_back(std::move(trial));
      return refit;
    } catch (const std::exception& e) {
      trial.error=e.what();
      trial.likelihood.nll2=trial.objectiveNll2=std::numeric_limits<double>::quiet_NaN();
      result.trials.push_back(std::move(trial));
      throw;
    }
  };
  std::vector<double> best;
  double bestScore=std::numeric_limits<double>::infinity();
  // The same native conditional trajectory scores every loss vector. Use a
  // simplex because a profiled FSR energy can move onto or off its zero bound.
  ROOT::Math::Functor objective([&](const double* values) {
    try {
      evaluate(values,FreeLossTrialPhase::Minimize,false);
      return result.trials.back().objectiveNll2;
    } catch (const std::exception&) {
      return 1.e30;
    }
  },dimensions);
  auto minimize=[&](const std::vector<double>& start) {
    ++result.attempts;
    ROOT::Minuit2::Minuit2Minimizer optimizer(ROOT::Minuit2::kSimplex);
    optimizer.SetFunction(objective);
    optimizer.SetMaxFunctionCalls(controls.maxCallsPerStart);
    optimizer.SetTolerance(controls.tolerance);
    optimizer.SetPrintLevel(-1);
    for (std::size_t i=0;i<size;++i)
      optimizer.SetLimitedVariable(i,"b"+std::to_string(i),start[i],.05*controls.maxLogLoss,0.,controls.maxLogLoss);
    if (moving)
      for (std::size_t i=0;i<size;++i)
        optimizer.SetLimitedVariable(size+i,"u"+std::to_string(i),start[size+i],.04,0.,1.);
    if (!optimizer.Minimize() || !std::isfinite(optimizer.MinValue()) || optimizer.MinValue()>=1.e30)
      return;
    ++result.converged;
    if (optimizer.MinValue()<bestScore) {
      bestScore=optimizer.MinValue();
      best.assign(optimizer.X(),optimizer.X()+dimensions);
      result.minuitStatus=optimizer.Status();
    }
  };
  if (moving) {
    // The one-kick solution is a feasible boundary of the larger model.
    auto single=fitMaterialKick(fitter,hits,settings,controls,KickSolver::ContinuousSimplex,std::nullopt,false);
    result.calls=single.calls;
    result.trials=std::move(single.trials);
    if (single.fitted) {
      std::vector<double> start(dimensions,0.);
      const double anchor=(single.sMm-range.lower)/(range.upper-range.lower);
      start[0]=single.b;
      start[size]=std::clamp(anchor,0.,1.);
      for (std::size_t i=1;i<size;++i) start[size+i]=double(i)/size;
      const double score=objective(start.data());
      if (score<1.e30) {best=start;bestScore=score;}
      for (std::size_t i=1;i<size;++i) start[i]=.025*controls.maxLogLoss;
      minimize(start);
    }
  }
  for (double totalStart : {.01,.15,.6}) {
    std::vector<double> start(dimensions,controls.maxLogLoss*totalStart/size);
    if (moving)
      for (std::size_t i=0;i<size;++i)
        start[size+i]=totalStart*.45+(.95-totalStart)*double(i+1)/(size+1);
    minimize(start);
  }
  if (best.empty()) {
    result.error="No accepted multiple-kick material fit";
    return result;
  }
  result.fitted=evaluate(best.data(),FreeLossTrialPhase::Repeat,runBackward);
  result.likelihood=result.trials.back().likelihood;
  if (std::abs(result.likelihood.nll2-bestScore)>1.e-7)
    throw std::runtime_error("Multiple-kick minimum did not reproduce");
  result.b=result.trials.back().b;
  result.locationActive=result.b>0.;
  result.status=2;
  return result;
}
} // namespace

FreeLossFitResult FreeLossFitter::fit(const std::vector<edm4hep::TrackerHit>& hits,
    const FitSettings& ordinary, const FreeLossSettings& controls, bool runBackward) const {
  FreeLossFitResult result;
  auto& diagnostic = result.diagnostics;
  diagnostic.solver = controls.kickSolver;
  try {
    const auto solver = parseKickSolver(controls.kickSolver);
    const bool moving=solver==KickSolver::ContinuousSimplex && controls.continuousKickCount>1;
    const bool multiple=moving || ordinary.intervals.size()>1;
    if (ordinary.intervals.size()>1 && solver!=KickSolver::FixedSite) {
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
      if (!multiple) fixedS = MaterialKickPath(hits).atHit(ordinary.intervals.front());
    }
    auto settings = ordinary;
    settings.intervalMeanLogLoss.clear();
    settings.chargedEcalEnergy = controls.chargedEcalEnergy;
    settings.chargedEcalEnergyMode = controls.chargedEcalEnergyMode;
    settings.neutralEcalEnergy = controls.neutralEcalEnergy;
    settings.beamSpot = controls.beamSpot;
    auto best = multiple ? fitMultipleKicks(m_fitter,hits,settings,controls,moving,runBackward)
                         : fitMaterialKick(m_fitter,hits,settings,controls,solver,fixedS,runBackward);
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
    if (!multiple) diagnostic.interval = MaterialKickPath(hits).owner(best.sMm);
    diagnostic.b = best.b;
    diagnostic.sMm = best.sMm;
    diagnostic.locationActive = best.locationActive;
    diagnostic.lowerBound = best.b == 0.;
    diagnostic.upperBound = std::any_of(endpoint.breakpoints.begin(),endpoint.breakpoints.end(),
        [&](const auto& kick) {return kick.fittedLogLoss==controls.maxLogLoss;});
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
