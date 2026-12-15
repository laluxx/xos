#!/usr/bin/env python3
"""Type-directed synthesis fuzzer for Monad.

Unlike the property corpus, this runner starts from a requested type and builds
closed programs whose constructors preserve that type.  It deliberately covers
three compiler-owned semantic layers:

* explicit ITT judgments and NbE definitional equality;
* dependent/refinement annotations crossing the ITT -> HM bridge;
* the production QTT proof pipeline, where generated programs must receive a
  VERIFIED quantitative/ownership verdict before their runtime result counts.

The generator is deterministic and fuel-bounded: branching constructors split
rather than duplicate their remaining fuel, keeping generated source size
linear in the requested depth.  A failure always reports a seed, ordinal and
profile and stores the complete reproducer under build/test/synthesis-fuzz/last.
Generated programs are checked, compiled, executed, and compared with a small
construction-time value oracle; the QTT profile additionally requires the
compiler's independent proof pipeline to certify the synthesized definition.
"""

from __future__ import annotations

import argparse
import dataclasses
import os
import random
import shutil
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Mapping, Sequence

from src.testing.monad_binary import resolve_monad_binary

ROOT = Path(__file__).resolve().parents[4]
MONAD = resolve_monad_binary()
STATE_ROOT = ROOT / "build" / "test" / "synthesis-fuzz"
LAST_ROOT = STATE_ROOT / "last"
DEFAULT_PROFILES = ("judgment", "conversion", "refinement", "qtt")
VALID_PROFILES = frozenset(DEFAULT_PROFILES)
CHECK_TIMEOUT_S = 20
COMPILE_TIMEOUT_S = 30
RUN_TIMEOUT_S = 10


@dataclass(frozen=True)
class TypedExpr:
    typ: str
    src: str
    value: object | None = None
    size: int = 1


@dataclass(frozen=True)
class Binding:
    name: str
    typ: str
    value: object


@dataclass(frozen=True)
class SynthCase:
    seed: int
    ordinal: int
    profile: str
    depth: int
    source: str
    expected_stdout: str
    description: str
    qtt_definition: str | None = None

    @property
    def identity(self) -> str:
        return f"{self.profile}-seed-{self.seed}-case-{self.ordinal}-depth-{self.depth}"


@dataclass(frozen=True)
class PhaseResult:
    returncode: int
    output: str
    elapsed_ns: int
    timed_out: bool = False


@dataclass(frozen=True)
class CaseResult:
    case: SynthCase
    ok: bool
    phase: str
    message: str
    check: PhaseResult | None = None
    compile: PhaseResult | None = None
    run: PhaseResult | None = None
    replay: Path | None = None


@dataclass(frozen=True)
class Cli:
    seed: int
    cases: int
    depth: int
    profiles: tuple[str, ...]
    keep: bool
    fail_fast: bool
    shrink: bool
    max_shrink_steps: int
    verbose: bool
    source_mode: str


ANSI_RESET = "\033[0m"
ANSI_RE = __import__("re").compile(r"\x1b\[[0-9;?]*[ -/]*[@-~]")


