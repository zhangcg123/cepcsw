#include "MaterialKickGeometry.h"
#include "KalmanAdapter.h"
#include "BreakpointTrackSystem.h"
#include "TrackSystemSvc/MarlinTrkUtils.h"
#include "UTIL/BitSet32.h"
#include "UTIL/BitField64.h"
#include "UTIL/ILDConf.h"
#include "kaldet/ILDVMeasLayer.h"
#include "kaldet/ILDVTrackHit.h"
#include "kaldet/ILDCylinderHit.h"
#include "kaltest/TKalTrack.h"
#include "kaltest/TKalTrackSite.h"
#include "kaltest/TKalTrackState.h"
#include "kaltest/TKalFilterCond.h"
#include "kaltest/THelicalTrack.h"
#include "kaltest/TKalDetCradle.h"
#include "kaltest/TVSurface.h"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace breakpoint {
namespace {
void requireSuccess(int status, const char* operation) {
  if (status != MarlinTrk::IMarlinTrack::success)
    throw std::runtime_error(std::string(operation) + ": MarlinTrk status " + std::to_string(status));
}

class HitAcceptance : public TKalFilterCond {
public:
  explicit HitAcceptance(double maximum) : m_maximum(maximum) {}
  Bool_t IsAccepted(const TKalTrackSite& site) override {
    return std::isfinite(site.GetDeltaChi2()) && site.GetDeltaChi2() < m_maximum;
  }
private:
  double m_maximum;
};

std::unique_ptr<TKalTrackSite> makeSite(BreakpointTrackSystem& system,
                                      edm4hep::TrackerHit hit) {
  const auto* layer = system.layer(hit);
  if (!layer) throw std::runtime_error("No measurement layer for reconstructed hit");
  std::unique_ptr<ILDVTrackHit> nativeHit(layer->ConvertLCIOTrkHit(hit));
  if (!nativeHit) throw std::runtime_error("Cannot convert reconstructed hit");
  auto site = std::make_unique<TKalTrackSite>(*nativeHit, 5);
  site->SetHitOwner();
  nativeHit.release();
  site->SetOwner();
  return site;
}

TrackState readNative(TKalTrackSite& site, TVKalSite::EStType type) {
  const auto& native = site.GetState(type);
  TrackState state;
  state.pivot = {site.GetPivot().X(), site.GetPivot().Y(), site.GetPivot().Z()};
  for (int i = 0; i < 5; ++i) {
    state.mean(i, 0) = native(i, 0);
    for (int j = 0; j < 5; ++j) state.covariance(i, j) = native.GetCovMat()(i, j);
  }
  validateCovariance(state.covariance);
  return state;
}

std::unique_ptr<TKalTrackSite> sourceSite(BreakpointTrackSystem& system, double bz,
    const TrackState& input, edm4hep::TrackerHit sourceHit, TMatrixD& pivotJacobian) {
  auto source = makeSite(system, sourceHit);
  const auto& hit = source->GetHit();
  // Retain the exact surface pivot, not its float EDM serialization.
  const TVector3 pivot = hit.GetMeasLayer().HitToXv(hit);
  THelicalTrack helix(input.mean(0, 0), input.mean(1, 0), input.mean(2, 0),
      input.mean(3, 0), input.mean(4, 0), input.pivot.x, input.pivot.y, input.pivot.z, bz);
  TMatrixD covariance(input.covariance);
  pivotJacobian.ResizeTo(5, 5);
  pivotJacobian.UnitMatrix();
  double angle = 0;
  helix.MoveTo(pivot, angle, &pivotJacobian, &covariance);
  source->SetPivot(pivot);
  TKalMatrix mean(5, 1), cov(covariance);
  mean(0, 0) = helix.GetDrho(); mean(1, 0) = helix.GetPhi0();
  mean(2, 0) = helix.GetKappa(); mean(3, 0) = helix.GetDz(); mean(4, 0) = helix.GetTanLambda();
  source->Add(new TKalTrackState(mean, cov, *source, TVKalSite::kPredicted, 5));
  source->Add(new TKalTrackState(mean, cov, *source, TVKalSite::kFiltered, 5));
  return source;
}

TMatrixD displacedMean(const TrackState& source, double b, double offset, double bz) {
  TMatrixD mapped(source.mean);
  if (b == 0. || offset == 0.) {
    mapped(2,0) *= std::exp(b);
    return mapped;
  }
  const TVector3 pivot(source.pivot.x, source.pivot.y, source.pivot.z);
  THelicalTrack before(source.mean, pivot, bz);
  const double angle = materialKickAngle(before, offset);
  const auto point = before.CalcXAt(angle);
  double shift = 0.;
  before.MoveTo(point, shift);
  mapped(0,0)=before.GetDrho(); mapped(1,0)=before.GetPhi0();
  mapped(2,0)=before.GetKappa()*std::exp(b); mapped(3,0)=before.GetDz();
  mapped(4,0)=before.GetTanLambda();
  THelicalTrack after(mapped, point, bz);
  after.MoveTo(pivot, shift);
  mapped(0,0)=after.GetDrho(); mapped(1,0)=after.GetPhi0(); mapped(2,0)=after.GetKappa();
  mapped(3,0)=after.GetDz(); mapped(4,0)=after.GetTanLambda();
  return mapped;
}

TMatrixD displacedJacobian(const TrackState& source, double b, double offset, double bz) {
  TMatrixD f(5,5);
  f.UnitMatrix();
  if (b == 0. || offset == 0.) {
    f(2,2)=std::exp(b);
    return f;
  }
  const double steps[] = {1.e-4, 1.e-7, std::min(.01*std::abs(source.mean(2,0)),
      std::max(1.e-8,std::abs(source.mean(2,0))*1.e-5)), 1.e-4, 1.e-6};
  for (int j=0;j<5;++j) {
    auto plus=source, minus=source;
    plus.mean(j,0)+=steps[j]; minus.mean(j,0)-=steps[j];
    const auto difference=stateDifference(displacedMean(plus,b,offset,bz),displacedMean(minus,b,offset,bz));
    for (int k=0;k<5;++k) f(k,j)=difference(k,0)/(2.*steps[j]);
  }
  return f;
}

TrackState mapKick(const TrackState& input, double b, double offset, double bz,
                   bool inverse, TMatrixD& f) {
  if (!std::isfinite(b) || b<0. || !std::isfinite(offset) || offset<0. ||
      !std::isfinite(input.mean(2,0)) || input.mean(2,0)==0.)
    throw std::invalid_argument("Invalid displaced breakpoint");
  TrackState result=input;
  if (!inverse || b==0. || offset==0.) {
    const double exponent=inverse ? -b : b;
    result.mean=displacedMean(input,exponent,offset,bz);
    f=displacedJacobian(input,exponent,offset,bz);
  } else {
    // The path offset is defined on the incoming helix. Invert that same
    // outward map at the upstream pivot before updating the inward hit.
    result.mean=displacedMean(input,-b,offset,bz);
    for (int i=0;;++i) {
      auto residual=stateDifference(displacedMean(result,b,offset,bz),input.mean);
      f=displacedJacobian(result,b,offset,bz);
      double determinant=0.; f.Invert(&determinant);
      if (!std::isfinite(determinant) || determinant==0.)
        throw std::runtime_error("Singular inverse displaced breakpoint");
      if (residual.NormInf()<1.e-8) break;
      if (i==8) throw std::runtime_error("Inverse displaced breakpoint did not close");
      result.mean-=f*residual;
    }
  }
  result.covariance=f*input.covariance*transpose(f);
  validateCovariance(result.covariance);
  return result;
}

MeasurementStep nativeStep(BreakpointTrackSystem& system, double bz, double maximum,
    const TrackState& input, edm4hep::TrackerHit sourceHit, edm4hep::TrackerHit targetHit,
    const std::vector<DisplacedMaterialKick>& inverseKicks = {}) {
  TKalTrack track;
  track.SetOwner();
  TMatrixD pivotJacobian;
  auto source = sourceSite(system, bz, input, sourceHit, pivotJacobian);
  auto* sourcePointer = source.release();
  track.Add(sourcePointer);

  auto target = makeSite(system, targetHit);
  HitAcceptance acceptance(maximum);
  target->SetFilterCond(&acceptance);
  MeasurementStep result;
  TMatrixD lossMap(5, 5);
  lossMap.UnitMatrix();
  if (!inverseKicks.empty()) {
    // Same physical owner as outward: propagation reaches hit i with the
    // post-loss curvature, then exp(-b) restores the pre-loss state at i.
    // Native KalTest still performs the entire measurement update.
    // The local track constructor registers this sole live fit. Native
    // material routines use its mass; never silently inherit another fit.
    if (TVKalSystem::GetCurInstancePtr() != &track)
      throw std::runtime_error("Inverse breakpoint requires its own active native track");
    sourcePointer->GetState(TVKalSite::kFiltered).Propagate(*target);
    auto& prediction = target->GetState(TVKalSite::kPredicted);
    auto restored=readNative(*target,TVKalSite::kPredicted);
    for (const auto& kick : inverseKicks) {
      TMatrixD jacobian(5,5);
      restored=mapKick(restored,kick.logLoss,kick.offsetMm,bz,true,jacobian);
      lossMap=jacobian*lossMap;
    }
    prediction.SetStateVec(TKalMatrix(restored.mean));
    prediction.SetCovMat(TKalMatrix(restored.covariance));
    if (!target->Filter()) throw std::runtime_error("KalTest rejected inverse-breakpoint hit update");
    track.Add(target.get());
  } else if (!track.AddAndFilter(*target)) {
    throw std::runtime_error("KalTest rejected propagation/hit update");
  }
  auto* targetPointer = target.release(); // track now owns the accepted site
  result.predicted = readNative(*targetPointer, TVKalSite::kPredicted);
  result.filtered = readNative(*targetPointer, TVKalSite::kFiltered);
  result.transport = lossMap * sourcePointer->GetState(TVKalSite::kFiltered).GetPropMat() * pivotJacobian;
  result.noise = lossMap * sourcePointer->GetState(TVKalSite::kFiltered).GetProcNoiseMat()
      * transpose(lossMap);
  result.chi2 = targetPointer->GetDeltaChi2();
  result.dimension = targetPointer->GetDimension();
  return result;
}

} // namespace

