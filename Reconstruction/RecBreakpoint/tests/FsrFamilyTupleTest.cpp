#include "BeamSpotFsrTuple.h"
#include "CalorimeterFitTuple.h"
#include "TFile.h"
#include "TLeaf.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
void checkSharedCalorimeterTuple() {
  TTree tree("shared","shared");
  breakpoint::CalorimeterFitTuple primary,ecal;
  primary.book(tree,"",true,true);ecal.book(tree,"ecal_only_",true,false);
  assert(tree.GetBranch("beam_spot_free_loss_rts_index"));
  assert(tree.GetBranch("ecal_only_bp110_ebrem_only_electron_ip_parameters"));
  assert(tree.GetBranch("ecal_only_bp110_no_ebrem_no_fsr_minus2_log_likelihood"));
  assert(tree.GetBranch("ecal_only_bp110_fsr_only_fsr_photon_energy_gev"));
  assert(tree.GetBranch("ecal_only_neutral_ecal_free_loss_fsr_electron_p4"));
  assert(!tree.GetBranch("ecal_only_bp110_ebrem_only_rts_index"));
  assert(!tree.GetBranch("ecal_only_beam_spot_free_loss_rts_pt"));
  assert(!tree.GetBranch("ecal_only_free_loss_fsr_status"));
  for (const std::string hypothesis : {"bp110_fsr_only_", "bp110_ebrem_and_fsr_", "neutral_ecal_free_loss_fsr_"}) {
    assert(tree.GetBranch((hypothesis + "rts_index").c_str()));
    assert(!tree.GetBranch(("ecal_only_" + hypothesis + "rts_index").c_str()));
  }
  for (const std::string hypothesis : {"no_ebrem_no_fsr", "fsr_only", "ebrem_only", "ebrem_and_fsr"}) {
    const std::string prefix = "bp110_" + hypothesis + "_";
    for (const char* field : {"minus2_log_likelihood", "score_valid", "constraint_mask", "electron_ip_parameters"})
      assert(tree.GetBranch((prefix + field).c_str()));
    assert(std::string(tree.GetLeaf((prefix + "minus2_log_likelihood").c_str())->GetTypeName()) == "Double_t");
  }
  assert(!tree.GetBranch("null_110_nll2"));
  assert(!tree.GetBranch("charged_ecal_free_loss_optimizer_nll2"));
  std::set<std::string> names;
  for (int i=0;i<tree.GetListOfBranches()->GetEntries();++i)
    assert(names.insert(tree.GetListOfBranches()->At(i)->GetName()).second);
  breakpoint::FreeLossSettings controls;
  primary.reset(1,controls);
  ecal.reset(1,controls);
  primary.fsrOnly110.status=2;primary.fsrOnly110.energy=3.;
  primary.fsrOnly110.rtsIndex=0;
  ecal.fsrOnly110.status=-2;ecal.fsrOnly110.error="missing ECAL";
  primary.null110.fitStatus={2}; primary.null110.actualMask={3}; primary.null110.nll2={-5.};
  primary.fsrOnly110.mask=3; primary.fsrOnly110.nll2=-6.;
  auto& both = primary.fsr.families[2];
  both.status=2; both.mask=3; both.nll2=-6.; both.materialB=0.;
  primary.status[3]=2; ecal.status[3]=-1;
  primary.prepareScores(); ecal.prepareScores(); tree.Fill();
  // A fitted kick at zero is eligible. Reusing the no-kick result is not.
  primary.materialFsrOptimized=true;
  primary.null110.actualMask={1};
  primary.fsrOnly110.nll2=breakpoint::FsrFamilyTuple::missing;
  ecal.reset(1,controls);
  primary.prepareScores(); ecal.prepareScores(); tree.Fill();
  tree.GetEntry(0);
  assert(tree.GetLeaf("bp110_no_ebrem_no_fsr_minus2_log_likelihood")->GetValue()==-5.);
  assert(tree.GetLeaf("bp110_no_ebrem_no_fsr_score_valid")->GetValue()==1);
  assert(tree.GetLeaf("bp110_fsr_only_score_valid")->GetValue()==1);
  assert(tree.GetLeaf("bp110_fsr_only_rts_index")->GetValue()==0);
  assert(tree.GetLeaf("bp110_ebrem_and_fsr_rts_index")->GetValue()==-1);
  assert(tree.GetLeaf("bp110_ebrem_and_fsr_score_valid")->GetValue()==0);
  assert(tree.GetLeaf("bp110_ebrem_only_score_valid")->GetValue()==0);
  assert(tree.GetLeaf("ecal_only_bp110_fsr_only_status")->GetValue()==-2);
  assert(tree.GetLeaf("bp110_ebrem_only_constraint_status")->GetValue()==2);
  tree.GetEntry(1);
  assert(tree.GetLeaf("bp110_no_ebrem_no_fsr_score_valid")->GetValue()==0);
  assert(tree.GetLeaf("bp110_fsr_only_score_valid")->GetValue()==0);
  assert(tree.GetLeaf("bp110_ebrem_and_fsr_score_valid")->GetValue()==1);
  assert(tree.GetLeaf("ecal_only_bp110_fsr_only_status")->GetValue()==0);
  assert(std::isnan(tree.GetLeaf("ecal_only_bp110_fsr_only_fsr_photon_energy_gev")->GetValue()));
  assert(tree.GetLeaf("bp110_fsr_only_fsr_photon_energy_gev")->GetValue()==3.);
  assert(tree.GetLeaf("ecal_only_bp110_ebrem_only_constraint_status")->GetValue()==0);
}
int main(int argc,char** argv) {
  assert(argc==2);
  checkSharedCalorimeterTuple();
  {
    TFile file(argv[1],"RECREATE");TTree tree("test","test");
    breakpoint::BeamSpotFsrTuple tuple;tuple.book(tree);tuple.reset();
    breakpoint::FsrFamilyTuple fsrOnly;fsrOnly.book(tree,"bp110_fsr_only_",breakpoint::FsrTupleLayout::FsrOnly110);
    assert(!tree.GetBranch("beam_fsr_pre_ip_parameters"));
    assert(tree.GetBranch("bp110_ebrem_and_fsr_fsr_photon_energy_gev"));
    assert(tree.GetBranch("neutral_ecal_free_loss_fsr_electron_p4"));
    breakpoint::BeamSpotFsrResult result;result.energy=2.;result.variance=.3;
    breakpoint::TrackState electron;electron.mean.Zero();electron.mean(1,0)=.2;electron.mean(2,0)=.1;electron.mean(4,0)=.4;
    electron.covariance.UnitMatrix();electron.covariance*=1.e-6;
    TMatrixD joint(6,6);joint.UnitMatrix();joint*=1.e-6;joint(5,5)=.3;
    result.post=breakpoint::toEDM(electron,3.,1);result.p4=breakpoint::electronAndFsrP4(electron,2.,joint);
    for(int i=0;i<6;++i)for(int j=0;j<6;++j)result.jointIpEnergyCovariance.push_back(joint(i,j));
    tuple.assignElectron(0,result.post);tuple.families[0].error="undetermined";
    tuple.assign(2,result,3);tuple.assign(3,result,3,3);fsrOnly.assign(result,3);tree.Fill();
    tuple.reset();fsrOnly=breakpoint::FsrFamilyTuple{};tree.Fill();
    fsrOnly.status=-2;fsrOnly.error="missing ECAL";tree.Fill();tree.Write();
  }
  TFile file(argv[1],"READ");auto* tree=file.Get<TTree>("test");assert(tree);
  std::vector<double>* electron=nullptr;tree->SetBranchAddress("bp110_ebrem_and_fsr_electron_p4",&electron);
  std::vector<double>* fsrElectron=nullptr;tree->SetBranchAddress("bp110_fsr_only_electron_p4",&fsrElectron);
  std::vector<double>* fsrCov=nullptr;tree->SetBranchAddress("bp110_fsr_only_joint_ip_energy_covariance",&fsrCov);
  std::vector<double>* fsrP4Cov=nullptr;tree->SetBranchAddress("bp110_fsr_only_joint_p4_covariance",&fsrP4Cov);
  std::string* error=nullptr;tree->SetBranchAddress("bp110_fsr_only_error",&error);
  tree->GetEntry(0);assert(tree->GetLeaf("bp110_ebrem_and_fsr_fsr_photon_energy_gev")->GetValue()==2.);
  assert(tree->GetLeaf("neutral_ecal_free_loss_fsr_status")->GetValue()==3.);
  assert(tree->GetLeaf("free_loss_fsr_status")->GetValue()==1.);
  assert(std::isnan(tree->GetLeaf("free_loss_fsr_energy")->GetValue()));assert(electron->size()==4);
  assert(*fsrElectron==*electron && fsrCov->size()==36 && fsrP4Cov->size()==64);
  assert(tree->GetLeaf("bp110_fsr_only_status")->GetValue()==2.);
  assert(tree->GetLeaf("bp110_fsr_only_constraint_mask")->GetValue()==3.);
  assert(tree->GetLeaf("bp110_fsr_only_fsr_photon_energy_gev")->GetValue()==2.);
  tree->GetEntry(1);assert(tree->GetLeaf("bp110_ebrem_and_fsr_status")->GetValue()==0.);
  assert(std::isnan(tree->GetLeaf("bp110_ebrem_and_fsr_fsr_photon_energy_gev")->GetValue()));assert(electron->empty());
  assert(tree->GetLeaf("bp110_fsr_only_status")->GetValue()==0. && fsrElectron->empty() && fsrCov->empty() && fsrP4Cov->empty());
  assert(std::isnan(tree->GetLeaf("bp110_fsr_only_fsr_photon_energy_gev")->GetValue()));
  tree->GetEntry(2);assert(tree->GetLeaf("bp110_fsr_only_status")->GetValue()==-2.);
  assert(*error=="missing ECAL" && fsrElectron->empty() && fsrCov->empty());
  std::cout<<"PASS family branch names, valid/undetermined/retained status, persisted p4 and row reset\n";
}