@dataclass
class SynthRenderer:
    """Small dependency-free renderer matching the project CLI visual language."""

    color: bool = True
    glyph_style: str = "unicode"
    requested_width: int | None = None

    @classmethod
    def from_environment(cls) -> "SynthRenderer":
        mode = os.environ.get("MONAD_CLI_COLOR", "").strip().lower()
        if mode == "never" or "NO_COLOR" in os.environ or os.environ.get("CLICOLOR") == "0":
            color = False
        elif mode == "always":
            color = True
        else:
            color = sys.stdout.isatty() and os.environ.get("TERM", "") != "dumb"
        glyphs = os.environ.get("MONAD_CLI_GLYPHS", "unicode").strip().lower()
        raw_width = os.environ.get("MONAD_CLI_WIDTH", "").strip()
        try:
            requested_width = int(raw_width) if raw_width else None
        except ValueError:
            requested_width = None
        return cls(color=color, glyph_style=glyphs, requested_width=requested_width)

    def paint(self, code: str, text: str) -> str:
        return f"\033[{code}m{text}{ANSI_RESET}" if self.color else text

    def glyph(self, rich: str, plain: str) -> str:
        if self.glyph_style == "ascii":
            return plain
        encoding = sys.stdout.encoding or "utf-8"
        try:
            rich.encode(encoding)
        except UnicodeEncodeError:
            return plain
        return rich

    def width(self) -> int:
        if self.requested_width is not None:
            return max(64, min(self.requested_width, 118))
        return max(64, min(shutil.get_terminal_size((96, 24)).columns, 118))

    @staticmethod
    def visible_width(text: str) -> int:
        return len(ANSI_RE.sub("", text))

    def rule(self, width: int) -> str:
        return self.glyph("─", "-") * max(1, width)

    def campaign(self, cli: "Cli") -> None:
        bullet = self.paint("1;35", self.glyph("◆", "*"))
        title = self.paint("1;35", "Synthesis campaign")
        lead = f"{bullet} {title} "
        print(lead + self.paint("2;35", self.rule(max(3, self.width() - self.visible_width(lead)))))
        rows = (
            ("seed", str(cli.seed)),
            ("cases", str(cli.cases)),
            ("fuel", str(cli.depth)),
            ("profiles", "  ".join(cli.profiles)),
            ("source", cli.source_mode),
        )
        key_width = max(len(key) for key, _ in rows)
        for key, value in rows:
            print(f"  {self.paint('2', key.ljust(key_width))}  {self.paint('2', self.glyph('·', ':'))}  {value}")
        print()

    def case_header(self, case: "SynthCase", index: int, total: int) -> None:
        diamond = self.paint("1;36", self.glyph("◇", ">"))
        counter = self.paint("1", f"{index:03d}/{total:03d}")
        profile = self.paint("1;36", case.profile)
        seed = self.paint("2", f"seed {case.seed}")
        print(f"{diamond} {counter}  {profile}  {self.paint('2', self.glyph('·', ':'))} {seed}")
        print(f"  {self.paint('2', case.description)}")

    def code_block(self, source: str, *, title: str = "generated.mon") -> None:
        lines = source.rstrip("\n").splitlines() or [""]
        inner_width = max(44, self.width() - 6)
        tl, tr, bl, br, hz, vt = (
            self.glyph("╭", "+"), self.glyph("╮", "+"),
            self.glyph("╰", "+"), self.glyph("╯", "+"),
            self.glyph("─", "-"), self.glyph("│", "|"),
        )
        title_text = f" {title} "
        top_fill = max(1, inner_width - len(title_text) - 1)
        print(f"  {self.paint('2', tl + hz)}{self.paint('1;35', title_text)}{self.paint('2', hz * top_fill + tr)}")
        for raw in lines:
            chunks = [raw[i:i + inner_width] for i in range(0, len(raw), inner_width)] or [""]
            for chunk in chunks:
                padding = " " * max(0, inner_width - len(chunk))
                print(f"  {self.paint('2', vt)} {self.paint('97', chunk)}{padding} {self.paint('2', vt)}")
        print(f"  {self.paint('2', bl + hz * (inner_width + 2) + br)}")

    @staticmethod
    def _duration(phase: "PhaseResult | None") -> str:
        if phase is None:
            return "—"
        ms = phase.elapsed_ns / 1_000_000.0
        if ms < 1.0:
            return f"{ms * 1000:.0f}µs"
        if ms < 1000.0:
            return f"{ms:.0f}ms"
        return f"{ms / 1000.0:.2f}s"

    def case_result(self, result: "CaseResult") -> None:
        if result.ok:
            mark = self.paint("1;32", self.glyph("✓", "OK"))
            state = self.paint("1;32", "PASS")
        else:
            mark = self.paint("1;31", self.glyph("✗", "X"))
            state = self.paint("1;31", "FAIL")
        parts = [
            f"check {self._duration(result.check)}",
            f"compile {self._duration(result.compile)}",
            f"run {self._duration(result.run)}",
        ]
        if result.ok:
            oracle = result.case.expected_stdout.rstrip("\n")
            parts.append(f"oracle {oracle!r}")
            if result.case.qtt_definition:
                parts.append(self.paint("1;36", "QTT VERIFIED"))
        else:
            parts.append(self.paint("1;31", f"phase {result.phase}"))
        separator = f" {self.paint('2', self.glyph('·', ':'))} "
        print(f"  {mark} {state}  {separator.join(parts)}")
        if not result.ok:
            print(f"    {self.paint('1;31', result.message)}")
        print()

    def failure_panel(self, result: "CaseResult", shrunk: "CaseResult | None") -> None:
        mark = self.paint("1;31", self.glyph("◆", "!"))
        title = self.paint("1;31", "Failure")
        lead = f"{mark} {title} "
        print(lead + self.paint("2;31", self.rule(max(3, self.width() - self.visible_width(lead)))))
        print(f"  {self.paint('2', 'phase'.ljust(8))}  {self.paint('2', self.glyph('·', ':'))}  {result.phase}")
        print(f"  {self.paint('2', 'message'.ljust(8))}  {self.paint('2', self.glyph('·', ':'))}  {result.message}")
        if result.replay:
            print(f"  {self.paint('2', 'replay'.ljust(8))}  {self.paint('2', self.glyph('·', ':'))}  {result.replay.relative_to(ROOT)}")
        if shrunk is not None and shrunk.replay:
            print(f"  {self.paint('2', 'shrink'.ljust(8))}  {self.paint('2', self.glyph('·', ':'))}  depth {shrunk.case.depth}  {self.glyph('→', '->')}  {shrunk.replay.relative_to(ROOT)}")
        phase = result.run or result.compile or result.check
        if phase and phase.output.strip():
            print(f"  {self.paint('2', 'diagnostic'.ljust(8))}  {self.paint('2', self.glyph('·', ':'))}")
            diagnostic = phase.output.rstrip().splitlines()[-12:]
            for line in diagnostic:
                print(f"    {self.paint('31', line)}")
        print()

    def summary(self, counts: Mapping[str, Sequence[int]], failures: int, elapsed: float) -> None:
        bullet = self.paint("1;35", self.glyph("◆", "*"))
        title = self.paint("1;35", "Results")
        lead = f"{bullet} {title} "
        print(lead + self.paint("2;35", self.rule(max(3, self.width() - self.visible_width(lead)))))
        print(f"  {self.paint('2', 'profile'.ljust(14))} {self.paint('2', 'passed'.rjust(9))}  {self.paint('2', 'rate'.rjust(6))}")
        total_cases = 0
        total_passed = 0
        for profile, values in counts.items():
            total, passed = int(values[0]), int(values[1])
            total_cases += total
            total_passed += passed
            rate = 100.0 * passed / total if total else 0.0
            status = self.paint("1;32" if passed == total else "1;31", f"{passed}/{total}")
            status_field = status if self.color else status.rjust(9)
            print(f"  {profile.ljust(14)} {status_field:>9}  {rate:5.1f}%")
        throughput = total_cases / elapsed if elapsed > 0 else 0.0
        print()
        if failures:
            mark = self.paint("1;31", self.glyph("✗", "X"))
            verdict = self.paint("1;31", f"{failures} failure{'s' if failures != 1 else ''}")
        else:
            mark = self.paint("1;32", self.glyph("✓", "OK"))
            verdict = self.paint("1;32", f"{total_passed}/{total_cases} preserved")
        print(f"{mark} {verdict}  {self.paint('2', self.glyph('·', ':'))}  {elapsed:.2f}s  {self.paint('2', self.glyph('·', ':'))}  {throughput:.1f} programs/s")


