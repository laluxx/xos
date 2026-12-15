import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location('probe_spectrum', Path(__file__).resolve().parents[1] / 'scripts/probe_spectrum.py')
probe = importlib.util.module_from_spec(spec)
spec.loader.exec_module(probe)


def snapshot(epoch, count):
    return {'epoch': epoch, 'counters': dict.fromkeys(probe.COUNTERS, count),
            'resources': {'surfaces': 1}, 'sourceAgeMs': 20}


class SpectrumProbeTests(unittest.TestCase):
    def test_interval_rates(self):
        result = probe.compare(snapshot(1, 10), snapshot(1, 160), 5)
        self.assertEqual(result['ratesPerSecond']['sourceFrames'], 30)
        self.assertEqual(result['counts']['publications'], 150)
        self.assertIn('not compositor FPS', result['scope'])

    def test_reset_rejected(self):
        for before, after, duration in [(snapshot(1, 2), snapshot(2, 5), 1),
                                        (snapshot(1, 2), snapshot(1, 1), 1),
                                        (snapshot(1, 2), snapshot(1, 3), 0)]:
            with self.assertRaises(ValueError):
                probe.compare(before, after, duration)
