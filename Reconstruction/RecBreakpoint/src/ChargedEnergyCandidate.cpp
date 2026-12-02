#include "ChargedEnergyCandidate.h"
#include <cmath>
#include <set>
#include <stdexcept>

namespace breakpoint {
ChargedEnergyCandidate collectChargedEnergy(const edm4hep::Track& track,
    const edm4hep::ReconstructedParticleCollection& pfos,
    const edm4hep::ClusterCollection& ecalClusters,
    double stochasticError, double constantError) {
  if (!std::isfinite(stochasticError) || stochasticError < 0 ||
      !std::isfinite(constantError) || constantError < 0 ||
      stochasticError + constantError <= 0)
    throw std::invalid_argument("Invalid charged ECAL energy error");
  ChargedEnergyCandidate result;
  std::set<edm4hep::Cluster> available, selected;
  for (const auto& cluster : ecalClusters) available.insert(cluster);
  int linkedPfos = 0;
  double variance = 0;
  for (const auto& pfo : pfos) {
    if (pfo.getCharge() == 0) continue;
    bool ownsTrack = false;
    for (const auto& linked : pfo.getTracks())
      if (linked == track) { ownsTrack = true; break; }
    if (!ownsTrack) continue;
    if (++linkedPfos > 1) return {3, 0, 0, {}};
    result.pfoIndices.push_back(pfo.id().index);
    for (const auto& cluster : pfo.getClusters()) {
      if (!available.count(cluster) || cluster.hits_size() == 0 ||
          !std::isfinite(cluster.getEnergy()) || cluster.getEnergy() <= 0) continue;
      if (!selected.insert(cluster).second) continue;
      const double value = cluster.getEnergy();
      result.clusterIndices.push_back(cluster.id().index);
      result.energy += value;
      const double sigma = stochasticError * std::sqrt(value) + constantError * value;
      variance += sigma * sigma;
    }
  }
  result.sigma = std::sqrt(variance);
  if (linkedPfos == 1 && result.energy > 0) result.status = 2;
  return result;
}
} // namespace breakpoint