def _seed_for(base_seed: int, ordinal: int, profile: str) -> int:
    """Stable 64-bit seed mixing without relying on randomized Python hash()."""
    value = (base_seed & ((1 << 64) - 1)) ^ 0x9E3779B97F4A7C15
    for byte in profile.encode("utf-8"):
        value ^= byte
        value = (value * 0x100000001B3) & ((1 << 64) - 1)
    value ^= (ordinal + 1) * 0xD6E8FEB86659FD93
    value &= (1 << 64) - 1
    value ^= value >> 32
    value = (value * 0xD6E8FEB86659FD93) & ((1 << 64) - 1)
    value ^= value >> 32
    return value


def _small_int(rng: random.Random) -> int:
    return rng.choice([-13, -7, -3, -1, 0, 1, 2, 3, 5, 8, 13, rng.randint(-20, 20)])


def _split_binary_fuel(rng: random.Random, fuel: int) -> tuple[int, int]:
    """Spend one constructor and distribute the remaining synthesis fuel."""
    remaining = max(0, fuel - 1)
    left = rng.randint(0, remaining)
    return left, remaining - left


def _fresh_name(counter: list[int], prefix: str = "v") -> str:
    index = counter[0]
    counter[0] += 1
    return f"{prefix}{index}"


def _matching_bindings(env: Sequence[Binding], typ: str) -> list[Binding]:
    return [binding for binding in env if binding.typ == typ]


