#include "EcalDepthCalibration.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace breakpoint {
namespace {
using Result = EcalDepthCalibration;
struct Coefficients { double intercept, slope; };
// eeHX, December 2026. Interpolate the response at fixed shower depth.
// See docs/ecal-depth-calibration.md for selection, fit and validation.
constexpr std::array<double, 3> knots{.90, .95, .98};
constexpr std::array<Coefficients, 3> barrelFit{{
    {.0379877163, -3.6783205290}, {.0081331296, -.9447856654}, {-.0010235807, -.6405929021}}};
constexpr std::array<Coefficients, 3> endcapFit{{
    {.1056186993, -4.4590447381}, {.0201399625, -.9681649888}, {.0016190113, -.5146356855}}};

struct Ray { double u, v; };
struct Bar {
  edm4hep::Vector3f position;
  double distance, energy;
  bool measuresU, lastPair;
};

// Use (phi, z/R) on the barrel and (x/|z|, y/|z|) on each endcap.
Ray project(const edm4hep::Vector3f& p, bool barrel, double distance) {
  return {barrel ? std::atan2(double(p.y), double(p.x)) : p.x / distance,
          (barrel ? p.z : p.y) / distance};
}

bool inside(const Bar& bar, Ray center, bool barrel, bool seed) {
  // The unmeasured coordinate is the bar center, hence the longer window.
  if (!barrel) {
    // Apply the strict window in mm. Rescaling each coordinate before
    // subtraction can move bars exactly on the 150 mm edge inside.
    const double u = std::abs(bar.position.x - center.u * bar.distance);
    const double v = std::abs(bar.position.y - center.v * bar.distance);
    return (bar.measuresU ? u : v) < (seed ? 100. : 150.) &&
           (bar.measuresU ? v : u) < 320.;
  }
  const Ray ray = project(bar.position, true, bar.distance);
  const double u = std::abs(std::remainder(ray.u - center.u, 6.283185307179586) * bar.distance);
  const double v = std::abs((ray.v - center.v) * bar.distance);
  if (bar.measuresU) return u < (seed ? 90. : 150.) && v < (seed ? 230. : 252.);
  return v < (seed ? 100. : 150.) && u < (seed ? 245. : 280.);
}
} // namespace

EcalDepthCalibration ecalDepthCalibration(
    const ChargedEnergyCandidate& charged, bool emptyNeutralWindow,
    const edm4hep::CalorimeterHitCollection* barrelHits,
    const edm4hep::CalorimeterHitCollection* endcapHits) {
  if (charged.status != 2 || charged.clusterIndices.size() != 1) return {Result::NotSingle};
  if (!emptyNeutralWindow) return {Result::NoEmptyWindow};
  const auto& p = charged.position;
  const double r = std::hypot(double(p.x), double(p.y)), z = std::abs(p.z);
  const bool barrel = r > 1770. && z < 1.28 * r;
  const bool endcap = z >= 2930. && std::atan2(r, z) < 0.6283185307179586; // 36 degrees
  if (!(charged.energy >= 20. && charged.energy <= 80.) || !(barrel || endcap) ||
      !std::isfinite(r) || !std::isfinite(z)) return {Result::OutsideAcceptance};

  const auto* hits = barrel ? barrelHits : endcapHits;
  if (!hits || hits->size() % 2) return {Result::MissingProfile};
  const Ray center = project(p, barrel, barrel ? r : z);
  Ray seed = center;
  double peakU = 0., peakV = 0.;
  std::vector<Bar> bars;
  bars.reserve(hits->size() / 2);
  for (std::size_t i = 0; i < hits->size(); i += 2) {
    // The TDR crystal digitizer writes both readout ends consecutively.
    const auto first = (*hits)[i], second = (*hits)[i + 1];
    const auto id = first.getCellID();
    const auto pos = first.getPosition();
    const double energy = double(first.getEnergy()) + second.getEnergy();
    if (id != second.getCellID() || (id & 31) != (barrel ? 20 : 29) ||
        !std::isfinite(energy)) return {Result::MissingProfile};
    if (energy <= 0. || (!barrel && pos.z * p.z <= 0.)) continue;
    const auto layer = barrel ? (id >> 14) & 31 : (id >> 25) & 15;
    const auto view = barrel ? (id >> 19) & 63 : (id >> 29) & 1;
    const double d = barrel ? std::hypot(double(pos.x), double(pos.y)) : std::abs(pos.z);
    if (layer < 1 || layer > 9 || view > 1 || !(d > 0.) || !std::isfinite(d))
      return {Result::MissingProfile};
    if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z))
      return {Result::MissingProfile};
    const Bar bar{pos, d, energy, barrel ? view == 1 : view == 0, layer == 9};
    bars.push_back(bar);
    if (!inside(bar, center, barrel, true)) continue;
    if (bar.measuresU && energy > peakU) { peakU = energy; seed.u = project(pos, barrel, d).u; }
    if (!bar.measuresU && energy > peakV) { peakV = energy; seed.v = project(pos, barrel, d).v; }
  }
  if (!peakU || !peakV) return {Result::MissingProfile};
  double total = 0., last = 0.;
  for (const auto& bar : bars) {
    if (!inside(bar, seed, barrel, false)) continue;
    total += bar.energy;
    if (bar.lastPair) last += bar.energy;
  }
  if (total < 1.) return {Result::MissingProfile};
  const double ratio = total / charged.energy, fraction = last / total;
  if (ratio < knots.front() || ratio >= .986) return {Result::OutsideRatio, ratio, fraction};

  const auto& fit = barrel ? barrelFit : endcapFit;
  const int i = ratio < knots[1] ? 0 : 1;
  const double t = (std::min(ratio, knots.back()) - knots[i]) / (knots[i + 1] - knots[i]);
  const auto bias = [fraction](Coefficients c) {
    return c.intercept + c.slope * std::min(fraction, .03);
  };
  return {barrel ? Result::Barrel : Result::Endcap, ratio, fraction,
          1. + (1. - t) * bias(fit[i]) + t * bias(fit[i + 1])};
}
} // namespace breakpoint
