# MinBias-Pythia-Geant4
# Lightweight continuous-integration test project.
#
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.20)

project(
  MinBiasLightweightCI
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)

find_package(
  Python3 3.10 REQUIRED
  COMPONENTS Interpreter
)

get_filename_component(
  REPOSITORY_ROOT
  "${CMAKE_CURRENT_LIST_DIR}/../.."
  ABSOLUTE
)

function(add_lightweight_cpp_test test_name)

  add_executable(
    "${test_name}"
    ${ARGN}
  )

  target_include_directories(
    "${test_name}"
    PRIVATE
      "${REPOSITORY_ROOT}/include"
  )

  target_compile_options(
    "${test_name}"
    PRIVATE
      -Wall
      -Wextra
      -Wpedantic
  )

  add_test(
    NAME "${test_name}"
    COMMAND "${test_name}"
  )

  set_tests_properties(
    "${test_name}"
    PROPERTIES
      WORKING_DIRECTORY "${REPOSITORY_ROOT}"
  )

endfunction()

add_lightweight_cpp_test(
  particle_decision
  "${REPOSITORY_ROOT}/tests/ParticleDecisionTest.cc"
)

add_lightweight_cpp_test(
  cell_segmentation
  "${REPOSITORY_ROOT}/tests/CellSegmentationTest.cc"
  "${REPOSITORY_ROOT}/src/CellSegmentation.cc"
  "${REPOSITORY_ROOT}/src/EndcapGeometry.cc"
  "${REPOSITORY_ROOT}/src/Sampling.cc"
)

add_lightweight_cpp_test(
  seed_policy
  "${REPOSITORY_ROOT}/tests/SeedPolicyTest.cc"
)

add_lightweight_cpp_test(
  root_schema
  "${REPOSITORY_ROOT}/tests/RootSchemaTest.cc"
)

add_lightweight_cpp_test(
  transport_seed_policy
  "${REPOSITORY_ROOT}/tests/TransportSeedPolicyTest.cc"
)

add_lightweight_cpp_test(
  event_state_transport_seed
  "${REPOSITORY_ROOT}/tests/EventStateTransportSeedTest.cc"
  "${REPOSITORY_ROOT}/src/EventState.cc"
)

add_lightweight_cpp_test(
  stable_random
  "${REPOSITORY_ROOT}/tests/StableRandomTest.cc"
)

add_lightweight_cpp_test(
  configuration
  "${REPOSITORY_ROOT}/tests/ConfigurationTest.cc"
  "${REPOSITORY_ROOT}/src/Configuration.cc"
)

add_lightweight_cpp_test(
  output_transaction
  "${REPOSITORY_ROOT}/tests/OutputTransactionTest.cc"
  "${REPOSITORY_ROOT}/src/OutputTransaction.cc"
)

add_lightweight_cpp_test(
  interruption
  "${REPOSITORY_ROOT}/tests/InterruptionTest.cc"
  "${REPOSITORY_ROOT}/src/Interruption.cc"
)

add_lightweight_cpp_test(
  single_particle_kinematics
  "${REPOSITORY_ROOT}/tests/SingleParticleKinematicsTest.cc"
)

add_lightweight_cpp_test(
  single_particle_analysis
  "${REPOSITORY_ROOT}/validation/cycle-06/tests/SingleParticleAnalysisTest.cc"
  "${REPOSITORY_ROOT}/validation/cycle-06/src/SingleParticleAnalysis.cc"
  "${REPOSITORY_ROOT}/src/Sampling.cc"
)

target_include_directories(
  single_particle_analysis
  PRIVATE
    "${REPOSITORY_ROOT}/validation/cycle-06/include"
)

# Mapa de células: executável C++ conferido por um teste em Python.
add_executable(
  cell_map
  "${REPOSITORY_ROOT}/app/cell_map.cc"
  "${REPOSITORY_ROOT}/src/CellSegmentation.cc"
  "${REPOSITORY_ROOT}/src/Sampling.cc"
)

target_include_directories(
  cell_map
  PRIVATE
    "${REPOSITORY_ROOT}/include"
)

target_compile_options(
  cell_map
  PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
  NAME cell_map
  COMMAND
    "${Python3_EXECUTABLE}"
    -B
    "${REPOSITORY_ROOT}/tests/test_cell_map.py"
    --binary "$<TARGET_FILE:cell_map>"
)

set_tests_properties(
  cell_map
  PROPERTIES
    WORKING_DIRECTORY "${REPOSITORY_ROOT}"
    ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1"
)

set(
  LIGHTWEIGHT_PYTHON_TESTS
  validation/cycle-06/tests/test_hadronic_tail_aggregator.py
  validation/cycle-06/tests/test_hadronic_tail_systematics.py
  validation/cycle-07/tests/test_integrated_minbias_executor.py
  validation/cycle-07/tests/test_integrated_minbias_preflight.py
  validation/cycle-06/tests/test_longitudinal_containment.py
  validation/cycle-08/tests/test_neutrino_transport_executor.py
  validation/cycle-08/tests/test_neutrino_transport_preflight.py
  validation/cycle-08/tests/test_neutrino_transport_stage83_executor.py
  validation/cycle-08/tests/test_neutrino_transport_stage83_preflight.py
  validation/cycle-09/tests/test_performance_reproducibility_executor.py
  validation/cycle-09/tests/test_performance_reproducibility_preflight.py
  validation/cycle-11/tests/test_partition_stability_analyzer.py
  test_root_schema_contract.py
  validation/cycle-06/tests/test_statistical_aggregator.py
  validation/cycle-06/tests/test_statistical_campaign_executor.py
)

foreach(test_file IN LISTS LIGHTWEIGHT_PYTHON_TESTS)

  get_filename_component(
    test_name
    "${test_file}"
    NAME_WE
  )

  # Entradas com pasta são relativas à raiz; as demais ficam em tests/.
  if(test_file MATCHES "/")
    set(test_path "${REPOSITORY_ROOT}/${test_file}")
  else()
    set(test_path "${REPOSITORY_ROOT}/tests/${test_file}")
  endif()

  add_test(
    NAME "${test_name}"
    COMMAND
      "${Python3_EXECUTABLE}"
      -B
      "${test_path}"
  )

  set_tests_properties(
    "${test_name}"
    PROPERTIES
      WORKING_DIRECTORY "${REPOSITORY_ROOT}"
      ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1"
  )

endforeach()
