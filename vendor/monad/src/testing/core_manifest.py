"""Execution roles for Monad sources shipped under core/."""

from __future__ import annotations

from pathlib import Path


NATIVE_MODULES = frozenset(
    {
        "Configuration.mon",
        "Control/Concurrent.mon",
        "Effect.mon",
        "Data/Json.mon",
        "Graphics.mon",
        "Graphics/Vulkan.mon",
        "IO.mon",
        "IO/Console.mon",
        "IO/Directory.mon",
        "IO/File.mon",
        "IO/Pipe.mon",
        "IO/Readline.mon",
        "Logic/CartesianSearch.mon",
        "Logic/Derivation.mon",
        "Logic/Derivation/Admissibility.mon",
        "Logic/Derivation/Indexed.mon",
        "Logic/Derivation/Judgment.mon",
        "Logic/Derivation/Notation.mon",
        "Logic/Derivation/Refinement.mon",
        "Logic/Derivation/Schema.mon",
        "Logic/Derivation/Substitution.mon",
        "Logic/Derivation/SymbolicSearch.mon",
        "Logic/FirstOrder/Modal.mon",
        "Mat.mon",
        "Math.mon",
        "Math/Angle.mon",
        "Network/Socket.mon",
        "Syntax/Agda.mon",
        "Syntax/Reader.mon",
        "System/Posix/Term.mon",
        "System/Posix/FileDescriptor.mon",
        "System/Posix/Network.mon",
        "System/Posix/Process.mon",
        "System/Terminal/ANSI.mon",
        "Text/Format.mon",
        "Text/Parser.mon",
        "Text/Parser/Stream.mon",
        "Text/Unicode.mon",
        "Web/HTML.mon",
        "Web/HTTP.mon",
        "Web/Server.mon",
        "prelude/Audio/Render.mon",
        "prelude/Audio/Synth.mon",
        "prelude/Control/Incremental.mon",
        "prelude/Control/Lazy.mon",
        "prelude/Control/Strict.mon",
        "prelude/Data/Bifoldable.mon",
        "prelude/Data/Bool.mon",
        "prelude/Data/Char.mon",
        "prelude/Data/Either.mon",
        "prelude/Data/Embedding.mon",
        "prelude/Data/Enum.mon",
        "prelude/Data/Eq.mon",
        "prelude/Data/Fin.mon",
        "prelude/Data/Float.mon",
        "prelude/Data/Foldable.mon",
        "prelude/Data/Int.mon",
        "prelude/Data/Injection.mon",
        "prelude/Data/List.mon",
        "prelude/Data/Log.mon",
        "prelude/Data/Map.mon",
        "prelude/Data/Maybe.mon",
        "prelude/Data/Nat.mon",
        "prelude/Data/NonEmpty.mon",
        "prelude/Data/Ord.mon",
        "prelude/Data/Queue.mon",
        "prelude/Data/Relation.mon",
        "prelude/Data/Semigroup.mon",
        "prelude/Data/Sequence/Consumer.mon",
        "prelude/Data/Sequence/Spine.mon",
        "prelude/Data/Sequence/Transform.mon",
        "prelude/Data/Sequence/Unfold.mon",
        "prelude/Data/Set.mon",
        "prelude/Data/String.mon",
        "prelude/Data/Tuple.mon",
        "prelude/Data/Tree/Binary.mon",
        "prelude/Data/Validation.mon",
        "prelude/Data/Vec.mon",
        "prelude/Function.mon",
        "prelude/Graphics/Spirv.mon",
        "prelude/Numeric.mon",
        "prelude/Sequence.mon",
        "prelude/Test/BindingSyntax.mon",
        "prelude/Test/QuickCheck.mon",
        "prelude/Text/LineEditor.mon",
        "prelude/Text/Read.mon",
        "prelude/Text/Show.mon",
        "tests/concrete_plan_search_demo.mon",
    }
)

# Historical source roles describe provenance, not execution eligibility.
# Every positive source is compiled by the Core runner, including research
# modules and fixtures. New files still require an explicit inventory role.
SOURCE_ONLY_FILES = frozenset(
    {
        "Primitive.mon",
        "Control/Arrow.mon",
        "prelude/Algebra/FiniteField.mon",
        "prelude/Algebra/OrderedField.mon",
        "prelude/Algebra/Scalar.mon",
        "prelude/Control/Applicative.mon",
        "prelude/Control/Apply.mon",
        "prelude/Control/Category.mon",
        "prelude/Control/Evaluation.mon",
        "prelude/Control/Monad.mon",
        "prelude/Data/DecidableSetoid.mon",
        "prelude/Data/Distributive.mon",
        "prelude/Data/FiniteMap.mon",
        "prelude/Data/Functor.mon",
        "prelude/Data/Profunctor.mon",
        "prelude/Data/Traversable.mon",
        "prelude/Data/Sequence/Producer.mon",
        "prelude/Subr.mon",
        "Tui.mon",
    }
)

SOURCE_ONLY_ROOTS = (
    Path("Builtin"),
    # Still compiled by discovery; these experimental compiler modules do not
    # yet have a complete import graph for the native-source audit.
    Path("Compiler"),
    Path("Syntax/Agda"),
    Path("Logic/Derivation"),
    Path("tests"),
)

# Rejection contracts must fail for their intended semantic reason in the
# fixture itself. A parse error, missing import, or unrelated dependency's
# type error is not evidence that the requested rejection works.
EXPECTED_REJECTIONS = {
    "tests/derivation_cycle14_reject_axiom.mon":
        r"(?i)(admissib|unsupported inference rule)",
    "tests/derivation_cycle18_reject_postulate.mon":
        r"error\[MON-(?:00092|00495)\]",
    "tests/derivation_cycle19_reject_shape.mon":
        r"error\[MON-(?:00092|00495)\]",
    "tests/derivation_cycle20_reject_scope.mon":
        r"error\[MON-(?:00092|00495)\]",
    "tests/fixtures/Cycle73-Rejected-Inductives.mon":
        r"error\[MON-00044\]",
}


def classify_core_source(relative_path: Path) -> str | None:
    relative_path = Path(relative_path)
    normalized = relative_path.as_posix()
    if normalized in NATIVE_MODULES:
        return "native"
    if relative_path.parts and relative_path.parts[0] == "tests":
        if normalized in EXPECTED_REJECTIONS:
            return "expected-negative"
        return "fixture"
    if normalized in SOURCE_ONLY_FILES:
        return "non-native"
    if any(relative_path == root or root in relative_path.parents
           for root in SOURCE_ONLY_ROOTS):
        return "non-native"
    return None
