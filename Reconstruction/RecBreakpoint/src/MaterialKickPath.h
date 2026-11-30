#ifndef RECBREAKPOINT_MATERIALKICKPATH_H
#define RECBREAKPOINT_MATERIALKICKPATH_H

#include "LocationFitScan.h"
#include "UTIL/BitField64.h"
#include "UTIL/ILDConf.h"
#include "edm4hep/TrackerHit.h"

namespace breakpoint {

// s is measured outwards from hit 0 along the reconstructed hit chords (mm).
class MaterialKickPath {
public:
  explicit MaterialKickPath(const std::vector<edm4hep::TrackerHit>& hits) {
    if (hits.size() < 2) throw std::invalid_argument("A material kick requires an outgoing hit interval");
    std::vector<int> systems, layers;
    UTIL::BitField64 id(lcio::ILDCellID0::encoder_string);
    auto previous = hits.front().getPosition();
    double length = 0;
    for (const auto& hit : hits) {
      const auto p = hit.getPosition();
      length += std::hypot(p.x - previous.x, p.y - previous.y, p.z - previous.z);
      if (!std::isfinite(length)) throw std::invalid_argument("Nonfinite reconstructed hit path");
      m_path.push_back(length);
      previous = p;
      id.setValue(hit.getCellID());
      systems.push_back(id["subdet"]);
      layers.push_back(id["layer"]);
    }
    m_sites = locationScanPoints(systems, layers);
    m_sites.erase(m_sites.begin()); // The first scan entry is the independent null hypothesis.
  }

  const std::vector<int>& sites() const { return m_sites; }
  double atHit(int i) const {
    if (i < 0 || static_cast<std::size_t>(i) >= m_path.size()-1)
      throw std::out_of_range("Material site needs a following hit");
    return m_path[i];
  }
  double maximum() const {
    if (m_sites.empty()) throw std::invalid_argument("No eligible reconstructed material sites");
    return atHit(m_sites.back());
  }
  int owner(double sMm) const {
    if (!std::isfinite(sMm) || sMm < 0 || sMm > m_path.back())
      throw std::out_of_range("Material location outside the reconstructed hit path");
    // At a measured site the kick is downstream of its hit update. Coincident
    // observations share a coordinate; the last possible outgoing interval owns it.
    return static_cast<int>(std::upper_bound(m_path.begin(), m_path.end()-1, sMm)-m_path.begin())-1;
  }
  double offset(double sMm) const { return sMm-atHit(owner(sMm)); }
private:
  std::vector<double> m_path;
  std::vector<int> m_sites;
};

} // namespace breakpoint
#endif
