#ifndef RECBREAKPOINT_MATERIALSITES_H
#define RECBREAKPOINT_MATERIALSITES_H

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace breakpoint {
struct MaterialSearchRange {
  double lower, upper;

  double width() const { return upper-lower; }
  double at(double fraction) const {
    if (fraction<=0.) return lower;
    if (fraction>=1.) return upper;
    return std::min(upper,lower+fraction*width());
  }
};

inline MaterialSearchRange materialSearchRange(double pathLength) {
  if (!(pathLength>0.) || !std::isfinite(pathLength))
    throw std::invalid_argument("A reconstructed material search requires a positive hit-path length");
  // Keep the kick between the first and last hit updates.
  const double inset=std::min(.01,.25*pathLength);
  return {inset,pathLength-inset};
}

// Try the search endpoints and each distinct hit coordinate between them.
inline std::vector<double> materialSites(const std::vector<double>& hitPath, MaterialSearchRange range) {
  std::vector<double> points{range.lower};
  for (double s : hitPath)
    if (s>points.back() && s<range.upper) points.push_back(s);
  points.push_back(range.upper);
  return points;
}
} // namespace breakpoint
#endif
