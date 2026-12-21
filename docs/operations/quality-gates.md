# Build, test, and quality gates

This document defines the canonical software-quality verification
contracts of `PythiaGeantOneStage`.

It describes the quality mechanisms that are present and traceable in
the current repository.

Historical development checks are not promoted to permanent gates
unless the corresponding configuration or workflow remains tracked in
the repository.

## 1. Scope

The quality contract covers:

- full scientific CMake configuration and build;
- the canonical full-project CTest suite;
- project warning policy;
- invalid-input regression testing;
- dependency-light regression testing;
- `clang-format`;
- `clang-tidy`;
- code coverage;
- permanent CPU sanitizer validation;
- local pre-merge verification.

Runtime failure and output-publication behavior are documented
separately in:

```text
docs/operations/failure-contracts.md
```

## 2. Full scientific build

The complete simulator requires the scientific dependency stack used
by the main CMake project, including Geant4, Pythia 8, ROOT, and
Python.

From the repository root, a normal release-style configuration is:

```bash
cmake \
    -S . \
    -B build \
    -DCMAKE_BUILD_TYPE=Release
```

The project is built with:

```bash
cmake \
    --build build \
    --parallel 2
```

The exact parallelism value is operational rather than semantic.
It may be adjusted according to available memory and CPU resources.

A successful build is required before the full CTest suite is treated
as meaningful.

## 3. Canonical full-project CTest suite

The top-level `CMakeLists.txt` defines the canonical project test
suite.

The expected registered CTest count is:

```text
45
```

The Cycle 13.7 baseline had 36 tests. Cycle 15 added
`compare_root_exclusions` (PR 15.1) and `minbias_cli` (PR 15.2), PR 16.1 added
`build_info_generation`, PR 16.2 added `check_blocks`, PR 17.1 added
`overlay_bcs`, PR 17.2 added `apply_calibration` and
`calibration_constants` and PR 18.1 added `cell_map` and `cells_bcs`. Of the 45
tests, 20 exercise historical validation code under `validation/`; the list
is in `docs/VALIDATION.md`, section 2.

The suite can be enumerated without execution using:

```bash
ctest \
    --test-dir build \
    -N
```

The complete suite is executed with:

```bash
ctest \
    --test-dir build \
    --output-on-failure
```

The quality contract requires:

```text
configured tests: 45
failed tests: 0
```

The expected count is a structural regression guard.

If tests are deliberately added or removed, the expected count must
be reviewed and updated together with the corresponding quality
baseline.

A count mismatch must not be silently ignored.

## 4. Centralized compiler warning policy

Project-owned C++ targets in the full scientific build inherit the
central warning interface defined in the top-level CMake project.

For GNU-compatible, Clang, and AppleClang compilers, the policy is:

```text
-Wall
-Wextra
-Wpedantic
```

The intent is to apply the warning policy consistently to project
targets without mixing dependency-provided compiler options into the
project warning contract.

The centralized warning policy is not equivalent to a permanent
compiler `-Werror` policy.

Warnings should nevertheless be reviewed as quality defects rather
than treated as harmless output.

The independent lightweight CMake project applies the same three
warning options directly to its C++ test targets.

## 5. Negative CLI regression testing

The canonical CTest suite registers:

```text
cli_invalid_inputs
```

using:

```text
tests/test_cli_invalid_inputs.py
```

against the built `pythia_geant` executable.

This test exercises rejected command-line and configuration input
paths and verifies that invalid input does not silently become an
accepted simulation configuration.

The existence of this regression test is part of the quality
contract.

The number of semantic negative cases must be derived from the test
definition itself when auditing that suite.

A simple textual grep for words such as `invalid` or `failure` is not
a reliable case counter and must not be used as the canonical case
count.

## 6. Lightweight test project

A dependency-light CMake project is maintained under:

```text
ci/lightweight
```

It allows a substantial subset of project behavior to be tested
without configuring the full Geant4/Pythia/ROOT application.

At the Cycle 13.7 baseline it contains:

```text
C++ lightweight tests:    12
Python lightweight tests: 16
total lightweight tests:  28
```

It can be configured with:

```bash
cmake \
    -S ci/lightweight \
    -B build-lightweight \
    -DCMAKE_BUILD_TYPE=Release
```

Built with:

```bash
cmake \
    --build build-lightweight \
    --parallel 2
```

and executed with:

```bash
ctest \
    --test-dir build-lightweight \
    --output-on-failure
```

The lightweight suite complements rather than replaces the full
scientific build and its canonical 45-test CTest suite.

## 7. clang-format gate

The tracked CI quality workflow uses:

```text
clang-format-21
```

At the Cycle 13.7 baseline, the formatting gate expects exactly:

```text
60 tracked C/C++ source and header files
```

