"""Cycle 21 source preflight: complete contract, no forged native authority."""
import argparse
import re
from pathlib import Path

REQUIRED=(
 'Logic/Derivation/KernelArtifact.mon',
 'docs/Derivation-Proof-Artifacts.org',
 'tests/kernel_artifact_reference.py',
 'tests/test_cycle21_artifact_reference.py',
 'tests/test_cycle21_source_contract.py',
 'tests/review_kernel_artifact.py',
 'tests/fixtures/cycle21-identity.json',
 'tests/fixtures/cycle21-forged.json',
 'tests/test_cycle21_cli.py',
 'tests/run_derivation_cycle21_native.sh',
)

def inspect(root):
    errors=[]
    for f in REQUIRED:
        if not (root/f).is_file(): errors.append('MISSING '+f)
    if errors:return errors
    src=(root/REQUIRED[0]).read_text(encoding='utf-8')
    paper=(root/REQUIRED[1]).read_text(encoding='utf-8')
    ref=(root/REQUIRED[2]).read_text(encoding='utf-8')
    native=(root/'tests/run_derivation_cycle21_native.sh').read_text(encoding='utf-8')
    code=src.split(';;; Code:')[-1]
    for marker in ('import Logic.Derivation.ScopedKernel','data KACandidate :: Type',
                   'KACloseRequest : SCExpr 0 -> SCExpr 0 -> KACandidate',
                   'data KAReviewStatus :: Type','KAUnknown','KARejected','KAReferenceChecked'):
        if marker not in code:errors.append('SOURCE missing '+marker)
    if re.search(r'^\s*(?:KAAdmit|KACertified|KAUnsafeCast|KAProof|KATrusted|KAAxiom)\s*:',code,re.M):
        errors.append('SOURCE must not issue unchecked proof authority')
    for marker in ('object_pairs_hook=_unique_pairs','MAX_BYTES','MAX_DEPTH','MAX_NODES',
                   'sc.require_scoped(term, 0)','sc.require_scoped(goal, 0)',
                   'sc.synth((), request.goal)','sc.check_closed(request.term, request.goal)',
                   "Review('UNKNOWN'", "Review('REFERENCE_CHECKED'",'sha256(blob)'):
        if marker not in ref:errors.append('REFERENCE missing '+marker)
    for marker in ('Γ','⊢','𝒰','Π','Σ','Id','≡','↦','J','⟦','⟧','↛','λ','⊥','→',
                   'Lean','Agda','unknown','canonical','soundness','separate','trusted'):
        if marker not in paper:errors.append('PAPER missing '+marker)
    for marker in ('check_cycle21_artifacts.py','test_cycle21_artifact_reference.py',
                   'test_cycle21_source_contract.py','test_cycle21_cli.py','run_derivation_cycle20_native.sh',
                   'BLOCKED','exit 2'):
        if marker not in native:errors.append('NATIVE missing '+marker)
    return errors

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1]);a=p.parse_args()
    problems=inspect(a.core)
    for problem in problems:print('FAIL',problem)
    if not problems:print('CYCLE21 SOURCE READY: canonical closed artifacts are only reference-checked; no native certificate')
    raise SystemExit(1 if problems else 0)
