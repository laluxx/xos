"""Lossless LLM handoff snapshot invariants."""

from pathlib import Path
import importlib.machinery
import importlib.util
import json
import os
import shutil
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]


def load_make_tool():
    loader = importlib.machinery.SourceFileLoader(
        "monadc_make_handoff_contract", str(ROOT / "make"))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


class HandoffProtocolTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.make_tool = load_make_tool()

    def test_snapshot_delta_is_exact_and_directional(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / "a.txt").write_text("a\n", encoding="utf-8")
            (root / "b.txt").write_text("b\n", encoding="utf-8")
            base = m.workspace_snapshot(root)

            (root / "a.txt").write_text("changed\n", encoding="utf-8")
            (root / "b.txt").unlink()
            (root / "c.txt").write_text("new\n", encoding="utf-8")
            current = m.workspace_snapshot(root)

            self.assertEqual(
                m._handoff_delta(base, current),
                {"added": ["c.txt"], "modified": ["a.txt"], "deleted": ["b.txt"]},
            )

    def test_snapshot_id_changes_with_content_and_executable_state(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            path = root / "tool"
            path.write_text("echo hi\n", encoding="utf-8")
            first = m.workspace_snapshot(root)
            path.chmod(path.stat().st_mode | 0o111)
            second = m.workspace_snapshot(root)
            self.assertNotEqual(first["snapshot_id"], second["snapshot_id"])

    def test_generated_build_tree_is_pruned_but_new_source_is_kept(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / "src").mkdir()
            (root / "src" / "new.c").write_text("int x;\n", encoding="utf-8")
            (root / "build" / "dist").mkdir(parents=True)
            (root / "build" / "dist" / "recursive.tar.gz").write_text("generated", encoding="utf-8")
            paths = set(m.workspace_paths(root))
            self.assertIn("src/new.c", paths)
            self.assertNotIn("build/dist/recursive.tar.gz", paths)

    def test_core_binaries_and_crash_dumps_are_not_archived_but_scripts_are(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            native_binary = root / "core" / "prelude" / "Data" / "Bool"
            native_binary.parent.mkdir(parents=True)
            native_binary.write_bytes(b"\x7fELF\x02\x01\x01\x00")
            native_binary.chmod(0o755)

            test_script = root / "core" / "tests" / "run-check"
            test_script.parent.mkdir(parents=True)
            test_script.write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")
            test_script.chmod(0o755)

            crash_dump = root / "src" / "emit" / "qemu_hir_trap.core"
            crash_dump.parent.mkdir(parents=True)
            crash_dump.write_bytes(b"\x7fELF\x02\x01\x01\x00")
            root_core_dump = root / "vgcore.123"
            root_core_dump.write_bytes(
                b"\x7fELF\x02\x01\x01" + b"\x00" * 9 + b"\x04\x00")
            stale_archive = root / "core.tar.gz"
            stale_archive.write_bytes(b"previous archive")

            paths = set(m.workspace_paths(root))
            self.assertNotIn("core/prelude/Data/Bool", paths)
            self.assertIn("core/tests/run-check", paths)
            self.assertNotIn("src/emit/qemu_hir_trap.core", paths)
            self.assertNotIn("vgcore.123", paths)
            self.assertNotIn("core.tar.gz", paths)


    def test_vendor_header_closure_includes_generated_llvm_config_and_native_headers(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            vendor = Path(td)
            include = vendor / "include"
            (include / "llvm-c").mkdir(parents=True)
            (include / "clang-c").mkdir(parents=True)
            (include / "readline").mkdir(parents=True)
            (vendor / "lib").mkdir(parents=True)
            (vendor / "bin").mkdir(parents=True)
            (include / "llvm-c" / "Visibility.h").write_text(
                '#include "llvm/Config/llvm-config.h"\n', encoding="utf-8")
            (include / "gmp.h").write_text("/* gmp */\n", encoding="utf-8")
            for name in ("readline.h", "history.h", "keymaps.h"):
                (include / "readline" / name).write_text("/* readline */\n", encoding="utf-8")
            (vendor / "lib" / "libgmp.so").write_text("", encoding="utf-8")
            (vendor / "lib" / "libreadline.so").write_text("", encoding="utf-8")
            self.assertIn("llvm/Config/llvm-config.h", m.vendor_header_closure_missing(vendor))
            (include / "llvm" / "Config").mkdir(parents=True)
            (include / "llvm" / "Config" / "llvm-config.h").write_text("/* config */\n", encoding="utf-8")
            self.assertEqual(m.vendor_header_closure_missing(vendor), [])

    def test_patch_payload_roundtrip_is_hash_checked(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / "payload.bin"
            path.write_bytes(b"abc\x00def\n" * 20)
            entry = m._snapshot_entry(Path(td), "payload.bin")
            payload = m._patch_payload(path)
            self.assertEqual(m._decode_patch_payload(payload, entry), path.read_bytes())
            wrong_entry = dict(entry)
            wrong_entry["sha256"] = "0" * 64
            with self.assertRaises(m.CliError):
                m._decode_patch_payload(payload, wrong_entry)

    def test_compact_verified_patch_applies_only_declared_delta(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td) / "receiver"
            agent = Path(td) / "agent"
            root.mkdir()
            agent.mkdir()
            for base_root in (root, agent):
                (base_root / "a.txt").write_text("base\n", encoding="utf-8")
                (base_root / "keep.txt").write_text("untouched\n", encoding="utf-8")
            paths = ["a.txt", "keep.txt"]
            base = m.workspace_snapshot(root, paths)
            (agent / "a.txt").write_text("changed\n", encoding="utf-8")
            (agent / "new.txt").write_text("new\n", encoding="utf-8")
            current = m.workspace_snapshot(agent, ["a.txt", "keep.txt", "new.txt"])
            base_map = m._snapshot_file_map(base)
            current_map = m._snapshot_file_map(current)
            patch_path = Path(td) / "change.mpatch"
            patch_path.write_text(json.dumps({
                "schema": m.PATCH_SCHEMA,
                "project": m.PROJECT.name,
                "base_snapshot_id": base["snapshot_id"],
                "current_snapshot_id": current["snapshot_id"],
                "deletions_authorized": False,
                "delta": {"modified": ["a.txt"], "added": ["new.txt"], "deleted": []},
                "operations": [
                    {
                        "action": "modify", "path": "a.txt",
                        "base": base_map["a.txt"], "current": current_map["a.txt"],
                        "payload": m._patch_payload(agent / "a.txt"),
                    },
                    {
                        "action": "add", "path": "new.txt",
                        "base": None, "current": current_map["new.txt"],
                        "payload": m._patch_payload(agent / "new.txt"),
                    },
                ],
            }), encoding="utf-8")

            old = (m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR, m.PATCH_BACKUP_DIR)
            try:
                m.ROOT = root
                m.BUILD_ROOT = root / "build"
                m.HANDOFF_RECEIPT_DIR = m.ROOT / ".monad" / "handoff"
                m.PATCH_BACKUP_DIR = m.BUILD_ROOT / "patch-backups"
                m._write_handoff_receipt(base)
                ctx = m.AppContext(m.PROJECT, 1, "test", m.UI)
                self.assertEqual(m._run_verified_patch([str(patch_path), "--dry-run"], ctx), 0)
                self.assertEqual((root / "a.txt").read_text(), "base\n")
                self.assertEqual(m._run_verified_patch([str(patch_path)], ctx), 0)
                self.assertEqual((root / "a.txt").read_text(), "changed\n")
                self.assertEqual((root / "new.txt").read_text(), "new\n")
                self.assertEqual((root / "keep.txt").read_text(), "untouched\n")
            finally:
                m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR, m.PATCH_BACKUP_DIR = old


    def test_patch_create_advances_agent_base_for_sequential_patches(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td) / "agent"
            root.mkdir()
            tracked = root / "state.txt"
            tracked.write_text("A\n", encoding="utf-8")
            base = m.workspace_snapshot(root, ["state.txt"])
            m._write_handoff_manifest(
                root,
                base=base,
                current=base,
                with_vendor=False,
                with_binaries=False,
                deletions_authorized=False,
            )

            old = (
                m.ROOT, m.BUILD_ROOT, m.DIST_DIR, m.HANDOFF_RECEIPT_DIR,
                m.PATCH_BACKUP_DIR,
            )
            try:
                m.ROOT = root
                m.BUILD_ROOT = root / "build"
                m.DIST_DIR = m.BUILD_ROOT / "dist"
                m.HANDOFF_RECEIPT_DIR = m.ROOT / ".monad" / "handoff"
                m.PATCH_BACKUP_DIR = m.BUILD_ROOT / "patch-backups"
                ctx = m.AppContext(m.PROJECT, 1, "test", m.UI)

                tracked.write_text("B\n", encoding="utf-8")
                first = Path(td) / "first.mpatch"
                self.assertEqual(m.run_patch_create([str(first), "--no-verify"], ctx), 0)
                first_patch = json.loads(first.read_text(encoding="utf-8"))
                first_current = first_patch["current_snapshot_id"]
                self.assertEqual(first_patch["base_snapshot_id"], base["snapshot_id"])

                advanced = json.loads((root / m.HANDOFF_FILENAME).read_text(encoding="utf-8"))
                self.assertEqual(advanced["base"]["snapshot_id"], first_current)
                self.assertEqual(advanced["current"]["snapshot_id"], first_current)
                self.assertEqual(advanced["delta"], {"added": [], "modified": [], "deleted": []})
                self.assertTrue((m.HANDOFF_RECEIPT_DIR / f"{first_current}.json").is_file())

                tracked.write_text("C\n", encoding="utf-8")
                second = Path(td) / "second.mpatch"
                self.assertEqual(m.run_patch_create([str(second), "--no-verify"], ctx), 0)
                second_patch = json.loads(second.read_text(encoding="utf-8"))
                self.assertEqual(second_patch["base_snapshot_id"], first_current)
                self.assertEqual(second_patch["delta"], {
                    "added": [], "modified": ["state.txt"], "deleted": [],
                })
            finally:
                (
                    m.ROOT, m.BUILD_ROOT, m.DIST_DIR, m.HANDOFF_RECEIPT_DIR,
                    m.PATCH_BACKUP_DIR,
                ) = old

    def test_patch_create_keep_base_preserves_cumulative_mode(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td) / "agent"
            root.mkdir()
            tracked = root / "state.txt"
            tracked.write_text("A\n", encoding="utf-8")
            base = m.workspace_snapshot(root, ["state.txt"])
            m._write_handoff_manifest(
                root, base=base, current=base, with_vendor=False,
                with_binaries=False, deletions_authorized=False,
            )
            old = (m.ROOT, m.BUILD_ROOT, m.DIST_DIR, m.HANDOFF_RECEIPT_DIR)
            try:
                m.ROOT = root
                m.BUILD_ROOT = root / "build"
                m.DIST_DIR = m.BUILD_ROOT / "dist"
                m.HANDOFF_RECEIPT_DIR = m.ROOT / ".monad" / "handoff"
                tracked.write_text("B\n", encoding="utf-8")
                patch = Path(td) / "cumulative.mpatch"
                ctx = m.AppContext(m.PROJECT, 1, "test", m.UI)
                self.assertEqual(
                    m.run_patch_create([str(patch), "--no-verify", "--keep-base"], ctx), 0
                )
                manifest = json.loads((root / m.HANDOFF_FILENAME).read_text(encoding="utf-8"))
                self.assertEqual(manifest["base"]["snapshot_id"], base["snapshot_id"])
            finally:
                m.ROOT, m.BUILD_ROOT, m.DIST_DIR, m.HANDOFF_RECEIPT_DIR = old

    def test_persistent_receipt_survives_build_cleanup_and_stays_out_of_snapshot(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td) / "receiver"
            root.mkdir()
            (root / "state.txt").write_text("base\n", encoding="utf-8")
            base = m.workspace_snapshot(root)
            old = (m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR)
            try:
                m.ROOT = root
                m.BUILD_ROOT = root / "build"
                m.HANDOFF_RECEIPT_DIR = root / ".monad" / "handoff"
                receipt = m._write_handoff_receipt(base)
                (m.BUILD_ROOT / "scratch").mkdir(parents=True)
                (root / "downloaded.mpatch").write_text("artifact\n", encoding="utf-8")
                shutil.rmtree(m.BUILD_ROOT)
                self.assertTrue(receipt.is_file())
                self.assertNotIn(".monad/handoff/" + receipt.name, m.workspace_paths(root))
                self.assertNotIn("downloaded.mpatch", m.workspace_paths(root))
                self.assertEqual(m.workspace_snapshot(root)["snapshot_id"], base["snapshot_id"])
            finally:
                m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR = old

    def test_clean_migrates_legacy_receipts_before_removing_build(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td) / "receiver"
            root.mkdir()
            (root / "state.txt").write_text("base\n", encoding="utf-8")
            base = m.workspace_snapshot(root)
            old = (m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR)
            try:
                m.ROOT = root
                m.BUILD_ROOT = root / "build"
                m.HANDOFF_RECEIPT_DIR = root / ".monad" / "handoff"
                legacy = m.BUILD_ROOT / "handoff" / f"{base['snapshot_id']}.json"
                legacy.parent.mkdir(parents=True)
                legacy.write_text(json.dumps({
                    "schema": m.HANDOFF_SCHEMA, "project": m.PROJECT.name, "snapshot": base,
                }), encoding="utf-8")
                self.assertEqual(m._migrate_legacy_handoff_receipts(), 1)
                persistent = m.HANDOFF_RECEIPT_DIR / legacy.name
                self.assertTrue(persistent.is_file())
                shutil.rmtree(m.BUILD_ROOT)
                recovered, source = m._resolve_handoff_base(base["snapshot_id"])
                self.assertEqual(source, "persistent receipt")
                self.assertEqual(recovered["snapshot_id"], base["snapshot_id"])
            finally:
                m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR = old

    def test_missing_receipt_recovers_from_exact_workspace(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td) / "receiver"
            root.mkdir()
            (root / "state.txt").write_text("base\n", encoding="utf-8")
            base = m.workspace_snapshot(root)
            old = (m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR)
            try:
                m.ROOT = root
                m.BUILD_ROOT = root / "build"
                m.HANDOFF_RECEIPT_DIR = root / ".monad" / "handoff"
                recovered, source = m._resolve_handoff_base(base["snapshot_id"])
                self.assertEqual(source, "exact workspace snapshot")
                self.assertEqual(recovered["snapshot_id"], base["snapshot_id"])
                self.assertFalse(m.HANDOFF_RECEIPT_DIR.exists(), "resolver must be read-only")
            finally:
                m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR = old

    def test_legacy_build_receipt_is_still_accepted(self):
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td) / "receiver"
            root.mkdir()
            (root / "state.txt").write_text("base\n", encoding="utf-8")
            base = m.workspace_snapshot(root)
            old = (m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR)
            try:
                m.ROOT = root
                m.BUILD_ROOT = root / "build"
                m.HANDOFF_RECEIPT_DIR = root / ".monad" / "handoff"
                legacy = m.BUILD_ROOT / "handoff" / f"{base['snapshot_id']}.json"
                legacy.parent.mkdir(parents=True)
                legacy.write_text(json.dumps({
                    "schema": m.HANDOFF_SCHEMA, "project": m.PROJECT.name, "snapshot": base,
                }), encoding="utf-8")
                recovered, source = m._resolve_handoff_base(base["snapshot_id"])
                self.assertEqual(source, "legacy build receipt")
                self.assertEqual(recovered["snapshot_id"], base["snapshot_id"])
            finally:
                m.ROOT, m.BUILD_ROOT, m.HANDOFF_RECEIPT_DIR = old

    def test_agent_handoff_skill_is_shipped_as_authored_source(self):
        skill = ROOT / ".agents" / "skills" / "monad-handoff" / "SKILL.md"
        self.assertTrue(skill.is_file())
        text = skill.read_text(encoding="utf-8")
        self.assertIn("./make patch-create", text)
        self.assertIn("./make doctor", text)
        self.assertIn("Never infer deletion from absence", text)

    def test_escaping_symlink_is_rejected(self):
        if os.name == "nt":
            self.skipTest("symlink creation is privilege-dependent on Windows")
        m = self.make_tool
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / "escape").symlink_to("../outside")
            with self.assertRaises(m.CliError):
                m.workspace_snapshot(root)


if __name__ == "__main__":
    unittest.main()
