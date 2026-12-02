#include "SevenDimensionalFit.h"
#include "MaterialKickPath.h"
#include "edm4hep/TrackerHitCollection.h"
#include <cassert>
#include <iostream>

using namespace breakpoint;
namespace {
PairedFitResult fixture(double s,double b,bool backward,bool zero=false,double targetS=65.) {
  auto m=std::make_shared<GaussianTrackModel>();
  m->seedCovariance.ResizeTo(5,5);m->seedCovariance.UnitMatrix();m->seedCovariance*=.002;
  for (int i=0;i<3;++i) {
    const int dim=i==1 ? 2 : 1;
    GaussianHitModel hit{TMatrixD(dim,5),TMatrixD(dim,dim),TMatrixD(dim,1)};
    hit.derivative(0,0)=1.;hit.noise(0,0)=.006;
    if (dim==2) {
      hit.derivative(1,3)=1.;hit.noise(1,1)=.012;
      hit.noise(0,1)=hit.noise(1,0)=.001;
    }
    hit.residual(0,0)=i==0 ? 0. : zero ? -.25 : i==1 ? .35 : .35*(1.+targetS/100.);
    m->hits.push_back(hit);
    if (!i) continue;
    GaussianTransitionModel edge{TMatrixD(5,5),TMatrixD(5,5),TMatrixD(5,1)};
    edge.transport.UnitMatrix();edge.noise(0,0)=.001;
    edge.sourceShift(0,0)=i==1 ? b : b*s/100.;
    m->transitions.push_back(edge);
  }
  PairedFitResult out;out.rts.kickSMm=s;out.rts.gaussianModel=m;
  out.rts.smoothedChi2Status=1;out.rts.ip.omega=.003;
  if (backward) out.backward=out.rts;
  return out;
}
bool close(double x,double y,double tol) {return std::abs(x-y)<tol;}
}
int main() {
  edm4hep::TrackerHitCollection owned;
  std::vector<edm4hep::TrackerHit> hits;
  for (double x : {0.,50.,100.,200.}) {
    auto h=owned.create();h.setPosition({x,0.,0.});hits.push_back(h);
  }
  MaterialKickPath path(hits);
  FreeLossSettings controls;controls.maxCallsPerStart=400;controls.tolerance=1.e-6;
  ConditionalKickFit model=[](double s,double b,bool back){return fixture(s,b,back);};
  auto fit=[&](KickSolver solver,std::optional<double> fixedS) {
    auto r=solveMaterialKick(path,model,controls,solver,fixedS,true);
    if (!r.fitted) {
      for (const auto& t : r.trials) if (!t.valid) {std::cerr<<t.error<<"\n";break;}
      throw std::runtime_error(r.error);
    }
    assert(r.status==2 && r.fitted->backward && r.locationActive);
    assert(r.calls==int(r.trials.size()) && r.trials.back().phase==FreeLossTrialPhase::Repeat);
    assert(r.likelihood.nll2==evaluateFitLikelihood(r.fitted->rts).nll2);
    return r;
  };
  const auto simplex=fit(KickSolver::ContinuousSimplex,{}), joint=fit(KickSolver::Iterated7D,{});
  if (!close(simplex.sMm,65.,.2) || !close(joint.sMm,65.,.2))
    std::cerr<<"Expected s=65 mm, got SIMPLEX "<<simplex.sMm<<" and iterated 7D "<<joint.sMm<<"\n";
  assert(close(simplex.sMm,65.,.2) && close(joint.sMm,65.,.2));
  assert(close(simplex.b,.35,.001) && close(joint.b,.35,.001));
  assert(joint.iterations>0 && joint.minuitStatus==-99 && simplex.minuitStatus==-99);
  const auto scan=fit(KickSolver::DiscreteScan,{});
  assert(scan.sMm==50. && scan.likelihood.nll2>joint.likelihood.nll2);
  const auto range=path.searchRange();
  const ConditionalKickFit outer=[](double s,double b,bool back){return fixture(s,b,back,false,165.);};
  for (auto solver : {KickSolver::DiscreteScan,KickSolver::ContinuousSimplex,KickSolver::Iterated7D}) {
    const auto result=solveMaterialKick(path,outer,controls,solver,std::nullopt,false);
    if (!result.fitted) throw std::runtime_error(result.error);
    assert(result.sMm>path.atHit(2));
    if (solver!=KickSolver::DiscreteScan) assert(close(result.sMm,165.,.2));
    for (const auto& trial : result.trials) assert(trial.sMm>=range.lower && trial.sMm<=range.upper);
  }
  const MaterialKickPath ecalPath(hits,50.);
  const auto ecalRange=ecalPath.searchRange();
  assert(ecalRange.lower==range.lower && ecalRange.upper==245.);
  assert(ecalPath.owner(199.)==2 && ecalPath.owner(200.)==3);
  assert(ecalPath.owner(245.)==3 && ecalPath.offset(245.)==45.);
  const ConditionalKickFit gap=[](double s,double b,bool back){return fixture(s,b,back,false,235.);};
  for (auto solver : {KickSolver::DiscreteScan,KickSolver::ContinuousSimplex,KickSolver::Iterated7D}) {
    const auto result=solveMaterialKick(ecalPath,gap,controls,solver,std::nullopt,false);
    if (!result.fitted) throw std::runtime_error(result.error);
    assert(ecalPath.owner(result.sMm)==3);
    if (solver!=KickSolver::DiscreteScan) assert(close(result.sMm,235.,.2));
    for (const auto& trial : result.trials) assert(trial.sMm>=ecalRange.lower && trial.sMm<=ecalRange.upper);
  }
  for (auto solver : {KickSolver::FixedSite,KickSolver::DiscreteScan,KickSolver::ContinuousSimplex,KickSolver::Iterated7D}) {
    const auto fixed=fit(solver,50.);
    assert(fixed.sMm==50. && close(fixed.b,scan.b,.001) && close(fixed.likelihood.nll2,scan.likelihood.nll2,1.e-5));
  }
  assert(evaluateFitLikelihood(model(0.,0.,false).rts).nll2==evaluateFitLikelihood(model(73.,0.,false).rts).nll2);
  const auto noLoss=solveMaterialKick(path,[](double s,double b,bool back){return fixture(s,b,back,true);},
                                       controls,KickSolver::Iterated7D,{},false);
  assert(noLoss.status==2 && noLoss.b==0. && !noLoss.locationActive);
  // Pure covariance signal: the normalized optimum is V=1 for residual one.
  // Omitting log det V would instead drive b to its upper bound.
  ConditionalKickFit covariance=[](double s,double b,bool back) {
    auto pair=fixture(s,b,back); auto m=std::make_shared<GaussianTrackModel>(*pair.rts.gaussianModel);
    m->hits.resize(1);m->transitions.clear();auto& h=m->hits.front();
    h.derivative.Zero();h.noise(0,0)=.3+2.*b;h.residual(0,0)=1.;pair.rts.gaussianModel=m;return pair;
  };
  const auto normalized=solveMaterialKick(path,covariance,controls,KickSolver::Iterated7D,20.,false);
  assert(normalized.status==2 && close(normalized.b,.35,.001));
  const auto rejected=solveMaterialKick(path,[](double,double,bool)->PairedFitResult {throw std::runtime_error("invalid fixture");},
                                         controls,KickSolver::Iterated7D,{},false);
  assert(rejected.status<0 && !rejected.fitted && rejected.converged==0 && !rejected.trials.empty() && !rejected.trials.front().valid);
  controls.maxCallsPerStart=1;
  auto limited=solveMaterialKick(path,model,controls,KickSolver::Iterated7D,{},false);
  assert(limited.status<0 && !limited.fitted && limited.calls==limited.attempts);
  std::cout<<"PASS fixed-site, discrete, continuous, joint 7D, logdet-only optimum, zero-loss invariance, failures\n";
}
