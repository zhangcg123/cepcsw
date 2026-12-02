#ifndef RECBREAKPOINT_MATERIALKICKPATH_H
#define RECBREAKPOINT_MATERIALKICKPATH_H

#include "MaterialSites.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include "edm4hep/TrackerHit.h"

namespace breakpoint {

// s is measured outwards from hit 0 along the reconstructed hit chords (mm).
class MaterialKickPath {
public:
  explicit MaterialKickPath(const std::vector<edm4hep::TrackerHit>& hits,
                            std::optional<double> ecalGapMm = std::nullopt) : m_ecalGapMm(ecalGapMm) {
    if (hits.size() < 2) throw std::invalid_argument("A material kick requires an outgoing hit interval");
    auto previous = hits.front().getPosition();
    double length = 0;
    for (const auto& hit : hits) {
      const auto p = hit.getPosition();
      length += std::hypot(p.x - previous.x, p.y - previous.y, p.z - previous.z);
      if (!std::isfinite(length)) throw std::invalid_argument("Nonfinite reconstructed hit path");
      m_path.push_back(length);
      previous = p;
    }
  }

  MaterialSearchRange searchRange() const {
    auto range = materialSearchRange(m_path.back());
    if (m_ecalGapMm) {
      range.upper = m_path.back() + *m_ecalGapMm - 5.;
      if (!std::isfinite(range.upper) || range.upper <= range.lower)
        throw std::invalid_argument("ECAL search endpoint lies before the reconstructed search start");
    }
    return range;
  }
  std::vector<double> sites(MaterialSearchRange range) const { return materialSites(m_path,range); }
  double atHit(int i) const {
    if (i < 0 || static_cast<std::size_t>(i) >= m_path.size()-1)
      throw std::out_of_range("Material site needs a following hit");
    return m_path[i];
  }
  int owner(double sMm) const {
    if (!std::isfinite(sMm) || sMm < 0 || sMm > m_path.back() + m_ecalGapMm.value_or(0.))
      throw std::out_of_range("Material location outside the reconstructed hit path");
    // At a measured site the kick is downstream of its hit update. Coincident
    // observations share a coordinate; the last possible outgoing interval owns it.
    const auto end = m_ecalGapMm ? m_path.end() : m_path.end()-1;
    return static_cast<int>(std::upper_bound(m_path.begin(), end, sMm)-m_path.begin())-1;
  }
  double offset(double sMm) const { return sMm-m_path[owner(sMm)]; }
private:
  std::vector<double> m_path;
  std::optional<double> m_ecalGapMm;
};

} // namespace breakpoint
#endif
