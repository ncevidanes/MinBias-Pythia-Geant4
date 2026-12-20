cmake_minimum_required(VERSION 3.20)

project(PythiaGeantOneStage VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(
  PYTHIA_SANITIZER_FLAGS
  -fsanitize=address,undefined
  -fno-omit-frame-pointer
  -fno-sanitize-recover=all
)

option(
  PYTHIA_ENABLE_SANITIZERS
  "Enable AddressSanitizer and UndefinedBehaviorSanitizer for project targets"
  OFF
)

if(PYTHIA_ENABLE_SANITIZERS)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    message(FATAL_ERROR
      "PYTHIA_ENABLE_SANITIZERS requires GNU GCC or Clang")
  endif()

  add_compile_options(
    ${PYTHIA_SANITIZER_FLAGS}
  )

  add_link_options(
    -fsanitize=address,undefined
    -fno-sanitize-recover=all
  )

  message(
    STATUS
    "CPU sanitizers enabled: AddressSanitizer + UndefinedBehaviorSanitizer"
  )
endif()

find_package(Geant4 11.2 REQUIRED)
include(${Geant4_USE_FILE})

find_program(
  PYTHIA8_CONFIG_EXECUTABLE
  NAMES pythia8-config
  DOC "Path to the pythia8-config helper"
)

if(NOT PYTHIA8_CONFIG_EXECUTABLE)
  message(FATAL_ERROR
    "pythia8-config was not found. Activate the environment containing "
    "PYTHIA 8 or add its bin directory to PATH.")
endif()

execute_process(
  COMMAND "${PYTHIA8_CONFIG_EXECUTABLE}" --cxxflags
  OUTPUT_VARIABLE PYTHIA8_CXXFLAGS_RAW
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
  COMMAND "${PYTHIA8_CONFIG_EXECUTABLE}" --libs
  OUTPUT_VARIABLE PYTHIA8_LIBS_RAW
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)

execute_process(
  COMMAND "${PYTHIA8_CONFIG_EXECUTABLE}" --version
  OUTPUT_VARIABLE PG_PYTHIA_VERSION
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)

find_program(ROOT_CONFIG_EXECUTABLE NAMES root-config)
if(NOT ROOT_CONFIG_EXECUTABLE)
  message(FATAL_ERROR
    "root-config was not found. Activate the environment containing ROOT "
    "or add its bin directory to PATH.")
endif()

execute_process(
  COMMAND "${ROOT_CONFIG_EXECUTABLE}" --version
  OUTPUT_VARIABLE PG_ROOT_VERSION
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
  COMMAND "${ROOT_CONFIG_EXECUTABLE}" --cflags
  OUTPUT_VARIABLE ROOT_CXXFLAGS_RAW
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
  COMMAND "${ROOT_CONFIG_EXECUTABLE}" --libs
  OUTPUT_VARIABLE ROOT_LIBS_RAW
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)

# git_commit e git_describe são lidos no build, não só no configure
# (lacuna 12 do plano de reorganização): cmake/GenerateBuildInfo.cmake roda
# aqui, para o cabeçalho existir desde o configure, e de novo a cada build
# pelo alvo pythia_build_info. O cabeçalho só é reescrito quando muda.
find_package(Git QUIET)

set(PG_BUILD_INFO_HEADER "${PROJECT_BINARY_DIR}/generated/BuildInfo.hh")
set(PG_BUILD_INFO_ARGS
  "-DPG_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
  "-DPG_TEMPLATE=${PROJECT_SOURCE_DIR}/cmake/BuildInfo.hh.in"
  "-DPG_OUTPUT=${PG_BUILD_INFO_HEADER}"
  "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
  "-DPROJECT_VERSION=${PROJECT_VERSION}"
  "-DPG_ROOT_VERSION=${PG_ROOT_VERSION}"
  "-DGeant4_VERSION=${Geant4_VERSION}"
  "-DPG_PYTHIA_VERSION=${PG_PYTHIA_VERSION}"
)

file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/generated")
execute_process(
  COMMAND "${CMAKE_COMMAND}" ${PG_BUILD_INFO_ARGS}
    -P "${PROJECT_SOURCE_DIR}/cmake/GenerateBuildInfo.cmake"
  COMMAND_ERROR_IS_FATAL ANY
)

add_custom_target(
  pythia_build_info
  COMMAND "${CMAKE_COMMAND}" ${PG_BUILD_INFO_ARGS}
    -P "${PROJECT_SOURCE_DIR}/cmake/GenerateBuildInfo.cmake"
  BYPRODUCTS "${PG_BUILD_INFO_HEADER}"
  COMMENT "Atualizando generated/BuildInfo.hh com o commit atual"
  VERBATIM
)

separate_arguments(PYTHIA8_CXXFLAGS NATIVE_COMMAND "${PYTHIA8_CXXFLAGS_RAW}")
separate_arguments(PYTHIA8_LIBS NATIVE_COMMAND "${PYTHIA8_LIBS_RAW}")
separate_arguments(ROOT_CXXFLAGS NATIVE_COMMAND "${ROOT_CXXFLAGS_RAW}")
separate_arguments(ROOT_LIBS NATIVE_COMMAND "${ROOT_LIBS_RAW}")

# Preserve the project's C++17 contract even if a dependency helper
# injects its own -std= flag.
list(FILTER PYTHIA8_CXXFLAGS EXCLUDE REGEX "^-std=")
list(FILTER ROOT_CXXFLAGS EXCLUDE REGEX "^-std=")

# Centralized warning policy for project-owned C++ targets.
# Keep dependency-provided flags separate from the project's warning contract.
add_library(pythia_project_warnings INTERFACE)

if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
  target_compile_options(
    pythia_project_warnings
    INTERFACE
      -Wall
      -Wextra
      -Wpedantic
  )
endif()

function(pythia_enable_project_warnings target)
  if(NOT TARGET "${target}")
    message(FATAL_ERROR
      "pythia_enable_project_warnings: unknown target '${target}'")
  endif()

  target_link_libraries(
    ${target}
    PRIVATE
      pythia_project_warnings
  )
endfunction()

add_executable(
  pythia_geant
  app/main.cc
  src/ActionInitialization.cc
  src/CalorimeterSD.cc
  src/CellSegmentation.cc
  src/Configuration.cc
  src/DetectorConstruction.cc
  src/EndcapGeometry.cc
  src/EventAction.cc
  src/EventState.cc
  src/Interruption.cc
  src/LineageInfo.cc
  src/OutputTransaction.cc
  src/PrimaryGeneratorAction.cc
  src/RootOutput.cc
  src/RunAction.cc
  src/Sampling.cc
  src/SteppingAction.cc
  src/TrackingAction.cc
)

target_include_directories(
  pythia_geant
  PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/generated"
)
target_compile_options(
  pythia_geant
  PRIVATE
    ${PYTHIA8_CXXFLAGS}
)
pythia_enable_project_warnings(pythia_geant)
add_dependencies(pythia_geant pythia_build_info)
target_link_libraries(
  pythia_geant
  PRIVATE
    ${Geant4_LIBRARIES}
    ${PYTHIA8_LIBS}
)

# Mapa de células (lacuna 4, Ciclo 18): o mesmo código de segmentação do
# simulador, sem Geant4 nem ROOT. Usado por minbias cells.
add_executable(
  cell_map
  app/cell_map.cc
  src/CellSegmentation.cc
  src/Sampling.cc
)
target_include_directories(
  cell_map
  PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
)
pythia_enable_project_warnings(cell_map)

# Varredura de material em X0 e lambda (PR 19.3): a geometria do simulador
# percorrida pelo G4Navigator, sem física.
add_executable(
  material_scan
  app/material_scan.cc
  src/CalorimeterSD.cc
  src/CellSegmentation.cc
  src/Configuration.cc
  src/DetectorConstruction.cc
  src/EndcapGeometry.cc
  src/EventState.cc
  src/LineageInfo.cc
  src/Sampling.cc
)
target_include_directories(
  material_scan
  PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
)
pythia_enable_project_warnings(material_scan)
target_link_libraries(
  material_scan
  PRIVATE
    ${Geant4_LIBRARIES}
)

# Validação de partícula única (Ciclos 6.3 a 6.6), em validation/cycle-06/.
add_library(
  single_particle_analysis
  validation/cycle-06/src/SingleParticleAnalysis.cc
  src/Sampling.cc
)
target_include_directories(
  single_particle_analysis
  PUBLIC
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_SOURCE_DIR}/validation/cycle-06/include"
)
pythia_enable_project_warnings(single_particle_analysis)

