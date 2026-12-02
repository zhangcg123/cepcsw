#include "ChargedEnergyCandidate.h"
#include "HcalEnergyCandidate.h"
#include "edm4hep/CalorimeterHitCollection.h"
#include "edm4hep/TrackCollection.h"
#include <cmath>
#include <stdexcept>

void require(bool ok) {
  if (!ok) throw std::runtime_error("Charged ECAL candidate regression failed");
}
int main() {
  using namespace breakpoint;
  edm4hep::TrackCollection tracks;
  edm4hep::ClusterCollection final, preEcal;
  edm4hep::CalorimeterHitCollection finalHits, preHits;
  edm4hep::ReconstructedParticleCollection pfos;
  const auto track = tracks.create(), other = tracks.create();
  auto charged = final.create(); charged.setEnergy(10);
  auto hit = finalHits.create(); hit.setCellID(32); hit.setPosition({1000, 10, 20});
  charged.addToHits(hit);
  auto pfo = pfos.create(); pfo.setCharge(-1); pfo.addToTracks(track); pfo.addToClusters(charged);
  pfo.addToClusters(charged); // duplicate relation must not duplicate energy
  const auto measured = collectChargedEnergy(track, pfos, final, .011, .004);
  require(measured.status == 2 && measured.energy == 10 && measured.clusterIndices.size() == 1);
  require(std::abs(measured.sigma - (.011*std::sqrt(10.)+.004*10.)) < 1.e-12);
  require(collectChargedEnergy(other, pfos, final, .011, .004).status == 1);

  auto source = preEcal.create(); source.setEnergy(13);
  auto preHit = preHits.create(); preHit.setCellID(33); preHit.setPosition({1000, 11, 20});
  source.addToHits(preHit);
  edm4hep::ReconstructedParticleCollection prePfos;
  auto pre = prePfos.create(); pre.setCharge(-1); pre.addToTracks(track);
  pre.addToClusters(source);
  edm4hep::ClusterCollection hcal;
  auto hc = hcal.create(); hc.setEnergy(50); hc.addToHits(preHit);
  pre.addToClusters(hc); // HCAL is not part of the ECAL energy measurement.
  const auto direct = collectChargedEnergy(track, prePfos, preEcal, .011, .004);
  require(direct.status == 2 && direct.energy == 13 && direct.clusterIndices == std::vector<int>{0});
  require(direct.pfoIndices == std::vector<int>{pre.id().index});
  pre.addToClusters(hc);
  const auto h = collectHcalEnergy(prePfos, direct.pfoIndices, hcal, 4, .30, .07);
  require(h.clusterIndices.size() == 1 && h.rawEnergies[0] == 50 && h.energy == 200);
  require(std::abs(h.sigma - (.30*std::sqrt(200.)+.07*200.)) < 1.e-12);
  require(collectHcalEnergy(prePfos, direct.pfoIndices, hcal, 4, .30, .07, h.clusterIndices).energy == 0);
  require(collectHcalEnergy(prePfos, {}, hcal, 4, .30, .07).energy == 0);
  bool invalid = false;
  try { collectHcalEnergy(prePfos, direct.pfoIndices, hcal, 0, .30, .07); }
  catch (const std::invalid_argument&) { invalid = true; }
  require(invalid);
  edm4hep::ClusterCollection missing;
  require(collectChargedEnergy(track, pfos, missing, .011, .004).status == 1);
  auto secondPfo = pfos.create(); secondPfo.setCharge(-1); secondPfo.addToTracks(track);
  require(collectChargedEnergy(track, pfos, final, .011, .004).status == 3);
}
