#ifndef RECBREAKPOINT_FITTER_H
#define RECBREAKPOINT_FITTER_H

#include "KalmanAdapter.h"
#include "NeutralEnergyMeasurement.h"
#include "ChargedEnergyMeasurement.h"
#include "TrackLikelihood.h"
#include <vector>
#include <map>
#include <optional>
#include <variant>

namespace breakpoint {
struct BeamSpotFsrResult;
struct FitSettings {
  std::vector<int> intervals; // i selects the outward transition hit[i] -> hit[i+1]
  double meanLogLoss = 0;
  double sigmaLogLoss = 0.001; // Historical tuple metadata; absent from the objective.
  double seedScale = 1;
  double backwardSeedScale = 100; // scales the full first-forward endpoint covariance
  // Overrides of the fixed physical loss on selected intervals.
  std::map<int, double> intervalMeanLogLoss;
  std::optional<std::pair<double, double>> chargedEcalEnergy; // measured E, sigma [GeV]; terminal RTS measurement
  ChargedEnergyMode chargedEcalEnergyMode = ChargedEnergyMode::ElectronPhoton;
  bool resolvedEcalSum = false; // internal110 routing; never a configurable option
  std::optional<std::pair<double, double>> neutralEcalEnergy; // photon E, sigma [GeV]; post-loss virtual site
  std::optional<BeamSpotSettings> beamSpot; // initial transverse KF measurement
  // Passive capture for the same normalized likelihood in each RTS family.
  bool captureGaussianModel = false;
  bool beamSpotFsrLoss = false;
  bool captureFsrTrajectory = false;
  bool delayedNeutral = false; // branch experiment; preserves the original path when off
};

// One terminal total-energy observation replaces, never supplements, the two parts.
// Independent H0/H_F references opt in without a breakpoint; ordinary fits do not.
inline bool combineResolvedEcalMeasurements(FitSettings& settings, bool allowNoBreakpoint=false) {
  if (settings.resolvedEcalSum && settings.chargedEcalEnergyMode != ChargedEnergyMode::ElectronPhoton)
    throw std::invalid_argument("Resolved ECAL sum requires ElectronPhoton");
  if (!settings.resolvedEcalSum ||
      (settings.intervals.size()!=1 && !(allowNoBreakpoint && settings.intervals.empty())) ||
      !settings.chargedEcalEnergy || !settings.neutralEcalEnergy)
    return false;
  const auto charged=*settings.chargedEcalEnergy, neutral=*settings.neutralEcalEnergy;
  for (const auto& value : {charged,neutral})
    if (!std::isfinite(value.first) || value.first<=0 || !std::isfinite(value.second) || value.second<=0)
      throw std::invalid_argument("Invalid resolved ECAL energy or uncertainty");
  const double energy=charged.first+neutral.first;
  const double sigma=std::hypot(charged.second,neutral.second);
  if (!std::isfinite(energy) || !std::isfinite(sigma))
    throw std::invalid_argument("Nonfinite resolved ECAL sum");
  settings.chargedEcalEnergy=std::make_pair(energy,sigma);
  settings.neutralEcalEnergy.reset();
  settings.delayedNeutral=false;
  return true;
}

// A physical b has no conditional variance. ECAL projections therefore have
// derivatives in the five stochastic helix coordinates only.
ChargedEnergyProjection fixedEnergyProjection(const TrackState& state, double b, bool photonOnly,
                                              ChargedEnergyMode mode);

struct IntervalResult {
  int index = -1;
  double priorLogLoss = 0; // Historical field name; records the imposed physical b.
  double fittedLogLoss = 0;
  double fittedVariance = 0;
  double localLogLoss = 0;
  double localVariance = 0;
  double covarianceClosure = 0;
};

struct FitResult {
  double kickOffsetMm=std::numeric_limits<double>::quiet_NaN(); // Arc from upstream owning hit [mm].
  double kickSMm=std::numeric_limits<double>::quiet_NaN(); // Reconstructed path from the first hit [mm].
  std::shared_ptr<BeamSpotFsrResult> beamFsr;
  std::vector<TMatrixD> fsrMeans, fsrCovariances, fsrGains;
  std::vector<int> fsrNodeHits;
  bool resolvedEcalSum = false; // actual total-energy update, not merely requested mode
  std::optional<BeamSpotMeasurement> beamSpot;
  edm4hep::TrackState ip{};
  std::vector<TrackState> predicted, filtered, smoothed;
  std::vector<TrackState> backwardPredicted, backwardFiltered, endpoint;
  std::vector<double> backwardChi2;
  std::vector<double> localChi2;
  // Complete final-pass quadratic objective, indexed by receiving hit.
  // Conditional material trials carry only native transport noise.
  std::vector<double> smoothedChi2, smoothedMeasurementChi2, smoothedProcessChi2;
  std::vector<double> smoothedNativeMeasurementChi2;
  double smoothedSeedChi2 = 0, smoothedTotalChi2 = 0;
  int smoothedChi2Status = 0;
  std::string smoothedChi2Error;
  std::vector<IntervalResult> breakpoints;
  double chargedEcalPredictedEnergy = 0, chargedEcalResidual = 0;
  double chargedEcalInnovationVariance = 0, chargedEcalChi2 = 0;
  double chargedEcalPostfitChi2 = 0;
  std::optional<std::variant<MeasurementStep, LossMeasurementStep>> chargedEcalStep;
  std::optional<NeutralEnergyMeasurement> neutralEcal;
  std::vector<int> persistentHits;
  std::vector<LossTrackState> persistentPredicted, persistentFiltered, persistentSmoothed;
  std::vector<int> persistentPredictedDiffuse, persistentFilteredDiffuse;
  std::vector<TMatrixD> persistentTransport, persistentNoise;
  double chi2 = 0;
  int measurementDimensions = 0;
  int freeLossParameterCount = 0; // one unpenalized b in exact-diffuse fit
  std::shared_ptr<const GaussianTrackModel> gaussianModel;
  std::string gaussianModelError;
};

struct PairedFitResult {
  FitResult rts;
  std::optional<FitResult> backward;
};

// Score the shared fit, including each enabled ECAL observation exactly once.
TrackLikelihoodResult evaluateFitLikelihood(const FitResult& result);

/// Native conditional helix filter and RTS endpoint for a physical material kick.
class BreakpointFitter {
public:
  explicit BreakpointFitter(const KalmanAdapter& adapter) : m_adapter(adapter) {}
  PairedFitResult fit(const std::vector<edm4hep::TrackerHit>& hits,
                const FitSettings& settings, bool runBackward = true) const;
  // Condition the native helix trajectory on one deterministic material kick.
  // Its covariance is conditional on the supplied b and s.
  PairedFitResult fitConditional(const std::vector<edm4hep::TrackerHit>& hits,
      const FitSettings& settings, double sMm, double b, bool runBackward=false) const;
private:
  FitResult fitBeamSpotFsr(const std::vector<edm4hep::TrackerHit>& hits, const FitSettings& settings,
      double sMm=std::numeric_limits<double>::quiet_NaN(), double b=0.) const;
  FitResult fitNoBreakpointRTS(const std::vector<edm4hep::TrackerHit>& hits,
                       const FitSettings& settings) const;
  FitResult fitMaterialRTS(const std::vector<edm4hep::TrackerHit>& hits,
                          const FitSettings& settings, double b, double offsetMm) const;
  void scoreSmoothed(const std::vector<edm4hep::TrackerHit>& hits, FitResult& result,
      const std::vector<TMatrixD>& predictedMeans, const std::vector<TMatrixD>& predictedCovs,
      const std::vector<TMatrixD>& smoothedMeans, const std::vector<TMatrixD>& noises,
      const std::vector<TrackState>& measurementReferences,
      const std::vector<int>& hitNodes = {}) const;
  void finishBeamSpot(FitResult& result) const;
  FitResult finishBackward(const std::vector<edm4hep::TrackerHit>& hits,
      const FitSettings& settings, FitResult result) const;
  const KalmanAdapter& m_adapter;
};
} // namespace breakpoint
#endif
