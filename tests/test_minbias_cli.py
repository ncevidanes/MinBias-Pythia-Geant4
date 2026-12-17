#!/usr/bin/env python3
"""Testes do script minbias: parsing, entradas inválidas e commit do build.

Não executam o simulador: o comando montado para build/pythia_geant é
verificado diretamente, e a checagem de proveniência usa um repositório git
temporário com um BuildInfo.hh falso.
"""

from __future__ import annotations

import contextlib
import importlib.machinery
import importlib.util
import io
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parents[1]
SCRIPT = PROJECT_DIR / "minbias"

loader = importlib.machinery.SourceFileLoader("minbias_cli", str(SCRIPT))
spec = importlib.util.spec_from_loader("minbias_cli", loader)
minbias = importlib.util.module_from_spec(spec)
loader.exec_module(minbias)


def parse(*argv: str):
    return minbias.build_parser().parse_args(list(argv))


def parse_error(*argv: str) -> str:
    stderr = io.StringIO()
    with contextlib.redirect_stderr(stderr):
        with unittest.TestCase().assertRaises(SystemExit) as raised:
            parse(*argv)
    if raised.exception.code != 2:
        raise AssertionError(f"código de saída {raised.exception.code}")
    return stderr.getvalue()


class ParsingTest(unittest.TestCase):
    def test_subcommand_is_required(self) -> None:
        parse_error()

    def test_unknown_subcommand(self) -> None:
        parse_error("simulate")

    def test_run_defaults_to_production(self) -> None:
        args = parse("run")
        self.assertEqual(args.config, minbias.DEFAULT_RUN_CONFIG)
        self.assertEqual(
            minbias.run_arguments(args),
            ["--config", str(minbias.DEFAULT_RUN_CONFIG)])

    def test_run_arguments_order_and_values(self) -> None:
        args = parse("run", "--output", "out.root", "--dry-run", "--seed", "7",
                     "--threads", "2", "--mu", "50", "--events", "20",
                     "--config", "/abs/x.conf")
        cwd = Path.cwd()
        self.assertEqual(minbias.run_arguments(args), [
            "--config", "/abs/x.conf",
            "--events", "20",
            "--mu", "50.0",
            "--threads", "2",
            "--seed", "7",
            "--output", str(cwd / "out.root"),
            "--dry-run",
        ])

    def test_first_bcid_is_passed_after_events(self) -> None:
        args = parse("run", "--first-bcid", "100", "--events", "20")
        self.assertEqual(minbias.run_arguments(args)[2:], [
            "--events", "20", "--first-bcid", "100"])
        self.assertEqual(
            minbias.run_arguments(parse("run", "--first-bcid", "0"))[2:],
            ["--first-bcid", "0"])

    def test_relative_config_is_resolved_from_cwd(self) -> None:
        args = parse("run", "--config", "config/smoke.conf")
        self.assertEqual(minbias.run_arguments(args)[1],
                         str(Path.cwd() / "config" / "smoke.conf"))

    def test_contract_options_are_not_exposed(self) -> None:
        for option, value in (("--physics-list", "FTFP_BERT"),
                              ("--production-cut-mm", "0.7"),
                              ("--generator-mode", "single_particle"),
                              ("--particle-pdg", "11"),
                              ("--particle-kinetic-energy-gev", "10"),
                              ("--particle-eta", "0"),
                              ("--particle-phi", "0")):
            with self.subTest(option=option):
                self.assertIn("unrecognized arguments",
                              parse_error("run", option, value))

    def test_invalid_numbers(self) -> None:
        cases = [
            ("run", "--events", "0"), ("run", "--events", "-5"),
            ("run", "--events", "abc"), ("run", "--events", "2.5"),
            ("run", "--threads", "0"), ("run", "--seed", "0"),
            ("run", "--mu", "nan"), ("run", "--mu", "inf"),
            ("run", "--mu", "-1"), ("run", "--mu", "x"),
            ("run", "--first-bcid", "-1"), ("run", "--first-bcid", "abc"),
            ("run", "--first-bcid", "2.5"),
            ("build", "--jobs", "0"), ("check", "--jobs", "-1"),
            ("overlay", "a.root", "--before", "-1", "--after", "1",
             "--output", "o.root"),
            ("overlay", "a.root", "--before", "1", "--after", "x",
             "--output", "o.root"),
            ("overlay", "a.root", "--before", "1", "--after", "1",
             "--spacing-ns", "0", "--output", "o.root"),
            ("overlay", "a.root", "--before", "1", "--after", "1",
             "--spacing-ns", "nan", "--output", "o.root"),
            ("calibrate", "a.root", "b.root", "--output", "o.root"),
            ("cells", "a.root", "--output", "o.root", "--before", "1"),
        ]
        for case in cases:
            with self.subTest(case=case):
                parse_error(*case)

    def test_missing_values(self) -> None:
        for case in (("run", "--events"), ("run", "--config"),
                     ("run", "--first-bcid"),
                     ("build", "--jobs"), ("inspect",),
                     ("inspect", "a.root", "--against"),
                     ("overlay", "a.root", "--after", "1", "--output", "o.root"),
                     ("overlay", "a.root", "--before", "1", "--output", "o.root"),
                     ("overlay", "a.root", "--before", "1", "--after", "1"),
                     ("overlay", "--before", "1", "--after", "1",
                      "--output", "o.root"),
                     ("calibrate", "a.root"),
                     ("calibrate", "--output", "o.root"),
                     ("calibrate", "a.root", "--output", "o.root",
                      "--table"),
                     ("cells", "a.root"),
                     ("cells", "--output", "o.root"),
                     ("cells", "a.root", "--output")):
            with self.subTest(case=case):
                parse_error(*case)

    def test_paths_with_quotes_are_rejected(self) -> None:
        for case in (("inspect", 'a".root'), ("inspect", "a.root",
                                                "--against", "b\\c.root"),
                     ("inspect", "--blocks", "a.root", 'b".root'),
                     ("run", "--output", 'x".root'),
                     ("overlay", 'a".root', "--before", "1", "--after", "1",
                      "--output", "o.root"),
                     ("overlay", "a.root", "--before", "1", "--after", "1",
                      "--output", 'o".root'),
                     ("calibrate", 'a".root', "--output", "o.root"),
                     ("calibrate", "a.root", "--output", "o.root",
                      "--table", 't".csv'),
                     ("cells", 'a".root', "--output", "o.root"),
                     ("cells", "a.root", "--output", 'o".root')):
            with self.subTest(case=case):
                self.assertIn("aspas", parse_error(*case))

    def test_valid_other_subcommands(self) -> None:
        self.assertEqual(parse("build").jobs, 2)
        self.assertEqual(parse("build", "--jobs", "4").jobs, 4)
        self.assertFalse(parse("check").full)
        self.assertTrue(parse("check", "--full").full)
        args = parse("inspect", "a.root", "--against", "b.root")
        self.assertEqual((args.file, args.against, args.blocks),
                         ([Path("a.root")], Path("b.root"), False))
        args = parse("inspect", "--blocks", "a.root", "b.root")
        self.assertEqual((args.file, args.blocks),
                         ([Path("a.root"), Path("b.root")], True))
        args = parse("overlay", "b.root", "a.root", "--before", "2",
                     "--after", "0", "--output", "o.root")
        self.assertEqual((args.file, args.before, args.after, args.spacing_ns,
                          args.output),
                         ([Path("b.root"), Path("a.root")], 2, 0, 25.0,
                          Path("o.root")))
        args = parse("overlay", "a.root", "--before", "0", "--after", "1",
                     "--spacing-ns", "12.5", "--output", "o.root")
        self.assertEqual(args.spacing_ns, 12.5)
        args = parse("calibrate", "a.root", "--output", "o.root")
        self.assertEqual((args.file, args.output, args.table),
                         (Path("a.root"), Path("o.root"),
                          minbias.DEFAULT_CALIBRATION_TABLE))
        args = parse("calibrate", "a.root", "--output", "o.root",
                     "--table", "t.csv")
        self.assertEqual(args.table, Path("t.csv"))
        args = parse("cells", "b.root", "a.root", "--output", "o.root")
        self.assertEqual((args.file, args.output),
                         ([Path("b.root"), Path("a.root")], Path("o.root")))


