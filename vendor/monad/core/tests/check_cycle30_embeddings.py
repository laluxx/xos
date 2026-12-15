#!/usr/bin/env python3
"""Cycle 30 source contract; strict research boundary, not proof checking."""
from pathlib import Path
import argparse
import re

REQUIRED = (
    'prelude/Data/Injection.mon',
    'prelude/Data/Embedding.mon',
    'prelude/Data/FiniteMap.mon',
    'Logic/Derivation/Injections.mon',
    'Logic/Derivation/EmbeddingHierarchy.mon',
    'proofs/Cycle29/Injections.agda',
    'proofs/Cycle30/Embeddings.agda',
    'docs/Derivation-Embedding-Hierarchy.org',
    'tests/finite_embeddings_reference.py',
    'tests/test_cycle30_finite_embeddings.py',
    'tests/test_cycle30_source_contract.py',
    'tests/run_derivation_cycle30_native.sh',
)


def inspect(core: Path) -> list[str]:
    errors = [f'missing: {path}' for path in REQUIRED if not (core / path).is_file()]
    if errors:
        return errors
    mon = (core / REQUIRED[1]).read_text(encoding='utf-8')
    finite = (core / 'prelude/Data/FiniteMap.mon').read_text(encoding='utf-8')
    bridge = (core / 'Logic/Derivation/EmbeddingHierarchy.mon').read_text(encoding='utf-8')
    agda = (core / 'proofs/Cycle30/Embeddings.agda').read_text(encoding='utf-8')
    paper = (core / 'docs/Derivation-Embedding-Hierarchy.org').read_text(encoding='utf-8')
    ref = (core / 'tests/finite_embeddings_reference.py').read_text(encoding='utf-8')
    runner = (core / 'tests/run_derivation_cycle30_native.sh').read_text(encoding='utf-8')
    if '{-# OPTIONS --safe --without-K #-}' not in agda:
        errors.append('Agda source missing safe/without-K options')
    clean = '\n'.join(line.split('--')[0] for line in agda.splitlines())
    for bad in (r'(?m)^\s*postulate\b', r'\btrustMe\b', r'\{!!\}', r'\?\d+\b',
                r'\bTERMINATING\b', r'\bNON_TERMINATING\b', r'\b{-#\s*OPTIONS\s*--cubical'):
        if re.search(bad, clean):
            errors.append(f'unsafe Agda form: {bad}')
    agda_names = (
        'Surjective :', 'record Bijection ', 'record Equivalence ',
        'equivalence→bijection :', 'bijection→equivalence :',
        'compose-surjective :', 'compose-bijection :', 'image-injection :',
        'skip :', 'skip-injective :', 'skip-injection :', 'skip-omits :',
    )
    for name in agda_names:
        if name not in agda:
            errors.append(f'missing Agda derivation: {name}')
    if 'Agda.Builtin.Sigma' not in agda or 'Cycle29.Injections' not in agda:
        errors.append('Agda function bundle must reuse earlier constructive definitions')
    for name in (
        'import Data.FiniteMap', 'method skip-embedding-fin ::',
        'AsEmbedding (SkipFinInjection hole)', 'method lift-embedding-fin ::', 'FS (f i)',
        'method surjective-fin? ::', 'finite-map-surjective? n m f',
        'method bijective-fin? ::', 'injective-fin? n f',
        'and surjective-fin? n m f', 'finite-map-image-member? n f target',
        'finite-map-image-cardinality n m f', 'inverse-bijection-fin?',
        'if bijective-fin? n m f', 'nat-leq? n m',
        'finite-map-compose first second index',
    ):
        if name not in mon:
            errors.append(f'missing embedding API or delegation: {name}')
    for name in ('method finite-map-surjective?', 'all-fin m',
                 'method finite-map-image-cardinality', 'fold-fin m',
                 'first-satisfying-from n Z', 'method finite-map-bijective?',
                 'finite-map-image-member? n f target'):
        if name not in finite:
            errors.append(f'missing finite-map shared algorithm: {name}')
    if 'first-satisfying-from n Z' in mon:
        errors.append('embedding facade reimplements the bounded search')
    nav = mon.partition(';;; Navigation:')[2].partition(';;; Code:')[0]
    for line in nav.splitlines():
        if ' · ' in line or '─' in line:
            if not line.startswith('  ') or line.startswith('   '):
                errors.append('Unicode navigation indentation is not two spaces')
    for name in ('EmbeddingObservation', 'AskTypedEmbedding', 'UNTRUSTED',
                 'TypedContextMorphisms', 'NO TRUSTED'):
        if name not in (bridge.upper() if name == 'NO TRUSTED' else bridge):
            errors.append(f'missing research-only bridge interface: {name}')
    for bad in ('EmbeddingProof :', 'EmbeddingChecked :', 'TrustedEmbedding :',
                'AdmitEmbedding :', 'KernelCertifyEmbedding :'):
        if bad in bridge:
            errors.append('untrusted bridge exported a proof constructor')
    if 'The former does not invoke choice.' not in paper:
        errors.append('paper silently drops computational choice distinction')
    for name in ('Setoid', 'Fintype', 'Fin', 'Agda', 'Lean', 'Σ', 'OPEN',
                 'cardinality', 'surjective', 'truncated', 'J', 'mixfix'):
        if name.lower() not in paper.lower():
            errors.append(f'paper incomplete: {name}')
    for name in ('class FinEmbedding:', 'class FiniteRangeEquivalence:',
                 'def inverse_bijection(', 'def to_range_equivalence(',
                 'def independent_surjective(', 'def finite_pigeonhole('):
        if name not in ref:
            errors.append(f'missing reference operation: {name}')
    if not runner.rstrip().endswith('exit 2') or 'agda --safe --without-K' not in runner:
        errors.append('runner must never report a trusted native proof')
    return errors


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1])
    failures = inspect(parser.parse_args().core)
    for failure in failures:
        print('FAIL:', failure)
    if failures:
        raise SystemExit(1)
    print('CYCLE30 SOURCE READY — AGDA UNCHECKED, NATIVE CERTIFICATION OPEN')
