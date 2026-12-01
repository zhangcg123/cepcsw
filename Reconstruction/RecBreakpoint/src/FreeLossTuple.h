#ifndef RECBREAKPOINT_FREELOSSTUPLE_H
#define RECBREAKPOINT_FREELOSSTUPLE_H

#include "FreeLossFitter.h"
#include <string>
class TTree;

namespace breakpoint {
/// Tuple serialization only, kept out of both the optimizer and Gaudi flow.
class FreeLossTuple {
public:
  void book(TTree& tree, const std::string& prefix = "free_loss_", bool trials = true, bool bp110 = false);
  void reset(bool enabled, const FreeLossSettings& controls, double sigmaLogLoss);
  void assign(const FreeLossDiagnostics& diagnostic);
  double minus2LogLikelihood() const { return m_nll2; }
  bool applied() const { return m_status == int(FreeLossStatus::Applied); }
private:
  bool m_enabled = false, m_applied = false, m_lower = false, m_upper = false;
  bool m_covarianceConditional = false, m_recordTrials = true;
  std::string m_lossTreatment = "ConditionalPhysicalKick", m_solver;
  double m_missingPrior = std::numeric_limits<double>::quiet_NaN(), m_sMm = 0;
  bool m_locationActive = false;
  int m_calls = 0, m_iterations = 0, m_attempts = 0, m_converged = 0;
  double m_maxLogLoss = 1, m_tolerance = .001;
  int m_maxCalls = 180;
  int m_status = 0, m_interval = -1, m_minuitStatus = -99;
  double m_b = 0, m_errorB = 0, m_edm = 0, m_nll2 = 0, m_quadratic = 0, m_logdet = 0;
  double m_objectiveNll2 = 0;
  double m_chargedEcalPredicted = 0, m_chargedEcalResidual = 0;
  double m_chargedEcalVariance = 0, m_chargedEcalChi2 = 0;
  NeutralEnergyMeasurement m_neutral;
  std::vector<double> m_neutralPredictedState, m_neutralFilteredState, m_neutralSmoothedState;
  std::vector<double> m_neutralPredictedCov, m_neutralFilteredCov, m_neutralSmoothedCov;
  std::string m_error;
  std::vector<double> m_trialB, m_trialSMm, m_trialNll2, m_trialObjectiveNll2;
  std::vector<int> m_trialValid, m_trialPhase;
  std::vector<std::string> m_trialError;
};
} // namespace breakpoint
#endif
