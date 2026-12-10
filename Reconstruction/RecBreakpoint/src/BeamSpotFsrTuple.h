#ifndef BP_BEAM_SPOT_FSR_TUPLE_H
#define BP_BEAM_SPOT_FSR_TUPLE_H
#include "BeamSpotFsrFitter.h"
#include <array>
#include <limits>
#include <string>

class TTree;

namespace breakpoint {
enum class FsrTupleLayout { Diagnostic, FsrOnly110, EbremAndFsr110 };
inline constexpr const char* ebremAndFsr110Prefix = "bp110_ebrem_and_fsr_";

struct FsrFamilyTuple {
  static constexpr double missing=std::numeric_limits<double>::quiet_NaN();
  int status=0,mask=0,active=0,direction=0;
  int rtsIndex=-1;
  double kickSMm=missing, materialB=missing;
  double energy=missing,variance=missing,px=missing,py=missing,pz=missing;
  double primary=missing,neutral=missing,closure=missing,materialClosure=missing,nll2=missing;
  std::vector<double> electronIp,electronP4,jointIpEnergy,jointP4;
  std::vector<int> materialIntervals;
  std::vector<double> materialLosses, materialPathLengths;
  std::string error;
  void book(TTree& tree,const std::string& prefix, FsrTupleLayout layout=FsrTupleLayout::Diagnostic);
  void assignElectron(const edm4hep::TrackState& ip,int state=1);
  void assign(const BeamSpotFsrResult& result,int actualMask,int state=2);
};
struct BeamSpotFsrTuple {
  std::array<FsrFamilyTuple,4> families;
  void book(TTree& tree);
  void reset();
  void assignElectron(int i,const edm4hep::TrackState& ip,int state=1);
  void assign(int i,const BeamSpotFsrResult& result,int actualMask,int state=2);
};
}
#endif
