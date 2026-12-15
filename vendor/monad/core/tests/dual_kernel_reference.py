"""Cycle 22 differential gate: disagreement and unknown NEVER grant admission.

This harness is allowed to import both reference models; the second checker
module itself must remain entirely independent of the first implementation.
Agreement is useful bug-finding evidence but NOT a proof of kernel soundness.
"""
from __future__ import annotations
from dataclasses import dataclass

import kernel_artifact_reference as first
import independent_kernel_reference as second

@dataclass(frozen=True)
class Comparison:
    status: str  # AGREED_REFERENCE_CHECKED | AGREED_REJECTED | UNKNOWN | DISAGREEMENT
    primary: str
    secondary: str
    digest: str | None = None


def compare(blob: bytes, *, second_budget: int=100000) -> Comparison:
    left = first.review(blob)
    right = second.review(blob, budget=second_budget)
    statuses = {left.status, right.status}
    # A malformed noncanonical transport has no shared identity to certify.
    digest = left.digest if left.digest is not None and left.digest == right.digest else None
    if 'UNKNOWN' in statuses:
        status = 'UNKNOWN'
    elif left.status != right.status:
        status = 'DISAGREEMENT'
    elif left.status == 'REFERENCE_CHECKED' and digest is not None:
        status = 'AGREED_REFERENCE_CHECKED'
    elif left.status == 'REJECTED':
        status = 'AGREED_REJECTED'
    else:
        status = 'DISAGREEMENT'
    return Comparison(status, left.status, right.status, digest)
