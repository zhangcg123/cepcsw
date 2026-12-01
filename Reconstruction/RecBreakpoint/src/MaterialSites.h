#ifndef RECBREAKPOINT_MATERIALSITES_H
#define RECBREAKPOINT_MATERIALSITES_H

#include <stdexcept>
#include <vector>

namespace breakpoint {
// Enumerate silicon hits and the first TPC row 0 with an outgoing interval.
inline std::vector<int> materialSites(const std::vector<int>& systems,
    const std::vector<int>& layers) {
  if (systems.size()!=layers.size())
    throw std::invalid_argument("Misaligned material-site detector and layer IDs");
  std::vector<int> points;
  bool addedTpcRow0=false;
  for (std::size_t i=0;i+1<systems.size();++i) {
    const bool silicon=systems[i]>=1 && systems[i]<=3;
    const bool tpcRow0=systems[i]==4 && layers[i]==0 && !addedTpcRow0;
    if (silicon || tpcRow0) points.push_back(static_cast<int>(i));
    if (tpcRow0) addedTpcRow0=true;
  }
  return points;
}
} // namespace breakpoint
#endif
