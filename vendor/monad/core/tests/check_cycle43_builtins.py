#!/usr/bin/env python3
"""Cycle-43 source and finite-semantics preflight; no native certification."""
import subprocess,sys,shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1]
files=['Primitive.mon','Builtin/Equality.mon','Builtin/Sigma.mon',
       'Builtin/Bool.mon','Builtin/Nat.mon','Builtin/Maybe.mon','Builtin/List.mon',
       'Builtin/Unit.mon','Builtin/Empty.mon','Builtin/Decidable.mon',
       'docs/agda-builtin-inventory.json','docs/Monad-Agda-Primitive-Builtin-Program.org']
missing=[f for f in files if not (root/f).is_file()]
if missing:
    sys.exit('REJECT: missing '+', '.join(missing))
status=subprocess.run([sys.executable,'-m','unittest','-v','test_cycle43_builtins'],
                      cwd=root/'tests',check=False).returncode
if status: sys.exit(status)
print('REFERENCE CHECKED — no native proof certificate issued')
if not shutil.which('monadc'):
    print('NATIVE BLOCKED (no compiler executable available)')
