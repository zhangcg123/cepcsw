cmake_minimum_required(VERSION 3.15)

# Numerical helper tests also build standalone, without Gaudi or geometry.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(RecBreakpoint LANGUAGES CXX)
  include(CTest)
endif()

add_library(RecBreakpointHelpers STATIC src/AugmentedTransport.cpp)
target_compile_features(RecBreakpointHelpers PUBLIC cxx_std_17)
target_include_directories(RecBreakpointHelpers PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
set_target_properties(RecBreakpointHelpers PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  add_library(RecBreakpointLikelihood STATIC src/TrackLikelihood.cpp)
  target_compile_features(RecBreakpointLikelihood PUBLIC cxx_std_17)
  target_include_directories(RecBreakpointLikelihood PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_link_libraries(RecBreakpointLikelihood PUBLIC Eigen3::Eigen ROOT::Matrix)
  set_target_properties(RecBreakpointLikelihood PROPERTIES POSITION_INDEPENDENT_CODE ON)
  gaudi_add_module(RecBreakpoint
    SOURCES src/RecBreakpoint.cpp src/TrackState.cpp src/KalmanAdapter.cpp
            src/RecBreakpointIdentification.cpp src/BaselineKFDiagnostics.cpp
            src/BreakpointFitter.cpp src/BeamSpotFsrFitter.cpp src/DiffuseLossState.cpp
            src/SevenDimensionalFit.cpp src/FreeLossFitter.cpp src/FreeLossTuple.cpp src/FitPairTuple.cpp src/LocationFitScan.cpp
            src/LocationScanTuple.cpp
            src/CaloStateTuple.cpp src/RecoAssociationTuple.cpp src/TruthElectronSelector.cpp
            src/PhotonCaloProjection.cpp src/PhotonCaloTuple.cpp
            src/NeutralLossCandidate.cpp src/NeutralEnergyMeasurement.cpp
            src/ChargedEnergyCandidate.cpp
            src/TruthLayerOwnership.cpp src/TruthBreakpointOwnership.cpp src/TruthBreakpointTuple.cpp
            src/LikelihoodTuple.cpp src/BeamSpotMeasurement.cpp
            # Reuse the exact maintained relation-driven reader, without
            # linking the GSF algorithm plugin or changing its implementation.
            ../RecGsfTracking/src/TruthBHLossEventData.cpp
    LINK RecBreakpointHelpers RecBreakpointLikelihood ROOT::Minuit2 TrackSystemSvcLib Gaudi::GaudiKernel
         k4FWCore::k4FWCore EDM4HEP::edm4hep EDM4HEP::edm4hepDict
         GsfTruthEventData GsfTruthEventDataDict
         ${ROOT_LIBRARIES} ${LCIO_LIBRARIES})
  target_include_directories(RecBreakpoint PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../RecGsfTracking/src
    ${PROJECT_SOURCE_DIR}/Service/TrackSystemSvc/src)
  # A schema update must build against generated headers, not the old install.
  target_include_directories(RecBreakpoint BEFORE PRIVATE
    ${PROJECT_BINARY_DIR}/Simulation/GsfTruthEventData/generated)
  install(TARGETS RecBreakpoint
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT shlib)
  # Keep this plugin discoverable after a package-only build/install, without
  # requiring a rebuild of every module to merge the global Gaudi databases.
  install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/RecBreakpoint.components
    ${CMAKE_CURRENT_BINARY_DIR}/genConfDir/RecBreakpoint/RecBreakpoint.confdb
    DESTINATION "${CMAKE_INSTALL_LIBDIR}")
endif()

if(BUILD_TESTING)
  add_executable(RecBreakpointLocationScanPointsTest tests/LocationScanPointsTest.cpp)
  target_compile_features(RecBreakpointLocationScanPointsTest PRIVATE cxx_std_17)
  target_compile_options(RecBreakpointLocationScanPointsTest PRIVATE -UNDEBUG)
  target_include_directories(RecBreakpointLocationScanPointsTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  add_test(NAME RecBreakpointLocationScanPoints COMMAND RecBreakpointLocationScanPointsTest)
  add_executable(RecBreakpointTransportTest tests/TransportTest.cpp)
  target_link_libraries(RecBreakpointTransportTest PRIVATE RecBreakpointHelpers)
  add_test(NAME RecBreakpointTransport COMMAND RecBreakpointTransportTest)
  if(TARGET RecBreakpointLikelihood)
    add_executable(RecBreakpointSevenDimensionalFitTest tests/SevenDimensionalFitTest.cpp)
    target_compile_features(RecBreakpointSevenDimensionalFitTest PRIVATE cxx_std_17)
    target_compile_options(RecBreakpointSevenDimensionalFitTest PRIVATE -UNDEBUG)
    target_include_directories(RecBreakpointSevenDimensionalFitTest PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/include
      ${PROJECT_SOURCE_DIR}/Service/TrackSystemSvc/include ${LCIO_INCLUDE_DIRS})
    target_link_libraries(RecBreakpointSevenDimensionalFitTest PRIVATE
      $<TARGET_FILE:RecBreakpoint> EDM4HEP::edm4hep ROOT::Matrix ${LCIO_LIBRARIES})
    add_dependencies(RecBreakpointSevenDimensionalFitTest RecBreakpoint)
    add_test(NAME RecBreakpointSevenDimensionalFit COMMAND RecBreakpointSevenDimensionalFitTest)
    foreach(fsr_test IN ITEMS FsrJoint FsrFamilyTuple)
      add_executable(RecBreakpoint${fsr_test}Test tests/${fsr_test}Test.cpp)
      target_compile_features(RecBreakpoint${fsr_test}Test PRIVATE cxx_std_17)
      target_compile_options(RecBreakpoint${fsr_test}Test PRIVATE -UNDEBUG)
      target_include_directories(RecBreakpoint${fsr_test}Test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${PROJECT_SOURCE_DIR}/Service/TrackSystemSvc/include)
      # Tests exercise the same compiled implementation as the Gaudi plugin.
      target_link_libraries(RecBreakpoint${fsr_test}Test PRIVATE
        $<TARGET_FILE:RecBreakpoint> RecBreakpointLikelihood EDM4HEP::edm4hep ROOT::Tree)
      add_dependencies(RecBreakpoint${fsr_test}Test RecBreakpoint)
    endforeach()
    add_test(NAME RecBreakpointFsrJoint COMMAND RecBreakpointFsrJointTest)
    add_test(NAME RecBreakpointFsrFamilyTuple COMMAND RecBreakpointFsrFamilyTupleTest
      ${CMAKE_CURRENT_BINARY_DIR}/fsr-family-test.root)
    add_executable(RecBreakpointCompactTruthReaderTest tests/CompactTruthReaderTest.cpp
      ../RecGsfTracking/src/TruthBHLossEventData.cpp)
    target_compile_features(RecBreakpointCompactTruthReaderTest PRIVATE cxx_std_17)
    target_compile_options(RecBreakpointCompactTruthReaderTest PRIVATE -UNDEBUG)
    target_include_directories(RecBreakpointCompactTruthReaderTest PRIVATE ../RecGsfTracking/src)
    target_include_directories(RecBreakpointCompactTruthReaderTest BEFORE PRIVATE
      ${PROJECT_BINARY_DIR}/Simulation/GsfTruthEventData/generated)
    target_link_libraries(RecBreakpointCompactTruthReaderTest PRIVATE GsfTruthEventData EDM4HEP::edm4hep)
    add_test(NAME RecBreakpointCompactTruthReader COMMAND RecBreakpointCompactTruthReaderTest)
    add_executable(RecBreakpointTruthElectronSelectorTest tests/TruthElectronSelectorTest.cpp
      src/TruthElectronSelector.cpp)
    target_compile_features(RecBreakpointTruthElectronSelectorTest PRIVATE cxx_std_17)
    target_compile_options(RecBreakpointTruthElectronSelectorTest PRIVATE -UNDEBUG)
    target_include_directories(RecBreakpointTruthElectronSelectorTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(RecBreakpointTruthElectronSelectorTest PRIVATE EDM4HEP::edm4hep)
    add_test(NAME RecBreakpointTruthElectronSelector COMMAND RecBreakpointTruthElectronSelectorTest)
    add_executable(RecBreakpointLocationScanTupleTest tests/LocationScanTupleTest.cpp
      src/LocationScanTuple.cpp)
    target_compile_features(RecBreakpointLocationScanTupleTest PRIVATE cxx_std_17)
    target_compile_options(RecBreakpointLocationScanTupleTest PRIVATE -UNDEBUG)
    target_include_directories(RecBreakpointLocationScanTupleTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(RecBreakpointLocationScanTupleTest PRIVATE EDM4HEP::edm4hep ROOT::Tree)
    add_test(NAME RecBreakpointLocationScanTuple COMMAND RecBreakpointLocationScanTupleTest)
    add_executable(RecBreakpointTruthEcalTupleTest tests/TruthEcalTupleTest.cpp
      src/RecoAssociationTuple.cpp)
    target_compile_features(RecBreakpointTruthEcalTupleTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointTruthEcalTupleTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_include_directories(RecBreakpointTruthEcalTupleTest BEFORE PRIVATE
      ${PROJECT_BINARY_DIR}/Simulation/GsfTruthEventData/generated)
    target_link_libraries(RecBreakpointTruthEcalTupleTest PRIVATE GsfTruthEventData
      EDM4HEP::edm4hep ROOT::Tree ROOT::TreePlayer)
    add_test(NAME RecBreakpointTruthEcalTuple COMMAND RecBreakpointTruthEcalTupleTest)
    add_executable(RecBreakpointPhotonProjectionTest tests/PhotonProjectionTest.cpp
      src/PhotonCaloProjection.cpp)
    target_compile_features(RecBreakpointPhotonProjectionTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointPhotonProjectionTest PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/Service/TrackSystemSvc/include
      ${KalTest_INCLUDE_DIRS})
    target_link_libraries(RecBreakpointPhotonProjectionTest PRIVATE EDM4HEP::edm4hep
      ${KalTest_LIBRARIES} ROOT::Matrix ROOT::Physics)
    add_test(NAME RecBreakpointPhotonProjection COMMAND RecBreakpointPhotonProjectionTest)
    add_executable(RecBreakpointTruthOwnershipTest tests/TruthOwnershipTest.cpp src/TruthLayerOwnership.cpp)
    target_compile_features(RecBreakpointTruthOwnershipTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointTruthOwnershipTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
      ${CMAKE_CURRENT_SOURCE_DIR}/../RecGsfTracking/src)
    target_link_libraries(RecBreakpointTruthOwnershipTest PRIVATE GsfTruthEventData EDM4HEP::edm4hep)
    add_test(NAME RecBreakpointTruthOwnership COMMAND RecBreakpointTruthOwnershipTest)
    add_executable(RecBreakpointTruthMatchTest tests/TruthBreakpointMatchTest.cpp
      src/TruthLayerOwnership.cpp src/TruthBreakpointOwnership.cpp
      ../RecGsfTracking/src/TruthBHLossEventData.cpp)
    target_compile_features(RecBreakpointTruthMatchTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointTruthMatchTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
      ${CMAKE_CURRENT_SOURCE_DIR}/../RecGsfTracking/src ${LCIO_INCLUDE_DIRS})
    target_include_directories(RecBreakpointTruthMatchTest BEFORE PRIVATE
      ${PROJECT_BINARY_DIR}/Simulation/GsfTruthEventData/generated)
    target_link_libraries(RecBreakpointTruthMatchTest PRIVATE GsfTruthEventData EDM4HEP::edm4hep
      ${ROOT_LIBRARIES} ${LCIO_LIBRARIES})
    add_test(NAME RecBreakpointTruthMatch COMMAND RecBreakpointTruthMatchTest)
    add_executable(RecBreakpointNeutralLossCandidateTest tests/NeutralLossCandidateTest.cpp
      src/NeutralLossCandidate.cpp)
    target_compile_features(RecBreakpointNeutralLossCandidateTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointNeutralLossCandidateTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(RecBreakpointNeutralLossCandidateTest PRIVATE EDM4HEP::edm4hep)
    add_test(NAME RecBreakpointNeutralLossCandidate COMMAND RecBreakpointNeutralLossCandidateTest)
    add_executable(RecBreakpointChargedEnergyCandidateTest tests/ChargedEnergyCandidateTest.cpp
      src/ChargedEnergyCandidate.cpp)
    target_compile_features(RecBreakpointChargedEnergyCandidateTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointChargedEnergyCandidateTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(RecBreakpointChargedEnergyCandidateTest PRIVATE EDM4HEP::edm4hep)
    add_test(NAME RecBreakpointChargedEnergyCandidate COMMAND RecBreakpointChargedEnergyCandidateTest)
    add_executable(RecBreakpointLikelihoodTest tests/LikelihoodTest.cpp)
    target_link_libraries(RecBreakpointLikelihoodTest PRIVATE RecBreakpointLikelihood)
    add_test(NAME RecBreakpointLikelihood COMMAND RecBreakpointLikelihoodTest)
    add_executable(RecBreakpointDiffuseTest tests/DiffuseTest.cpp
      src/DiffuseLossState.cpp src/TrackState.cpp)
    target_compile_features(RecBreakpointDiffuseTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointDiffuseTest PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src
      ${PROJECT_SOURCE_DIR}/Service/TrackSystemSvc/include)
    target_link_libraries(RecBreakpointDiffuseTest PRIVATE ROOT::Matrix EDM4HEP::edm4hep)
    add_test(NAME RecBreakpointDiffuse COMMAND RecBreakpointDiffuseTest)
    add_executable(RecBreakpointNeutralEnergyTest tests/NeutralEnergyTest.cpp
      src/NeutralEnergyMeasurement.cpp src/TrackState.cpp)
    target_compile_features(RecBreakpointNeutralEnergyTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointNeutralEnergyTest PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/Service/TrackSystemSvc/include
      ${KalTest_INCLUDE_DIRS})
    target_link_libraries(RecBreakpointNeutralEnergyTest PRIVATE RecBreakpointLikelihood EDM4HEP::edm4hep
      ${KalTest_LIBRARIES} ROOT::Physics)
    add_test(NAME RecBreakpointNeutralEnergy COMMAND RecBreakpointNeutralEnergyTest)
    add_executable(RecBreakpointDelayedNeutralTest tests/DelayedNeutralTest.cpp src/TrackState.cpp)
    target_compile_features(RecBreakpointDelayedNeutralTest PRIVATE cxx_std_17)
    target_compile_options(RecBreakpointDelayedNeutralTest PRIVATE -UNDEBUG)
    target_include_directories(RecBreakpointDelayedNeutralTest PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/Service/TrackSystemSvc/include
      ${KalTest_INCLUDE_DIRS})
    target_link_libraries(RecBreakpointDelayedNeutralTest PRIVATE RecBreakpointLikelihood EDM4HEP::edm4hep
      ${KalTest_LIBRARIES} ROOT::Physics)
    add_test(NAME RecBreakpointDelayedNeutral COMMAND RecBreakpointDelayedNeutralTest)
    add_executable(RecBreakpointChargedEnergyTest tests/ChargedEnergyTest.cpp src/TrackState.cpp)
    target_compile_features(RecBreakpointChargedEnergyTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointChargedEnergyTest PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/include
      ${PROJECT_SOURCE_DIR}/Service/TrackSystemSvc/include
      ${KalTest_INCLUDE_DIRS})
    target_link_libraries(RecBreakpointChargedEnergyTest PRIVATE EDM4HEP::edm4hep
      ROOT::Matrix ${KalTest_LIBRARIES} ROOT::Physics)
    add_test(NAME RecBreakpointChargedEnergy COMMAND RecBreakpointChargedEnergyTest)
    add_executable(RecBreakpointBeamSpotTest tests/BeamSpotTest.cpp
      src/BeamSpotMeasurement.cpp src/TrackState.cpp)
    target_compile_features(RecBreakpointBeamSpotTest PRIVATE cxx_std_17)
    target_include_directories(RecBreakpointBeamSpotTest PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/Service/TrackSystemSvc/include
      ${KalTest_INCLUDE_DIRS})
    target_link_libraries(RecBreakpointBeamSpotTest PRIVATE RecBreakpointLikelihood EDM4HEP::edm4hep
      ${KalTest_LIBRARIES} ROOT::Physics)
    add_test(NAME RecBreakpointBeamSpot COMMAND RecBreakpointBeamSpotTest)
  endif()
endif()
