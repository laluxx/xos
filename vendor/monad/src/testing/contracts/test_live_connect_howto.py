"""The live-connect guide documents the executable public workflow."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[3]


class LiveConnectHowToContracts(unittest.TestCase):
    def test_guide_covers_setup_evaluation_persistence_and_recovery(self):
        guide = (ROOT / "how_to/LiveConnect/README.org").read_text(encoding="utf-8")
        for required in (
            "monad connect <PID|ProcessName>",
            "live[PID] λ",
            "+ 3 3",
            "x = 3",
            ":bindings",
            ":resume",
            ":detach",
            "MONAD_RUNTIME_DIR",
            "MONAD_LIVE_DISABLE",
            "Process lifetime",
            "Security model",
            "Troubleshooting",
        ):
            self.assertIn(required, guide)


if __name__ == "__main__":
    unittest.main()
