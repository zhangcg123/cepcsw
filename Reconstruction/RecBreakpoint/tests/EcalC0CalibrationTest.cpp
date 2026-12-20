#include "EcalC0Calibration.h"
#include "edm4hep/TrackCollection.h"
#include <cassert>
#include <cmath>

using namespace breakpoint;
namespace {
using Hits = edm4hep::CalorimeterHitCollection;
void bar(Hits& hits, unsigned id, edm4hep::Vector3f pos, float e) {
  for (float part : {.25f, .75f}) {
    auto h = hits.create();
    h.setCellID(id);
    h.setPosition(pos);
    h.setEnergy(e * part);
  }
}
void close(double a, double b) {
  assert(std::abs(a - b) < 1.e-9);
}
} // namespace

int main() {
  Hits barrel, endcap, hcalHits;
  edm4hep::TrackCollection tracks;
  edm4hep::ClusterCollection ecal, hcal;
  edm4hep::ReconstructedParticleCollection pfos;
  auto t = tracks.create();
  edm4hep::TrackState ip{};
  ip.location = edm4hep::TrackState::AtIP;
  t.addToTrackStates(ip);
  ChargedEnergyCandidate charged;
  charged.status = 2;
  charged.energy = 47;
  charged.pfoIndices = {0};
  charged.clusterIndices = {0};
  charged.position = {1900, 0, 0};
  NeutralLossCandidate neutral;
  neutral.energy = 5;
  neutral.clusterIndices = {1};
  neutral.pfoIndices = {1};
  auto e = ecal.create();
  e.setPosition(charged.position);
  auto hc = hcal.create();
  // One hit inside the early HCAL cone, one too deep and one too far away.
  for (int i = 0; i < 3; ++i) {
    auto h = hcalHits.create();
    h.setCellID(22u | ((i == 1 ? 7u : 6u) << 9));
    h.setEnergy(.25f);
    h.setPosition({2300, i == 2 ? 200.f : 0.f, 0});
    hc.addToHits(h);
  }
  for (int i = 0; i < 2; ++i) {
    auto p = pfos.create();
    p.addToClusters(e);
    p.addToClusters(hc);
  }
  const auto add = [&](unsigned layer, unsigned view, unsigned m, unsigned row, float energy) {
    bar(barrel, 20u | (m << 5) | (7u << 10) | (layer << 14) | (view << 19) | (row << 25), {1900, 0, 0},
        energy);
  };
  add(1, 0, 2, 4, 13);
  add(1, 1, 2, 0, 12);
  add(1, 1, 3, 0, 4);
  add(2, 1, 2, 1, 11);
  add(2, 0, 2, 2, 9.5f);
  add(9, 1, 3, 0, .5f);
  bar(barrel, 20u | (1u << 14), {1900, 800, 0}, 23);
  EcalC0 first, second;
  const auto run = [&] {
    calibrateEcalC0({{t, charged, neutral, first}}, &barrel, &endcap, pfos, ecal, &hcal);
  };
  run();
  assert(first.status == EcalC0::Applied && first.group == 3);
  close(first.assigned, 52);
  close(first.local, 50);
  close(first.earlyHcal, 1);
  // Golden response from reduced_c0.py on the same crystal pattern.
  close(first.inputs[0], .03);
  close(first.inputs[2], .1740266579888399);
  close(first.energy, 55.74907040959381);
  close(first.nominalSigma, .6907749266538972);
  close(first.sigma, first.nominalSigma * 2.0019328063020203);
  auto other = tracks.create();
  ip.phi = -2.35619449;
  ip.tanLambda = 3220.f / std::hypot(1181.7f, 1075.f);
  other.addToTrackStates(ip);
  ChargedEnergyCandidate otherCharged = charged;
  otherCharged.energy = 51;
  otherCharged.pfoIndices.clear();
  otherCharged.position = {-1181.7f, -1075.f, 3220};
  NeutralLossCandidate empty;
  const auto end = [&](unsigned layer, unsigned view, float energy) {
    bar(endcap, 29u | (2u << 6) | (2u << 13) | (layer << 25) | (view << 29), otherCharged.position, energy);
  };
  end(1, 0, 20);
  end(1, 1, 29);
  end(9, 1, 1);
  calibrateEcalC0({{t, charged, neutral, first}, {other, otherCharged, empty, second}}, &barrel, &endcap,
                  pfos, ecal, &hcal);
  assert(second.status == EcalC0::Applied && second.group == 4);
  close(first.local, 50);
  close(second.local, 50);
  close(second.inputs[4], -.2);
  close(second.inputs[7], .03 * (.16 - 4));
  close(second.energy, 51.14739134368047);
  close(second.nominalSigma, .12478010334691689);
  close(second.sigma, second.nominalSigma * 3.2469615692979783);
  // A second candidate with identical axes cannot reuse the first shower's bars.
  calibrateEcalC0({{t, charged, neutral, first}, {t, charged, neutral, second}}, &barrel, &endcap, pfos, ecal,
                  &hcal);
  assert(first.status == EcalC0::Applied && second.status == EcalC0::InsufficientLight);
  calibrateEcalC0({{t, charged, neutral, first}}, &barrel, nullptr, pfos, ecal, &hcal);
  assert(first.status == EcalC0::MissingBanks && std::isnan(first.energy));
  charged.status = 3;
  run();
  assert(first.status == EcalC0::NoObservation);
  charged.status = 2;
  barrel.create().setCellID(20);
  run();
  assert(first.status == EcalC0::InvalidReadout && std::isnan(first.sigma));
}