def synth_qtt_expr(
    rng: random.Random,
    typ: str,
    depth: int,
    env: Sequence[Binding] = (),
    counter: list[int] | None = None,
) -> TypedExpr:
    """Synthesize a term in the QTT common fragment with a known value.

    The grammar intentionally avoids arithmetic and opaque builtin calls: those
    currently make the ownership ANF checker report UNSUPPORTED.  It also keeps
    synthesized QTT binders in the integer fragment because nested heterogeneous
    lambda applications are not yet a stable source surface.  `with`, `begin`,
    variables, literals, and fully-applied integer lambdas are independently
    checked by the production QTT pipeline.
    """
    if typ != "Int":
        raise ValueError(f"QTT synthesis currently supports Int only, got {typ}")
    if counter is None:
        counter = [0]
    matches = _matching_bindings(env, typ)
    base_choices = ["literal"] + (["var"] if matches else [])
    if depth <= 0:
        choice = rng.choice(base_choices)
    else:
        choices = base_choices + ["begin", "with", "apply"]
        # Bias toward binders/applications so usage and closure evidence vary.
        choice = rng.choices(choices, weights=[2 if c in base_choices else 4 for c in choices], k=1)[0]

    if choice == "literal":
        value = _small_int(rng)
        return TypedExpr("Int", str(value), value)

    if choice == "var":
        binding = rng.choice(matches)
        return TypedExpr(typ, binding.name, binding.value)

    if choice == "begin":
        side_fuel, result_fuel = _split_binary_fuel(rng, depth)
        side = synth_qtt_expr(rng, "Int", side_fuel, env, counter)
        result = synth_qtt_expr(rng, typ, result_fuel, env, counter)
        return TypedExpr(typ, f"(begin {side.src} {result.src})", result.value, side.size + result.size + 1)

    bind_type = "Int"
    name = _fresh_name(counter, "q")
    bound_fuel, body_fuel = _split_binary_fuel(rng, depth)
    bound = synth_qtt_expr(rng, bind_type, bound_fuel, env, counter)
    extended = tuple(env) + (Binding(name, bind_type, bound.value),)
    body = synth_qtt_expr(rng, typ, body_fuel, extended, counter)

    if choice == "with":
        return TypedExpr(
            typ,
            f"(with [{name} {bound.src}] {body.src})",
            body.value,
            bound.size + body.size + 1,
        )

    return TypedExpr(
        typ,
        f"((lambda ([{name} : {bind_type}] -> {typ}) {body.src}) {bound.src})",
        body.value,
        bound.size + body.size + 1,
    )


