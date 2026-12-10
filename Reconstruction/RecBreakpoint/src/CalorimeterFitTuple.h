#ifndef RECBREAKPOINT_CALORIMETER_FIT_TUPLE_H
#define RECBREAKPOINT_CALORIMETER_FIT_TUPLE_H

#include "BeamSpotFsrTuple.h"
#include "CaloStateTuple.h"
#include "RtsTrackTuple.h"
#include "FreeLossTuple.h"
#include "LikelihoodTuple.h"
#include "Null110Reference.h"
#include <array>

namespace breakpoint {
// One calorimeter observation's results; inputs and tracker fits stay shared.
struct CalorimeterFitTuple {
  static constexpr const char* prefixes[] = {
    "beam_spot_ordinary_", "beam_spot_free_loss_",
    "charged_ecal_ordinary_", "charged_ecal_free_loss_",
    "neutral_ecal_ordinary_", "neutral_ecal_free_loss_"
  };
  Null110Reference null110;
  FsrFamilyTuple fsrOnly110;
  double fsrOnlyEnergy=FsrFamilyTuple::missing, fsrOnlyError=FsrFamilyTuple::missing;
  int fsrOnlyResolvedSum=0, fsrOnlyDimensions=0;
  BeamSpotFsrTuple fsr;
  std::array<RtsTrackTuple,6> tracks;
  std::array<CaloStateTuple,6> calo;
  std::array<LikelihoodTuple,3> likelihood;
  std::array<FreeLossTuple,3> optimization;
  std::array<int,6> status{},mask{},requestedMask{};
  std::array<std::string,6> error;

  // Publish one scalar per track for likelihood comparisons.
  double nullScore = FsrFamilyTuple::missing;
  int nullMask = 0;
  bool nullScoreValid = false, fsrScoreValid = false;
  bool materialScoreValid = false, materialFsrScoreValid = false;
  bool materialFsrOptimized = false;

  void prepareScores();

  void book(TTree& tree, bool fsrEnabled);
  void reset(int finalMaterialStage, const FreeLossSettings& controls);
};
}
#endif