The CI invocation uses dry-run error mode:

```bash
clang-format-21 \
    --dry-run \
    --Werror \
    --style=file \
    <tracked C/C++ files>
```

Formatting is therefore a non-mutating CI check.

The tracked file-count assertion is also a regression guard. If the
C++ source inventory changes deliberately, the expected count in the
workflow must be reviewed.

## 8. clang-tidy gate

The quality workflow uses:

```text
clang-tidy-21
```

against a compile database generated from the independent lightweight
CMake project.

At the Cycle 13.7 baseline, the expected lightweight translation-unit
count is:

```text
21
```

Each selected translation unit is checked with:

```text
--warnings-as-errors='*'
```

Therefore a `clang-tidy` diagnostic promoted by the configured checks
causes the quality gate to fail.

The 21-translation-unit expectation is a structural guard and must be
reviewed if the lightweight project changes intentionally.

## 9. Permanent CPU sanitizer gate

AddressSanitizer and UndefinedBehaviorSanitizer are permanent tracked quality gates.

The top-level CMake option `PYTHIA_ENABLE_SANITIZERS` is disabled by default and enables `-fsanitize=address,undefined`, `-fno-omit-frame-pointer` and `-fno-sanitize-recover=all` for supported GNU GCC and Clang builds.

The permanent CI implementation is `.github/workflows/sanitizer-ci.yml`. It uses the controlled HEP environment and requires the canonical 45-test full-project CTest inventory.

ASan and UBSan operate in fail-fast mode. LeakSanitizer reporting is disabled because the executable links against externally built HEP libraries whose process-lifetime allocations are outside this repository ownership boundary. Address-safety checks remain enabled.

A project-owned ASan or UBSan diagnostic is a quality-gate failure.

## 10. Coverage gate

Canonical coverage configuration is stored in:

```text
ci/coverage-baseline.env
```

and executed through:

```text
scripts/run_coverage.sh
```

The tracked CI coverage workflow enables strict baseline enforcement
with:

```text
COVERAGE_ENFORCE_BASELINE=1
```

The canonical baseline identifier is:

```text
cycle-19.4
```

It derives from `cycle-13.6F2-R1A-R1`; the global counts changed in PRs
15.7, 17.3, 17.4, 18.1, 18.3, 18.4, 18.4a, 19.2, 19.3 and 19.4 and the CTest count in PRs 16.1, 16.2, 17.1 and 17.2.

The baseline expects:

```text
CTest count: 45

global lines:
  total:    2416
  executed: 1278

global branches:
  total: 5354
  taken: 1815
```

The coverage baseline also records selected component-level line and
branch counts.

Coverage counts are regression evidence, not a universal statement of
test adequacy.

A changed baseline must be justified by an intentional
coverage-relevant modification rather than silently regenerated merely
to make a failing gate pass.

## 11. Coverage toolchain contract

The tracked coverage workflow validates a controlled scientific
toolchain before accepting canonical coverage.

The current CI contract includes:

```text
GCC:     14.3.0
G++:     14.3.0
gcov:    14.3.0
ROOT:    6.36.06
Pythia8: 8.312
Geant4:  11.3.2
gcovr:   8.6 baseline expectation
```

Toolchain identity matters because coverage instrumentation and branch
accounting can change across compiler and coverage-tool versions.

Coverage results produced with a materially different toolchain should
not be assumed automatically equivalent to the canonical baseline.

## 12. CI workflows

The current repository tracks three GitHub Actions workflows relevant to
this quality contract:

```text
.github/workflows/lightweight-ci.yml
.github/workflows/coverage-ci.yml
.github/workflows/sanitizer-ci.yml
```

The lightweight workflow provides:

- compiler/tool version validation;
- tracked C++ file-count validation;
- `clang-format-21`;
- lightweight compile database generation;
- `clang-tidy-21`;
- lightweight C++ and Python tests.

The coverage workflow provides:

- the full scientific coverage environment;
- scientific toolchain identity checks;
- strict canonical coverage execution;
- coverage summary reporting.

The existence of a local development check does not imply that it is a
CI gate. Only tracked workflow behavior should be described as
automatically enforced CI behavior.

## 13. Recommended local pre-merge sequence

When the full scientific dependency environment is available, the
recommended local regression sequence is:

```bash
cmake \
    -S . \
    -B build \
    -DCMAKE_BUILD_TYPE=Release

cmake \
    --build build \
    --parallel 2

ctest \
    --test-dir build \
    --output-on-failure
```

The lightweight suite can additionally be executed independently:

```bash
cmake \
    -S ci/lightweight \
    -B build-lightweight \
    -DCMAKE_BUILD_TYPE=Release

cmake \
    --build build-lightweight \
    --parallel 2

ctest \
    --test-dir build-lightweight \
    --output-on-failure
```

