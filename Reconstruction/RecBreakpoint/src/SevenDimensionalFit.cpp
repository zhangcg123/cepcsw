#include "SevenDimensionalFit.h"
#include "MaterialKickPath.h"
#include "ScalarMeasurementSite.h"

#include <array>
#include <map>

namespace breakpoint {
KickSolver parseKickSolver(const std::string& value) {
  if (value=="FixedSite") return KickSolver::FixedSite;
  if (value=="DiscreteScan") return KickSolver::DiscreteScan;
  if (value=="ContinuousSimplex") return KickSolver::ContinuousSimplex;
  if (value=="Iterated7D") return KickSolver::Iterated7D;
  throw std::invalid_argument("KickSolver must be FixedSite, DiscreteScan, ContinuousSimplex or Iterated7D");
}

PairedFitResult KickFitResult::evaluateTrial(double loss, double pathMm, FreeLossTrialPhase phase,
    bool backward, const std::function<PairedFitResult()>& fit) {
  ++calls;
  auto& trial = trials.emplace_back();
  trial.b = loss;
  trial.sMm = pathMm;
  trial.phase = phase;
  try {
    auto pair = fit();
    const auto validEndpoint = [](const FitResult& endpoint) {
      return std::isfinite(endpoint.ip.omega) && endpoint.ip.omega != 0.;
    };
    if (!validEndpoint(pair.rts) || (backward && (!pair.backward || !validEndpoint(*pair.backward))))
      throw std::runtime_error("Invalid conditional kick endpoint");
    trial.likelihood = evaluateFitLikelihood(pair.rts);
    trial.objectiveNll2 = trial.likelihood.nll2;
    if (!std::isfinite(trial.objectiveNll2))
      throw std::runtime_error("Nonfinite conditional kick score");
    if (pair.rts.chargedEcalStep) {
      trial.chargedEcalPredictedEnergy = pair.rts.chargedEcalPredictedEnergy;
      trial.chargedEcalResidual = pair.rts.chargedEcalResidual;
      trial.chargedEcalInnovationVariance = pair.rts.chargedEcalInnovationVariance;
      trial.chargedEcalChi2 = pair.rts.chargedEcalChi2;
    }
    trial.valid = true;
    return pair;
  } catch (const std::exception& e) {
    trial.error = e.what();
    trial.likelihood.nll2 = trial.objectiveNll2 = std::numeric_limits<double>::quiet_NaN();
    throw;
  }
}

namespace {
struct Point { double b, s; };
struct Evaluation {
  Point p;
  TrackLikelihoodResult score;
  std::shared_ptr<const GaussianTrackModel> model;
  bool profiled;
};

// One call path for every method, derivative probe, boundary check and final refit.
struct Objective {
  const ConditionalKickFit& fit;
  KickFitResult& result;
  std::map<std::pair<double,double>,double> scores;
  long long callLimit=std::numeric_limits<long long>::max();

