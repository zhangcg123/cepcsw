#include "BreakpointFitter.h"
#include "MaterialKickPath.h"
#include "BeamSpotFsrFitter.h"
#include "ScalarMeasurementSite.h"
#include "DelayedNeutralConditioning.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>
#include <limits>
#include <stdexcept>

namespace breakpoint {
ChargedEnergyProjection fixedEnergyProjection(const TrackState& state,double b,bool photonOnly,
                                              ChargedEnergyMode mode) {
  auto projection=chargedEnergyProjection(state,ChargedEnergyMode::ElectronOnly);
  const double scale=photonOnly ? std::expm1(b) : mode==ChargedEnergyMode::ElectronPhoton ? std::exp(b) : 1.;
  projection.energy*=scale;
  projection.derivative*=scale;
  return projection;
}
namespace {
struct Transition {
  TrackState predicted;
  TMatrixD sourceTargetCross{5, 5};
  TMatrixD transport{5, 5};
  TMatrixD noise{5, 5};
};

// One terminal native KF update and RTS edge for the conditional helix state.
TrackState constrainChargedEnergy(FitResult& result,const TrackState& live,MeasurementStep ecalStep,
                                 const FitSettings& settings,double b=0.) {
  const auto [measuredEnergy, sigmaEnergy] = *settings.chargedEcalEnergy;
  if (!std::isfinite(measuredEnergy) || measuredEnergy <= 0 ||
      !std::isfinite(sigmaEnergy) || sigmaEnergy <= 0)
    throw std::invalid_argument("Invalid charged ECAL energy measurement");
  const auto& ecalPredicted = ecalStep.predicted;
  const auto& transport = ecalStep.transport;
  const auto& noise = ecalStep.noise;
  const auto projection=fixedEnergyProjection(ecalPredicted,b,false,settings.chargedEcalEnergyMode);
  const double predictedEnergy = projection.energy;
  const auto& energyDerivative = projection.derivative;
  const double observationVariance = sigmaEnergy * sigmaEnergy;
  const double innovationVariance =
      (energyDerivative * ecalPredicted.covariance * transpose(energyDerivative))(0, 0)
      + observationVariance;
  if (!std::isfinite(innovationVariance) || innovationVariance <= 0)
    throw std::runtime_error("Invalid charged ECAL innovation variance");
  const double residual = measuredEnergy - predictedEnergy;
  GaussianHitModel observation{energyDerivative, TMatrixD(1, 1), TMatrixD(1, 1)};
  observation.noise(0, 0) = observationVariance;
  observation.residual(0, 0) = residual;
  const auto ecalFiltered = updateScalarState(ecalPredicted, observation);
  ecalStep.filtered = ecalFiltered;
  result.chargedEcalStep = ecalStep;
  const TMatrixD smoothingGain = live.covariance * transpose(transport) *
      inverseCovariance(ecalPredicted.covariance);
  TMatrixD complement(live.mean.GetNrows(), live.mean.GetNrows());
  complement.UnitMatrix();
  complement -= smoothingGain * transport;
  TrackState terminalSmoothed;
  terminalSmoothed.pivot = live.pivot;
  terminalSmoothed.mean = live.mean + smoothingGain *
      stateDifference(ecalFiltered.mean, ecalPredicted.mean);
  terminalSmoothed.covariance = complement * live.covariance * transpose(complement) +
      smoothingGain * (noise + ecalFiltered.covariance) * transpose(smoothingGain);
  validateCovariance(terminalSmoothed.covariance);
  result.chargedEcalPredictedEnergy = predictedEnergy;
  result.chargedEcalResidual = residual;
  result.chargedEcalInnovationVariance = innovationVariance;
  result.chargedEcalChi2 = residual * residual / innovationVariance;
  const TMatrixD innovationShift = stateDifference(ecalFiltered.mean, ecalPredicted.mean);
  const TMatrixD processScoreDirection = inverseCovariance(ecalPredicted.covariance) * innovationShift;
  const double processChi2 = (transpose(processScoreDirection) * noise * processScoreDirection)(0, 0);
  if (!std::isfinite(processChi2) || processChi2 < -1.e-8)
    throw std::runtime_error("Invalid tracker-to-ECAL process penalty");
  result.chargedEcalPostfitChi2 = residual * residual * observationVariance /
      (innovationVariance * innovationVariance) + std::max(0., processChi2);
  result.chi2 += result.chargedEcalChi2;
  ++result.measurementDimensions;
  return terminalSmoothed;
}

} // namespace

TrackLikelihoodResult evaluateFitLikelihood(const FitResult& result) {
  if (result.beamFsr) return result.beamFsr->likelihood;
  if (result.smoothedChi2Status != 1)
    throw std::runtime_error("Complete RTS score unavailable: " + result.smoothedChi2Error);
  if (!result.gaussianModel)
    throw std::runtime_error("Gaussian model unavailable: " + result.gaussianModelError);
  if (std::isfinite(result.kickSMm) || result.breakpoints.size()>1)
    return conditionalLikelihood(*result.gaussianModel);
  auto score = result.chargedEcalStep
      ? evaluateTrackLikelihood(*result.gaussianModel)
      : evaluateSmoothedTrackLikelihood(*result.gaussianModel, result.smoothedTotalChi2);
  // The independent no-kick reference captures tracker sites before its terminal ECAL update.
  if (result.chargedEcalStep) {
    score.nll2 += result.chargedEcalChi2 +
        std::log(2. * std::acos(-1.) * result.chargedEcalInnovationVariance);
    score.quadratic += result.chargedEcalChi2;
    score.logDeterminant += std::log(result.chargedEcalInnovationVariance);
    ++score.measurementDimensions;
  }
  if (result.beamSpot) {
    // p(beam,hits,ECAL) = p(beam|seed) * p(hits,ECAL|beam).
    // The complete smoothed score already includes beam; the QR tracker score does not.
    if (result.chargedEcalStep) {
      score.nll2 += result.beamSpot->chi2;
      score.quadratic += result.beamSpot->chi2;
    }
    score.nll2 += std::log(2. * std::acos(-1.) * result.beamSpot->innovationVariance);
    score.logDeterminant += std::log(result.beamSpot->innovationVariance);
    ++score.measurementDimensions;
  }
  return score;
}

PairedFitResult BreakpointFitter::fit(const std::vector<edm4hep::TrackerHit>& hits,
                                     const FitSettings& input, bool runBackward) const {
  auto settings=input;
  if (!settings.conditionalKicks.empty() || settings.intervals.size()>1) {
    const MaterialKickPath path(hits);
    std::vector<IntervalResult> kicks;
    double totalB=0.;
    auto append=[&](int site,double b,double s,double offset) {
      if (!std::isfinite(b) || b<0.) throw std::invalid_argument("Invalid multiple-kick material loss");
      kicks.push_back({site,b,b,0.,b,0.,0.,s,offset});
      totalB+=b;
    };
    if (settings.conditionalKicks.empty()) {
      if (std::adjacent_find(settings.intervals.begin(),settings.intervals.end(),
                             std::greater_equal<int>())!=settings.intervals.end() ||
          settings.intervalMeanLogLoss.size()!=settings.intervals.size())
        throw std::invalid_argument("Multiple fixed kicks require ordered distinct sites and a loss per site");
      for (int site : settings.intervals) append(site,settings.intervalMeanLogLoss.at(site),path.atHit(site),0.);
    } else {
      if (settings.conditionalKicks.size()<2)
        throw std::invalid_argument("Multiple moving kicks require at least two sites");
      settings.intervals.clear();
      for (const auto& kick : settings.conditionalKicks) {
        if (!kicks.empty() && kick.sMm<kicks.back().sMm)
          throw std::invalid_argument("Moving kicks must be in path order");
        const int site=path.owner(kick.sMm);
        append(site,kick.b,kick.sMm,kick.sMm-path.atHit(site));
        settings.intervals.push_back(site);
      }
    }
    if (!std::isfinite(std::exp(totalB)) || !(settings.backwardSeedScale>0.) ||
        !std::isfinite(settings.backwardSeedScale))
      throw std::invalid_argument("Invalid total material loss or inward seed covariance scale");
    settings.captureGaussianModel=true;
    const bool resolved=combineResolvedEcalMeasurements(settings);
    if (settings.neutralEcalEnergy || settings.delayedNeutral)
      throw std::invalid_argument("Multiple kicks require a single combined ECAL observation");
    if (settings.beamSpotFsrLoss) {
      if (runBackward) throw std::invalid_argument("Beam FSR is RTS only");
      auto result=fitBeamSpotFsr(hits,settings,std::numeric_limits<double>::quiet_NaN(),totalB);
      result.resolvedEcalSum=resolved;
      return {std::move(result),std::nullopt};
    }
    auto first=fitMaterialRTS(hits,settings,totalB,std::move(kicks));
    first.resolvedEcalSum=resolved;
    if (!runBackward) return {std::move(first),std::nullopt};
    auto inward=finishBackward(hits,settings,first);
    return {std::move(first),std::move(inward)};
  }
  if (!settings.intervals.empty()) {
    const int site=settings.intervals.front();
    for (const auto& entry:settings.intervalMeanLogLoss)
      if (entry.first!=site) throw std::invalid_argument("Loss value outside selected site");
    const auto fixed=settings.intervalMeanLogLoss.find(site);
    const double b=fixed==settings.intervalMeanLogLoss.end() ? settings.meanLogLoss : fixed->second;
    return fitConditional(hits,settings,MaterialKickPath(hits).atHit(site),b,runBackward);
  }
  if (settings.beamSpotFsrLoss) {
    if (runBackward) throw std::invalid_argument("Beam FSR experiment is RTS only");
    return {fitBeamSpotFsr(hits, settings), std::nullopt};
  }
  const bool resolvedSum=combineResolvedEcalMeasurements(settings);
  if (settings.delayedNeutral)
    throw std::invalid_argument("Delayed neutral requires a material breakpoint");
  if (!(settings.backwardSeedScale>0.) || !std::isfinite(settings.backwardSeedScale))
    throw std::invalid_argument("BackwardSeedScale must be finite and positive");
  if (settings.neutralEcalEnergy || (settings.chargedEcalEnergy &&
      settings.chargedEcalEnergyMode==ChargedEnergyMode::ElectronPhoton))
    throw std::invalid_argument("No-breakpoint fit only supports electron-only charged energy");
  if (hits.size()<3) throw std::runtime_error("Insufficient hits");
  if (!settings.intervalMeanLogLoss.empty()) throw std::invalid_argument("Loss value without a selected site");

  // Share the first forward population. Neither continuation feeds the other.
  auto first=fitNoBreakpointRTS(hits, settings);
  first.resolvedEcalSum=resolvedSum;
  if (!runBackward) return {std::move(first), std::nullopt};
  auto inward = finishBackward(hits,settings,first);
  return {std::move(first), std::move(inward)};
}

PairedFitResult BreakpointFitter::fitConditional(const std::vector<edm4hep::TrackerHit>& hits,
    const FitSettings& input, double sMm, double b, bool runBackward) const {
  if (hits.size()<3 || !std::isfinite(b) || b<0. || !std::isfinite(std::exp(b)))
    throw std::invalid_argument("Invalid fixed material loss or insufficient hits");
  if (!(input.backwardSeedScale>0.) || !std::isfinite(input.backwardSeedScale))
    throw std::invalid_argument("Invalid inward seed covariance scale");
  const MaterialKickPath path(hits);
  const int site=path.owner(sMm);
  auto settings=input;
  settings.intervals={site};
  settings.meanLogLoss=b;
  settings.intervalMeanLogLoss.clear();
  settings.captureGaussianModel=true;
  const bool resolved=combineResolvedEcalMeasurements(settings);
  if (settings.beamSpotFsrLoss) {
    if (runBackward) throw std::invalid_argument("Beam FSR is RTS only");
    auto fit=fitBeamSpotFsr(hits,settings,sMm,b);
    fit.resolvedEcalSum=resolved;
    return {std::move(fit),std::nullopt};
  }
  if (settings.delayedNeutral && (!settings.neutralEcalEnergy || runBackward))
    throw std::invalid_argument("Delayed neutral requires one neutral measurement and RTS only");
  if (settings.chargedEcalEnergy && settings.neutralEcalEnergy &&
      settings.chargedEcalEnergyMode==ChargedEnergyMode::ElectronPhoton)
    throw std::invalid_argument("Separate photon observation requires electron-only charged energy");
  const double offset=path.offset(sMm);
  auto first=fitMaterialRTS(hits,settings,b,{{site,b,b,0.,b,0.,0.,sMm,offset}});
  first.kickSMm=sMm;
  first.kickOffsetMm=offset;
  first.resolvedEcalSum=resolved;
  if (!runBackward) return {std::move(first),std::nullopt};
  auto inward=finishBackward(hits,settings,first);
  return {std::move(first),std::move(inward)};
}

FitResult BreakpointFitter::fitNoBreakpointRTS(const std::vector<edm4hep::TrackerHit>& hits,
                                      const FitSettings& settings) const {
  FitResult result;
  const auto seed = m_adapter.seed(hits, settings.seedScale, settings.beamSpot);
  result.beamSpot = seed.beamSpot;
  result.predicted.push_back(seed.predicted);
  result.filtered.push_back(seed.filtered);
  result.localChi2.push_back(seed.chi2);
  result.chi2 = seed.chi2;
  result.measurementDimensions = seed.dimension;
  std::vector<Transition> transitions;

  // Forward pass. Every real hit is updated exactly once by native KalTest.
  for (std::size_t i = 0; i + 1 < hits.size(); ++i) {
    const auto& source = result.filtered.back();
    Transition transition;
    const auto step = m_adapter.advance(source, hits[i], hits[i + 1]);
    transition.predicted = step.predicted;
    transition.transport = step.transport;
    transition.noise = step.noise;
    transition.sourceTargetCross = source.covariance * transpose(step.transport);
    transitions.push_back(transition);
    result.predicted.push_back(step.predicted);
    result.filtered.push_back(step.filtered);
    result.localChi2.push_back(step.chi2);
    result.chi2 += step.chi2;
    result.measurementDimensions += step.dimension;
  }

  // Rauch-Tung-Striebel backward pass using each retained transition joint.
  // With no breakpoint, every transition stays five-dimensional.
  result.smoothed = result.filtered;
  if (settings.chargedEcalEnergy)
    result.smoothed.back() = constrainChargedEnergy(result, result.filtered.back(),
        m_adapter.predictCalorimeter(result.filtered.back(), hits.back()), settings);
  for (int i = static_cast<int>(transitions.size()) - 1; i >= 0; --i) {
    const auto& edge = transitions[i];
    const auto& downstream = result.smoothed[i + 1];
    const TMatrixD gain = edge.sourceTargetCross * inverseCovariance(edge.predicted.covariance);
    auto& smoothed = result.smoothed[i];
    smoothed.mean = result.filtered[i].mean + gain * stateDifference(downstream.mean, edge.predicted.mean);
    // Conditional-covariance (Joseph) form avoids cancellation of loose seed errors.
    TMatrixD remaining(5, 5);
    remaining.UnitMatrix();
    remaining -= gain * edge.transport;
    smoothed.covariance = remaining * result.filtered[i].covariance * transpose(remaining)
        + gain * (edge.noise + downstream.covariance) * transpose(gain);
    try { validateCovariance(smoothed.covariance); }
    catch (const std::exception& error) {
      throw std::runtime_error("Smoothed covariance at hit " + std::to_string(i) + ": " + error.what());
    }
  }
  if (!settings.beamSpot) result.ip = m_adapter.propagateToIP(result.smoothed.front(), hits.front());
  result.endpoint = result.smoothed;
  if (settings.captureFsrTrajectory) {
    for (std::size_t i=0;i<hits.size();++i) {
      result.fsrMeans.push_back(result.smoothed[i].mean);
      result.fsrCovariances.push_back(result.smoothed[i].covariance);
      result.fsrNodeHits.push_back(i);
      if (i+1<hits.size()) result.fsrGains.push_back(result.filtered[i].covariance * transpose(transitions[i].transport) * inverseCovariance(transitions[i].predicted.covariance));
    }
  }
  std::vector<TMatrixD> predicted, covariances, smoothed, noises;
  for (std::size_t i=0;i<hits.size();++i) {
    predicted.push_back(result.predicted[i].mean);
    covariances.push_back(result.predicted[i].covariance);
    smoothed.push_back(result.smoothed[i].mean);
    if (i) noises.push_back(transitions[i-1].noise);
  }
  scoreSmoothed(hits,result,predicted,covariances,smoothed,noises,result.predicted);
  result.smoothedTotalChi2 += result.chargedEcalPostfitChi2;
  if (settings.beamSpot) finishBeamSpot(result);
  if (settings.captureGaussianModel) {
    try {
      auto model = std::make_shared<GaussianTrackModel>();
      model->seedCovariance.ResizeTo(result.predicted.front().covariance);
      model->seedCovariance = result.predicted.front().covariance;
      for (std::size_t i = 0; i < hits.size(); ++i) {
        model->hits.push_back(m_adapter.gaussianHitModel(hits[i], result.predicted[i]));
        if (i) {
          const auto& edge = transitions[i - 1];
          model->transitions.push_back({edge.transport, edge.noise,
              stateDifference(result.predicted[i - 1].mean, result.filtered[i - 1].mean)});
        }
      }
      result.gaussianModel = std::move(model);
    } catch (const std::exception& error) {
      result.gaussianModelError = error.what();
    }
  }
  return result;
}

FitResult BreakpointFitter::finishBackward(const std::vector<edm4hep::TrackerHit>& hits,
    const FitSettings& settings, FitResult result) const {
    result.gaussianModel.reset(); // the marginal likelihood uses the forward model
    result.smoothed.clear();
    result.smoothedChi2.clear(); result.smoothedMeasurementChi2.clear();
    result.smoothedProcessChi2.clear(); result.smoothedNativeMeasurementChi2.clear();
    result.smoothedChi2Status=0;
    result.persistentHits.clear();result.persistentPredicted.clear();result.persistentFiltered.clear();
    result.persistentSmoothed.clear();result.persistentTransport.clear();result.persistentNoise.clear();
    result.chargedEcalStep.reset();
    // Scale a COPY of the original first-pass forward endpoint covariance.
    // Preserve its mean and every correlation; apply the scale once.
    // This still reuses hit information; it is not an independent smoother.
    result.backwardFiltered.resize(hits.size());
    result.backwardPredicted.resize(hits.size());
    result.backwardChi2.assign(hits.size(), 0);
    auto backwardSeed = result.filtered.back();
    if (settings.backwardSeedScale != 1.0) {
      backwardSeed.covariance *= settings.backwardSeedScale;
      validateCovariance(backwardSeed.covariance);
    }
    result.backwardFiltered.back() = backwardSeed;
    result.backwardPredicted.back() = backwardSeed; // seed, no hit update

    auto kick=result.breakpoints.rbegin();
    std::vector<DisplacedMaterialKick> inverseKicks;
    for (int i=static_cast<int>(hits.size())-2;i>=0;--i) {
      inverseKicks.clear();
      for (;kick!=result.breakpoints.rend() && kick->index==i;++kick)
        if (kick->fittedLogLoss!=0.) inverseKicks.push_back({kick->fittedLogLoss,kick->offsetMm});
      const auto step=m_adapter.advanceBackward(result.backwardFiltered[i+1],hits[i+1],hits[i],inverseKicks);
      result.backwardPredicted[i]=step.predicted;
      result.backwardFiltered[i]=step.filtered;
      result.backwardChi2[i]=step.chi2;
    }
    result.endpoint = result.backwardFiltered;
    result.ip = m_adapter.propagateToIP(result.endpoint.front(), hits.front());
    return result;
}

FitResult BreakpointFitter::fitMaterialRTS(const std::vector<edm4hep::TrackerHit>& hits,
    const FitSettings& settings,double b,std::vector<IntervalResult> kicks) const {
  const int interval=kicks.front().index;
  FitResult result;
  result.breakpoints=std::move(kicks);
  const auto seed = m_adapter.seed(hits, settings.seedScale, settings.beamSpot);
  result.beamSpot = seed.beamSpot;
  result.predicted.push_back(seed.predicted);
  result.filtered.push_back(seed.filtered);
  result.localChi2.push_back(seed.chi2);
  result.chi2 = seed.chi2;
  result.measurementDimensions = seed.dimension;

  // Every covariance in this recursion is five-dimensional. The exact
  // material coordinates only enter the displaced map and ECAL responses.
  std::vector<TMatrixD> predictedMean{seed.predicted.mean}, predictedCov{seed.predicted.covariance};
  std::vector<TMatrixD> filteredMean{seed.filtered.mean}, filteredCov{seed.filtered.covariance};
  std::vector<TMatrixD> transports, noises;
  std::vector<int> hitNodes{0}, nodeHits{0};
  int neutralNode=-1;
  TrackState neutralReference;
  GaussianHitModel chargedObservation{TMatrixD(1,5),TMatrixD(1,1),TMatrixD(1,1)};
  auto append=[&](const TrackState& predicted,const TrackState& filtered,
                  const TMatrixD& f,const TMatrixD& q,int hit) {
    predictedMean.push_back(predicted.mean); predictedCov.push_back(predicted.covariance);
    filteredMean.push_back(filtered.mean); filteredCov.push_back(filtered.covariance);
    transports.push_back(f); noises.push_back(q); nodeHits.push_back(hit);
  };
  auto observeNeutral=[&](const TrackState& predicted) {
    const auto [energy,sigma]=*settings.neutralEcalEnergy;
    if (!(energy>0.) || !(sigma>0.) || !std::isfinite(energy) || !std::isfinite(sigma))
      throw std::invalid_argument("Invalid neutral energy measurement");
    NeutralEnergyMeasurement neutral;
    neutral.predicted=LossTrackState::introduce(predicted,b,0.);
    const auto p=neutralEnergyProjection(neutral.predicted);
    neutral.energy=energy; neutral.sigma=sigma; neutral.predictedEnergy=p.energy;
    neutral.observation={p.derivative,TMatrixD(1,1),TMatrixD(1,1)};
    neutral.observation.noise(0,0)=sigma*sigma;
    neutral.observation.residual(0,0)=neutral.residual=energy-p.energy;
    auto observation=neutral.observation;
    const auto h=p.derivative.GetSub(0,0,0,4);
    observation.derivative.ResizeTo(h); observation.derivative=h;
    const double variance=(h*predicted.covariance*transpose(h))(0,0);
    neutral.predictedError=std::sqrt(std::max(0.,variance));
    neutral.innovationVariance=variance+sigma*sigma;
    neutral.chi2=neutral.residual*neutral.residual/neutral.innovationVariance;
    // At b=0 this scalar is a constant observation with exactly zero gain.
    auto filtered=b==0. ? predicted : updateScalarState(predicted,observation);
    neutral.filtered=LossTrackState::introduce(filtered,b,0.);
    const auto post=neutralEnergyProjection(neutral.filtered);
    neutral.filteredEnergy=post.energy;
    const auto hp=post.derivative.GetSub(0,0,0,4);
    neutral.filteredError=std::sqrt(std::max(0.,(hp*filtered.covariance*transpose(hp))(0,0)));
    result.neutralEcal=std::move(neutral);
    return filtered;
  };
  auto material=result.breakpoints.begin();
  for (int i=0;i+1<static_cast<int>(hits.size());++i) {
    auto live=result.filtered.back();
    TMatrixD kick(5,5); kick.UnitMatrix();
    while (material!=result.breakpoints.end() && material->index==i) {
      TMatrixD jacobian(5,5);
      live=m_adapter.displacedKick(live,material->fittedLogLoss,material->offsetMm,jacobian);
      kick=jacobian*kick;
      ++material;
      if (settings.neutralEcalEnergy) {
        neutralReference=live;
        if (!settings.delayedNeutral) live=observeNeutral(live);
        append(neutralReference,live,kick,TMatrixD(5,5),-1);
        neutralNode=nodeHits.size()-1;
        kick.UnitMatrix();
      }
    }
    const auto step=m_adapter.advance(live,hits[i],hits[i+1]);
    result.predicted.push_back(step.predicted); result.filtered.push_back(step.filtered);
    result.localChi2.push_back(step.chi2); result.chi2+=step.chi2;
    result.measurementDimensions+=step.dimension;
    append(step.predicted,step.filtered,step.transport*kick,step.noise,i+1);
    hitNodes.push_back(nodeHits.size()-1);
  }
  if (settings.chargedEcalEnergy) {
    const auto& live=result.filtered.back();
    constrainChargedEnergy(result,live,m_adapter.predictCalorimeter(live,hits.back()),settings,b);
    const auto& step=std::get<MeasurementStep>(*result.chargedEcalStep);
    const auto p=fixedEnergyProjection(step.predicted,b,false,settings.chargedEcalEnergyMode);
    chargedObservation={p.derivative,TMatrixD(1,1),TMatrixD(1,1)};
    chargedObservation.noise(0,0)=std::pow(settings.chargedEcalEnergy->second,2);
    chargedObservation.residual(0,0)=result.chargedEcalResidual;
    append(step.predicted,step.filtered,step.transport,step.noise,-2);
  }

  auto smoothedMean = filteredMean;
  auto smoothedCov = filteredCov;
  std::vector<TMatrixD> delayedGains(transports.size());
  for (int i = static_cast<int>(filteredMean.size()) - 2; i >= 0; --i) {
    const auto& f = transports[i];
    const TMatrixD gain = filteredCov[i] * transpose(f) * inverseCovariance(predictedCov[i + 1]);
    if (settings.delayedNeutral || settings.captureFsrTrajectory) { delayedGains[i].ResizeTo(gain); delayedGains[i]=gain; }
    smoothedMean[i] = filteredMean[i] + gain * stateDifference(smoothedMean[i + 1], predictedMean[i + 1]);
    TMatrixD remaining(filteredCov[i].GetNrows(), filteredCov[i].GetNrows());
    remaining.UnitMatrix();
    remaining -= gain * f;
    smoothedCov[i] = remaining * filteredCov[i] * transpose(remaining)
        + gain * (noises[i] + smoothedCov[i + 1]) * transpose(gain);
    validateCovariance(smoothedCov[i]);
  }
  if (settings.captureFsrTrajectory) {
    result.fsrMeans=smoothedMean; result.fsrCovariances=smoothedCov;
    result.fsrGains=delayedGains; result.fsrNodeHits=nodeHits;
  }
  if (settings.delayedNeutral) {
    auto reference=neutralReference;
    reference.mean=smoothedMean[neutralNode]; reference.covariance=smoothedCov[neutralNode];
    observeNeutral(reference);
    result.neutralEcal->delayed=true;
    auto obs=result.neutralEcal->observation;
    const auto h=obs.derivative.GetSub(0,0,0,4);
    obs.derivative.ResizeTo(h); obs.derivative=h;
    if (b!=0.) conditionTrajectory(smoothedMean,smoothedCov,delayedGains,neutralNode,obs);
    result.chi2 += result.neutralEcal->chi2;
    result.localChi2.at(interval+1) += result.neutralEcal->chi2;
    ++result.measurementDimensions;
    if (result.chargedEcalStep) {
      auto& step = std::get<MeasurementStep>(*result.chargedEcalStep);
      step.filtered.mean = smoothedMean.back(); step.filtered.covariance = smoothedCov.back();
    }
  }
  auto nodeObservation = [&](std::size_t node) {
    const int hit = nodeHits[node];
    if (hit==-2) return chargedObservation;
    if (hit>=0) return m_adapter.gaussianHitModel(hits[hit],result.predicted[hit]);
    auto observation=result.neutralEcal->observation;
    const auto h=observation.derivative.GetSub(0,0,0,4);
    observation.derivative.ResizeTo(h); observation.derivative=h;
    if (settings.delayedNeutral)
      observation.residual+=h*stateDifference(result.neutralEcal->predicted.track().mean,predictedMean[node]);
    return observation;
  };
  for (std::size_t i = 0; i < hits.size(); ++i) {
    const int node = hitNodes[i];
    TrackState track = result.filtered[i];
    for (int row = 0; row < 5; ++row) {
      track.mean(row, 0) = smoothedMean[node](row, 0);
      for (int col = 0; col < 5; ++col) track.covariance(row, col) = smoothedCov[node](row, col);
    }
    result.smoothed.push_back(track);
  }
  result.endpoint = result.smoothed;
  if (!settings.beamSpot) result.ip = m_adapter.propagateToIP(result.endpoint.front(), hits.front());
  if (result.neutralEcal) {
    auto track=neutralReference;
    track.mean=smoothedMean[neutralNode]; track.covariance=smoothedCov[neutralNode];
    assignSmoothedNeutralEnergy(*result.neutralEcal,LossTrackState::introduce(track,b,0.));
    if (!settings.delayedNeutral) {
      result.chi2+=result.neutralEcal->chi2; ++result.measurementDimensions;
      result.localChi2[interval+1]+=result.neutralEcal->chi2;
    }
  }
  // A zero kick gives the photon observation exactly zero gain in either order.
  if (!settings.delayedNeutral || b==0.) {
    scoreSmoothed(hits,result,predictedMean,predictedCov,smoothedMean,noises,
                  result.predicted,hitNodes);
    result.smoothedTotalChi2 += result.chargedEcalPostfitChi2;
  } else {
    // Original forward covariances cannot be used in the old conditional-Q
    // shortcut after a past measurement is added. Score actual affine factors.
    result.smoothedChi2.assign(hits.size(),0);
    result.smoothedMeasurementChi2.assign(hits.size(),0);
    result.smoothedProcessChi2.assign(hits.size(),0);
    result.smoothedNativeMeasurementChi2.assign(hits.size(),0);
    result.smoothedSeedChi2 = supportedQuadratic(stateDifference(smoothedMean.front(),predictedMean.front()),predictedCov.front());
    result.smoothedChi2.front() = result.smoothedSeedChi2;
    result.smoothedTotalChi2 = result.smoothedSeedChi2;
    result.chargedEcalPostfitChi2=0;
    for (std::size_t node=0;node<nodeHits.size();++node) {
      const auto obs=nodeObservation(node);
      const TMatrixD residual=obs.residual-obs.derivative*stateDifference(smoothedMean[node],predictedMean[node]);
      const double measurement=supportedQuadratic(residual,obs.noise);
      double process=0;
      if (node) {
        const TMatrixD w=stateDifference(smoothedMean[node],predictedMean[node])-
            transports[node-1]*stateDifference(smoothedMean[node-1],filteredMean[node-1]);
        process=supportedQuadratic(w,noises[node-1]);
      }
      result.smoothedTotalChi2+=measurement+process;
      if (nodeHits[node]==-2) result.chargedEcalPostfitChi2=measurement+process;
      else {
        const int hit=nodeHits[node]<0 ? interval+1 : nodeHits[node];
        result.smoothedMeasurementChi2[hit]+=measurement;
        result.smoothedProcessChi2[hit]+=process;
        result.smoothedChi2[hit]+=measurement+process;
        if (nodeHits[node]>=0)
          result.smoothedNativeMeasurementChi2[hit]=m_adapter.measurementScore(hits[hit],result.smoothed[hit],result.predicted[hit]).native;
      }
    }
    result.smoothedChi2Status=1;
  }
  if (settings.beamSpot) finishBeamSpot(result);
  if (settings.captureGaussianModel) {
    try {
      auto model = std::make_shared<GaussianTrackModel>();
      model->seedCovariance.ResizeTo(predictedCov.front());
      model->seedCovariance = predictedCov.front();
      if (result.beamSpot) {
        const auto& beam=*result.beamSpot;
        model->seedCovariance=beam.predicted.covariance;
        model->hits.push_back(beam.observation);
        model->transitions.push_back({beam.transport,beam.noise,
            stateDifference(beam.predicted.mean,beam.filtered.mean)});
      }
      for (std::size_t i = 0; i < nodeHits.size(); ++i) {
        auto hitModel = nodeObservation(i);
        model->hits.push_back(std::move(hitModel));
        if (i) model->transitions.push_back({transports[i - 1], noises[i - 1],
            stateDifference(predictedMean[i - 1], filteredMean[i - 1])});
      }
      result.gaussianModel = std::move(model);
    } catch (const std::exception& error) {
      result.gaussianModelError = error.what();
    }
  }
  return result;
}

void BreakpointFitter::finishBeamSpot(FitResult& result) const {
  if (!result.beamSpot) throw std::runtime_error("Beam measurement missing from fitted trajectory");
  auto& measurement = *result.beamSpot;
  smoothBeamSpot(measurement, result.smoothed.front());
  // The beam is the first measurement node. Complete the retained boundary RTS
  // edge and publish it, without traversing the same material inward a second time.
  result.ip = toEDM(repivotBeamState(measurement.smoothed, {0,0,0}, m_adapter.bz()),
                    m_adapter.bz(), edm4hep::TrackState::AtIP);
  // Replace the marginalized first-hit seed penalty by the original beam seed,
  // beam observation and beam-to-hit process terms of this same trajectory.
  const TMatrixD delta = stateDifference(measurement.smoothed.mean, measurement.predicted.mean);
  const double originalSeed = (transpose(delta) * inverseCovariance(measurement.predicted.covariance) * delta)(0,0);
  const double change = originalSeed + measurement.smoothedChi2 + measurement.processChi2 - result.smoothedSeedChi2;
  result.smoothedSeedChi2 = originalSeed;
  result.smoothedMeasurementChi2.front() += measurement.smoothedChi2;
  result.smoothedProcessChi2.front() += measurement.processChi2;
  result.smoothedChi2.front() += change;
  result.smoothedTotalChi2 += change;
  result.chi2 += measurement.chi2;
  result.localChi2.front() += measurement.chi2;
  ++result.measurementDimensions;
}

void BreakpointFitter::scoreSmoothed(const std::vector<edm4hep::TrackerHit>& hits,
    FitResult& result, const std::vector<TMatrixD>& predictedMeans,
    const std::vector<TMatrixD>& predictedCovs, const std::vector<TMatrixD>& smoothedMeans,
    const std::vector<TMatrixD>& noises, const std::vector<TrackState>& references,
    const std::vector<int>& hitNodes) const {
  const double nan=std::numeric_limits<double>::quiet_NaN();
  result.smoothedChi2.assign(hits.size(),nan);
  result.smoothedMeasurementChi2.assign(hits.size(),nan);
  result.smoothedNativeMeasurementChi2.assign(hits.size(),nan);
  result.smoothedProcessChi2.assign(hits.size(),nan);
  result.smoothedTotalChi2=result.smoothedSeedChi2=nan;
  try {
    const TMatrixD seedDelta=stateDifference(smoothedMeans.front(),predictedMeans.front());
    result.smoothedSeedChi2=(transpose(seedDelta)*inverseCovariance(predictedCovs.front())*seedDelta)(0,0);
    double total=0;
    for (std::size_t i=0;i<hits.size();++i) {
      const auto measurement=m_adapter.measurementScore(hits[i],result.smoothed[i],references[i]);
      double process=0;
      const int first = i ? (hitNodes.empty() ? i : hitNodes[i-1]+1) : 1;
      const int last = hitNodes.empty() ? i : hitNodes[i];
      for (int node=first;node<=last;++node) {
        const TMatrixD delta=stateDifference(smoothedMeans[node],predictedMeans[node]);
        const TMatrixD u=inverseCovariance(predictedCovs[node])*delta;
        // At the RTS mean, w=Q*u, hence w^T Q^+ w = u^T Q u.
        // This exact conditional identity avoids inverting singular MS noise
        // or adding noise to the deterministic material jump.
        const double penalty=(transpose(u)*noises[node-1]*u)(0,0);
        if (!std::isfinite(penalty) || penalty < -1.e-8)
          throw std::runtime_error("Invalid smoothed process penalty");
        process+=std::max(0.,penalty);
      }
      const double neutral = result.neutralEcal && i == static_cast<std::size_t>(result.breakpoints.front().index+1)
          ? result.neutralEcal->smoothedChi2 : 0.;
      result.smoothedMeasurementChi2[i]=measurement.affine+neutral;
      result.smoothedNativeMeasurementChi2[i]=measurement.native;
      result.smoothedProcessChi2[i]=process;
      result.smoothedChi2[i]=measurement.affine+neutral+process+(i==0 ? result.smoothedSeedChi2 : 0.);
      total+=result.smoothedChi2[i];
    }
    if (!std::isfinite(total) || total<0) throw std::runtime_error("Invalid complete smoothed chi2");
    result.smoothedTotalChi2=total;
    result.smoothedChi2Status=1;
  } catch (const std::exception& error) {
    // Passive diagnostics must not change endpoint publication or filtering.
    result.smoothedChi2Status=-1;
    result.smoothedChi2Error=error.what();
    result.smoothedTotalChi2=nan;
  }
}

} // namespace breakpoint