std::unique_ptr<MarlinTrk::IMarlinTrack> KalmanAdapter::initialized(
    const edm4hep::TrackState& state, edm4hep::TrackerHit hit, bool inward) const {
  std::unique_ptr<MarlinTrk::IMarlinTrack> track(m_system->createTrack());
  if (!track) throw std::runtime_error("Cannot create MarlinTrk track");
  requireSuccess(track->addHit(hit), "Register source hit");
  requireSuccess(track->initialise(state, m_bz, inward), "Initialize KF state");
  return track;
}

std::array<int, 3> KalmanAdapter::seedHitIndices(
    const std::vector<edm4hep::TrackerHit>& hits) const {
  std::vector<int> usable;
  for (std::size_t i = 0; i < hits.size(); ++i) {
    if (!UTIL::BitSet32(hits[i].getType())[UTIL::ILDTrkHitTypeBit::ONE_DIMENSIONAL])
      usable.push_back(static_cast<int>(i));
  }
  return selectSeedHitIndices(usable, m_seedSelection);
}

edm4hep::TrackState KalmanAdapter::prefit(const std::vector<edm4hep::TrackerHit>& hits,
                                       double scale) const {
  const auto indices = seedHitIndices(hits);
  std::vector<edm4hep::TrackerHit> prefitHits{
      hits[indices[0]], hits[indices[1]], hits[indices[2]]};
  edm4hep::TrackState prefit{};
  requireSuccess(MarlinTrk::createPrefit(prefitHits, &prefit, m_bz, false), "Three-hit prefit");
  prefit.covMatrix.fill(0);
  const int diagonal[] = {0, 2, 5, 9, 14};
  const double variances[] = {1.e6, 1.e2, 1.e-4, 1.e6, 1.e2};
  for (int i = 0; i < 5; ++i) prefit.covMatrix[diagonal[i]] = scale * variances[i];
  return prefit;
}