class BuildCommitTest(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.project = Path(self.temporary.name)
        environment = {**os.environ, "GIT_AUTHOR_NAME": "t",
                       "GIT_AUTHOR_EMAIL": "t@example.invalid",
                       "GIT_COMMITTER_NAME": "t",
                       "GIT_COMMITTER_EMAIL": "t@example.invalid"}
        for command in (["git", "init", "-q"],
                        ["git", "commit", "-q", "--allow-empty", "-m", "x"]):
            subprocess.run(command, cwd=self.project, env=environment,
                           check=True)
        self.head = subprocess.run(
            ["git", "rev-parse", "HEAD"], cwd=self.project, text=True,
            stdout=subprocess.PIPE, check=True).stdout.strip()
        self.build = self.project / "build"

    def tearDown(self) -> None:
        self.temporary.cleanup()

    def make_build(self, commit: str, binary: bool = True) -> None:
        (self.build / "generated").mkdir(parents=True, exist_ok=True)
        (self.build / "generated" / "BuildInfo.hh").write_text(
            'inline constexpr std::string_view kGitCommit = "'
            + commit + '";\n', encoding="utf-8")
        if binary:
            (self.build / minbias.BINARY_NAME).write_text("", encoding="utf-8")

    def check(self) -> Path:
        return minbias.require_current_build(self.project, self.build)

    def test_matching_build(self) -> None:
        self.make_build(self.head)
        self.assertEqual(self.check(), self.build / minbias.BINARY_NAME)
        self.assertEqual(minbias.build_commit(self.build), self.head)

    def test_cell_map_binary(self) -> None:
        self.make_build(self.head, binary=False)
        with self.assertRaisesRegex(minbias.MinbiasError, "cell_map"):
            minbias.require_current_build(self.project, self.build,
                                          minbias.CELL_MAP_NAME)
        (self.build / minbias.CELL_MAP_NAME).write_text("", encoding="utf-8")
        self.assertEqual(
            minbias.require_current_build(self.project, self.build,
                                          minbias.CELL_MAP_NAME),
            self.build / minbias.CELL_MAP_NAME)

    def test_build_from_other_commit(self) -> None:
        self.make_build("0" * 40)
        with self.assertRaisesRegex(minbias.MinbiasError, "outro commit"):
            self.check()

    def test_missing_build_dir(self) -> None:
        with self.assertRaisesRegex(minbias.MinbiasError, "minbias build"):
            self.check()

    def test_missing_binary(self) -> None:
        self.make_build(self.head, binary=False)
        with self.assertRaisesRegex(minbias.MinbiasError, "não existe"):
            self.check()

    def test_missing_build_info(self) -> None:
        self.build.mkdir()
        (self.build / minbias.BINARY_NAME).write_text("", encoding="utf-8")
        with self.assertRaisesRegex(minbias.MinbiasError, "BuildInfo"):
            self.check()

    def test_build_info_without_commit(self) -> None:
        (self.build / "generated").mkdir(parents=True)
        (self.build / "generated" / "BuildInfo.hh").write_text(
            "// vazio\n", encoding="utf-8")
        (self.build / minbias.BINARY_NAME).write_text("", encoding="utf-8")
        with self.assertRaisesRegex(minbias.MinbiasError, "commit não encontrado"):
            self.check()

    def test_not_a_git_repository(self) -> None:
        with tempfile.TemporaryDirectory() as other:
            with self.assertRaisesRegex(minbias.MinbiasError, "rev-parse"):
                minbias.head_commit(Path(other))


class ScriptTest(unittest.TestCase):
    def run_script(self, *argv: str) -> subprocess.CompletedProcess[str]:
        return subprocess.run([sys.executable, "-B", str(SCRIPT), *argv],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              text=True, check=False)

    def test_help(self) -> None:
        for argv in ((), ("build",), ("run",), ("check",), ("inspect",),
                     ("overlay",), ("calibrate",)):
            with self.subTest(argv=argv):
                result = self.run_script(*argv, "--help")
                self.assertEqual(result.returncode, 0, result.stderr)

    def test_usage_errors_exit_2(self) -> None:
        for argv in ((), ("run", "--events", "0"), ("frobnicate",)):
            with self.subTest(argv=argv):
                self.assertEqual(self.run_script(*argv).returncode, 2)

    def test_inspect_missing_file_exits_2(self) -> None:
        if not any((Path(p) / "root").is_file()
                   for p in os.environ.get("PATH", "").split(os.pathsep)):
            self.skipTest("root não está no PATH")
        result = self.run_script("inspect", "/nao/existe.root")
        self.assertEqual(result.returncode, 2)
        self.assertIn("arquivo não encontrado", result.stderr)

    def test_inspect_usage_errors_exit_2(self) -> None:
        if not any((Path(p) / "root").is_file()
                   for p in os.environ.get("PATH", "").split(os.pathsep)):
            self.skipTest("root não está no PATH")
        with tempfile.TemporaryDirectory() as temporary:
            first = Path(temporary) / "a.root"
            second = Path(temporary) / "b.root"
            first.write_bytes(b"")
            second.write_bytes(b"")
            cases = (
                (("inspect", str(first), str(second)), "use --blocks"),
                (("inspect", "--blocks", str(first), "--against", str(second)),
                 "--blocks não aceita --against"),
                (("inspect", "--blocks", str(first), "/nao/existe.root"),
                 "arquivo não encontrado"),
                (("overlay", str(first), "/nao/existe.root", "--before", "1",
                  "--after", "1", "--output", str(Path(temporary) / "o.root")),
                 "arquivo não encontrado"),
                (("overlay", str(first), "--before", "1", "--after", "1",
                  "--output", str(second)), "a saída já existe"),
                (("overlay", str(first), "--before", "1", "--after", "1",
                  "--output", "/nao/existe/o.root"),
                 "pasta da saída não existe"),
                (("calibrate", "/nao/existe.root", "--output",
                  str(Path(temporary) / "o.root")), "arquivo não encontrado"),
                (("calibrate", str(first), "--output",
                  str(Path(temporary) / "o.root"), "--table",
                  "/nao/existe.csv"), "arquivo não encontrado"),
                (("calibrate", str(first), "--output", str(second),
                  "--table", str(first)), "a saída já existe"),
            )
            for argv, message in cases:
                with self.subTest(argv=argv):
                    result = self.run_script(*argv)
                    self.assertEqual(result.returncode, 2)
                    self.assertIn(message, result.stderr)


if __name__ == "__main__":
    unittest.main()