def synth_judgment_expr(
    rng: random.Random,
    typ: str,
    depth: int,
    context: Mapping[str, str],
) -> TypedExpr:
    """Generate an expression with a construction-time typing derivation.

    This deliberately mirrors only ordinary typing rules (variables, literals,
    arithmetic, comparisons, equality and beta-redexes).  Conditional forms are
    intentionally excluded because explicit-context judgments do not currently
    treat the special `if` head as a closed language binding.  It does not duplicate the
    dependent checker or QTT usage semantics; the compiler remains responsible
    for those judgments.
    """
    matching = [name for name, item_type in context.items() if item_type == typ]
    if depth <= 0:
        if matching and rng.random() < 0.55:
            return TypedExpr(typ, rng.choice(matching))
        if typ == "Int":
            return TypedExpr("Int", str(_small_int(rng)))
        return TypedExpr("Bool", rng.choice(("True", "False")))

    if typ == "Int":
        choice = rng.choice(("base", "add", "sub", "mul", "beta"))
        if choice == "base":
            return synth_judgment_expr(rng, typ, 0, context)
        if choice == "beta":
            arg = synth_judgment_expr(rng, "Int", depth - 1, context)
            return TypedExpr("Int", f"((lambda ([z : Int] -> Int) z) {arg.src})", size=arg.size + 2)
        left_fuel, right_fuel = _split_binary_fuel(rng, depth)
        left = synth_judgment_expr(rng, "Int", left_fuel, context)
        right = synth_judgment_expr(rng, "Int", right_fuel, context)
        op = {"add": "+", "sub": "-", "mul": "*"}[choice]
        return TypedExpr("Int", f"({op} {left.src} {right.src})", size=left.size + right.size + 1)

    choice = rng.choice(("base", "compare", "equal"))
    if choice == "base":
        return synth_judgment_expr(rng, "Bool", 0, context)
    left_fuel, right_fuel = _split_binary_fuel(rng, depth)
    left = synth_judgment_expr(rng, "Int", left_fuel, context)
    right = synth_judgment_expr(rng, "Int", right_fuel, context)
    op = rng.choice(("<", "<=", ">", ">=")) if choice == "compare" else "="
    return TypedExpr("Bool", f"({op} {left.src} {right.src})", size=left.size + right.size + 1)


def _module_name(profile: str, seed: int, ordinal: int) -> str:
    return f"Synth{profile.title().replace('-', '')}{seed & 0xFFFF:04x}{ordinal}"


def _context_source(context: Mapping[str, str]) -> str:
    if not context:
        return "{}"
    return "{" + ", ".join(f"{name}: {typ}" for name, typ in context.items()) + "}"


