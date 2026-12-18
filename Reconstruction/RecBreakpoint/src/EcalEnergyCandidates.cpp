#include "ChargedEnergyCandidate.h"
#include "NeutralLossCandidate.h"

#include <cmath>
#include <set>
#include <stdexcept>

namespace breakpoint {
namespace {
constexpr double pi = 3.14159265358979323846;
struct Direction { double theta = 0, phi = 0; };

Direction direction(double x, double y, double z) {
  const double transverse = std::hypot(x, y);
  if (!std::isfinite(transverse) || !std::isfinite(z) ||
      !(std::hypot(transverse, z) > 0))
    throw std::invalid_argument("Invalid ECAL reference or cluster position");
  return {std::atan2(transverse, z), std::atan2(y, x)};
}

bool usableCluster(const edm4hep::Cluster& cluster, const std::set<edm4hep::Cluster>& ecal) {
  return ecal.count(cluster) && cluster.hits_size() > 0 &&
         std::isfinite(cluster.getEnergy()) && cluster.getEnergy() > 0;
}

double addClusterEnergy(double energy, double stochasticError, double constantError,
                        double& totalEnergy, double& variance) {
  const double sigma = ecalEnergyError(energy, stochasticError, constantError);
  totalEnergy += energy;
  variance += sigma * sigma;
  return sigma;
}
} // namespace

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
    if (++linkedPfos > 1) return {3, 0, 0, {}, {}, {}};
    result.pfoIndices.push_back(pfo.id().index);
    for (const auto& cluster : pfo.getClusters()) {
      if (!usableCluster(cluster, available)) continue;
      if (!selected.insert(cluster).second) continue;
      result.clusterIndices.push_back(cluster.id().index);
      if (selected.size() == 1) result.position = cluster.getPosition();
      addClusterEnergy(cluster.getEnergy(), stochasticError, constantError, result.energy, variance);
    }
  }
  result.sigma = std::sqrt(variance);
  if (linkedPfos == 1 && result.energy > 0) result.status = 2;
  return result;
}

NeutralLossCandidate collectNeutralLoss(const edm4hep::Track& track,
    const edm4hep::ReconstructedParticleCollection& pfos,
    const edm4hep::ClusterCollection& ecalClusters,
    double thetaWindow, double phiWindow,
    double stochasticError, double constantError) {
  if (!std::isfinite(thetaWindow) || !std::isfinite(phiWindow) ||
      thetaWindow <= 0 || thetaWindow >= pi ||
      phiWindow <= 0 || phiWindow >= pi ||
      !std::isfinite(stochasticError) || stochasticError < 0 ||
      !std::isfinite(constantError) || constantError < 0 ||
      stochasticError + constantError <= 0)
    throw std::invalid_argument("Invalid neutral-loss window or energy error");

  NeutralLossCandidate result;
  Direction reference;
  bool hasReference = false;
  for (const auto& state : track.getTrackStates()) {
    if (state.location != edm4hep::TrackState::AtCalorimeter) continue;
    const auto& point = state.referencePoint;
    reference = direction(point.x, point.y, point.z);
    hasReference = true;
    break;
  }
  if (!hasReference) return result;
  result.hasReference = true;

  std::set<edm4hep::Cluster> ecal;
  for (const auto& cluster : ecalClusters) ecal.insert(cluster);
  std::set<edm4hep::Cluster> selected;
  double variance = 0;
  for (const auto& pfo : pfos) {
    if (pfo.getCharge() != 0 || !pfo.getTracks().empty()) continue;
    bool selectedPfo = false;
    for (const auto& cluster : pfo.getClusters()) {
      if (!usableCluster(cluster, ecal)) continue;
      const double energy = cluster.getEnergy();
      const auto& point = cluster.getPosition();
      Direction candidate;
      try { candidate = direction(point.x, point.y, point.z); }
      catch (const std::invalid_argument&) { continue; }
      const double dphi = std::remainder(candidate.phi - reference.phi, 2 * pi);
      if (std::abs(candidate.theta - reference.theta) > thetaWindow ||
          std::abs(dphi) > phiWindow) continue;
      selectedPfo = true;
      if (!selected.insert(cluster).second) continue;
      result.clusterIndices.push_back(cluster.id().index);
      result.clusterEnergies.push_back(energy);
      const double sigma = addClusterEnergy(energy, stochasticError, constantError, result.energy, variance);
      result.clusterEnergyErrors.push_back(sigma);
    }
    if (selectedPfo) result.pfoIndices.push_back(pfo.id().index);
  }
  result.sigmaEnergy = std::sqrt(variance);
  return result;
}
} // namespace breakpoint