  PairedFitResult evaluate(Point p, FreeLossTrialPhase phase, bool backward = false) {
    if (result.calls>=callLimit) throw std::runtime_error("Material-kick call limit");
    auto pair = result.evaluateTrial(p.b, p.s, phase, backward, [&] { return fit(p.s, p.b, backward); });
    scores[{p.b,p.s}] = result.trials.back().objectiveNll2;
    return pair;
  }
  Evaluation model(Point p) {
    auto pair=evaluate(p,FreeLossTrialPhase::Minimize);
    if (!pair.rts.gaussianModel) throw std::runtime_error("Missing conditional Gaussian chain");
    return {p,result.trials.back().likelihood,pair.rts.gaussianModel,bool(pair.rts.beamFsr)};
  }
  double value(Point p, FreeLossTrialPhase phase=FreeLossTrialPhase::Minimize) {
    auto it=scores.find({p.b,p.s});
    if (it!=scores.end()) return it->second;
    if (result.calls>=callLimit) throw std::runtime_error("Material-kick call limit");
    try { evaluate(p,phase); return result.trials.back().objectiveNll2; }
    catch (const std::exception&) { return std::numeric_limits<double>::infinity(); }
  }
};

struct Candidate { Point p; double value; };
// A finite native fit can still be a descending point or an isolated valid trial.
// Check both box faces and diagonal directions at the requested coordinate resolution.
bool locallyMinimal(Objective& f, Point p, double best, double maxB,
                    MaterialSearchRange range,double tolerance) {
  const double hb=1.e-4*maxB,hs=std::min(.05,.001*range.width());
  const int steps=range.width()>0. ? 1 : 0;
  for (int i=-1;i<=1;++i) for (int j=-steps;j<=steps;++j) {
    Point q{std::clamp(p.b+i*hb,0.,maxB),std::clamp(p.s+j*hs,range.lower,range.upper)};
    if (q.b==p.b && q.s==p.s) continue;
    const double value=f.value(q,FreeLossTrialPhase::LocalScan);
    if (!std::isfinite(value) || value<best-tolerance) return false;
  }
  return true;
}

Candidate fixedSite(Objective& f,const FreeLossSettings& controls,double s) {
  const double maxB=controls.maxLogLoss;
  const std::array<double,8> grid{0.,.005,.025,.1,.25,.5,.75,1.};
  std::size_t bestIndex=0;
  Candidate best{{0.,s},std::numeric_limits<double>::infinity()};
  auto eval=[&](double b,FreeLossTrialPhase phase=FreeLossTrialPhase::Minimize) {
    const double value=f.value({b,s},phase);
    if (value<best.value) best={{b,s},value};
    return value;
  };
  for (std::size_t i=0;i<grid.size();++i) {
    double before=best.value;eval(grid[i]*maxB,FreeLossTrialPhase::Scan);
    if (best.value<before) bestIndex=i;
  }
  if (!std::isfinite(best.value)) throw std::runtime_error("No finite fixed-site conditional fit");
  double lo=grid[bestIndex ? bestIndex-1 : 0]*maxB;
  double hi=grid[std::min(bestIndex+1,grid.size()-1)]*maxB;
  constexpr double tau=.6180339887498948482;
  double left=hi-tau*(hi-lo),right=lo+tau*(hi-lo);
  double fl=eval(left),fr=eval(right);
  while (hi-lo>1.e-6*maxB) {
    ++f.result.iterations;
    if (fl<=fr) {hi=right;right=left;fr=fl;left=hi-tau*(hi-lo);fl=eval(left);}
    else {lo=left;left=right;fl=fr;right=lo+tau*(hi-lo);fr=eval(right);}
  }
  if (!locallyMinimal(f,best.p,best.value,maxB,{s,s},controls.tolerance))
    throw std::runtime_error("Fixed-site normalized likelihood does not have a supported bounded minimum");
  return best;
}

// Nelder-Mead in unit-box coordinates. Repeated clipped vertices must also pass
// a physical-neighborhood test before they can qualify as a bounded minimum.
Candidate simplex(Objective& f,const FreeLossSettings& controls,MaterialSearchRange range,double startU) {
  struct Vertex {double b,u,value;};
  auto eval=[&](double b,double u) {
    b=std::clamp(b,0.,1.);u=std::clamp(u,0.,1.);
    return Vertex{b,u,f.value({b*controls.maxLogLoss,range.at(u)})};
  };
  std::array<Vertex,3> v{eval(.05,startU),eval(.10,startU),eval(.05,startU+.08)};
  for (unsigned iter=0;iter<controls.maxCallsPerStart;++iter) {
    ++f.result.iterations;
    std::sort(v.begin(),v.end(),[](auto a,auto b){return a.value<b.value;});
    const auto a=v[0],b=v[1],c=v[2];
    if (!std::isfinite(a.value)) throw std::runtime_error("No finite initial SIMPLEX vertex");
    if (c.value-a.value<controls.tolerance &&
        std::max({std::abs(a.b-b.b),std::abs(a.b-c.b),std::abs(a.u-b.u),std::abs(a.u-c.u)})<1.e-4) {
      Point p{a.b*controls.maxLogLoss,range.at(a.u)};
      if (!locallyMinimal(f,p,a.value,controls.maxLogLoss,range,controls.tolerance))
        throw std::runtime_error("Collapsed SIMPLEX fails bounded likelihood stationarity");
      return {p,a.value};
    }
    const double mb=.5*(a.b+b.b),mu=.5*(a.u+b.u);
    auto move=[&](double k){return eval(mb+k*(mb-c.b),mu+k*(mu-c.u));};
    const auto reflection=move(1.);
    if (reflection.value<a.value) {
      const auto expansion=move(2.);
      v[2]=expansion.value<reflection.value ? expansion : reflection;
    } else if (reflection.value<b.value) v[2]=reflection;
    else {
      const bool outside=reflection.value<c.value;
      const auto contraction=move(outside ? .5 : -.5);
      if (contraction.value<(outside ? reflection.value : c.value)) v[2]=contraction;
      else {v[1]=eval(.5*(a.b+b.b),.5*(a.u+b.u));v[2]=eval(.5*(a.b+c.b),.5*(a.u+c.u));}
    }
  }
  throw std::runtime_error("SIMPLEX iteration limit");
}

// Conditional deviations are referred to a different prediction at each trial.
// Transport their unconditional mean to express all probes in the same measured coordinates.
struct Moments {
  std::vector<TMatrixD> mean, residual;
  explicit Moments(const GaussianTrackModel& m) {
    if (m.hits.empty() || m.transitions.size()+1!=m.hits.size() || m.seedCovariance.GetNrows()!=5)
      throw std::runtime_error("Incomplete conditional five-dimensional model");
    TMatrixD location(5,1);
    for (std::size_t i=0;i<m.hits.size();++i) {
      if (i) {
        const auto& edge=m.transitions[i-1];
        location=edge.transport*(location+edge.sourceShift);
      }
      mean.push_back(location);
      residual.push_back(m.hits[i].residual-m.hits[i].derivative*location);
    }
  }
};

// Vary ONLY the measurement covariance of the marginal model, holding every
// measurement's unconditional mean fixed. This differentiates log det S and
// d^T S^-1 d with respect to S; the native joint update supplies the mean term.
double covarianceObjective(const Evaluation& evaluation, const Moments& nominal) {
  auto m=*evaluation.model;
  if (m.hits.size()!=nominal.residual.size()) throw std::runtime_error("Kick probe changed observation topology");
  for (std::size_t i=0;i<m.hits.size();++i) {
    if (m.hits[i].residual.GetNrows()!=nominal.residual[i].GetNrows())
      throw std::runtime_error("Kick probe changed observation dimensions");
    m.hits[i].residual=nominal.residual[i];
    if (i) m.transitions[i-1].sourceShift.Zero();
  }
  double value=conditionalLikelihood(m).nll2;
  // Floating FSR has an extra profiled ECAL factor outside the tracking chain.
  if (evaluation.profiled) value+=evaluation.score.nll2-conditionalLikelihood(*evaluation.model).nll2;
  return value;
}
struct Derivative {
  std::vector<TMatrixD> state, residual;
  double covarianceScore=0, fullScore=0;
};
Derivative derivative(const Evaluation& low, const Evaluation& high, double range, const Moments& nominal) {
  const Moments left(*low.model), right(*high.model);
  Derivative d;
  d.covarianceScore=(covarianceObjective(high,nominal)-covarianceObjective(low,nominal))/range;
  d.fullScore=(high.score.nll2-low.score.nll2)/range;
  for (std::size_t i=0;i<nominal.mean.size();++i) {
    d.state.push_back((1./range)*(right.mean.at(i)-left.mean.at(i)));
    d.residual.push_back((1./range)*(right.residual.at(i)-left.residual.at(i)));
  }
  return d;
}
struct JointState { TMatrixD mean{7,1}, covariance{7,7}; edm4hep::Vector3d pivot{}; };

// Project the affine material posterior onto the box in its own information metric.
TMatrixD constrained(const TMatrixD& mean, const TMatrixD& cov,
                     const std::array<double,2>& lower,const std::array<double,2>& upper) {
  const auto information=inverseCovariance(cov);
  auto best=mean; double cost=std::numeric_limits<double>::infinity();
  for (int a=-1;a<=1;++a) for (int b=-1;b<=1;++b) {
    auto p=mean;
    if (a>=0) p(0,0)=a ? upper[0] : lower[0];
    if (b>=0) p(1,0)=b ? upper[1] : lower[1];
    if (a>=0 && b<0) p(1,0)+=cov(1,0)/cov(0,0)*(p(0,0)-mean(0,0));
    if (b>=0 && a<0) p(0,0)+=cov(0,1)/cov(1,1)*(p(1,0)-mean(1,0));
    if (p(0,0)<lower[0] || p(0,0)>upper[0] || p(1,0)<lower[1] || p(1,0)>upper[1]) continue;
    const auto delta=p-mean;
    const double q=(transpose(delta)*information*delta)(0,0);
    if (q<cost) {cost=q;best=p;}
  }
  if (!std::isfinite(cost)) throw std::runtime_error("Invalid constrained 7D proposal");
  return best;
}

// Native joint filtering and RTS with static increments db/maxB, ds/L.
// The unit step covariance is Levenberg damping centered on zero displacement
// at EVERY iteration. It never enters the physical model or reported likelihood.
TMatrixD jointProposal(const GaussianTrackModel& m, const Moments& nominal,
    const std::array<Derivative,2>& d, const std::array<double,2>& lower,
    const std::array<double,2>& upper) {
  JointState live;
  live.covariance.UnitMatrix(); live.covariance.SetSub(0,0,m.seedCovariance);
  std::vector<JointState> predicted, filtered;
  std::vector<TMatrixD> transport, noise;
  for (std::size_t i=0;i<m.hits.size();++i) {
    if (i) {
      const auto& e=m.transitions[i-1];
      TMatrixD f(7,7),q(7,7); f.UnitMatrix(); f.SetSub(0,0,e.transport); q.SetSub(0,0,e.noise);
      for (int j=0;j<2;++j) if (!d[j].state.empty())
        f.SetSub(0,5+j,d[j].state[i]-e.transport*d[j].state[i-1]);
      live.mean=f*live.mean;
      live.covariance=f*live.covariance*transpose(f)+q;
      validateCovariance(live.covariance);
      transport.push_back(std::move(f)); noise.push_back(std::move(q));
    }
    predicted.push_back(live);
    const auto& hit=m.hits[i];
    TMatrixD h(hit.derivative.GetNrows(),7); h.SetSub(0,0,hit.derivative);
    for (int j=0;j<2;++j) if (!d[j].state.empty())
      h.SetSub(0,5+j,(-1.)*(d[j].residual[i]+hit.derivative*d[j].state[i]));
    GaussianHitModel measurement{h,hit.noise,nominal.residual[i]-h*live.mean};
    ScalarMeasurementSite site(live,measurement);
    if (!site.Filter()) throw std::runtime_error("Native joint KalTest update failed");
    const auto& updated=site.GetState(TVKalSite::kFiltered);
    live.mean=updated; live.covariance=updated.GetCovMat(); validateCovariance(live.covariance);
    filtered.push_back(live);
  }
  const auto staticCov=live.covariance.GetSub(5,6,5,6);
  const auto staticMean=live.mean.GetSub(5,6,0,0);
  TMatrixD correction(2,1);
  for (int j=0;j<2;++j) correction(j,0)=d[j].covarianceScore;
  const auto step=constrained(staticMean-.5*(staticCov*correction),staticCov,lower,upper);
  live.mean+=live.covariance.GetSub(0,6,5,6)*inverseCovariance(staticCov)*(step-staticMean);
  for (int i=static_cast<int>(filtered.size())-2;i>=0;--i) {
    const auto& f=transport[i]; const auto& prev=filtered[i]; const auto& next=predicted[i+1];
    const auto gain=prev.covariance*transpose(f)*inverseCovariance(next.covariance);
    live.mean=prev.mean+gain*(live.mean-next.mean);
    TMatrixD complement(7,7); complement.UnitMatrix(); complement-=gain*f;
    live.covariance=complement*prev.covariance*transpose(complement)+gain*(noise[i]+live.covariance)*transpose(gain);
    validateCovariance(live.covariance);
    if (std::abs(live.mean(5,0)-step(0,0))>1.e-5 || std::abs(live.mean(6,0)-step(1,0))>1.e-5)
      throw std::runtime_error("Inconsistent static material state in joint RTS");
  }
  return live.mean.GetSub(5,6,0,0);
}

Candidate iterate(Objective& f,const MaterialKickPath& path,const FreeLossSettings& controls,
                  MaterialSearchRange range,std::optional<double> fixedS,double startU) {
  const double maxB=controls.maxLogLoss;
  const double length=range.width();
  Point p{.05*maxB,fixedS.value_or(range.at(startU))};
  const int firstCall=f.result.calls;
  for (;;) {
    if (static_cast<unsigned>(f.result.calls-firstCall)>=controls.maxCallsPerStart)
      throw std::runtime_error("Iterated 7D call limit");
    ++f.result.iterations;
    auto center=f.model(p);
    const Moments nominal(*center.model);
    std::array<Derivative,2> d;
    std::array<double,2> lower{-p.b/maxB,0.},upper{1.-p.b/maxB,0.};
    std::optional<Point> across;
    for (int j=0;j<(fixedS ? 1 : 2);++j) {
      double scale=j ? length : maxB;
      double x=j ? p.s : p.b;
      double h=j ? std::min(.05,1.e-3*length) : std::min(1.e-4,1.e-3*maxB);
      Point low=p,high=p;
      double lo=std::max(j ? range.lower : 0.,x-h),hi=std::min(j ? range.upper : maxB,x+h);
      if (j) {
        lower[1]=(range.lower-p.s)/length; upper[1]=(range.upper-p.s)/length;
        // A separate neutral observation moves to a different node across a hit.
        // Probe each smooth interval locally and compare the other side explicitly.
        const auto owner=path.owner(p.s);
        if (path.owner(lo)!=owner) {across=Point{p.b,lo};lo=p.s;}
        if (path.owner(hi)!=owner) {across=Point{p.b,hi};hi=p.s;}
        low.s=lo; high.s=hi;
      } else {low.b=lo; high.b=hi;}
      if (hi>lo) {
        auto left=lo==x ? center : f.model(low);
        auto right=hi==x ? center : f.model(high);
        d[j]=derivative(left,right,(hi-lo)/scale,nominal);
      } else {lower[j]=0.;upper[j]=0.;}
    }
    auto step=jointProposal(*center.model,nominal,d,lower,upper);
    // Test the normalized score's first-order condition in all feasible directions.
    // The projected step must be small in expected NLL gain as well as stationary.
    double gain=0.;
    bool stationary=true;
    for (int j=0;j<2;++j) {
      gain-=d[j].fullScore*step(j,0);
      const double feasible=std::clamp(-d[j].fullScore,lower[j],upper[j]);
      const double resolution=j ? std::min(1.,.05/std::max(length,1.e-10)) : 1.e-4;
      if (std::abs(feasible)>1.e-12 && std::abs(d[j].fullScore)*std::min(resolution,std::abs(feasible))>controls.tolerance)
        stationary=false;
    }
    if (across && f.value(*across)<center.score.nll2-controls.tolerance) {p=*across;continue;}
    if (stationary && std::abs(gain)<=controls.tolerance &&
        locallyMinimal(f,p,center.score.nll2,maxB,range,controls.tolerance))
      return {p,center.score.nll2};
    if (!(gain>0.) || !std::isfinite(gain)) throw std::runtime_error("Joint proposal fails normalized-score descent");
    bool accepted=false;
    for (double alpha=1.;alpha>=1./1024.;alpha*=.5) {
      auto next=[&](double x,double dx) {
        // Land exactly on an active box face even after roundoff in the RTS sweep.
        const double u=x+alpha*dx;
        if (u<=1.e-12) return 0.;
        if (u>=1.-1.e-12) return 1.;
        return u;
      };
      Point trial{maxB*next(p.b/maxB,step(0,0)),
                  fixedS ? *fixedS : range.at(next((p.s-range.lower)/length,step(1,0)))};
      if (f.value(trial)<=center.score.nll2-1.e-4*alpha*gain) {p=trial;accepted=true;break;}
    }
    if (!accepted) throw std::runtime_error("Joint proposal failed normalized-score line search");
  }
}
} // namespace

KickFitResult solveMaterialKick(const MaterialKickPath& path,const ConditionalKickFit& fit,
    const FreeLossSettings& controls,KickSolver solver,std::optional<double> fixedSMm,bool runBackward) {
  KickFitResult result;
  try {
    if (!std::isfinite(controls.maxLogLoss) || controls.maxLogLoss<=0. || controls.maxLogLoss>5. ||
        !controls.maxCallsPerStart || !std::isfinite(controls.tolerance) || controls.tolerance<=0.)
      throw std::invalid_argument("Invalid material-kick optimization controls");
    if (solver==KickSolver::FixedSite && !fixedSMm) throw std::invalid_argument("FixedSite needs a physical location");
    if (fixedSMm) path.owner(*fixedSMm);
    const auto range=fixedSMm ? MaterialSearchRange{*fixedSMm,*fixedSMm} : path.searchRange();
    Objective objective{fit,result,{}};
    std::optional<Candidate> best;
    std::string lastError;
    auto attempt=[&](std::optional<double> site,double start) {
      ++result.attempts;
      objective.callLimit=result.calls+static_cast<long long>(controls.maxCallsPerStart);
      try {
        auto candidate=solver==KickSolver::Iterated7D
            ? iterate(objective,path,controls,range,site,start)
            : site ? fixedSite(objective,controls,*site) : simplex(objective,controls,range,start);
        if (site && !fixedSMm && solver==KickSolver::ContinuousSimplex &&
            !locallyMinimal(objective,candidate.p,candidate.value,controls.maxLogLoss,range,controls.tolerance))
          throw std::runtime_error("Boundary SIMPLEX candidate fails full physical neighborhood check");
        ++result.converged;
        if (!best || candidate.value<best->value) best=candidate;
      } catch (const std::exception& e) {lastError=e.what();}
      objective.callLimit=std::numeric_limits<long long>::max();
    };
    if (fixedSMm) attempt(*fixedSMm,0.);
    else if (solver==KickSolver::DiscreteScan) {
      for (double s : path.sites(range)) attempt(s,0.);
    } else {
      for (double start : {.1,.5,.9}) attempt(std::nullopt,start);
      // Include both boundary faces, then check whether an inward move helps.
      if (solver==KickSolver::ContinuousSimplex) {
        attempt(range.lower,0.);attempt(range.upper,0.);
      } else {
        // Free s while iterating from the two actual faces (one-sided derivatives).
        attempt(std::nullopt,0.);attempt(std::nullopt,1.);
      }
    }
    if (!best) {
      for (auto it=result.trials.rbegin();it!=result.trials.rend();++it) if (!it->valid) {
        lastError+=" (conditional fit: "+it->error+")"; break;
      }
      throw std::runtime_error("No converged material-kick minimum: "+lastError);
    }
    auto pair=objective.evaluate(best->p,FreeLossTrialPhase::Repeat,runBackward);
    const auto score=result.trials.back().likelihood;
    if (std::abs(score.nll2-best->value)>1.e-7)
      throw std::runtime_error("Conditional material-kick minimum did not reproduce");
    result.status=2; result.fitted=std::move(pair); result.likelihood=score;
    result.b=best->p.b; result.sMm=best->p.s; result.locationActive=result.b>0.;
  } catch (const std::exception& e) {result.error=e.what();}
  return result;
}

KickFitResult fitMaterialKick(const BreakpointFitter& fitter,const std::vector<edm4hep::TrackerHit>& hits,
    const FitSettings& observations,const FreeLossSettings& controls,KickSolver solver,
    std::optional<double> fixedSMm,bool runBackward) {
  try {
    MaterialKickPath path(hits);
    return solveMaterialKick(path,[&](double s,double b,bool back) {
      return fitter.fitConditional(hits,observations,s,b,back);
    },controls,solver,fixedSMm,runBackward);
  } catch (const std::exception& e) {KickFitResult failed;failed.error=e.what();return failed;}
}
} // namespace breakpoint
