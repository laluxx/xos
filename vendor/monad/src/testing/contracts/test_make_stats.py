#!/usr/bin/env python3
"""Contracts for the first-class ``./make stats`` repository/source dashboard."""

from __future__ import annotations

import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
MAKE = ROOT / "make"
GIT = shutil.which("git")


@unittest.skipUnless(GIT, "git is required for stats contracts")
class MakeStatsContracts(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory(prefix="monad-stats-contract-")
        root = Path(self.temp.name)
        self.repo = root / "repo"
        self.remote = root / "remote.git"
        self.repo.mkdir()
        shutil.copy2(MAKE, self.repo / "make")
        (self.repo / "make").chmod(0o755)
        (self.repo / "src").mkdir()
        (self.repo / "src" / "main.c").write_text(
            "#include <stdio.h>\nint main(void) { return 0; }\n",
            encoding="utf-8",
        )
        (self.repo / "README.md").write_text("# Demo\n", encoding="utf-8")
        (self.repo / "core").mkdir()
        (self.repo / "core" / "Prelude.mon").write_text("def identity x = x\n", encoding="utf-8")
        (self.repo / "tests").mkdir()
        (self.repo / "tests" / "identity.mon").write_text("assert-eq (identity 1) 1\n", encoding="utf-8")
        (self.repo / "site.css").write_text("body { margin: 0; }\n", encoding="utf-8")
        (self.repo / "notes.org").write_text("* Notes\n", encoding="utf-8")
        (self.repo / "tool.js").write_text("console.log('stats');\n", encoding="utf-8")
        (self.repo / "CMakeLists.txt").write_text("cmake_minimum_required(VERSION 3.20)\n", encoding="utf-8")
        (self.repo / "sample.cpp").write_text("int value() { return 1; }\n", encoding="utf-8")
        (self.repo / "data.json").write_text("{\"ok\": true}\n", encoding="utf-8")
        (self.repo / "config.yml").write_text("enabled: true\n", encoding="utf-8")
        (self.repo / "doc.xml").write_text("<doc/>\n", encoding="utf-8")
        (self.repo / "index.html").write_text("<main></main>\n", encoding="utf-8")
        (self.repo / "script.sh").write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")

        self.git("init", "-q", "-b", "main")
        self.git("config", "user.email", "stats@example.invalid")
        self.git("config", "user.name", "Stats Contract")
        self.git("add", ".")
        self.git("commit", "-qm", "base")
        subprocess.run([GIT, "init", "-q", "--bare", str(self.remote)], check=True)
        self.git("remote", "add", "origin", str(self.remote))
        self.git("push", "-qu", "-u", "origin", "main")

        (self.repo / "src" / "main.c").write_text(
            "#include <stdio.h>\n"
            "int helper(void) { return 1; }\n"
            "int main(void) { return helper(); }\n",
            encoding="utf-8",
        )
        self.git("add", "src/main.c")
        self.git("commit", "-qm", "local helper")
        with (self.repo / "README.md").open("a", encoding="utf-8") as handle:
            handle.write("\nlocal docs\n")
        (self.repo / "tools.py").write_text(
            "#!/usr/bin/env python3\nprint('hello')\n",
            encoding="utf-8",
        )

    def tearDown(self) -> None:
        self.temp.cleanup()

    def git(self, *args: str) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [GIT, *args],
            cwd=self.repo,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=True,
        )

    def stats(self, *args: str) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [str(self.repo / "make"), "--color", "never", "--glyphs", "ascii", "stats", *args],
            cwd=self.repo,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=True,
        )

    def test_json_combines_commits_worktree_untracked_and_languages(self) -> None:
        payload = json.loads(self.stats("--json").stdout)
        repository = payload["repository"]
        self.assertTrue(repository["available"])
        self.assertEqual(repository["upstream"], "origin/main")
        self.assertEqual(repository["ahead"], 1)
        self.assertEqual(repository["behind"], 0)
        self.assertEqual(len(repository["commits"]), 1)
        self.assertEqual(repository["commits"][0]["subject"], "local helper")

        delta = {item["path"]: item for item in repository["delta"]}
        self.assertEqual(set(delta), {"README.md", "src/main.c", "tools.py"})
        self.assertEqual(delta["src/main.c"]["status"], "M")
        self.assertEqual(delta["tools.py"]["status"], "?")
        self.assertTrue(delta["tools.py"]["untracked"])
        self.assertGreater(repository["added_lines"], 0)

        languages = {item["language"]: item for item in payload["source"]["languages"]}
        self.assertTrue({
            "C", "C++", "Python", "Markdown", "Monad", "Org", "CSS", "CMake",
            "JavaScript", "Shell", "JSON", "YAML", "XML", "HTML",
        }.issubset(languages))
        expected_colors = {
            "C": "#555555",
            "C++": "#f34b7d",
            "Python": "#3572A5",
            "Markdown": "#083fa1",
            "Org": "#77aa99",
            "CSS": "#663399",
            "CMake": "#DA3434",
            "JavaScript": "#f1e05a",
            "Shell": "#89e051",
            "JSON": "#292929",
            "YAML": "#cb171e",
            "XML": "#0060ac",
            "HTML": "#e34c26",
        }
        for language, color in expected_colors.items():
            self.assertEqual(languages[language]["color"], color)
        self.assertEqual(languages["C"]["color_source"], "github-linguist")
        self.assertEqual(languages["Monad"]["color_source"], "project")
        areas = {item["key"]: item for item in languages["Monad"]["areas"]}
        self.assertEqual(set(areas), {"core", "tests"})
        self.assertEqual(areas["core"]["loc"], 1)
        self.assertEqual(areas["tests"]["loc"], 1)
        self.assertAlmostEqual(sum(item["share_of_language"] for item in areas.values()), 1.0)
        self.assertGreater(payload["source"]["totals"]["loc"], 0)

    def test_human_dashboard_lists_every_local_delta(self) -> None:
        output = self.stats().stdout
        self.assertIn("Repository", output)
        self.assertIn("Local commits (1)", output)
        self.assertIn("Local delta vs remote", output)
        self.assertIn("README.md", output)
        self.assertIn("src/main.c", output)
        self.assertIn("tools.py", output)
        self.assertIn("Source composition", output)
        self.assertIn("LOC", output)
        self.assertIn("core/", output)
        self.assertIn("tests/", output)
        self.assertIn("of Monad", output)
        self.assertIn("#663399", output)

    def test_fetch_refreshes_tracking_ref(self) -> None:
        payload = json.loads(self.stats("--fetch", "--json").stdout)
        self.assertTrue(payload["repository"]["fetched"])
        self.assertEqual(payload["repository"]["fetch_error"], "")

    def test_unicode_dashboard_contains_nerd_icons_and_truecolor(self) -> None:
        proc = subprocess.run(
            [str(self.repo / "make"), "--color", "always", "--glyphs", "unicode", "stats"],
            cwd=self.repo,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=True,
        )
        self.assertIn("\033[38;2;", proc.stdout)
        expected_sgr = {
            "C": "\033[38;2;85;85;85m",          # #555555
            "C++": "\033[38;2;243;75;125m",      # #f34b7d
            "Python": "\033[38;2;53;114;165m",   # #3572A5
            "Markdown": "\033[38;2;8;63;161m",   # #083fa1
            "Org": "\033[38;2;119;170;153m",     # #77aa99
            "CSS": "\033[38;2;102;51;153m",      # #663399
            "CMake": "\033[38;2;218;52;52m",     # #DA3434
            "JavaScript": "\033[38;2;241;224;90m", # #f1e05a
            "Shell": "\033[38;2;137;224;81m",    # #89e051
            "JSON": "\033[38;2;41;41;41m",       # #292929
            "YAML": "\033[38;2;203;23;30m",      # #cb171e
            "XML": "\033[38;2;0;96;172m",        # #0060ac
            "HTML": "\033[38;2;227;76;38m",      # #e34c26
        }
        for language, sgr in expected_sgr.items():
            self.assertIn(sgr, proc.stdout, language)
        self.assertIn("", proc.stdout)
        self.assertIn("", proc.stdout)
        self.assertTrue(any(icon in proc.stdout for icon in ("", "", "")))
        self.assertIn("󰏗", proc.stdout)
        self.assertIn("", proc.stdout)


if __name__ == "__main__":
    unittest.main()
