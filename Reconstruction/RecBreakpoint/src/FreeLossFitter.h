#ifndef RECBREAKPOINT_FREELOSSFITTER_H
#define RECBREAKPOINT_FREELOSSFITTER_H

#include "BreakpointFitter.h"
#include "TrackLikelihood.h"
#include <limits>
#include <optional>

namespace breakpoint {

struct FreeLossSettings {
  double maxLogLoss = 1; // upper bound on the actual material log loss
  unsigned maxCallsPerStart = 180;
  double tolerance = .001;
  std::optional<BeamSpotSettings> beamSpot; // initial KF measurement, shared with ordinary
  std::optional<std::pair<double, double>> chargedEcalEnergy; // terminal 6D KF observation [GeV]
  std::optional<std::pair<double, double>> neutralEcalEnergy; // post-loss 6D KF observation [GeV]
  ChargedEnergyMode chargedEcalEnergyMode = ChargedEnergyMode::ElectronPhoton;
  std::string kickSolver = "FixedSite";
};

enum class FreeLossStatus { NotAttempted = 0, NoInterval = 1, Applied = 2,
                            Unsupported = -1, Failed = -2 };
enum class FreeLossTrialPhase { Scan = 0, Minimize = 1, Repeat = 2, LocalScan = 3 };

struct FreeLossTrial {
  double sMm = std::numeric_limits<double>::quiet_NaN();
  double b = 0; // physical trial log(p_before/p_after)
  TrackLikelihoodResult likelihood;
  double chargedEcalPredictedEnergy = std::numeric_limits<double>::quiet_NaN();
  double chargedEcalResidual = std::numeric_limits<double>::quiet_NaN();
  double chargedEcalInnovationVariance = std::numeric_limits<double>::quiet_NaN();
  double chargedEcalChi2 = std::numeric_limits<double>::quiet_NaN();
  double objectiveNll2 = std::numeric_limits<double>::quiet_NaN();
  bool valid = false;
  FreeLossTrialPhase phase = FreeLossTrialPhase::Scan;
  std::string error;
};

struct FreeLossDiagnostics {
  std::optional<NeutralEnergyMeasurement> neutralEcal;
  FreeLossStatus status = FreeLossStatus::NotAttempted;
  int interval = -1;
  int minuitStatus = -99; // sentinel: no accepted converged minimum
  std::string solver;
  int calls = 0, iterations = 0, attempts = 0, converged = 0;
  bool locationActive = false;
  double sMm = std::numeric_limits<double>::quiet_NaN();
  double b = std::numeric_limits<double>::quiet_NaN(); // optimized physical log loss
  double bError = std::numeric_limits<double>::quiet_NaN(); // unavailable unless independently evaluated
  double priorSigmaLogLoss = std::numeric_limits<double>::quiet_NaN();
  double edm = std::numeric_limits<double>::quiet_NaN();
  TrackLikelihoodResult likelihood;
  double chargedEcalPredictedEnergy = std::numeric_limits<double>::quiet_NaN();
  double chargedEcalResidual = std::numeric_limits<double>::quiet_NaN();
  double chargedEcalInnovationVariance = std::numeric_limits<double>::quiet_NaN();
  double chargedEcalChi2 = std::numeric_limits<double>::quiet_NaN();
  double objectiveNll2 = std::numeric_limits<double>::quiet_NaN();
  bool lowerBound = false, upperBound = false;
  std::string error;
  std::vector<FreeLossTrial> trials;
};

struct FreeLossFitResult {
  std::optional<PairedFitResult> fitted;
  FreeLossDiagnostics diagnostics;
};

/// Adapt the shared physical-kick fit to the existing observation families and tuple.
class FreeLossFitter {
public:
  explicit FreeLossFitter(const BreakpointFitter& fitter) : m_fitter(fitter) {}
  FreeLossFitResult fit(const std::vector<edm4hep::TrackerHit>& hits,
                       const FitSettings& ordinary, const FreeLossSettings& controls,
                       bool runBackward = true) const;
private:
  const BreakpointFitter& m_fitter;
};

} // namespace breakpoint
#endif
