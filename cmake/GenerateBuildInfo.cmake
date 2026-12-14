# SPDX-License-Identifier: GPL-3.0-only
#
# Gera generated/BuildInfo.hh com o commit e o describe do momento do build.
# Roda no configure e de novo a cada build (alvo pythia_build_info), para que
# git_commit e git_describe acompanhem o HEAD mesmo sem reconfigurar.
# configure_file só reescreve o cabeçalho quando o conteúdo muda; um build
# sem commit novo não recompila nada.
#
# Variáveis esperadas (-D): PG_SOURCE_DIR, PG_TEMPLATE, PG_OUTPUT,
# PROJECT_VERSION, PG_ROOT_VERSION, Geant4_VERSION, PG_PYTHIA_VERSION.
# GIT_EXECUTABLE é opcional; sem ele, os dois campos ficam "unknown".

foreach(required PG_SOURCE_DIR PG_TEMPLATE PG_OUTPUT)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "GenerateBuildInfo.cmake: ${required} não definido")
  endif()
endforeach()

set(PG_GIT_COMMIT "unknown")
set(PG_GIT_DESCRIBE "unknown")

if(GIT_EXECUTABLE)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
    WORKING_DIRECTORY "${PG_SOURCE_DIR}"
    OUTPUT_VARIABLE PG_GIT_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE PG_GIT_COMMIT_RESULT
  )

  if(NOT PG_GIT_COMMIT_RESULT EQUAL 0)
    set(PG_GIT_COMMIT "unknown")
  endif()

  execute_process(
    COMMAND "${GIT_EXECUTABLE}" describe --always --dirty --tags
    WORKING_DIRECTORY "${PG_SOURCE_DIR}"
    OUTPUT_VARIABLE PG_GIT_DESCRIBE
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE PG_GIT_DESCRIBE_RESULT
  )

  if(NOT PG_GIT_DESCRIBE_RESULT EQUAL 0)
    set(PG_GIT_DESCRIBE "unknown")
  endif()
endif()

configure_file("${PG_TEMPLATE}" "${PG_OUTPUT}" @ONLY)