def generate_case(base_seed: int, ordinal: int, profile: str, depth: int) -> SynthCase:
    case_seed = _seed_for(base_seed, ordinal, profile)
    rng = random.Random(case_seed)
    module = _module_name(profile, case_seed, ordinal)

    if profile == "judgment":
        names = ("x", "y", "z")[: rng.randint(1, 3)]
        context = {name: rng.choice(("Int", "Bool")) for name in names}
        target = rng.choice(("Int", "Bool"))
        expr = synth_judgment_expr(rng, target, depth, context)
        sentinel = _small_int(rng)
        source = (
            f"(module {module})\n"
            f"proof = {_context_source(context)} ⊢ {expr.src} : {target}\n"
            f"(show {sentinel})\n"
        )
        return SynthCase(case_seed, ordinal, profile, depth, source, f"{sentinel}\n", f"Γ ⊢ e : {target}; nodes={expr.size}")

    if profile == "conversion":
        context_count = rng.randint(0, 2)
        context = {name: "Int" for name in ("x", "y")[:context_count]}
        term = synth_judgment_expr(rng, "Int", depth, context)
        # Beta creates a syntactically different term whose NbE normal form is
        # exactly `term`, so this probes the ITT conversion checker rather than
        # relying on arithmetic identities.
        lhs = f"((lambda ([q : Int] -> Int) q) {term.src})"
        sentinel = _small_int(rng)
        source = (
            f"(module {module})\n"
            f"proof = {_context_source(context)} ⊢ {lhs} ≡ {term.src} : Int\n"
            f"(show {sentinel})\n"
        )
        return SynthCase(case_seed, ordinal, profile, depth, source, f"{sentinel}\n", f"NbE β-conversion; nodes={term.size}")

    if profile == "refinement":
        threshold = rng.randint(-8, 8)
        relation = rng.choice((">", ">=", "<", "<="))
        if relation == ">":
            value = threshold + rng.randint(1, 7)
        elif relation == ">=":
            value = threshold + rng.randint(0, 7)
        elif relation == "<":
            value = threshold - rng.randint(1, 7)
        else:
            value = threshold - rng.randint(0, 7)
        type_name = f"SynthRef{case_seed & 0xFFFF:04x}{ordinal}"
        source = (
            f"(module {module})\n"
            f"(type {type_name} {{ x ∈ Int | ({relation} x {threshold}) }})\n"
            f"(define [good :: {type_name}] {value})\n"
            f"(define (synth-run [x : {type_name}] -> Int) x)\n"
            f"(show (synth-run good))\n"
        )
        return SynthCase(case_seed, ordinal, profile, depth, source, f"{value}\n", f"dependent refinement {relation} {threshold}")

    if profile == "qtt":
        expr = synth_qtt_expr(rng, "Int", depth)
        assert isinstance(expr.value, int)
        # The current production QTT certificate path requires at least one
        # local quantitative binder before ownership ANF is reached.  Keep that
        # compiler boundary explicit instead of treating closed constants as a
        # failed proof: the root binder is consumed once, then the synthesized
        # term determines the observable result.
        qtt_body = f"(with [root 0] (begin root {expr.src}))"
        source = (
            f"(module {module})\n"
            f"(define synth-run\n"
            f"  (lambda (-> Int)\n"
            f"    {qtt_body}))\n"
            f"(show (synth-run))\n"
        )
        return SynthCase(
            case_seed,
            ordinal,
            profile,
            depth,
            source,
            f"{expr.value}\n",
            f"QTT common-fragment synthesis; nodes={expr.size + 2}",
            qtt_definition="synth-run",
        )

    raise ValueError(f"unknown synthesis profile: {profile}")


def _run(cmd: Sequence[str], *, cwd: Path, timeout: int, env: Mapping[str, str]) -> PhaseResult:
    started = time.perf_counter_ns()
    try:
        proc = subprocess.run(
            list(cmd),
            cwd=cwd,
            env=dict(env),
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
            timeout=timeout,
        )
        return PhaseResult(proc.returncode, proc.stdout, time.perf_counter_ns() - started)
    except subprocess.TimeoutExpired as exc:
        output = exc.stdout if isinstance(exc.stdout, str) else ""
        return PhaseResult(-1, output, time.perf_counter_ns() - started, timed_out=True)


def _qtt_verified(output: str, definition: str) -> bool:
    marker = f"definition {definition}"
    start = output.find(marker)
    if start < 0:
        return False
    # Definition proof blocks terminate at the next top-level definition or
    # module verdict.  Search locally so another verified definition cannot
    # accidentally certify the generated one.
    tail = output[start:]
    boundaries = [pos for token in ("\n├─ definition ", "\n└─ module verdict:") if (pos := tail.find(token, 1)) >= 0]
    block = tail[: min(boundaries)] if boundaries else tail
    return "typed Core: valid" in block and "ownership ANF: valid" in block and "verdict: VERIFIED" in block


