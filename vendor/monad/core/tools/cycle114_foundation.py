#!/usr/bin/env python3
"""Audit the bounded foundation slice; report full-kernel debt separately.

No mode compiles, executes or typechecks Monad. An acyclic source closure
does not establish that the compiler supports the definitions in that closure.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys

from cycle101_bootstrap_closure import closure, discover

ENTRY = "Syntax.Agda.Core.Checkers.ParameterUsageCanaries"
CASES = 16


def check_canaries(text: str) -> None:
    identities = re.findall(r"FoundationCase (114\d\d)", text)
    assertions = re.findall(r"^  assert-eq\s", text, re.M)
    expected = [str(11400 + index) for index in range(1, CASES + 1)]
    if sorted(identities) != expected or len(assertions) != CASES:
        raise ValueError("expected sixteen distinct foundation requests and sixteen native assertions")


def unresolved_imports(core: Path) -> list[dict]:
    files, imports, errors = discover(core)
    if errors:
        raise ValueError("; ".join(errors))
    missing = sorted({dependency for deps in imports.values()
                      for dependency in deps if dependency not in files})
    return [{"module": dependency,
             "imported_by": sorted(module for module, deps in imports.items()
                                   if dependency in deps)}
            for dependency in missing]


def audit(core: Path) -> dict:
    check_canaries((core / "Syntax/Agda/Core/Checkers/ParameterUsageCanaries.mon").read_text())
    graph = closure(core, ENTRY)
    required = {"Syntax.Agda.Core.Syntax.Parameters", "Syntax.Agda.Core.Syntax.Module",
                "Syntax.Agda.Core.Syntax.Globals", "Syntax.Agda.Core.Rules.ParameterUsage",
                "Syntax.Agda.Core.Checkers.ParameterUsage"}
    if required - {module["module"] for module in graph["modules"]}:
        raise ValueError("missing original foundation dependency")
    return {"foundation": graph, "authored_cases": CASES,
            "unresolved_full_core": unresolved_imports(core), "native": "UNVERIFIED"}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", type=Path, default=Path(__file__).resolve().parents[1])
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--check", action="store_true")
    modes.add_argument("--kernel-check", action="store_true")
    modes.add_argument("--json", action="store_true")
    args = parser.parse_args()
    try:
        result = audit(args.core)
        if args.json:
            print(json.dumps(result, indent=2, ensure_ascii=False))
        elif args.kernel_check and result["unresolved_full_core"]:
            print("BLOCKED: unresolved full-core imports:", file=sys.stderr)
            for item in result["unresolved_full_core"]:
                print(f'  {item["module"]}', file=sys.stderr)
            return 2
        else:
            print(f'CYCLE114 SOURCE: {result["foundation"]["count"]} acyclic foundation modules; '
                  f'{CASES} authored cases; {len(result["unresolved_full_core"])} '
                  'unresolved full-core imports; native UNVERIFIED')
    except (OSError, ValueError) as error:
        print(f"BLOCKED: {error}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
