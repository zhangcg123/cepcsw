#include "EcalDepthCalibration.h"

#include <cassert>
#include <cmath>
#include <cstdint>

namespace {
using Hits = edm4hep::CalorimeterHitCollection;
using Result = breakpoint::EcalDepthCalibration;

void addBar(Hits& hits, bool barrel, unsigned layer, unsigned view,
            edm4hep::Vector3f p, float energy) {
  const std::uint64_t id = barrel
      ? 20u | (layer << 14) | (view << 19)
      : 29u | (layer << 25) | (view << 29) | unsigned(p.z > 0) << 5;
  for (const float fraction : {.25f, .75f}) {
    auto hit = hits.create();
    hit.setCellID(id);
    hit.setPosition(p);
    hit.setEnergy(fraction * energy);
  }
}

void close(double a, double b) { assert(std::abs(a - b) < 1.e-10); }
} // namespace

int main() {
  breakpoint::ChargedEnergyCandidate shower;
  shower.status = 2;
  shower.clusterIndices = {7};
  shower.energy = 50.;
  shower.position = {-1900, 1, 0};
  Hits barrel;
  // The cluster and the shower straddle the azimuthal seam. The distant
  // bar is not part of this shower. Both ends of the last pair contribute.
  addBar(barrel, true, 2, 1, {-1850, -1, 0}, 24);
  addBar(barrel, true, 2, 0, {-1850, 1, 0}, 23);
  addBar(barrel, true, 9, 0, {-2050, 0, 0}, .25);
  addBar(barrel, true, 9, 1, {-2050, 0, 0}, .25);
  addBar(barrel, true, 5, 1, {0, 1900, 0}, 80);
  const auto evaluate = [&] { return ecalDepthCalibration(shower, true, &barrel, nullptr); };
  const auto middle = evaluate();
  assert(middle.status == Result::Barrel);
  close(middle.patchRatio, .95);
  close(middle.lastPairFraction, .5 / 47.5);
  close(middle.response, 1. + .0081331296 - .9447856654 * .5 / 47.5);
  shower.energy = 47.5 / .925;
  close(evaluate().response, 1. + (.0379877163 + .0081331296) / 2.
                               - (3.678320529 + .9447856654) / 2. * .5 / 47.5);
  shower.energy = 47.5 / .984;
  close(evaluate().response, 1. - .0010235807 - .6405929021 * .5 / 47.5);
  for (const double ratio : {.899, .986, 1.02}) {
    shower.energy = 47.5 / ratio;
    const auto excluded = evaluate();
    assert(excluded.status == Result::OutsideRatio && excluded.response == 1.);
  }
  shower.energy = 19.;
  assert(evaluate().status == Result::OutsideAcceptance);
  shower.energy = 50.;
  assert(ecalDepthCalibration(shower, false, &barrel, nullptr).status == Result::NoEmptyWindow);
  assert(ecalDepthCalibration(shower, true, nullptr, nullptr).status == Result::MissingProfile);
  shower.clusterIndices.push_back(8);
  assert(evaluate().status == Result::NotSingle);
  shower.clusterIndices.pop_back();
  barrel.create().setCellID(20);
  assert(evaluate().status == Result::MissingProfile);
  barrel.create().setCellID(21);
  assert(evaluate().status == Result::MissingProfile);

  for (const int side : {-1, 1}) {
    shower.position = {900, 0, 3000.f * side};
    Hits endcap;
    addBar(endcap, false, 1, 0, {885, 0, 2950.f * side}, 22);
    // Neither deposits on the opposite side nor one view alone make a profile.
    addBar(endcap, false, 2, 1, {900, 0, -3000.f * side}, 80);
    const auto end = [&] { return ecalDepthCalibration(shower, true, nullptr, &endcap); };
    assert(end().status == Result::MissingProfile);
    addBar(endcap, false, 2, 1, {900, 0, 3000.f * side}, 24);
    addBar(endcap, false, 9, 0, {960, 0, 3200.f * side}, 2);
    // Exactly 150 mm from the projected seed is outside the patch.
    addBar(endcap, false, 2, 0, {750, 0, 3000.f * side}, 1);
    const auto late = end();
    assert(late.status == Result::Endcap);
    close(late.patchRatio, .96);
    close(late.lastPairFraction, 2. / 48.);
    // Save the measured fraction but cap the response model at 3%.
    close(late.response, 1. + (2. * .0201399625 + .0016190113) / 3.
                            - (2. * .9681649888 + .5146356855) / 3. * .03);
  }
}
