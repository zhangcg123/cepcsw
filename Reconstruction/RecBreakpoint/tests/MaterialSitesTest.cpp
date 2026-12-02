#include "MaterialSites.h"
#include <cassert>

int main() {
  using breakpoint::materialSearchRange;
  using breakpoint::materialSites;
  const auto range=materialSearchRange(1800.);
  assert(range.lower==.01 && range.upper==1799.99);
  assert(range.at(0.)==range.lower && range.at(1.)==range.upper);
  const std::vector<double> path{0.,0.,10.,10.,620.,1200.,1750.,1800.};
  assert((materialSites(path,range)==std::vector<double>{.01,10.,620.,1200.,1750.,1799.99}));
  const auto shortRange=materialSearchRange(.004);
  assert(shortRange.lower>0. && shortRange.width()>0. && shortRange.upper<.004);
  bool rejected=false; try { materialSearchRange(0.); } catch(const std::invalid_argument&) { rejected=true; }
  assert(rejected);
}
