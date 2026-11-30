#ifndef RECBREAKPOINT_MATERIALKICKGEOMETRY_H
#define RECBREAKPOINT_MATERIALKICKGEOMETRY_H

#include "kaltest/THelicalTrack.h"
#include <cmath>

namespace breakpoint {
inline double materialKickAngle(const THelicalTrack& helix, double offsetMm) {
  return -offsetMm / (helix.GetRho() * std::hypot(1., helix.GetTanLambda()));
}
}
#endif
