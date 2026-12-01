#include "MaterialSites.h"
#include <cassert>

int main() {
  using breakpoint::materialSites;
  const std::vector<int> systems{1,1,2,3,4,4,5}, layers{0,1,0,0,0,1,0};
  assert((materialSites(systems,layers)==std::vector<int>{0,1,2,3,4}));
  assert((materialSites({1,4,4,5},{0,1,2,0})==std::vector<int>{0})); // Missing row0: no substitute.
  assert((materialSites({1,4,4,5},{0,0,0,0})==std::vector<int>{0,1})); // Only first row0.
  assert((materialSites({1,4},{0,0})==std::vector<int>{0})); // Last-hit guard applies to row0.
  assert((materialSites({},{})==std::vector<int>{}));
  bool rejected=false; try { materialSites({1,4},{0}); } catch(const std::invalid_argument&) { rejected=true; }
  assert(rejected);
}