A developer with the matching LLVM tools can reproduce the formatting
gate over the tracked C/C++ inventory using:

```bash
mapfile -t files < <(
    git ls-files |
        grep -E '\.(c|cc|cpp|cxx|h|hh|hpp|hxx)$'
)

clang-format-21 \
    --dry-run \
    --Werror \
    --style=file \
    "${files[@]}"
```

The canonical CI workflow remains authoritative for its exact
`clang-tidy` translation-unit selection.

## 14. Failure interpretation

A quality gate failure should identify a specific violated contract.

Examples include:

```text
build failure
CTest regression
unexpected CTest inventory
compiler diagnostic
formatting drift
clang-tidy diagnostic
unexpected C++ inventory
unexpected lightweight translation-unit inventory
coverage baseline mismatch
coverage toolchain mismatch
```

A failed gate should be investigated at its cause.

Changing an expected count or baseline solely to convert a failure
into a pass is not a valid repair.

Expected values should change only when the corresponding project
change is intentional and reviewed.

## 15. Relationship between quality layers

The project uses complementary verification layers.

The full scientific suite verifies behavior in the complete dependency
environment.

The lightweight suite provides fast dependency-reduced regression
coverage.

Static analysis and formatting check source quality properties that
runtime tests do not cover.

Coverage measures exercised code structure but does not replace
correctness assertions.

Negative tests verify rejection behavior and interface robustness.

Operational failure contracts validate runtime behavior that ordinary
successful tests may not expose.

No single layer should be interpreted as replacing all others.

## 16. Baseline evolution

