#!/usr/bin/env python3
"""Fail-closed Cycle-44 research/source acceptance preflight.

Exit 0 means the Python reference/source gates passed.
Native Monad/Agda certification is a separate, explicit requirement.
"""
from pathlib import Path
import shutil
import subprocess
import sys

root=Path(__file__).resolve().parents[1]
paths=[
 'Builtin/Char.mon','Builtin/String.mon','Builtin/Int.mon','Builtin/Word.mon',
 'Builtin/FromNat.mon','Builtin/FromNeg.mon','Builtin/FromString.mon',
 'Builtin/Equality/Rewrite.mon',
 'docs/Monad-Agda-Builtin-Scalar-Literal-Contract.org',
 'docs/agda-builtin-inventory.json',
 'tests/builtin_scalar_reference.py','tests/test_cycle44_builtin_scalars.py'
]
missing=[name for name in paths if not (root/name).is_file()]
if missing:
    print('REJECT missing Cycle-44 files: '+', '.join(missing),file=sys.stderr)
    sys.exit(1)
result=subprocess.run([sys.executable,'-m','unittest','-q',
    'test_cycle43_builtins','test_cycle44_builtin_scalars'],cwd=root/'tests',check=False)
if result.returncode: sys.exit(result.returncode)
print('REFERENCE_CHECKED: no trusted Monad theorem was issued')
if not shutil.which('monadc'):
    print('NATIVE_BLOCKED: monadc is absent; source has not been compiled')
if not shutil.which('agda'):
    print('AGDA_BLOCKED: agda is absent; not mechanically certified')
