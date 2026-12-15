import hashlib
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import qml_audit


class AuditTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        (self.root / 'components').mkdir()
        (self.root / 'qmldir').write_text('Widget 1.0 components/Widget.qml\n')
        self.file = self.root / 'components/Widget.qml'
        self.file.write_text('import QtQuick\nItem {}\n')
        self.inventory = {'files': [{'path': 'components/Widget.qml', 'introduced': '05',
                                     'mode': 0o644, 'sha256': hashlib.sha256(self.file.read_bytes()).hexdigest()}]}

    def audit(self, strict=False):
        return qml_audit.audit(self.root, self.inventory, strict)

    def test_clean(self):
        self.assertEqual(self.audit(), ([], []))

    def test_missing_prior_cycle(self):
        self.file.unlink()
        errors, _ = self.audit()
        self.assertTrue(any('missing Cycle 05 file' in e for e in errors))
        self.assertTrue(any('points to missing' in e for e in errors))

    def test_local_edits_are_reported_not_rejected_by_default(self):
        self.file.write_text('import QtQuick\nItem { width: 12 }\n')
        errors, drift = self.audit()
        self.assertFalse(errors)
        self.assertEqual(len(drift), 1)
        self.assertEqual(self.audit(True)[0], drift)

    def test_missing_relative_script(self):
        self.file.write_text('import "Absent.js" as Absent\nItem {}\n')
        self.assertTrue(any('missing local import Absent.js' in e for e in self.audit()[0]))

    def test_missing_loader_source(self):
        self.file.write_text('import QtQuick\nLoader {\n    source: "Absent.qml"\n}\n')
        self.assertTrue(any("missing local source Absent.qml" in e for e in self.audit()[0]))

    def test_nested_reference_is_not_audited(self):
        (self.root / 'caelestia').mkdir()
        (self.root / 'caelestia/shell.qml').write_text('import "Absent.js" as Absent\n')
        self.assertEqual(self.audit(), ([], []))

    def test_duplicate_export_and_inventory(self):
        (self.root / 'qmldir').write_text('Widget 1.0 components/Widget.qml\nWidget 1.0 components/Widget.qml\n')
        self.inventory['files'] *= 2
        errors, _ = self.audit()
        self.assertTrue(any('duplicate inventory' in e for e in errors))
        self.assertTrue(any('duplicate export' in e for e in errors))