MeasurementStep KalmanAdapter::seed(const std::vector<edm4hep::TrackerHit>& hits,
                                    double scale, const std::optional<BeamSpotSettings>& beam) const {
  if (beam) {
    const auto beamSeed = repivotBeamState(fromEDM(prefit(hits, scale), m_bz),
                                           {beam->x, beam->y, 0}, m_bz);
    auto measurement = updateBeamSpot(beamSeed, *beam);
    const auto* ipLayer = m_system->ipLayer();
    if (!ipLayer || std::hypot(beam->x, beam->y) + std::abs(measurement.filtered.mean(0,0)) >= ipLayer->GetR())
      throw std::runtime_error("Beam state must lie inside the native IP navigation layer");

    TKalTrack track;
    track.SetOwner();
    // The existing vacuum IP layer supplies navigation, not a second hit update.
    // The physical source state and beam observation are at the beam pivot.
    double coordinates[2] = {0,0}, errors[2] = {1,1};
    auto anchor = std::make_unique<ILDCylinderHit>(*ipLayer, coordinates, errors, m_bz, edm4hep::TrackerHit{});
    auto source = std::make_unique<TKalTrackSite>(*anchor, 5);
    source->SetHitOwner();
    anchor.release();
    source->SetOwner();
    source->SetPivot(TVector3(beam->x, beam->y, 0));
    source->Add(new TKalTrackState(TKalMatrix(measurement.predicted.mean),
        TKalMatrix(measurement.predicted.covariance), *source, TVKalSite::kPredicted, 5));
    source->Add(new TKalTrackState(TKalMatrix(measurement.filtered.mean),
        TKalMatrix(measurement.filtered.covariance), *source, TVKalSite::kFiltered, 5));
    auto* sourcePointer = source.release();
    track.Add(sourcePointer);
    auto target = makeSite(*m_system, hits.front());
    HitAcceptance acceptance(m_maxChi2);
    target->SetFilterCond(&acceptance);
    // Exactly the same native propagation + real-hit update as nativeStep().
    if (!track.AddAndFilter(*target))
      throw std::runtime_error("KalTest rejected beam-to-first-hit propagation/update");
    auto* targetPointer = target.release();
    MeasurementStep step;
    step.predicted = readNative(*targetPointer, TVKalSite::kPredicted);
    step.filtered = readNative(*targetPointer, TVKalSite::kFiltered);
    step.transport = sourcePointer->GetState(TVKalSite::kFiltered).GetPropMat();
    step.noise = sourcePointer->GetState(TVKalSite::kFiltered).GetProcNoiseMat();
    step.chi2 = targetPointer->GetDeltaChi2();
    step.dimension = targetPointer->GetDimension();
    measurement.firstHitPredicted = step.predicted;
    measurement.transport = step.transport;
    measurement.noise = step.noise;
    const TMatrixD expected = step.transport * measurement.filtered.covariance * transpose(step.transport) + step.noise;
    for (int i=0;i<5;++i) for (int j=0;j<5;++j)
      measurement.covarianceClosure = std::max(measurement.covarianceClosure,
          std::abs(expected(i,j)-step.predicted.covariance(i,j)) /
          std::sqrt(step.predicted.covariance(i,i)*step.predicted.covariance(j,j)));
    if (measurement.covarianceClosure > 1.e-8)
      throw std::runtime_error("Beam-to-first-hit native covariance closure failed");
    step.beamSpot = std::move(measurement);
    return step;
  }
  return nativeStep(*m_system, m_bz, m_maxChi2, fromEDM(prefit(hits, scale), m_bz),
                    hits.front(), hits.front());
}

