"""Check pure settings and reload-report behavior without touching the live shell."""
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import awww_options
import bench_reload_cache
import profile_reload


class ReloadToolTests(unittest.TestCase):
    def test_awww_arguments_follow_persisted_daemon_settings(self):
        self.assertEqual(
            awww_options.daemon_arguments({
                'awwwFormat': 'bgr', 'awwwLayer': 'bottom',
                'awwwNamespace': 'work', 'awwwNoCache': True, 'awwwQuiet': True,
            }),
            ['awww-daemon', '--format', 'bgr', '--layer', 'bottom',
             '--namespace', 'work', '--no-cache', '--quiet'])

    def test_awww_arguments_reject_invalid_settings(self):
        for settings in [
            {'awwwFormat': 'rgbx'},
            {'awwwLayer': 'overlay'},
            {'awwwNoCache': 1},
        ]:
            with self.subTest(settings=settings), self.assertRaises(ValueError):
                awww_options.daemon_arguments(settings)

    def test_missing_settings_use_the_service_defaults(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'settings.json'
            self.assertEqual(awww_options.load_settings(path), {})
            path.write_text(json.dumps({'awwwFormat': 'rgb'}), encoding='utf-8')
            self.assertEqual(awww_options.daemon_arguments(
                awww_options.load_settings(path)),
                ['awww-daemon', '--format', 'rgb', '--layer', 'background'])

    def test_reload_reports_summarize_samples_without_reloading(self):
        samples = [
            {'completionMs': 14, 'generationReadyMs': 9},
            {'completionMs': 32, 'generationReadyMs': 20},
            {'completionMs': 22, 'generationReadyMs': 13},
        ]
        self.assertEqual(profile_reload.summarize(samples), {
            'runs': 3, 'medianCompletionMs': 22,
            'minimumCompletionMs': 14, 'medianGenerationReadyMs': 13,
        })
        self.assertEqual(bench_reload_cache.compare(samples), {
            'firstCompletionMs': 14,
            'subsequentMedianCompletionMs': 27,
            'subsequentRuns': 2,
            'scope': 'reload timing only; QML cache effects are not isolated',
        })


if __name__ == '__main__':
    unittest.main()