def _save_replay(case: SynthCase, result: CaseResult) -> Path:
    LAST_ROOT.mkdir(parents=True, exist_ok=True)
    dest = LAST_ROOT / case.identity
    if dest.exists():
        shutil.rmtree(dest)
    dest.mkdir(parents=True)
    (dest / "source.mon").write_text(case.source, encoding="utf-8")
    (dest / "expected.stdout").write_text(case.expected_stdout, encoding="utf-8")
    (dest / "metadata.txt").write_text(
        "\n".join(
            (
                f"seed={case.seed}",
                f"ordinal={case.ordinal}",
                f"profile={case.profile}",
                f"depth={case.depth}",
                f"description={case.description}",
                f"phase={result.phase}",
                f"message={result.message}",
            )
        )
        + "\n",
        encoding="utf-8",
    )
    for name, phase in (("check.log", result.check), ("compile.log", result.compile), ("run.log", result.run)):
        if phase is not None:
            (dest / name).write_text(phase.output, encoding="utf-8")
    return dest


def run_case(case: SynthCase, *, keep: bool = False) -> CaseResult:
    env = os.environ.copy()
    with tempfile.TemporaryDirectory(prefix=f"monad-synth-{case.profile}-") as tmp_name:
        tmp = Path(tmp_name)
        env["HOME"] = str(tmp)
        src = tmp / "case.mon"
        exe = tmp / "case"
        src.write_text(case.source, encoding="utf-8")

        check = _run([str(MONAD), "check", str(src)], cwd=ROOT, timeout=CHECK_TIMEOUT_S, env=env)
        if check.returncode != 0:
            result = CaseResult(case, False, "check", "synthesized well-typed program was rejected", check=check)
            replay = _save_replay(case, result)
            return dataclasses.replace(result, replay=replay)

        compile_cmd = [str(MONAD), str(src), "-o", str(exe)]
        if case.qtt_definition:
            compile_cmd.append("--trace=qtt-proof")
        compile_result = _run(compile_cmd, cwd=ROOT, timeout=COMPILE_TIMEOUT_S, env=env)
        if compile_result.returncode != 0:
            result = CaseResult(case, False, "compile", "checked program failed during compilation", check, compile_result)
            replay = _save_replay(case, result)
            return dataclasses.replace(result, replay=replay)

        if case.qtt_definition and not _qtt_verified(compile_result.output, case.qtt_definition):
            result = CaseResult(
                case,
                False,
                "qtt-proof",
                f"{case.qtt_definition} was not independently QTT VERIFIED",
                check,
                compile_result,
            )
            replay = _save_replay(case, result)
            return dataclasses.replace(result, replay=replay)

        run_result = _run([str(exe)], cwd=ROOT, timeout=RUN_TIMEOUT_S, env=env)
        if run_result.returncode != 0:
            result = CaseResult(case, False, "run", f"generated executable exited {run_result.returncode}", check, compile_result, run_result)
            replay = _save_replay(case, result)
            return dataclasses.replace(result, replay=replay)
        if run_result.output != case.expected_stdout:
            result = CaseResult(
                case,
                False,
                "oracle",
                f"runtime mismatch: expected {case.expected_stdout!r}, got {run_result.output!r}",
                check,
                compile_result,
                run_result,
            )
            replay = _save_replay(case, result)
            return dataclasses.replace(result, replay=replay)

        result = CaseResult(case, True, "ok", "ok", check, compile_result, run_result)
        if keep:
            replay = _save_replay(case, result)
            result = dataclasses.replace(result, replay=replay)
        return result


def shrink_failure(failure: CaseResult, *, base_seed: int, max_steps: int) -> CaseResult | None:
    """Find a lower-depth, type-correct reproducer for the same failure phase.

    Every candidate is regenerated through the same type-directed constructor,
    so minimization never degrades into untyped textual garbage.  Requiring the
    same failing phase avoids replacing (for example) a runtime miscompile with
    an unrelated checker rejection encountered at a smaller depth.
    """
    case = failure.case
    steps = 0
    for depth in range(case.depth):
        if steps >= max_steps:
            break
        candidate = generate_case(base_seed, case.ordinal, case.profile, depth)
        outcome = run_case(candidate)
        steps += 1
        if not outcome.ok and outcome.phase == failure.phase:
            return outcome
    return None