edm4hep::TrackState KalmanAdapter::referenceKF(
    const std::vector<edm4hep::TrackerHit>& hits, double scale, bool backwardFilter) const {
  auto track = initialized(prefit(hits, scale), hits.front(), false);
  for (auto hit : hits) {
    double chi2 = 0;
    requireSuccess(track->addAndFit(hit, chi2, m_maxChi2), "Reference KF update");
  }
  edm4hep::TrackState ip;
  auto first = hits.front();
  double chi2 = 0;
  int ndf = 0;
  if (backwardFilter) {
    auto last = hits.back();
    requireSuccess(track->smooth(last), "Reference KF last-hit smooth");
    edm4hep::TrackState seed;
    requireSuccess(track->getTrackState(last, seed, chi2, ndf), "Reference KF last state");
    // Match the standard finalizer: register the last hit as dummy only.
    auto inward = initialized(seed, last, false);
    for (int i = static_cast<int>(hits.size()) - 2; i >= 0; --i) {
      auto hit = hits[i];
      requireSuccess(inward->addAndFit(hit, chi2, m_maxChi2), "Reference inward KF update");
    }
    requireSuccess(inward->propagate(edm4hep::Vector3d{0, 0, 0}, first, ip, chi2, ndf),
                   "Reference inward KF IP propagation");
    return ip;
  }
  requireSuccess(track->smooth(), "Reference KF smooth");
  requireSuccess(track->extrapolate(edm4hep::Vector3d{0, 0, 0}, first, ip, chi2, ndf),
                 "Reference KF IP extrapolation");
  return ip;
}

