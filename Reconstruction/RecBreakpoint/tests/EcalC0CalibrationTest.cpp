#include "EcalC0Calibration.h"
#include "EcalC0Parameters.h"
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
unsigned crystal(unsigned pair, unsigned view, unsigned m, unsigned s, unsigned row) {
  return 20u | (m << 5) | (s << 10) | (pair << 14) | (view << 19) | (row << 25);
}
} // namespace

int main() {
  static_assert(EcalC0{}.inputs.size() == 9);
  for (int group = 0; group < 8; ++group) {
    const auto& beta = c0::response[group].beta;
    assert(c0::response[group].mixedSlope >= 0. && c0::response[group].mixedOffset >= 0.);
    assert(beta[5] == 0. && beta[7] == 0.);
    if (group % 2) {
      assert(beta[8] == 0. && beta[9] > 0.);
    } else {
      assert(beta[8] != 0. && beta[9] == 0.);
    }
  }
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
    bar(barrel, crystal(layer, view, m, 7, row), {1900, 0, 0}, energy);
  };
  add(1, 0, 2, 4, 13);
  add(1, 1, 2, 18, 12); // Last row of module 2 faces row zero of module 3.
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
  assert(first.status == EcalC0::Applied && first.group == 7);
  close(first.assigned, 52);
  close(first.local, 50);
  close(first.earlyHcal, 1);
  close(first.mixedWeight, 0.);
  // Frozen offline charged-reference fit on the same crystal pattern.
  close(first.inputs[0], .03);
  close(first.inputs[1], std::log(50. / 47.));
  close(first.inputs[2], .1740266579888399);
  close(first.inputs[3], std::pow(std::sqrt(12.) - std::sqrt(4.5), 2) / 50.);
  close(first.inputs[4], 0.);
  close(first.inputs[5], .5 / 50.);
  close(first.inputs[6], 0.);
  close(first.inputs[7], 0.);
  close(first.inputs[8], 0.);
  close(first.energy, 55.769723860316134);
  close(first.nominalSigma, 0.6937552226343638);
  close(first.sigma, 1.3235424769643778);
  // The neutral tag changes the error scale. Neutral energy is diagnostic only.
  NeutralLossCandidate empty;
  calibrateEcalC0({{t, charged, empty, second}}, &barrel, &endcap, pfos, ecal, &hcal);
  close(second.assigned, 47);
  close(second.energy, first.energy);
  close(second.sigma, second.nominalSigma * 13.39682011576168);
  // Both edge inputs pool different depths, even without a same-layer dip.
  const auto edgeInput = [&](unsigned a, unsigned b) {
    Hits edges;
    bar(edges, a, charged.position, 6);
    bar(edges, b, charged.position, 2);
    calibrateEcalC0({{t, charged, empty, second}}, &edges, &endcap, pfos, ecal, &hcal);
    assert(second.status == EcalC0::Applied);
    return second.inputs[2];
  };
  const double shared = -.5 * std::log1p(-2 * std::sqrt(6. * 2.) / 8.);
  const double imbalance = 1. - 2 * std::sqrt(6. * 2.) / 8.;
  const auto lastModule = crystal(9, 1, 31, 7, 20), firstModule = crystal(1, 1, 0, 7, 0);
  close(edgeInput(lastModule, firstModule), shared);
  close(second.inputs[3], imbalance);
  close(edgeInput(firstModule, lastModule), shared);
  // The facing rows can have light at different staves or different modules.
  close(edgeInput(lastModule, crystal(1, 1, 0, 8, 0)), shared);
  close(edgeInput(lastModule, crystal(1, 1, 0, 7, 18)), 0); // Far edge.
  close(second.inputs[3], 6. / 8.); // A physical edge still counts when the facing row is dark.
  close(edgeInput(lastModule, crystal(1, 1, 1, 7, 0)), 0);  // Non-adjacent module.
  close(edgeInput(crystal(1, 0, 3, 7, 23), crystal(9, 0, 3, 8, 0)), shared);
  close(edgeInput(crystal(1, 0, 3, 7, 23), crystal(9, 0, 4, 8, 0)), shared);
  close(edgeInput(crystal(1, 0, 3, 7, 23), crystal(9, 0, 3, 8, 23)), 0); // Far edge.
  // The two gaps bordering the leading module feed the same view.
  close(edgeInput(lastModule, crystal(1, 1, 30, 7, 18)), shared);
  close(edgeInput(lastModule, crystal(1, 1, 30, 7, 0)), 0);
  close(edgeInput(crystal(1, 0, 3, 14, 23), crystal(9, 0, 3, 0, 0)), 0); // No z wrap.
  close(second.inputs[3], 0.);
  // At the two ends of the barrel only the inward boundary has a neighbor.
  close(edgeInput(crystal(1, 0, 3, 0, 0), crystal(9, 0, 3, 1, 0)), 0);
  close(edgeInput(crystal(1, 0, 3, 14, 23), crystal(9, 0, 3, 13, 23)), 0);
  close(edgeInput(crystal(1, 0, 3, 14, 0), crystal(9, 0, 3, 13, 23)), shared);

  // Pool all eligible rows in the view, including the last deposit on its own.
  Hits gaps;
  bar(gaps, crystal(1, 1, 2, 7, 0), charged.position, 6);
  bar(gaps, crystal(2, 1, 1, 7, 24), charged.position, 2);
  bar(gaps, crystal(3, 1, 2, 7, 20), charged.position, 4);
  bar(gaps, crystal(4, 1, 3, 7, 0), charged.position, 1);
  bar(gaps, crystal(5, 1, 4, 7, 0), charged.position, 1); // Unrelated module.
  bar(gaps, crystal(6, 1, 2, 8, 0), charged.position, 2);
  calibrateEcalC0({{t, charged, empty, second}}, &gaps, &endcap, pfos, ecal, &hcal);
  close(second.inputs[2], -.5 * std::log1p(-2 * std::sqrt(12. * 3.) / 16.));
  close(second.inputs[3], 3. / 16.);

  // Keep the 12, 8, 12 GeV depth dip fixed while moving the neighbor's
  // light from its far edge to the facing edge. Only x3 and x4 change.
  const auto dip = [&](unsigned row) {
    Hits hits;
    bar(hits, crystal(1, 0, 2, 7, 4), charged.position, 12);
    bar(hits, crystal(1, 1, 2, 7, 18), charged.position, 6);
    bar(hits, crystal(1, 1, 3, 7, row), charged.position, 2);
    bar(hits, crystal(2, 0, 2, 7, 4), charged.position, 12);
    calibrateEcalC0({{t, charged, empty, second}}, &hits, &endcap, pfos, ecal, &hcal);
    assert(second.status == EcalC0::Applied && second.group == 1);
    close(second.inputs[6], 0.);
    close(second.inputs[7], 0.);
    close(second.inputs[8], std::sqrt(3.) / 16.);
  };
  dip(24);
  close(second.energy, 35.64718467165608);
  close(second.inputs[2], 0.);
  close(second.inputs[3], 6. / 32.);
  const auto far = second;
  dip(0);
  close(second.energy, 37.97835615357806);
  close(second.inputs[2], -.5 * std::log1p(-2 * std::sqrt(12.) / 32.));
  close(second.inputs[3], (8. - 2 * std::sqrt(12.)) / 32.);
  for (std::size_t k = 0; k < second.inputs.size(); ++k)
    if (k != 2 && k != 3) close(second.inputs[k], far.inputs[k]);
  // The endcap light changes the normalization, but its single edge
  // cannot supply a missing partner for a barrel edge.
  auto mixed = charged;
  mixed.position = {1181.7f, 1075.f, 3220};
  Hits cap;
  bar(cap, 29u | (2u << 6) | (2u << 13) | (9u << 25), mixed.position, 2);
  calibrateEcalC0({{t, mixed, empty, second}}, &gaps, &cap, pfos, ecal, &hcal);
  close(second.local, 18.);
  close(second.mixedWeight, 2. * std::sqrt(16. * 2.) / 18.);
  close(second.inputs[2], -.5 * std::log1p(-2 * std::sqrt(12. * 3.) / 18.));
  close(second.inputs[6], 0.);
  close(second.inputs[7], 0.);

  // An exact 16 + 16 GeV tie uses the endcap mean depth.
  bar(cap, 29u | (2u << 6) | (2u << 13) | (8u << 25), mixed.position, 14);
  calibrateEcalC0({{t, mixed, empty, second}}, &gaps, &cap, pfos, ecal, &hcal);
  assert(second.status == EcalC0::Applied && second.group == 0);
  close(second.mixedWeight, 1.);
  close(second.inputs[2], -.5 * std::log1p(-2 * std::sqrt(12. * 3.) / 32.));
  close(second.inputs[7], .03 * (141. / 32. - 4.));
  close(second.inputs[8], 0.);

  // Different leading staves in the two regions. The reconstructed
  // x3 uses sqrt(1*4) + sqrt(4*1), never sqrt((1+4)*(4+1)).
  Hits jointBarrel, jointEndcap;
  bar(jointBarrel, crystal(1, 0, 2, 7, 23), charged.position, 1);
  bar(jointBarrel, crystal(2, 0, 2, 8, 0), charged.position, 4);
  bar(jointBarrel, crystal(3, 0, 2, 7, 3), charged.position, 10);
  bar(jointEndcap, 29u | (1u << 5) | (8u << 6) | (8u << 13) | (1u << 25),
      {1184.3f, 1075.f, 3220}, 4);
  bar(jointEndcap, 29u | (1u << 5) | (8u << 6) | (9u << 13) | (1u << 25),
      {1217.1f, 1075.f, 3220}, 1);
  const auto checkBlend = [&](double barrelLight, double endcapLight, int group, bool clipped) {
    const double total = barrelLight + endcapLight;
    mixed.energy = 1.075 * total;
    calibrateEcalC0({{t, mixed, empty, second}}, &jointBarrel, &jointEndcap, pfos, ecal, &hcal);
    assert(second.status == EcalC0::Applied && second.group == group);
    close(second.local, total);
    const double m = 2. * std::sqrt(barrelLight * endcapLight) / total;
    const double u = -.5 * std::log1p(-8. / total);
    close(second.mixedWeight, m);
    close(second.inputs[2], u);
    close(second.inputs[3], 2. / total); // Opposite imbalances in separate regions cannot cancel.
    const auto& model = c0::response[group];
    double g = model.beta[0] + (1. - m) * model.beta[3] * u + m * (model.mixedSlope * u + model.mixedOffset);
    for (std::size_t i = 0; i < second.inputs.size(); ++i)
      if (i != 2) g += model.beta[i + 1] * second.inputs[i];
    if (clipped) {
      assert(g > model.center + .15);
      close(second.energy, total * std::exp(model.center + .15));
    } else {
      assert(std::abs(g - model.center) < .15);
      close(second.energy, total * std::exp(g));
    }
  };
  checkBlend(15., 5., 1, true);
  // Dilute the gap light so both regional fits also test the unclipped interpolation.
  bar(jointBarrel, crystal(4, 0, 2, 7, 3), charged.position, 5);
  checkBlend(20., 5., 1, false);
  bar(jointEndcap, 29u | (1u << 5) | (8u << 6) | (8u << 13) | (3u << 25),
      {1075.f, 1075.f, 3220}, 15);
  checkBlend(20., 20., 0, false);

  auto other = tracks.create();
  ip.phi = -2.35619449;
  ip.tanLambda = 3220.f / std::hypot(1181.7f, 1075.f);
  other.addToTrackStates(ip);
  ChargedEnergyCandidate otherCharged = charged;
  otherCharged.energy = 51;
  otherCharged.pfoIndices.clear();
  otherCharged.position = {-1181.7f, -1075.f, 3220};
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
  close(second.inputs[4], 0.);
  close(second.inputs[6], 0.);
  close(second.inputs[7], .03 * (.16 - 4));
  close(second.inputs[8], 0.);
  close(second.mixedWeight, 0.);
  close(second.energy, 51.84343175176463);
  close(second.nominalSigma, .16397121715177237);
  close(second.sigma, .5598204814968093);

  // Aim P and C at two real endcap rows, at different depths. The first
  // deposit sets the leading index. The retired x7 slot must remain zero.
  struct Face { unsigned part, stave; bool high; };
  const auto endcapGap = [&](unsigned view, Face a, Face b, int sign = 1) {
    Hits edges, noBarrel;
    const auto deposit = [&](Face f, unsigned pair, float energy) {
      const auto span = [&](unsigned v) {
        return c0::spans[c0::spanByPair[c0::segment[f.part][f.stave][v]][pair]];
      };
      const auto u = span(view), v = span(1 - view);
      assert(u.low < u.high && v.low < v.high);
      const float row = f.high ? u.high : u.low, along = .5f * (v.low + v.high);
      const edm4hep::Vector3f pos{view ? along : row, view ? row : along,
                                  sign * (2937.6f + 15.2f * (2 * pair + view))};
      bar(edges, 29u | (unsigned(sign > 0) << 5) | (f.part << 6) | (f.stave << 13) |
                 ((pair + 1) << 25) | (view << 29), pos, energy);
      return pos;
    };
    const auto p = deposit(a, 0, 6);
    auto axis = tracks.create();
    edm4hep::TrackState state{};
    state.location = edm4hep::TrackState::AtIP;
    state.phi = std::atan2(p.y, p.x);
    state.tanLambda = p.z / std::hypot(p.x, p.y);
    axis.addToTrackStates(state);
    auto cluster = otherCharged;
    cluster.position = deposit(b, 8, 2);
    calibrateEcalC0({{axis, cluster, empty, second}}, &noBarrel, &edges, pfos, ecal, &hcal);
    assert(second.status == EcalC0::Applied && second.group == 0);
    close(second.local, 8.);
    close(second.inputs[6], 0.);
    close(second.inputs[5], 2. / 8.);
    close(second.inputs[8], 0.);
    return second.inputs[2];
  };
  const double endcapSharing = shared;
  for (int sign : {-1, 1}) {
    close(endcapGap(0, {1, 1, true}, {1, 2, false}, sign), endcapSharing);
    close(second.inputs[3], imbalance);
    close(endcapGap(0, {1, 1, true}, {1, 2, true}, sign), 0.); // Far edge.
    close(second.inputs[3], 6. / 8.);
    close(endcapGap(1, {1, 1, true}, {3, 1, false}, sign), 0.); // Two parts away.
    // At the central opening, the physical neighbor can be offset by one
    // transverse index. Check all eight offset faces in both orientations.
    for (unsigned part : {4u, 6u}) {
      for (unsigned stave : {4u, 6u}) {
        close(endcapGap(0, {part, stave, stave == 4}, {part == 4 ? 3u : 7u, 5, stave == 6}, sign),
              endcapSharing);
        close(endcapGap(1, {part, stave, part == 4}, {5, stave == 4 ? 3u : 7u, part == 6}, sign),
              endcapSharing);
      }
    }
  }
  // An edge facing the hole has no overlapping neighbor, even if an
  // unrelated row fires one index away. Neither coordinate wraps.
  close(endcapGap(0, {5, 3, true}, {4, 4, false}), 0.);
  close(endcapGap(1, {3, 5, true}, {4, 4, false}), 0.);
  close(endcapGap(0, {4, 0, false}, {4, 1, false}), 0.);
  // Pool distinct gaps without requiring light on each opposite row.
  close(endcapGap(0, {4, 4, false}, {3, 5, false}), endcapSharing);

  // A second candidate with identical axes cannot reuse the first shower's bars.
  calibrateEcalC0({{t, charged, neutral, first}, {t, charged, neutral, second}}, &barrel, &endcap, pfos, ecal,
                  &hcal);
  assert(first.status == EcalC0::Applied && second.status == EcalC0::InsufficientLight);
  // Full leakage, even when both terms exceed the former caps.
  Hits late;
  bar(late, 20u | (9u << 14), {1900, 0, 0}, 10);
  calibrateEcalC0({{t, charged, neutral, first}}, &late, &endcap, pfos, ecal, &hcal);
  close(first.inputs[0], 1.1);
  // A bar halfway between P and C can be >405 mrad from both directions.
  Hits wide;
  const auto id = 20u | (1u << 14);
  bar(wide, id, {1732, 1000, 0}, 8);
  bar(wide, id, {-1732, -1000, 0}, 7);
  bar(wide, id, {1900, 0, 149}, 3);
  bar(wide, id, {1900, 0, 150}, 4);
  charged.position = {1000, 1732, 0};
  const auto window = [&] {
    calibrateEcalC0({{t, charged, empty, first}}, &wide, &endcap, pfos, ecal, &hcal);
    assert(first.status == EcalC0::Applied);
    return first.local;
  };
  close(window(), 11);
  charged.position = {-1732, -1000, 0};
  close(window(), 7); // Opposite hemisphere. Collapse to C.
  charged.clusterIndices.push_back(1);
  close(window(), 3); // Ambiguous centroid. Collapse to P.
  charged.clusterIndices.pop_back();
  // At the phi seam the short arc contains the negative-x bar only.
  auto seam = tracks.create();
  ip.phi = 3.1f;
  ip.tanLambda = 0;
  seam.addToTrackStates(ip);
  charged.position = {-1900, -80, 0};
  Hits seamBars;
  bar(seamBars, id, {-1900, 0, 0}, 11);
  bar(seamBars, id, {1900, 0, 0}, 12);
  calibrateEcalC0({{seam, charged, empty, first}}, &seamBars, &endcap, pfos, ecal, &hcal);
  close(first.local, 11);
  // The IP ray is transverse. Only the centroid projects onto the positive endcap.
  Hits noBars;
  charged.position = {1181.7f, 1075.f, 3220};
  Hits caps;
  bar(caps, 29u | (1u << 25), charged.position, 6);
  bar(caps, 29u | (1u << 25), {1181.7f, 1075.f, -3220}, 9);
  calibrateEcalC0({{t, charged, empty, first}}, &noBars, &caps, pfos, ecal, &hcal);
  close(first.local, 6);
  charged.energy = 0;
  run();
  assert(first.status == EcalC0::NoObservation); // N alone cannot supply C.
  charged.energy = 47;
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
