"""Read-only reference capture never turns unavailable observations into matches."""
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT


class ReferenceTests(unittest.TestCase):
    def test_public_reference_route(self):
        from xos.cli import parse_arguments
        args=parse_arguments(['run','--reference','--json'])
        self.assertTrue(args.reference)
        self.assertTrue(parse_arguments(['run','--reference-frame','--json']).reference_frame)

    def test_environment_is_a_strict_allowlist(self):
        from xos.reference import environment_snapshot
        self.assertEqual(environment_snapshot({'WAYLAND_DISPLAY':'wayland-1','XDG_CURRENT_DESKTOP':'Hyprland',
                                               'API_TOKEN':'private','UNRELATED':'private'}),
                         {'WAYLAND_DISPLAY':'wayland-1','XDG_CURRENT_DESKTOP':'Hyprland'})

    def test_source_roots_resolve_symlinks_without_exporting_contents(self):
        from xos.reference import root_observation
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp); source=path/'original';source.mkdir();(source/'init.el').write_text('private source text')
            link=path/'active';link.symlink_to(source,target_is_directory=True)
            row=root_observation(link)
            self.assertTrue(row['symlink'])
            self.assertEqual(row['resolved'],str(source))
            self.assertNotIn('private source text',str(row))

    def test_all_acceptance_categories_start_unverified(self):
        from xos.reference import scorecard
        report=scorecard({'id':'fixture'})
        self.assertGreaterEqual(len(report['categories']),23)
        self.assertFalse(report['complete'])
        self.assertTrue(all(row['status']=='unverified' for row in report['categories']))
        self.assertNotIn('percentage',report)


if __name__ == '__main__': unittest.main()
