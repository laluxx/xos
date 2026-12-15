"""Preserve and run the user's additive cycle 17/18 regressions via Make."""
from xos.config import ROOT


def load_tests(loader, standard_tests, pattern):
    directory=ROOT/'context/impasto'
    return loader.discover(str(directory),pattern='test_*.py',top_level_dir=str(directory))