The numerical guards documented here correspond to the Cycle 13.7
repository baseline, with the CTest count updated in Cycle 15 (36 to 38) in PR 16.1
(38 to 39), in PR 16.2 (39 to 40), in PR 17.1 (40 to 41) and in PR 17.2
(41 to 43) and PR 18.1 (43 to 45); PR 18.1 also added `app/cell_map.cc`
(tracked C/C++ files 54 to 55, lightweight translation units 19 to 20) and
the lightweight test `cell_map` (Python tests 15 to 16). PR 18.4a added
`include/SteppingAction.hh` and `src/SteppingAction.cc` (tracked C/C++
files 55 to 57); they need Geant4 and stay out of the lightweight
translation units.
The files moved to `validation/` in Cycle 15 remain tracked, compiled and
tested. PR 15.7 added `--first-bcid` to `app/main.cc`: 4 new lines and 8
new branches, all executed by the new CLI tests, which also reach the
BCID-range error in `Configuration::Validate` for the first time (1 line,
3 branches). Global lines went from 932/1931 to 937/1935 and branches from
1232/3822 to 1243/3830; the component counts did not change. PR 17.3
added `mu_profile` to `src/Configuration.cc` (profile parsing, SHA-256,
validation and `MuForBcid`): the file went from 233/262 to 361/400 lines
and from 653/1421 to 797/1789 branches, exercised by the new
`configuration_test` cases. `src/PrimaryGeneratorAction.cc`, not reached
by any test, went from 170 to 169 lines. Global lines went from 937/1935
to 1065/2072 and branches from 1243/3830 to 1387/4198; the component
counts did not change. PR 17.4 added the optional solenoid field and
upstream material: `src/Configuration.cc` went from 361/400 to 417/464
lines and from 797/1789 to 957/2174 branches, exercised by the new
`configuration_test` cases; `src/DetectorConstruction.cc`, not reached by
any test, went from 0/63 to 0/110 lines and from 0/90 to 0/194 branches.
Global lines went from 1065/2072 to 1121/2183 and branches from 1387/4198
to 1547/4687; the component counts did not change. PR 18.1 added
`app/cell_map.cc`, run by the new `cell_map` test: 40/43 lines and 33/50
branches; the lines not executed are the error path. Global lines went from
1121/2183 to 1161/2226 and branches from 1547/4687 to 1580/4737; the
component counts did not change. PR 18.3 added the optional time window:
`src/Configuration.cc` went from 417/464 to 438/488 lines and from
957/2174 to 1007/2286 branches, exercised by the new `configuration_test`
cases; `src/CalorimeterSD.cc` (0/38 to 0/45 lines, 0/18 to 0/22 branches)
and `src/EventAction.cc` (0/38 to 0/46 lines, 0/30 to 0/54 branches) are
not reached by any test; `src/EventState.cc` went from 65/65 to 67/67
lines with the two new counters reset in `Reset`, branches unchanged at
16/23. Global lines went from 1161/2226 to 1184/2267 and branches from
1580/4737 to 1630/4877; the EventState component count changed as above
and the other component counts did not change. PR 18.4 added the optional
luminous region (beam centre, z-t correlation and crossing angle):
`src/Configuration.cc` went from 438/488 to 496/550 lines and from
1007/2286 to 1118/2510 branches, exercised by the new `configuration_test`
cases; `src/PrimaryGeneratorAction.cc` (0/169 to 0/189 lines, 0/82 to
0/148 branches) is not reached by any test. Global lines went from
1184/2267 to 1242/2349 and branches from 1630/4877 to 1741/5167; the
component counts did not change. PR 18.4a added the time cut in the
solenoid field: `src/Configuration.cc` went from 496/550 to 499/553 lines
and from 1118/2510 to 1126/2523 branches, exercised by the new
`configuration_test` cases; `src/EventState.cc` went from 67/67 to 69/69
lines with the two new counters reset in `Reset`, branches unchanged at
16/23; `src/SteppingAction.cc` (new, 0/13 lines, 0/6 branches),
`src/EventAction.cc` (0/46 to 0/57 lines, 0/54 to 0/84 branches),
`src/DetectorConstruction.cc` (0/110 to 0/113 lines, 0/194 to 0/206
branches) and `src/ActionInitialization.cc` (0/11 to 0/13 lines, 0/34 to
0/44 branches) are not reached by any test. Global lines went from
1242/2349 to 1247/2383 and branches from 1741/5167 to 1749/5238; the
EventState component count changed as above and the other component
counts did not change. PR 19.2 widened the cell_id to 24 bits and added
the end-cap switch: `src/CellSegmentation.cc` went from 115/135 to 142/163
lines and from 103/291 to 152/374 branches and `src/Configuration.cc`
from 499/553 to 503/558 lines and from 1126/2523 to 1143/2556 branches,
exercised by the new `cell_segmentation_test` and `configuration_test`
cases. Global lines went from 1247/2383 to 1278/2416 and branches from
1749/5238 to 1815/5354; the component counts did not change. PR 19.3
added `include/EndcapGeometry.hh`, `src/EndcapGeometry.cc` and
`app/material_scan.cc` (tracked C/C++ files 57 to 60);
`src/EndcapGeometry.cc` is compiled into the lightweight
`cell_segmentation` test (lightweight translation units 20 to 21), and
`app/material_scan.cc` needs Geant4 and stays out of the lightweight
project. In coverage, `src/EndcapGeometry.cc` (new, 111/118 lines,
46/135 branches) is exercised by `cell_segmentation_test`;
`src/CellSegmentation.cc` went from 142/163 to 184/209 lines and from
152/374 to 172/452 branches, `src/Configuration.cc` from 503/558 to
512/569 lines and from 1143/2556 to 1165/2602 branches, `src/Sampling.cc`
from 90/101 to 140/152 lines and from 65/326 to 88/404 branches and
`app/cell_map.cc` from 40/43 to 58/61 lines and from 33/50 to 52/74
branches, exercised by the new test cases; `app/material_scan.cc` (new,
0/82 lines, 0/148 branches), `src/DetectorConstruction.cc` (0/113 to
0/181 lines, 0/206 to 0/752 branches) and `src/CalorimeterSD.cc` (0/45 to
0/51 lines, 0/22 to 0/60 branches) are not reached by any test. Global
lines went from 1278/2416 to 1508/2816 and branches from 1815/5354 to
1945/6447; the component counts did not change. PR 19.4 (hadronic
end-cap) adds no C/C++ file. In coverage, `src/EndcapGeometry.cc` went
from 111/118 to 158/166 lines and from 46/135 to 68/181 branches and
`src/Sampling.cc` from 140/152 to 167/180 lines and from 88/404 to
108/453 branches, exercised by `cell_segmentation_test`;
`src/DetectorConstruction.cc` (0/181 to 0/192 lines, 0/752 to 0/788
branches) is not reached by any test. Global lines went from 1508/2816 to
1582/2903 and branches from 1945/6447 to 1987/6578; the component counts
did not change.

Current structural expectations are:

```text
full CTest tests:                  45
tracked C/C++ files:               60
lightweight C++ tests:             12
lightweight Python tests:          16
lightweight total tests:           28
clang-tidy translation units:      21
coverage global lines:      1582/2903
coverage global branches:   1987/6578
```

These values are intentionally explicit.

When project structure changes, the appropriate procedure is:

1. explain why the structural inventory changed;
2. validate the new behavior;
3. update the corresponding tracked gate;
4. update this document in the same reviewed change.

## 17. Scope boundary

This quality contract documents engineering validation.

It does not define:

- release numbering;
- GitHub presentation;
- DOI publication;
- Zenodo deposition;
- scientific-paper submission;
- marketing or public release material.

Those activities remain outside Cycle 13.7.