MeasurementStep KalmanAdapter::advance(const TrackState& source,
    edm4hep::TrackerHit sourceHit, edm4hep::TrackerHit targetHit) const {
  return nativeStep(*m_system, m_bz, m_maxChi2, source, sourceHit, targetHit);
}

GaussianHitModel KalmanAdapter::gaussianHitModel(edm4hep::TrackerHit hit,
    const TrackState& reference) const {
  auto site = makeSite(*m_system, hit);
  const auto pivot = site->GetPivot();
  if (std::abs(reference.pivot.x - pivot.X()) > 1.e-8 ||
      std::abs(reference.pivot.y - pivot.Y()) > 1.e-8 ||
      std::abs(reference.pivot.z - pivot.Z()) > 1.e-8)
    throw std::runtime_error("Gaussian hit model pivot mismatch");
  TKalTrackState predicted(TKalMatrix(reference.mean), *site, TVKalSite::kPredicted, 5);
  TKalMatrix expected(site->GetDimension(), 1), derivative(site->GetDimension(), 5);
  if (!site->CalcExpectedMeasVec(predicted, expected) ||
      !site->CalcMeasVecDerivative(predicted, derivative))
    throw std::runtime_error("Gaussian hit model native projection failed");
  return {derivative, site->GetMeasNoiseMat(), site->GetMeasVec() - expected};
}

MeasurementScore KalmanAdapter::measurementScore(edm4hep::TrackerHit hit,
    const TrackState& state, const TrackState& reference) const {
  auto site = makeSite(*m_system, hit);
  // All means use this native site's pivot, just as in the live filter.
  const auto pivot = site->GetPivot();
  const auto matches = [&](const TrackState& value) {
    return std::abs(value.pivot.x-pivot.X()) < 1.e-8 &&
           std::abs(value.pivot.y-pivot.Y()) < 1.e-8 &&
           std::abs(value.pivot.z-pivot.Z()) < 1.e-8;
  };
  if (!matches(state) || !matches(reference))
    throw std::runtime_error("Measurement-score pivot mismatch");
  TKalTrackState finalState(TKalMatrix(state.mean), *site, TVKalSite::kSmoothed, 5);
  TKalTrackState referenceState(TKalMatrix(reference.mean), *site, TVKalSite::kPredicted, 5);
  TKalMatrix finalExpected(site->GetDimension(),1), referenceExpected(site->GetDimension(),1);
  TKalMatrix h(site->GetDimension(),5);
  if (!site->CalcExpectedMeasVec(finalState,finalExpected) ||
      !site->CalcExpectedMeasVec(referenceState,referenceExpected) ||
      !site->CalcMeasVecDerivative(referenceState,h))
    throw std::runtime_error("Measurement-score native projection failed");
  const TMatrixD inverse = inverseCovariance(site->GetMeasNoiseMat());
  const auto score = [&](const TMatrixD& expected) {
    const TMatrixD residual = site->GetMeasVec()-expected;
    const double value = (transpose(residual)*inverse*residual)(0,0);
    if (!std::isfinite(value) || value < 0) throw std::runtime_error("Invalid measurement score");
    return value;
  };
  return {score(referenceExpected+h*stateDifference(state.mean,reference.mean)),score(finalExpected)};
}

TrackState KalmanAdapter::displacedKick(const TrackState& source, double b, double offsetMm,
    TMatrixD& jacobian, bool inverse) const {
  return mapKick(source,b,offsetMm,m_bz,inverse,jacobian);
}

