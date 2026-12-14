#!/usr/bin/env python3
"""Testes de cmake/GenerateBuildInfo.cmake (lacuna 12).

O script roda num repositório git temporário e precisa refletir o HEAD e o
estado sujo do momento em que é chamado, sem reconfigurar, e não pode
reescrever o cabeçalho quando nada mudou.
"""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parents[1]
SCRIPT = PROJECT_DIR / "cmake" / "GenerateBuildInfo.cmake"
TEMPLATE = PROJECT_DIR / "cmake" / "BuildInfo.hh.in"
CMAKE = shutil.which("cmake")
GIT = shutil.which("git")


def field(header: Path, name: str) -> str:
    match = re.search(name + r'\s*=\s*"([^"]*)"', header.read_text())
    if match is None:
        raise AssertionError(f"{name} ausente em {header}")
    return match.group(1)


@unittest.skipIf(CMAKE is None or GIT is None, "cmake ou git ausente")
class GenerateBuildInfoTest(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.repo = self.root / "repo"
        self.repo.mkdir()
        self.header = self.root / "generated" / "BuildInfo.hh"
        self.header.parent.mkdir()
        self.env = dict(os.environ,
                        GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t",
                        GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@t",
                        GIT_CONFIG_GLOBAL=os.devnull,
                        GIT_CONFIG_NOSYSTEM="1",
                        GIT_CEILING_DIRECTORIES=str(self.root))
        self.git("init", "-q")
        (self.repo / "file.txt").write_text("a\n")
        self.git("add", "file.txt")
        self.git("commit", "-q", "-m", "first")

    def tearDown(self) -> None:
        self.temp.cleanup()

    def git(self, *args: str) -> str:
        return subprocess.run(
            [GIT, *args], cwd=self.repo, env=self.env, check=True,
            stdout=subprocess.PIPE, text=True).stdout.strip()

    def generate(self, git_executable: str | None = GIT,
                 source_dir: Path | None = None) -> None:
        arguments = [
            CMAKE,
            f"-DPG_SOURCE_DIR={source_dir or self.repo}",
            f"-DPG_TEMPLATE={TEMPLATE}",
            f"-DPG_OUTPUT={self.header}",
            f"-DGIT_EXECUTABLE={git_executable or ''}",
            "-DPROJECT_VERSION=0.1.0",
            "-DPG_ROOT_VERSION=6.36.06",
            "-DGeant4_VERSION=11.3.2",
            "-DPG_PYTHIA_VERSION=8.312",
            "-P", str(SCRIPT),
        ]
        subprocess.run(arguments, env=self.env, check=True,
                       stdout=subprocess.DEVNULL)

    def test_records_head_and_versions(self) -> None:
        self.generate()
        self.assertEqual(field(self.header, "kGitCommit"),
                         self.git("rev-parse", "HEAD"))
        self.assertEqual(field(self.header, "kGitDescribe"),
                         self.git("describe", "--always", "--dirty", "--tags"))
        self.assertEqual(field(self.header, "kProjectVersion"), "0.1.0")
        self.assertEqual(field(self.header, "kRootVersion"), "6.36.06")
        self.assertEqual(field(self.header, "kGeant4Version"), "11.3.2")
        self.assertEqual(field(self.header, "kPythiaVersion"), "8.312")

    def test_follows_new_commit_without_reconfigure(self) -> None:
        self.generate()
        first = field(self.header, "kGitCommit")
        (self.repo / "file.txt").write_text("b\n")
        self.git("commit", "-q", "-am", "second")
        self.generate()
        second = field(self.header, "kGitCommit")
        self.assertNotEqual(first, second)
        self.assertEqual(second, self.git("rev-parse", "HEAD"))

    def test_marks_dirty_tree_and_clears_it(self) -> None:
        (self.repo / "file.txt").write_text("dirty\n")
        self.generate()
        self.assertTrue(field(self.header, "kGitDescribe").endswith("-dirty"))
        self.git("checkout", "-q", "file.txt")
        self.generate()
        self.assertFalse(field(self.header, "kGitDescribe").endswith("-dirty"))

    def test_unchanged_state_does_not_rewrite_header(self) -> None:
        self.generate()
        past = 1_000_000_000
        os.utime(self.header, (past, past))
        self.generate()
        self.assertEqual(self.header.stat().st_mtime, past)

    def test_unknown_without_git(self) -> None:
        self.generate(git_executable=None)
        self.assertEqual(field(self.header, "kGitCommit"), "unknown")
        self.assertEqual(field(self.header, "kGitDescribe"), "unknown")

    def test_unknown_outside_repository(self) -> None:
        outside = self.root / "outside"
        outside.mkdir()
        self.generate(source_dir=outside)
        self.assertEqual(field(self.header, "kGitCommit"), "unknown")
        self.assertEqual(field(self.header, "kGitDescribe"), "unknown")

    def test_missing_required_variable_fails(self) -> None:
        result = subprocess.run(
            [CMAKE, f"-DPG_TEMPLATE={TEMPLATE}", "-P", str(SCRIPT)],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
            check=False)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("PG_SOURCE_DIR", result.stdout)


if __name__ == "__main__":
    unittest.main()
