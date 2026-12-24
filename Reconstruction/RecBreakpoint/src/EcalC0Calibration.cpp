#include "EcalC0Calibration.h"
#include "EcalC0Parameters.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <numeric>
#include <set>

namespace breakpoint {
namespace {
constexpr double pi = 3.14159265358979323846;
constexpr int endcapOffset = 32; // Keep endcap indices distinct from barrel modules and staves.
constexpr int endcapSize = std::size(c0::segment);

c0::Span endcapSpan(int part, int stave, int view, int pair) {
  return c0::spans[c0::spanByPair[c0::segment[part][stave][view]][pair]];
}

struct Ray {
  double x = 0, y = 0, z = 0;
  bool valid() const { return x != 0 || y != 0 || z != 0; }
  double dot(Ray b) const { return x * b.x + y * b.y + z * b.z; }
};

Ray unit(double x, double y, double z) {
  const double r = std::sqrt(x * x + y * y + z * z);
  return std::isfinite(r) && r > 0 ? Ray{x / r, y / r, z / r} : Ray{};
}
Ray direction(edm4hep::Vector3f p) {
  return unit(p.x, p.y, p.z);
}

struct Bar {
  double energy;
  int pair, view, edge;
  int segment[2];
  bool firstRow;
  int region; // 0 barrel, 1 negative endcap, 2 positive endcap.
};
struct Profile {
  Ray ip, center;
  // Barrel midpoint and half-span per unit radius, in (phi, z/r).
  double phi = 0, halfPhi = 0, cot = 0, halfCot = 0;
  std::vector<Bar> bars;
  double local = 0, barrel = 0;
  // Assign the leading module and stave using both orientations.
  double segments[2][48]{};
  double endcapSegments[2][2][endcapSize]{};
  double layers[18]{};
};

Profile profile(const C0Shower& shower) {
  Profile p;
  for (const auto& state : shower.track.getTrackStates()) {
    if (state.location == edm4hep::TrackState::AtIP)
      p.ip = unit(std::cos(double(state.phi)), std::sin(double(state.phi)), state.tanLambda);
  }
  if (shower.charged.clusterIndices.size() == 1) p.center = direction(shower.charged.position);
  if (!p.center.valid()) p.center = p.ip;
  // A reversed track must not open a window across half the detector.
  if (p.ip.dot(p.center) < 0) p.ip = p.center;
  const double phi = std::atan2(p.ip.y, p.ip.x);
  const double delta = std::remainder(std::atan2(p.center.y, p.center.x) - phi, 2 * pi);
  p.phi = phi + .5 * delta;
  p.halfPhi = .5 * std::abs(delta);
  const auto cot = [](Ray d) { return d.z / std::max(.01, std::hypot(d.x, d.y)); };
  p.cot = .5 * (cot(p.ip) + cot(p.center));
  p.halfCot = .5 * std::abs(cot(p.ip) - cot(p.center));
  return p;
}

// One rectangle spans the projected IP momentum and charged centroid.
// Distance in units of each half-width also resolves overlaps between tracks.
double windowDistance(const Profile& p, edm4hep::Vector3f pos, bool barrel, int view) {
  const bool measuresPhiOrX = view == int(barrel); // Barrel view 1 measures rΔφ, endcap view 0 measures x.
  const double along = barrel ? (measuresPhiOrX ? 260. : 290.) : 320.;
  const double mx = measuresPhiOrX ? 150. : along, my = measuresPhiOrX ? along : 150.;
  const double x = pos.x, y = pos.y, z = pos.z;
  if (barrel) {
    const double r = std::hypot(x, y);
    const double dx = r * std::remainder(std::atan2(y, x) - p.phi, 2 * pi);
    return std::max(std::abs(dx) / (mx + r * p.halfPhi),
                    std::abs(z - r * p.cot) / (my + r * p.halfCot));
  }
  // Only rays pointing towards this endcap can project to its z plane.
  const bool ip = z * p.ip.z > 0, center = z * p.center.z > 0;
  if (!ip && !center) return 1.;
  const auto project = [z](Ray d) {
    const double scale = z / d.z;
    return std::array<double, 2>{scale * d.x, scale * d.y};
  };
  const auto a = project(ip ? p.ip : p.center), b = project(center ? p.center : p.ip);
  return std::max(std::abs(x - .5 * (a[0] + b[0])) / (mx + .5 * std::abs(a[0] - b[0])),
                  std::abs(y - .5 * (a[1] + b[1])) / (my + .5 * std::abs(a[1] - b[1])));
}

bool collectBars(std::vector<Profile>& profiles, const edm4hep::CalorimeterHitCollection& hits, bool barrel) {
  if (hits.size() % 2) return false;
  constexpr int last[2][9] = {{18, 18, 20, 22, 22, 24, 26, 26, 28}, {24, 24, 24, 22, 22, 22, 22, 22, 20}};
  for (std::size_t i = 0; i < hits.size(); i += 2) {
    const auto first = hits[i], second = hits[i + 1];
    const std::uint32_t id = first.getCellID();
    // The offline bar record stores the two-end sum at float precision.
    const double energy = double(float(double(first.getEnergy()) + second.getEnergy()));
    if (first.getCellID() != second.getCellID() || (id & 31) != (barrel ? 20u : 29u) ||
        !std::isfinite(energy))
      return false;
    if (energy <= 0) continue;
    const auto pos = first.getPosition();
    if (!direction(pos).valid()) return false;
    const int pair = int(barrel ? (id >> 14) & 31 : (id >> 25) & 15) - 1;
    const int view = barrel ? (id >> 19) & 63 : (id >> 29) & 1;
    if (pair < 0 || pair >= 9 || view > 1) return false;
    Profile* owner = nullptr;
    double best = 1.; // Strict interior. An exact tie keeps the earlier input track.
    for (auto& p : profiles) {
      if (!p.ip.valid()) continue;
      const double score = windowDistance(p, pos, barrel, view);
      if (score < best) {
        best = score;
        owner = &p;
      }
    }
    if (!owner) continue;
    const int m = barrel ? (id >> 5) & 31 : (id >> 6) & 127;
    const int s = barrel ? (id >> 10) & 15 : (id >> 13) & 127;
    int edge;
    bool firstRow = false;
    if (barrel) {
      const int row = id >> 25, end = view ? last[m % 2][pair] : 23;
      if (row > end) return false;
      edge = std::min(row, end - row);
      firstRow = row == 0;
    } else {
      if (m >= endcapSize || s >= endcapSize) return false;
      const auto span = endcapSpan(m, s, view, pair);
      const double u = view ? pos.y : pos.x;
      const double low = u - span.low, high = span.high - u;
      edge = span.low < span.high ? int(std::nearbyint(std::max(0., std::min(low, high)) / 15.2)) : 30;
      firstRow = low <= high;
    }
    const int shift = barrel ? 0 : endcapOffset;
    const int region = barrel ? 0 : 1 + ((id >> 5) & 1);
    owner->bars.push_back({energy, pair, view, edge, {m + shift, s + shift}, firstRow, region});
    owner->local += energy;
    if (barrel) {
      owner->barrel += energy;
    } else {
      owner->endcapSegments[region - 1][0][m] += energy;
      owner->endcapSegments[region - 1][1][s] += energy;
    }
    owner->segments[0][m + shift] += energy;
    owner->segments[1][s + shift] += energy;
    owner->layers[2 * pair + view] += energy;
  }
  return true;
}

// HCAL only indicates leakage. Count a linked cluster once per shower,
// using the closest ECAL centroid on its selected PFO for the 60 mrad cut.
double earlyHcal(const C0Shower& shower, const edm4hep::ReconstructedParticleCollection& pfos,
                 const std::set<edm4hep::Cluster>& ecal, const std::set<edm4hep::Cluster>& hcal) {
  std::set<edm4hep::Cluster> seen;
  double sum = 0;
  for (const auto* owners : {&shower.charged.pfoIndices, &shower.neutral.pfoIndices}) {
    for (int index : *owners) {
      if (index < 0 || std::size_t(index) >= pfos.size()) return EcalC0::missing;
      const auto pfo = pfos[index];
      std::vector<Ray> axes;
      for (const auto& c : pfo.getClusters())
        if (ecal.count(c)) axes.push_back(direction(c.getPosition()));
      for (const auto& c : pfo.getClusters()) {
        if (!hcal.count(c) || !seen.insert(c).second) continue;
        for (const auto& hit : c.getHits()) {
          const auto id = hit.getCellID();
          const auto system = id & 31;
          const auto layer = (id >> (system == 22 ? 9 : 10)) & 63;
          const double energy = hit.getEnergy();
          if ((system != 22 && system != 30) || layer < 1 || layer > 48 || !std::isfinite(energy) ||
              energy < 0)
            return EcalC0::missing;
          if (layer > 6) continue;
          const auto ray = direction(hit.getPosition());
          if (std::any_of(axes.begin(), axes.end(), [&](Ray a) { return ray.dot(a) > std::cos(.060); }))
            sum += energy;
        }
      }
    }
  }
  return 4. * sum;
}

// View 0 steps in x (stave), view 1 in y (part). Near the central opening
// the opposing face can be offset in the other coordinate. Count a row
// once if any active neighbor overlaps its transverse span at this depth.
bool hasEndcapNeighbor(const Bar& bar, int across) {
  if (across < 0 || across >= endcapSize) return false;
  const int part = bar.segment[0] - endcapOffset, stave = bar.segment[1] - endcapOffset;
  const auto along = endcapSpan(part, stave, 1 - bar.view, bar.pair);
  for (int i = 0; i < endcapSize; ++i) {
    const auto other = endcapSpan(bar.view ? across : i, bar.view ? i : across, 1 - bar.view, bar.pair);
    if (std::max(along.low, other.low) < std::min(along.high, other.high)) return true;
  }
  return false;
}

// An edge borders a leading gap even when the row across it is dark.
bool bordersLeadingGap(const Bar& bar, int main) {
  const int segment = bar.segment[1 - bar.view];
  int across = segment + (bar.firstRow ? -1 : 1);
  if (segment >= endcapOffset)
    return (segment == main || across == main) && hasEndcapNeighbor(bar, across - endcapOffset);
  if (bar.view == 1)
    across = (across + 32) % 32; // Modules wrap in azimuth.
  else if (across < 0 || across >= 15)
    return false; // Outer z face of the barrel.
  return segment == main || across == main;
}

void evaluate(const Profile& p, EcalC0& out, double charged, bool hasNeutral) {
  const bool barrel = p.barrel > .5 * p.local;
  const double fraction = p.barrel / p.local;
  out.mixedWeight = 2. * std::sqrt(fraction * (1. - fraction));
  const double ratio = p.local / charged;
  out.group = 2 * ((ratio >= .95) + (ratio >= .975) + (ratio >= 1.)) + int(barrel);
  const auto layer = [&](int i) { return p.layers[std::clamp(i, 0, 17)] / p.local; };
  double sharing = 0, mismatch = 0, oneSided = 0, nextRow = 0, allRows = 0, late = 0, deficit = 0;
  for (int v = 0; v < 2; ++v) {
    const auto& segments = p.segments[1 - v];
    const int main = std::max_element(std::begin(segments), std::end(segments)) - segments;
    // Sharing and imbalance use the same facing rows and regional leaders.
    // The depth observables retain the shower-wide leading index.
    int leading[3] = {int(std::max_element(segments, segments + endcapOffset) - segments)};
    for (int r = 1; r <= 2; ++r) {
      const auto& weights = p.endcapSegments[r - 1][1 - v];
      leading[r] = endcapOffset + (std::max_element(std::begin(weights), std::end(weights)) - weights);
    }
    double edge[2][9]{}, total[2][9]{}, facing[3][2]{};
    for (const auto& bar : p.bars) {
      if (bar.view != v) continue;
      const int side = bar.segment[1 - v] != main;
      const double weight = bar.energy / p.local;
      total[side][bar.pair] += weight;
      if (bar.edge == 0) {
        edge[side][bar.pair] += weight;
        const int local = leading[bar.region];
        if (bordersLeadingGap(bar, local))
          facing[bar.region][bar.segment[1 - v] != local] += bar.energy;
      }
      if (bar.edge == 1) nextRow += weight;
    }
    double u = 0, w = 0, overlap = 0;
    for (int j = 0; j < 9; ++j) {
      const double a = edge[0][j], b = edge[1][j];
      u += a;
      w += b;
      overlap += std::sqrt(a * b);
      allRows += std::sqrt(total[0][j] * total[1][j]);
      if (j >= 6) late += a + b;
      if (barrel) {
        const int i = 2 * j + v;
        const double loss = std::max(0., .5 * (layer(i - 1) + layer(i + 1)) - layer(i));
        // The offline depth-by-depth edge fractions were cached as floats.
        const double left = float(a), right = float(b), norm = std::max(1.e-6, layer(i));
        deficit += (left + right) * loss * 2. * std::sqrt(left * right) / (norm * norm);
      }
    }
    for (const auto& region : facing) {
      sharing += std::sqrt(region[0] * region[1]);
      const double difference = std::sqrt(region[0]) - std::sqrt(region[1]);
      oneSided += difference * difference;
    }
    mismatch += std::max(0., std::sqrt(u * w) - overlap);
  }
  double depth = 0;
  for (int j = 0; j < 9; ++j) depth += j * (layer(2 * j) + layer(2 * j + 1));
  out.inputs = {layer(16) + layer(17) + out.earlyHcal / p.local,
                std::log(ratio),
                -.5 * std::log1p(-std::min(.99, 2. * sharing / p.local)),
                oneSided / p.local,
                allRows - .5 * nextRow,
                late,
                barrel ? 0. : mismatch,
                barrel ? 0. : .03 * (depth - 4.),
                deficit};
  const auto& model = c0::response[out.group];
  static_assert(std::size(c0::response[0].beta) == EcalC0{}.inputs.size() + 1);
  const double base =
      std::inner_product(out.inputs.begin(), out.inputs.end(), model.beta + 1, model.beta[0]);
  // Replace the x3 contribution by its interpolation without counting it twice.
  const double correction = base + out.mixedWeight *
      ((model.mixedSlope - model.beta[3]) * out.inputs[2] + model.mixedOffset);
  out.energy = p.local * std::exp(std::clamp(correction, model.center - .15, model.center + .15));
  const double leak = std::clamp(.978 - p.local / out.energy, 0., .35);
  const double scale = std::hypot(.0026 * std::sqrt(45. / std::clamp(out.energy, 10., 85.)), .15 * leak);
  out.nominalSigma = out.energy * std::clamp(scale, .001, .04);
  out.sigma = out.nominalSigma * c0::errorScale[out.group][hasNeutral];
  out.status = EcalC0::Applied;
}
} // namespace

void calibrateEcalC0(const std::vector<C0Shower>& showers, const edm4hep::CalorimeterHitCollection* barrel,
                     const edm4hep::CalorimeterHitCollection* endcap,
                     const edm4hep::ReconstructedParticleCollection& pfos,
                     const edm4hep::ClusterCollection& ecal, const edm4hep::ClusterCollection* hcal) {
  if (showers.empty()) return;
  std::vector<Profile> profiles;
  profiles.reserve(showers.size());
  for (const auto& shower : showers) {
    shower.result = {};
    profiles.push_back(profile(shower));
  }
  // An incomplete bank could silently underestimate the sum at the transition.
  const bool complete = barrel && endcap && hcal;
  const bool valid =
      complete && collectBars(profiles, *barrel, true) && collectBars(profiles, *endcap, false);
  std::set<edm4hep::Cluster> ec, hc;
  if (valid) {
    for (const auto& c : ecal) ec.insert(c);
    for (const auto& c : *hcal) hc.insert(c);
  }
  for (std::size_t i = 0; i < showers.size(); ++i) {
    const auto& shower = showers[i];
    auto& out = shower.result;
    const auto& p = profiles[i];
    const double charged = shower.charged.energy;
    // Keep the native sum for the existing tuple diagnostic. Only C enters L/C.
    out.assigned = charged + shower.neutral.energy;
    if (shower.charged.status != 2 || !std::isfinite(charged) || charged <= 0 || !std::isfinite(out.assigned))
      out.status = EcalC0::NoObservation;
    else if (!complete)
      out.status = EcalC0::MissingBanks;
    else if (!valid)
      out.status = EcalC0::InvalidReadout;
    else if (!p.ip.valid())
      out.status = EcalC0::MissingDirection;
    else {
      out.local = p.local;
      out.earlyHcal = earlyHcal(shower, pfos, ec, hc);
      if (!std::isfinite(out.earlyHcal))
        out.status = EcalC0::InvalidReadout;
      else if (p.local <= 1.)
        out.status = EcalC0::InsufficientLight;
      else
        evaluate(p, out, charged, !shower.neutral.clusterIndices.empty());
    }
  }
}
} // namespace breakpoint
