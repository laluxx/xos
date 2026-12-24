"""A rollback image needs actual bytes and matching completed VM evidence."""
import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch


class ReleaseHistoryTests(unittest.TestCase):
    def fixture(self,root):
        state=root/'state';state.mkdir();image=state/'xos-personal.iso';image.write_bytes(b'ISO protocol fixture')
        sha=hashlib.sha256(image.read_bytes()).hexdigest()
        (state/(image.name+'.sha256')).write_text(f'{sha}  {image.name}\n')
        (state/'releases').mkdir()
        release={'schema':1,'profile':'personal','path':str(image),'bytes':image.stat().st_size,'sha256':sha,
                 'verification':{mode:{'sha256':sha,'exit_code':0,'readiness':True} for mode in ('bios','uefi')}}
        (state/'releases/personal.json').write_text(json.dumps(release))
        lab=state/'laptop-test/example';lab.mkdir(parents=True)
        result={'schema':1,'kind':'laptop-installation','media_sha256':sha,'firmware':'uefi','ok':True,
                'stages':[{'phase':phase,'exit_code':0} for phase in ('install','finish','verify')]}
        (lab/'summary.json').write_text(json.dumps(result))
        return state,image,release,lab/'summary.json'

    def test_archive_survives_replacement_and_workspace_cleanup(self):
        from xos.release_history import archive
        import shutil
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);state,image,release,lab=self.fixture(root)
            destination=archive(state,'personal',root/'history')
            record=json.loads((destination/'release.json').read_text())
            retained=destination/record['image']
            self.assertEqual(record['qualification'],'vm-tested')
            self.assertEqual(record['physical_status'],'unverified')
            image.write_bytes(b'changed later build')
            shutil.rmtree(state)
            self.assertEqual(retained.read_bytes(),b'ISO protocol fixture')
            self.assertTrue((destination/'SHA256SUMS').is_file())

    def test_failed_mismatched_or_incomplete_evidence_is_never_archived(self):
        from xos.release_history import archive
        for change in ({'ok':False},{'media_sha256':'0'*64},{'stages':[{'phase':'install','exit_code':0}]},
                       {'stages':[{'phase':'install','exit_code':0},{'phase':'verify','exit_code':0}]},
                       {'stages':[{'phase':'install','exit_code':0},{'phase':'finish','exit_code':0},{'phase':'verify','exit_code':1}]}):
            with self.subTest(change=change),tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp);state,image,release,lab=self.fixture(root)
                data=json.loads(lab.read_text());data.update(change);lab.write_text(json.dumps(data))
                with self.assertRaises(ValueError):archive(state,'personal',root/'history')
                self.assertFalse((root/'history').exists())

    def test_firmware_failure_and_corrupt_media_are_rejected(self):
        from xos.release_history import archive
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);state,image,release,lab=self.fixture(root)
            release['verification']['bios']['exit_code']=124
            (state/'releases/personal.json').write_text(json.dumps(release))
            with self.assertRaises(ValueError):archive(state,'personal',root/'history')
            image.write_bytes(b'corrupt fixture')
            with self.assertRaises(ValueError):archive(state,'personal',root/'history')

    def test_repeated_archive_is_idempotent(self):
        from xos.release_history import archive
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);state,*_=self.fixture(root)
            first=archive(state,'personal',root/'history')
            self.assertEqual(archive(state,'personal',root/'history'),first)
            self.assertEqual(len(list((root/'history').iterdir())),1)

    def test_public_actions_have_separate_mutation_boundaries(self):
        from xos.cli import parse_arguments,mutates_workspace
        self.assertTrue(parse_arguments(['run','--release-history','--json']).release_history)
        self.assertTrue(parse_arguments(['run','--save-release']).save_release)
        self.assertTrue(mutates_workspace(['run','--save-release']))
        self.assertFalse(mutates_workspace(['run','--release-history','--json']))