MeasurementStep KalmanAdapter::advanceBackward(const TrackState& source,
    edm4hep::TrackerHit sourceHit, edm4hep::TrackerHit targetHit,
    const std::vector<DisplacedMaterialKick>& inverseKicks) const {
  return nativeStep(*m_system, m_bz, m_maxChi2, source, sourceHit, targetHit,inverseKicks);
}

edm4hep::TrackState KalmanAdapter::propagateToIP(const TrackState& state,
                                               edm4hep::TrackerHit hit) const {
  auto track = initialized(toEDM(state, m_bz, 2), hit, false);
  edm4hep::TrackState ip;
  double chi2 = 0;
  int ndf = 0;
  requireSuccess(track->propagate(edm4hep::Vector3d{0, 0, 0}, ip, chi2, ndf),
                 "Native KF IP propagation");
  // Native propagation fills the parameters but does not label the EDM state.
  // Our published result is explicitly the interaction-point endpoint.
  ip.location = edm4hep::TrackState::AtIP;
  return ip;
}

std::vector<const TVSurface*> KalmanAdapter::calorimeterSurfaces() const {
  std::vector<const TVSurface*> result;
  UTIL::BitField64 encoder(lcio::ILDCellID0::encoder_string);
  for (int side : {lcio::ILDDetID::barrel,lcio::ILDDetID::fwd,lcio::ILDDetID::bwd}) {
    encoder.reset();
    encoder[lcio::LCTrackerCellID::subdet()] = side==lcio::ILDDetID::barrel ?
        lcio::ILDDetID::ECAL : lcio::ILDDetID::ECAL_ENDCAP;
    encoder[lcio::LCTrackerCellID::side()] = side;
    encoder[lcio::LCTrackerCellID::layer()] = 0;
    for (const auto* layer : m_system->layers(encoder.lowWord()))
      result.push_back(&dynamic_cast<const TVSurface&>(*layer));
  }
  return result;
}

MeasurementStep KalmanAdapter::predictCalorimeter(const TrackState& state,
                                                     edm4hep::TrackerHit lastHit) const {
  // A real native track supplies the material routines' current mass/context.
  TKalTrack track;
  track.SetOwner();
  TMatrixD pivotJacobian;
  auto source = sourceSite(*m_system, m_bz, state, lastHit, pivotJacobian);
  auto* sourcePointer = source.release();
  track.Add(sourcePointer);
  const auto helix = static_cast<const TKalTrackState&>(sourcePointer->GetCurState()).GetHelix();

  UTIL::BitField64 encoder(lcio::ILDCellID0::encoder_string);
  encoder.reset();
  encoder[lcio::LCTrackerCellID::subdet()] = lcio::ILDDetID::ECAL;
  encoder[lcio::LCTrackerCellID::side()] = lcio::ILDDetID::barrel;
  encoder[lcio::LCTrackerCellID::layer()] = 0;
  const int barrelID = encoder.lowWord();
  encoder[lcio::LCTrackerCellID::subdet()] = lcio::ILDDetID::ECAL_ENDCAP;
  encoder[lcio::LCTrackerCellID::side()] = state.mean(4, 0) >= 0 ?
      lcio::ILDDetID::fwd : lcio::ILDDetID::bwd;
  const int endcapID = encoder.lowWord();
  const auto hit = lastHit.getPosition();
  const TVector3 hitPoint(hit.x, hit.y, hit.z);
  const ILDVMeasLayer* destination = nullptr;
  double nearestDistance = std::numeric_limits<double>::infinity();
  for (int layerID : {barrelID, endcapID}) {
    const ILDVMeasLayer* layerCandidate = nullptr;
    TVector3 layerPoint;
    double nearestAngle = std::numeric_limits<double>::infinity();
    for (const auto* layer : m_system->layers(layerID)) {
      TVector3 point;
      double angle = 0;
      int cellID = 0;
      if (layer->getIntersectionAndCellID(helix, point, angle, cellID,
            MarlinTrk::IMarlinTrack::modeForward) > 0 && std::abs(angle) < nearestAngle) {
        nearestAngle = std::abs(angle);
        layerCandidate = layer;
        layerPoint = point;
      }
    }
    if (layerCandidate && (layerPoint - hitPoint).Mag() < nearestDistance) {
      nearestDistance = (layerPoint - hitPoint).Mag();
      destination = layerCandidate;
    }
  }
  if (!destination) throw std::runtime_error("No forward ECAL-face intersection");
  TKalMatrix mean(5, 1), transport(5, 5), noise(5, 5);
  TVector3 pivot;
  if (m_system->detector().Transport(*sourcePointer, *destination, pivot, mean, transport, noise) != 0 ||
      !dynamic_cast<const TVSurface&>(*destination).IsOnSurface(pivot))
    throw std::runtime_error("Native transport did not reach ECAL face");

  MeasurementStep result;
  result.transport.UnitMatrix();
  result.noise.Zero();
  const TMatrixD totalTransport = transport * pivotJacobian;
  result.predicted = state;
  result.predicted.pivot = {pivot.X(), pivot.Y(), pivot.Z()};
  for (int i = 0; i < 5; ++i) {
    result.predicted.mean(i, 0) = mean(i, 0);
    for (int j = 0; j < 5; ++j) {
      result.transport(i, j) = totalTransport(i, j);
      result.noise(i, j) = noise(i, j);
    }
  }
  result.predicted.covariance = result.transport * state.covariance *
      transpose(result.transport) + result.noise;
  validateCovariance(result.predicted.covariance);
  result.filtered = result.predicted;
  return result;
}