add_executable(
  single_particle_analyzer
  validation/cycle-06/app/analyze_single_particle.cc
)
# ROOT 6.36.06 in the validated environment was built with C++20.
# Keep the simulator on C++17 and match ROOT only at this API boundary.
set_target_properties(
  single_particle_analyzer
  PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_compile_options(
  single_particle_analyzer
  PRIVATE
    ${ROOT_CXXFLAGS}
)
pythia_enable_project_warnings(single_particle_analyzer)
target_link_libraries(
  single_particle_analyzer
  PRIVATE
    single_particle_analysis
    ${ROOT_LIBS}
)

include(CTest)
if(BUILD_TESTING)
  find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)

  add_executable(
    particle_decision_test
    tests/ParticleDecisionTest.cc
  )
  target_include_directories(
    particle_decision_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(particle_decision_test)
  add_test(NAME particle_decision COMMAND particle_decision_test)

  add_executable(
    cell_segmentation_test
    tests/CellSegmentationTest.cc
    src/CellSegmentation.cc
    src/EndcapGeometry.cc
    src/Sampling.cc
  )
  target_include_directories(
    cell_segmentation_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(cell_segmentation_test)
  add_test(NAME cell_segmentation COMMAND cell_segmentation_test)

  add_executable(
    seed_policy_test
    tests/SeedPolicyTest.cc
  )
  target_include_directories(
    seed_policy_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(seed_policy_test)
  add_test(NAME seed_policy COMMAND seed_policy_test)

  add_executable(
    root_schema_test
    tests/RootSchemaTest.cc
  )
  target_include_directories(
    root_schema_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(root_schema_test)
  add_test(NAME root_schema COMMAND root_schema_test)

  add_executable(
    transport_seed_policy_test
    tests/TransportSeedPolicyTest.cc
  )
  target_include_directories(
    transport_seed_policy_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(transport_seed_policy_test)
  add_test(
    NAME transport_seed_policy
    COMMAND transport_seed_policy_test
  )

  add_executable(
    event_state_transport_seed_test
    tests/EventStateTransportSeedTest.cc
    src/EventState.cc
  )
  target_include_directories(
    event_state_transport_seed_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(event_state_transport_seed_test)
  add_test(
    NAME event_state_transport_seed
    COMMAND event_state_transport_seed_test
  )

  add_executable(
    event_state_behavior_test
    tests/EventStateBehaviorTest.cc
    src/EventState.cc
  )
  target_include_directories(
    event_state_behavior_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(event_state_behavior_test)
  add_test(
    NAME event_state_behavior
    COMMAND event_state_behavior_test
  )

  add_executable(
    lineage_info_test
    tests/LineageInfoTest.cc
    src/LineageInfo.cc
  )
  target_include_directories(
    lineage_info_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(lineage_info_test)
  target_link_libraries(
    lineage_info_test
    PRIVATE
      ${Geant4_LIBRARIES}
  )
  add_test(
    NAME lineage_info
    COMMAND lineage_info_test
  )

  add_executable(
    stable_random_test
    tests/StableRandomTest.cc
  )
  target_include_directories(
    stable_random_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(stable_random_test)
  add_test(
    NAME stable_random
    COMMAND stable_random_test
  )

  add_executable(
    pythia_reseed_test
    tests/PythiaReseedTest.cc
  )
  target_include_directories(
    pythia_reseed_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  target_compile_options(
    pythia_reseed_test
    PRIVATE
      ${PYTHIA8_CXXFLAGS}
  )
  pythia_enable_project_warnings(pythia_reseed_test)
  target_link_libraries(
    pythia_reseed_test
    PRIVATE
      ${PYTHIA8_LIBS}
  )
  add_test(
    NAME pythia_reseed
    COMMAND pythia_reseed_test
      "${PROJECT_SOURCE_DIR}/config/pythia_minbias.cmnd"
  )

  add_executable(
    configuration_test
    tests/ConfigurationTest.cc
    src/Configuration.cc
  )
  target_include_directories(
    configuration_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(configuration_test)
  add_test(NAME configuration COMMAND configuration_test)

  add_executable(
    output_transaction_test
    tests/OutputTransactionTest.cc
    src/OutputTransaction.cc
  )
  target_include_directories(
    output_transaction_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(output_transaction_test)
  add_test(
    NAME output_transaction
    COMMAND output_transaction_test
  )

  add_executable(
    interruption_test
    tests/InterruptionTest.cc
    src/Interruption.cc
  )
  target_include_directories(
    interruption_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(interruption_test)
  add_test(
    NAME interruption
    COMMAND interruption_test
  )

  add_test(
    NAME cli_invalid_inputs
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_cli_invalid_inputs.py"
      --binary "$<TARGET_FILE:pythia_geant>"
      --config "${PROJECT_SOURCE_DIR}/config/smoke.conf"
  )

  add_executable(
    single_particle_kinematics_test
    tests/SingleParticleKinematicsTest.cc
  )
  target_include_directories(
    single_particle_kinematics_test
    PRIVATE
      "${PROJECT_SOURCE_DIR}/include"
  )
  pythia_enable_project_warnings(single_particle_kinematics_test)
  add_test(
    NAME single_particle_kinematics
    COMMAND single_particle_kinematics_test
  )

  add_executable(
    single_particle_analysis_test
    validation/cycle-06/tests/SingleParticleAnalysisTest.cc
  )
  pythia_enable_project_warnings(single_particle_analysis_test)
  target_link_libraries(
    single_particle_analysis_test
    PRIVATE
      single_particle_analysis
  )
  add_test(
    NAME single_particle_analysis
    COMMAND single_particle_analysis_test
  )

  add_test(
    NAME single_particle_analyzer_cli
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-06/tests/test_single_particle_analyzer_cli.py"
      --binary "$<TARGET_FILE:single_particle_analyzer>"
  )

  add_test(
    NAME statistical_aggregator
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-06/tests/test_statistical_aggregator.py"
  )

  add_test(
    NAME root_schema_contract
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_root_schema_contract.py"
  )

  add_test(
    NAME statistical_campaign_executor
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-06/tests/test_statistical_campaign_executor.py"
  )

  add_test(
    NAME longitudinal_containment
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-06/tests/test_longitudinal_containment.py"
  )

  add_test(
    NAME hadronic_tail_systematics
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-06/tests/test_hadronic_tail_systematics.py"
  )

  add_test(
    NAME hadronic_tail_aggregator
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-06/tests/test_hadronic_tail_aggregator.py"
  )

  add_test(
    NAME integrated_minbias_preflight
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-07/tests/test_integrated_minbias_preflight.py"
  )

  add_test(
    NAME integrated_minbias_executor
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-07/tests/test_integrated_minbias_executor.py"
  )

  add_test(
    NAME neutrino_transport_preflight
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-08/tests/test_neutrino_transport_preflight.py"
  )

  add_test(
    NAME neutrino_transport_executor
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-08/tests/test_neutrino_transport_executor.py"
  )

  add_test(
    NAME neutrino_transport_stage83_preflight
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-08/tests/test_neutrino_transport_stage83_preflight.py"
  )

  add_test(
    NAME neutrino_transport_stage83_executor
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-08/tests/test_neutrino_transport_stage83_executor.py"
  )
  add_test(
    NAME performance_reproducibility_preflight
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-09/tests/test_performance_reproducibility_preflight.py"
  )
  add_test(
    NAME performance_reproducibility_analyzer
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-09/tests/test_performance_reproducibility_analyzer.py"
  )

  add_test(
    NAME partition_stability_analyzer
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-11/tests/test_partition_stability_analyzer.py"
  )

  add_test(
    NAME partition_root_adapter
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-11/tests/test_partition_root_adapter.py"
  )

  add_test(
    NAME cycle10_metadata_analyzer
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-10/tests/test_cycle10_metadata_analyzer.py"
  )

  add_test(
    NAME cycle11_schema4_analyzer
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-11/tests/test_cycle11_schema4_analyzer.py"
  )

  add_test(
    NAME performance_reproducibility_executor
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/validation/cycle-09/tests/test_performance_reproducibility_executor.py"
  )

  execute_process(
    COMMAND "${ROOT_CONFIG_EXECUTABLE}" --bindir
    OUTPUT_VARIABLE PG_ROOT_BINDIR
    OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY
  )
  find_program(
    ROOT_EXECUTABLE
    NAMES root
    HINTS "${PG_ROOT_BINDIR}"
    REQUIRED
  )

  add_test(
    NAME compare_root_exclusions
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_compare_root_exclusions.py"
      --root "${ROOT_EXECUTABLE}"
  )

  add_test(
    NAME minbias_cli
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_minbias_cli.py"
  )

  add_test(
    NAME build_info_generation
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_build_info.py"
  )

  add_test(
    NAME check_blocks
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_check_blocks.py"
      --root "${ROOT_EXECUTABLE}"
  )

  add_test(
    NAME overlay_bcs
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_overlay_bcs.py"
      --root "${ROOT_EXECUTABLE}"
  )

  add_test(
    NAME apply_calibration
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_apply_calibration.py"
      --root "${ROOT_EXECUTABLE}"
  )

  add_test(
    NAME cell_map
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_cell_map.py"
      --binary "$<TARGET_FILE:cell_map>"
  )

  add_test(
    NAME cells_bcs
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_cells_bcs.py"
      --root "${ROOT_EXECUTABLE}"
  )

  add_test(
    NAME calibration_constants
    COMMAND "${Python3_EXECUTABLE}" -B
      "${PROJECT_SOURCE_DIR}/tests/test_calibration_constants.py"
      --root "${ROOT_EXECUTABLE}"
  )
endif()

install(TARGETS pythia_geant RUNTIME DESTINATION bin)
