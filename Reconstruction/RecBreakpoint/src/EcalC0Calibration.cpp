#include "EcalC0Calibration.h"
#include "EcalC0Parameters.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <set>

namespace breakpoint {
namespace {
constexpr double pi = 3.14159265358979323846;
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
};
struct Profile {
  Ray ip, entry, center;
  std::vector<Bar> bars;
  double local = 0, barrel = 0;
  // Assign the leading module and stave using both orientations.
  double segments[2][48]{};
  double layers[18]{};
};

Profile profile(const C0Shower& shower) {
  Profile p;
  for (const auto& state : shower.track.getTrackStates()) {
    if (state.location == edm4hep::TrackState::AtIP)
      p.ip = unit(std::cos(double(state.phi)), std::sin(double(state.phi)), state.tanLambda);
    if (state.location == edm4hep::TrackState::AtCalorimeter && !p.entry.valid())
      p.entry = direction(state.referencePoint);
  }
  if (!p.entry.valid()) p.entry = p.ip;
  if (shower.charged.clusterIndices.size() == 1) p.center = direction(shower.charged.position);
  if (!p.center.valid()) p.center = p.entry;
  return p;
}

// The IP direction and the cluster direction bound the projected strip.
// Widen it by 150 mm in the measured coordinate and by the bar half-window
// in the other coordinate. Keep the two projections on the same phi branch.
bool inWindow(const Profile& p, edm4hep::Vector3f pos, bool barrel, int view) {
  const double x = pos.x, y = pos.y, z = pos.z, r = std::hypot(x, y), phi = std::atan2(y, x);
  const auto offset = [&](Ray d) -> std::array<double, 2> {
    if (barrel)
      return {r * std::remainder(phi - std::atan2(d.y, d.x), 2 * pi),
              z - d.z * r / std::max(.01, std::hypot(d.x, d.y))};
    const double scale = z * d.z > 0 ? z / d.z : 1.e5;
    return {x - d.x * scale, y - d.y * scale};
  };
  const auto a = offset(p.ip), b = offset(p.center);
  const auto outside = [&](int j) { return std::max(std::min(a[j], b[j]), -std::max(a[j], b[j])); };
  const int measured = (view == int(barrel)) ? 0 : 1;
  return outside(measured) < 150. && outside(1 - measured) < (barrel ? (measured ? 290. : 260.) : 320.);
}

bool collectBars(std::vector<Profile>& profiles, const edm4hep::CalorimeterHitCollection& hits, bool barrel) {
  if (hits.size() % 2) return false;
  constexpr int last[2][9] = {{18, 18, 20, 22, 22, 24, 26, 26, 28}, {24, 24, 24, 22, 22, 22, 22, 22, 20}};
  const double minCos = std::cos(.405);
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
    const auto ray = direction(pos);
    if (!ray.valid()) return false;
    Profile* owner = nullptr;
    double best = minCos;
    for (auto& p : profiles) {
      if (!p.ip.valid()) continue;
      const double score = std::max({ray.dot(p.ip), ray.dot(p.entry), ray.dot(p.center)});
      if (score > best) {
        best = score;
        owner = &p;
      }
    }
    if (!owner) continue;
    const int pair = int(barrel ? (id >> 14) & 31 : (id >> 25) & 15) - 1;
    const int view = barrel ? (id >> 19) & 63 : (id >> 29) & 1;
    if (pair < 0 || pair >= 9 || view > 1) return false;
    if (!inWindow(*owner, pos, barrel, view)) continue;
    const int m = barrel ? (id >> 5) & 31 : (id >> 6) & 127;
    const int s = barrel ? (id >> 10) & 15 : (id >> 13) & 127;
    int edge;
    if (barrel) {
      const int row = id >> 25, end = view ? last[m % 2][pair] : 23;
      if (row > end) return false;
      edge = std::min(row, end - row);
    } else {
      if (m >= 11 || s >= 11) return false;
      const auto index = c0::spanByPair[c0::segment[m][s][view]][pair];
      const auto span = c0::spans[index];
      const double u = view ? pos.y : pos.x;
      edge = index ? int(std::nearbyint(std::max(0., std::min(u - span.low, span.high - u)) / 15.2)) : 30;
    }
    const int shift = barrel ? 0 : 32;
    owner->bars.push_back({energy, pair, view, edge, {m + shift, s + shift}});
    owner->local += energy;
    if (barrel) owner->barrel += energy;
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

// Rows zero and one are the outermost two crystal rows. In each view compare
// the leading segment with the union of the others at each crossed pair.
void evaluate(const Profile& p, EcalC0& out, bool hasNeutral) {
  const bool barrel = p.barrel > .5 * p.local;
  const double ratio = p.local / out.assigned;
  out.group = 2 * ((ratio >= .95) + (ratio >= .975) + (ratio >= 1.)) + int(barrel);
  const auto layer = [&](int i) { return p.layers[std::clamp(i, 0, 17)] / p.local; };
  double sharing = 0, mismatch = 0, oneSided = 0, nextRow = 0, allRows = 0, late = 0, deficit = 0;
  for (int v = 0; v < 2; ++v) {
    const auto& segments = p.segments[1 - v];
    const int main = std::max_element(std::begin(segments), std::end(segments)) - segments;
    double edge[2][9]{}, total[2][9]{};
    for (const auto& bar : p.bars) {
      if (bar.view != v) continue;
      const int side = bar.segment[1 - v] != main;
      const double weight = bar.energy / p.local;
      total[side][bar.pair] += weight;
      if (bar.edge == 0) edge[side][bar.pair] += weight;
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
    const double g = std::sqrt(u * w);
    sharing += g;
    mismatch += std::max(0., g - overlap);
    oneSided += std::max(0., u + w - 2 * g);
  }
  double depth = 0;
  for (int j = 0; j < 9; ++j) depth += j * (layer(2 * j) + layer(2 * j + 1));
  out.inputs = {std::min(.085, layer(16) + layer(17)) + std::min(.06, out.earlyHcal / p.local),
                std::log(ratio),
                barrel ? -.5 * std::log1p(-std::min(.99, 2 * sharing)) + deficit : sharing,
                oneSided,
                allRows - .5 * nextRow,
                late,
                barrel ? 0. : mismatch,
                barrel ? 0. : .03 * (depth - 4.)};
  const auto& model = c0::response[out.group];
  const double correction =
      std::inner_product(out.inputs.begin(), out.inputs.end(), model.beta + 1, model.beta[0]);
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
    out.assigned = shower.charged.energy + shower.neutral.energy;
    if (shower.charged.status != 2 || !std::isfinite(out.assigned) || out.assigned <= 0)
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
        evaluate(p, out, !shower.neutral.clusterIndices.empty());
    }
  }
}
} // namespace breakpoint
