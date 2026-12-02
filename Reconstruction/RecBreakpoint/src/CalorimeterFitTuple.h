#ifndef RECBREAKPOINT_CALORIMETER_FIT_TUPLE_H
#define RECBREAKPOINT_CALORIMETER_FIT_TUPLE_H

#include "BeamSpotFsrTuple.h"
#include "CaloStateTuple.h"
#include "FitPairTuple.h"
#include "FreeLossTuple.h"
#include "LikelihoodTuple.h"
#include "Null110Reference.h"
#include "TTree.h"
#include <array>
#include <cmath>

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
  std::array<FitPairTuple,6> tracks;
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

  void prepareScores() {
    const auto valid = [](double score, int actualMask, bool fitted) {
      return fitted && actualMask == 3 && std::isfinite(score);
    };
    nullScore = null110.nll2.size()==1 ? null110.nll2.front() : FsrFamilyTuple::missing;
    nullMask = null110.actualMask.size()==1 ? null110.actualMask.front() : 0;
    nullScoreValid = valid(nullScore,nullMask,
        null110.fitStatus.size()==1 && null110.fitStatus.front()==2);
    fsrScoreValid = valid(fsrOnly110.nll2,fsrOnly110.mask,fsrOnly110.status==2);
    materialScoreValid = valid(optimization[1].minus2LogLikelihood(),mask[3],
        optimization[1].applied() && tracks[3].status()==2 && status[3]==2);
    const auto& both = fsr.families[2];
    materialFsrScoreValid = valid(both.nll2,both.mask,both.status==2 && materialFsrOptimized);
  }

  void book(TTree& tree, const std::string& prefix, bool fsrEnabled, bool primary, bool fullDiagnostics = true) {
    if (fullDiagnostics) {
      const auto name = prefix+"bp110_no_ebrem_no_fsr_";
      null110.book(tree,name);
      tree.Branch((name+"minus2_log_likelihood").c_str(),&nullScore);
      tree.Branch((name+"constraint_mask").c_str(),&nullMask);
      tree.Branch((name+"score_valid").c_str(),&nullScoreValid);
    }
    if (fsrEnabled) {
      fsr.book(tree,prefix,primary);
      tree.Branch((prefix+ebremAndFsr110Prefix+"score_valid").c_str(),&materialFsrScoreValid);
      if (primary) {
        tree.Branch((prefix+ebremAndFsr110Prefix+"rts_index").c_str(),&fsr.families[2].rtsIndex);
        tree.Branch((prefix+"neutral_ecal_free_loss_fsr_rts_index").c_str(),&fsr.families[3].rtsIndex);
      }
    }
    if (fsrEnabled && fullDiagnostics) {
      const auto name = prefix+"bp110_fsr_only_";
      fsrOnly110.book(tree,name,FsrTupleLayout::FsrOnly110);
      if (primary) tree.Branch((name+"rts_index").c_str(),&fsrOnly110.rtsIndex);
      tree.Branch((name+"score_valid").c_str(),&fsrScoreValid);
      tree.Branch((name+"ecal_observed_energy").c_str(),&fsrOnlyEnergy);
      tree.Branch((name+"ecal_observed_error").c_str(),&fsrOnlyError);
      tree.Branch((name+"resolved_ecal_sum_applied").c_str(),&fsrOnlyResolvedSum);
      tree.Branch((name+"measurement_dimensions").c_str(),&fsrOnlyDimensions);
    }
    for (std::size_t i=primary ? 0 : 2;i<tracks.size();++i) {
      if (!fullDiagnostics && i%2==0) continue; // Ordinary tracks are shared by all material solvers.
      const bool material110 = i==3;
      const auto name=prefix+(material110 ? "bp110_ebrem_only_" : prefixes[i]);
      tracks[i].book(tree,name,false,primary,fullDiagnostics,material110);
      calo[i].book(tree,name+"rts_");
      if (i%2==0) likelihood[i/2].book(tree,name+"likelihood_");
      tree.Branch((name+"constraint_status").c_str(),&status[i]);
      tree.Branch((name+"constraint_mask").c_str(),&mask[i]);
      tree.Branch((name+"constraint_requested_mask").c_str(),&requestedMask[i]);
      tree.Branch((name+"constraint_error").c_str(),&error[i]);
      if (i%2) optimization[i/2].book(tree,material110 ? name : name+"optimizer_",fullDiagnostics,material110);
      if (material110) tree.Branch((name+"score_valid").c_str(),&materialScoreValid);
    }
  }
  void reset(int finalMaterialStage, const FreeLossSettings& controls) {
    null110.reset();fsr.reset();fsrOnly110=FsrFamilyTuple{};
    materialFsrOptimized=false;
    fsrOnlyEnergy=fsrOnlyError=FsrFamilyTuple::missing;
    fsrOnlyResolvedSum=fsrOnlyDimensions=0;
    for (std::size_t i=0;i<tracks.size();++i) {
      tracks[i].reset();calo[i].reset();
      if (i%2==0) likelihood[i/2].reset();
      if (i%2) optimization[i/2].reset(int(i/2)==finalMaterialStage,controls);
      status[i]=mask[i]=requestedMask[i]=0;error[i].clear();
    }
  }
};
}
#endif
