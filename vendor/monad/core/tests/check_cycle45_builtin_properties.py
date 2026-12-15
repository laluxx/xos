#!/usr/bin/env python3
"""Cycle 45 independent reference + source gates (no trusted certificates)."""
from pathlib import Path
import shutil
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
REQUIRED=[
 'Builtin/Float.mon','Builtin/Float/Properties.mon',
 'Builtin/Char/Properties.mon','Builtin/String/Properties.mon',
 'Builtin/Word/Properties.mon',
 'docs/Monad-Agda-Float-Properties-Contract.org',
 'docs/agda-builtin-inventory.json',
 'tests/builtin_float_reference.py',
 'tests/test_cycle45_builtin_properties.py',
 'tests/test_cycle45_source_contract.py'
]
missing=[p for p in REQUIRED if not (ROOT/p).is_file()]
if missing:
    raise SystemExit('REJECT: missing '+', '.join(missing))
cmd=[sys.executable,'-m','unittest','-q',
     'test_cycle43_builtins','test_cycle44_builtin_scalars',
     'test_cycle44_preflight','test_cycle45_builtin_properties',
     'test_cycle45_source_contract']
result=subprocess.run(cmd,cwd=ROOT/'tests',check=False)
if result.returncode:
    raise SystemExit(result.returncode)
print('REFERENCE_CHECKED: Python behavioral model and source contracts only')
print('NATIVE_'+('AVAILABLE_UNTESTED' if shutil.which('monadc') else 'BLOCKED'))
print('AGDA_'+('AVAILABLE_UNTESTED' if shutil.which('agda') else 'BLOCKED'))