def _parse_args(argv: Sequence[str] | None = None) -> Cli:
    parser = argparse.ArgumentParser(description="Monad type-directed synthesis fuzzer")
    parser.add_argument("--seed", type=int, default=1, help="base deterministic seed")
    parser.add_argument("--cases", type=int, default=24, help="number of synthesized programs")
    parser.add_argument("--depth", type=int, default=4, help="maximum synthesis depth/fuel")
    parser.add_argument("--profiles", default=",".join(DEFAULT_PROFILES), help="comma-separated profiles: judgment,conversion,refinement,qtt")
    parser.add_argument("--source", choices=("all", "failures", "none"), default="all", help="generated-source display policy (default: all)")
    parser.add_argument("--no-source", action="store_const", const="none", dest="source", help="alias for --source none")
    parser.add_argument("--keep", action="store_true", help="save passing reproducers too")
    parser.add_argument("--fail-fast", action="store_true", help="stop after the first failure")
    parser.add_argument("--no-shrink", action="store_true", help="do not try smaller type-correct generations after failure")
    parser.add_argument("--max-shrink-steps", type=int, default=8)
    parser.add_argument("-v", "--verbose", action="store_true", help="show extra failure/reproducer details")
    ns = parser.parse_args(argv)
    if ns.cases < 1:
        parser.error("--cases must be positive")
    if ns.depth < 0:
        parser.error("--depth must be non-negative")
    profiles = tuple(item.strip() for item in ns.profiles.split(",") if item.strip())
    unknown = set(profiles) - VALID_PROFILES
    if unknown:
        parser.error("unknown profile(s): " + ", ".join(sorted(unknown)))
    if not profiles:
        parser.error("at least one synthesis profile is required")
    return Cli(
        ns.seed, ns.cases, ns.depth, profiles, ns.keep, ns.fail_fast,
        not ns.no_shrink, max(0, ns.max_shrink_steps), ns.verbose, ns.source,
    )


def main(argv: Sequence[str] | None = None) -> int:
    cli = _parse_args(argv)
    ui = SynthRenderer.from_environment()
    if not MONAD.exists():
        raise SystemExit(f"compiler not found at {MONAD}; run ./make all first")

    if LAST_ROOT.exists():
        shutil.rmtree(LAST_ROOT)
    STATE_ROOT.mkdir(parents=True, exist_ok=True)

    ui.campaign(cli)
    failures: list[CaseResult] = []
    counts = {profile: [0, 0] for profile in cli.profiles}  # total, passed
    started = time.perf_counter()

    for ordinal in range(cli.cases):
        profile = cli.profiles[ordinal % len(cli.profiles)]
        case = generate_case(cli.seed, ordinal, profile, cli.depth)
        ui.case_header(case, ordinal + 1, cli.cases)
        if cli.source_mode == "all":
            ui.code_block(case.source)
        outcome = run_case(case, keep=cli.keep)
        counts[profile][0] += 1
        if outcome.ok:
            counts[profile][1] += 1
            ui.case_result(outcome)
            continue

        failures.append(outcome)
        if cli.source_mode == "failures":
            ui.code_block(case.source)
        ui.case_result(outcome)
        shrunk: CaseResult | None = None
        if cli.shrink and cli.max_shrink_steps:
            shrunk = shrink_failure(outcome, base_seed=cli.seed, max_steps=cli.max_shrink_steps)
        ui.failure_panel(outcome, shrunk)
        if cli.fail_fast:
            break

    elapsed = time.perf_counter() - started
    ui.summary(counts, len(failures), elapsed)
    if failures:
        first = failures[0]
        print()
        print(
            f"  {ui.paint('2', ui.glyph('↳', '->'))} "
            f"replay: {ui.paint('1;36', './make fuzz-synthesis')} "
            f"--seed {cli.seed} --cases {first.case.ordinal + 1} --depth {cli.depth} "
            f"--profiles {','.join(cli.profiles)} --fail-fast"
        )
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
