#!/usr/bin/env python3
"""Cycle 29 source contracts. Source readiness is NOT proof certification."""
from pathlib import Path
import argparse
import re

REQUIRED = (
    'prelude/Data/Injection.mon',
    'prelude/Data/FiniteMap.mon',
    'Logic/Derivation/Injections.mon',
    'proofs/Cycle29/Injections.agda',
    'docs/Derivation-Injections.org',
    'tests/finite_injections_reference.py',
    'tests/test_cycle29_injections.py',
    'tests/test_cycle29_source_contract.py',
    'tests/run_derivation_cycle29_native.sh',
)


def inspect(core: Path) -> list[str]:
    errors = [f'missing: {name}' for name in REQUIRED if not (core / name).is_file()]
    if errors:
        return errors
    mon = (core / REQUIRED[0]).read_text(encoding='utf-8')
    finite = (core / 'prelude/Data/FiniteMap.mon').read_text(encoding='utf-8')
    bridge = (core / 'Logic/Derivation/Injections.mon').read_text(encoding='utf-8')
    agda = (core / 'proofs/Cycle29/Injections.agda').read_text(encoding='utf-8')
    paper = (core / 'docs/Derivation-Injections.org').read_text(encoding='utf-8')
    ref = (core / 'tests/finite_injections_reference.py').read_text(encoding='utf-8')
    runner = (core / 'tests/run_derivation_cycle29_native.sh').read_text(encoding='utf-8')
    if '{-# OPTIONS --safe --without-K #-}' not in agda:
        errors.append('Agda proof lacks safe without-K options')
    body = '\n'.join(line.split('--')[0] for line in agda.splitlines())
    for pattern in (r'(?m)^\s*postulate\b',r'\bNON_TERMINATING\b',r'\bTERMINATING\b',
                    r'\btrustMe\b',r'\{!!\}',r'\?\d+\b',r'\b{-#\s*OPTIONS\s*--cubical'):
        if re.search(pattern, body):
            errors.append('unsafe Agda source: ' + pattern)
    for name in ('record Injection ', 'record PartialInjection ', 'record TotalInjection ',
                 'Injective :', 'left-inverse→injective :', 'compose-injection :',
                 'from-injection :', 'to-injection :', 'Image :',
                 'image-preimage-unique :', 'successor-total-injection :'):
        if name not in agda:
            errors.append('missing Agda theorem interface: ' + name)
    if 'PartialInjection.injective-when-defined' not in agda or 'cong just p' not in agda:
        errors.append('totalization loses proof-relevant equality transport')
    # Compatibility surface remains stable while algorithms move to ONE module.
    for name in ('partial-injective-fin?', 'total-fin?', 'total-injective-fin?',
                 'injective-fin?', 'preimage-partial-fin?', 'preimage-fin?',
                 'compose-injection-fin', 'import Data.FiniteMap',
                 'finite-map-partial-injective? n f', 'finite-map-total? n f',
                 'finite-map-injective? n f', 'finite-map-preimage-partial? n f target',
                 'finite-map-preimage? n f target', 'finite-map-compose first second index'):
        if name not in mon:
            errors.append('missing delegation or finite injection API: ' + name)
    for name in ('method finite-map-partial-injective?', 'all-fin n',
                 'method finite-map-preimage-partial?', 'method finite-map-preimage?',
                 'first-satisfying-from n Z', 'if eq? image-x image-y'):
        if name not in finite:
            errors.append('missing shared bounded finite algorithm: ' + name)
    for method in ('finite-map-preimage-partial?', 'finite-map-preimage?'):
        block = re.search(r'(?ms)^method ' + re.escape(method) +
                          r' ::.*?(?=^method |^;;; |\Z)', finite)
        if not block or 'first-satisfying-from n Z' not in block.group(0):
            errors.append('finite preimage lacks its bounded search: ' + method)
    if 'first-satisfying-from n Z' in mon:
        errors.append('injection facade must not duplicate bounded algorithms')
    tree = mon.partition(';;; Navigation:')[2].partition(';;; Code:')[0]
    for line in tree.splitlines():
        if ' · ' in line or '─' in line:
            if not line.startswith('  ') or line.startswith('   '):
                errors.append('noncanonical two-space Unicode navigation')
    for name in ('data InjectionQuestion ::', 'AskTotality', 'AskPartialInjectivity',
                 'InjectionObservation', 'UNTRUSTED', 'left inverse'):
        if name not in bridge:
            errors.append('missing untrusted general interface: ' + name)
    for bad in ('InjectionTrusted :', 'InjectionProof :', 'InjectionChecked :',
                'AdmitInjection :', 'CertifyInjection :'):
        if bad in bridge:
            errors.append('forged authority in untrusted bridge: ' + bad)
    for name in ('PartialInjective', 'TotalInjection', 'injection', 'left inverse',
                 'inverse-on-image', 'Agda', 'UNCHECKED', '↣', '↪', 'OPEN'):
        if name not in paper:
            errors.append('paper missing formal distinction: ' + name)
    for name in ('def independent_injective(', 'def inverse_on_image(',
                 'def totalized(', 'def audit_finite(', "return 'UNKNOWN'",
                 'def compose(', 'None'):
        if name not in ref:
            errors.append('missing finite reference mechanism: ' + name)
    if 'agda --safe --without-K' not in runner or 'exit 2' not in runner or not runner.rstrip().endswith('exit 2'):
        errors.append('native runner not fail-closed')
    if 'test_cycle29_injections.py' not in runner or 'check_cycle29_injections.py' not in runner:
        errors.append('native runner missing source/reference gates')
    return errors


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1])
    errors = inspect(ap.parse_args().core)
    for e in errors: print('FAIL:', e)
    if errors: raise SystemExit(1)
    print('CYCLE29 SOURCE READY — AGDA UNCHECKED; NATIVE CERTIFICATION OPEN')
