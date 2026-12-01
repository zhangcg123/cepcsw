#include "Null110Reference.h"
#include "edm4hep/TrackState.h"
#include "TTree.h"
#include <algorithm>
#include <cassert>
#include <cmath>

int main() {
  TTree tree("tracks","tracks");
  breakpoint::Null110Reference tuple;
  const std::string prefix="bp110_no_ebrem_no_fsr_";
  tuple.book(tree,prefix);
  edm4hep::TrackState state{};
  state.location=edm4hep::TrackState::AtIP;
  state.D0=1; state.phi=2; state.omega=3; state.Z0=4; state.tanLambda=5; state.time=6;
  state.referencePoint={7,8,9};
  for (std::size_t i=0;i<state.covMatrix.size();++i) state.covMatrix[i]=i+.25f;

  tuple.status=tuple.pointCount=1;
  tuple.kind={0}; tuple.hit={-1}; tuple.setup={110};
  tuple.resolvedEcalSum={1};
  tuple.appendIP(&state);
  tree.Fill();
  tuple.reset();
  tree.Fill();  // Unprocessed track.
  tuple.appendIP(nullptr);
  tree.Fill();  // Attempted fit without an IP endpoint.

  int status=0;
  std::vector<int> kinds,setups,locations,resolved;
  std::vector<double> parameters,covariance,reference,time;
  auto* k=&kinds; auto* s=&setups; auto* l=&locations; auto* sum=&resolved;
  auto* p=&parameters; auto* c=&covariance; auto* r=&reference; auto* t=&time;
  auto read=[&](const char* suffix,auto* address) {
    assert(tree.SetBranchAddress((prefix+suffix).c_str(),address)>=0);
  };
  read("status",&status); read("kind",&k); read("setup",&s);
  read("electron_ip_parameters",&p); read("electron_ip_covariance",&c);
  read("ip_reference_point",&r); read("ip_time",&t); read("ip_location",&l);
  read("resolved_ecal_sum_applied",&sum);
  tree.GetEntry(0);
  assert(status==1 && kinds==std::vector<int>{0} && setups==std::vector<int>{110});
  assert((parameters==std::vector<double>{1,2,3,4,5}));
  assert((reference==std::vector<double>{7,8,9}));
  assert(covariance.size()==21);
  for (std::size_t i=0;i<covariance.size();++i) assert(covariance[i]==i+.25);
  assert(time==std::vector<double>{6} && locations==std::vector<int>{edm4hep::TrackState::AtIP});
  assert(resolved==std::vector<int>{1});
  tree.GetEntry(1);
  assert(status==0 && kinds.empty() && setups.empty() && resolved.empty());
  assert(parameters.empty() && covariance.empty() && reference.empty() && time.empty() && locations.empty());
  tree.GetEntry(2);
  assert(parameters.size()==5 && covariance.size()==21 && reference.size()==3 && time.size()==1);
  for (const auto* values : {p,c,r,t})
    assert(std::all_of(values->begin(), values->end(), [](double x){return std::isnan(x);}));
  assert(locations==std::vector<int>{-1});
  tree.ResetBranchAddresses();
}