edm4hep::TrackState KalmanAdapter::propagateToCalorimeter(
    const TrackState& state, edm4hep::TrackerHit lastHit) const {
  // A fresh native track has the fitted endpoint as its initial (dummy-hit)
  // site. The CompleteTracks convenience helper takes a real hit previously
  // used by the same native fit, which this standalone endpoint does not have.
  // Use its underlying no-hit native propagation instead; no last-hit update
  // is repeated and no shared MarlinTrk code needs to change.
  auto track = initialized(toEDM(state, m_bz, edm4hep::TrackState::AtLastHit),
                           lastHit, false);
  UTIL::BitField64 encoder(lcio::ILDCellID0::encoder_string);
  encoder.reset();
  encoder[lcio::LCTrackerCellID::subdet()] = lcio::ILDDetID::ECAL;
  encoder[lcio::LCTrackerCellID::side()] = lcio::ILDDetID::barrel;
  encoder[lcio::LCTrackerCellID::layer()] = 0;
  edm4hep::TrackState barrel, endcap;
  double chi2 = 0;
  int ndf = 0, detectorElement = 0;
  const int barrelStatus = track->propagateToLayer(encoder.lowWord(), barrel, chi2,
      ndf, detectorElement, MarlinTrk::IMarlinTrack::modeForward);
  encoder[lcio::LCTrackerCellID::subdet()] = lcio::ILDDetID::ECAL_ENDCAP;
  encoder[lcio::LCTrackerCellID::side()] = state.mean(4, 0) >= 0 ?
      lcio::ILDDetID::fwd : lcio::ILDDetID::bwd;
  const int endcapStatus = track->propagateToLayer(encoder.lowWord(), endcap, chi2,
      ndf, detectorElement, MarlinTrk::IMarlinTrack::modeForward);
  const int success = MarlinTrk::IMarlinTrack::success;
  if (barrelStatus != success && endcapStatus != success)
    throw std::runtime_error("Native ECAL-face propagation failed: barrel status " +
        std::to_string(barrelStatus) + ", endcap status " + std::to_string(endcapStatus));
  auto distanceToHit = [&lastHit](const edm4hep::TrackState& candidate) {
    const auto hit = lastHit.getPosition();
    const auto point = candidate.referencePoint;
    return std::hypot(std::hypot(hit.x - point.x, hit.y - point.y), hit.z - point.z);
  };
  edm4hep::TrackState calo = barrelStatus != success ? endcap :
      endcapStatus != success ? barrel :
      distanceToHit(barrel) < distanceToHit(endcap) ? barrel : endcap;
  calo.location = edm4hep::TrackState::AtCalorimeter;
  return calo;
}

} // namespace breakpoint
