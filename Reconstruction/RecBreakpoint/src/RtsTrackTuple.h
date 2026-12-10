#ifndef RECBREAKPOINT_RTSTRACKTUPLE_H
#define RECBREAKPOINT_RTSTRACKTUPLE_H

#include "BreakpointFitter.h"
#include "edm4hep/Track.h"
#include <string>
class TTree;

namespace breakpoint {
/// A smoothed track endpoint. Serialization only; never runs a fit.
/// Status: 0 absent, 1 copied endpoint, 2 fitted result, 3 input KF fallback.
class RtsTrackTuple {
public:
  void book(TTree& tree, const std::string& prefix, bool bp110 = false);
  void reset();
  void assign(const FitResult& fit, double bz, int status, int rtsIndex);
  void assignKF(const edm4hep::Track& track, double bz, int rtsIndex);
  int status() const { return m_status; }
  int rtsIndex() const { return m_rtsIndex; }
private:
  struct Endpoint {
    double pt = 0, ptError = 0, kickSMm = std::numeric_limits<double>::quiet_NaN();
    bool resolvedEcalSum = false;
    std::vector<double> parameters, covariance, loss, lossVariance;
    void book(TTree& tree, const std::string& prefix, const std::string& ipPrefix);
    void assign(const FitResult& fit, double bz);
  };
  struct States {
    std::vector<double> parameters, covariance;
    void book(TTree& tree, const std::string& prefix);
    void assign(const std::vector<TrackState>& states);
  };
  int m_status = 0, m_rtsIndex = -1;
  Endpoint m_rts;
  double m_forwardChi2 = 0, m_smoothedChi2 = 0;
  double m_kfChi2 = 0; // Only for status 3; never mislabeled as an RTS score.
  int m_smoothedStatus = 0;
  std::string m_smoothedError;
  std::vector<int> m_intervals;
  std::vector<double> m_kickPathLengths;
  std::vector<double> m_forwardLocal, m_smoothedLocal;
  // Complete RTS score terms; native measurement is a separate cross-check.
  std::vector<double> m_smoothedMeasurement, m_smoothedProcess, m_smoothedNative;
  double m_smoothedSeed = 0;
  States m_forwardPredicted, m_forwardFiltered, m_smoothed;
};
} // namespace breakpoint
#endif
