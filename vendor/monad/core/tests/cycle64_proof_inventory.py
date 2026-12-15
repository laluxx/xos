#!/usr/bin/env python3
"""Inventory proof artifacts; never infer certification from their presence."""
from pathlib import Path
import json
import shutil
import subprocess
import sys

ROOT=Path(__file__).resolve().parent.parent
FILES=sorted((ROOT/'proofs').rglob('*.agda'))

def main():
    agda=shutil.which('agda')
    version=None
    if agda:
        p=subprocess.run([agda,'--version'],capture_output=True,text=True,timeout=8)
        if p.returncode==0:version=p.stdout.strip()
    listing=[{'path':str(f.relative_to(ROOT)),'lines':len(f.read_text().splitlines()),
              'mechanical_status':'NOT_VERIFIED',
              'reason':'typechecker not executed by inventory'} for f in FILES]
    out={'schema':'monad.agda.proof-inventory.cycle64.v1',
         'toolchain_detected':version, 'number_of_candidates':len(listing),
         'proofs':listing,'trusted_kernel_certificates':0}
    print(json.dumps(out,ensure_ascii=False,indent=2,sort_keys=True))
if __name__=='__main__':main()
