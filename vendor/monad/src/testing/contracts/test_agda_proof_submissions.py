"""Check submitted Agda proof models and execute the scoped-syntax canaries.

These prove formal model properties under Agda, not native Monad code.
"""
from __future__ import annotations

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[3]
PROOF_SOURCES = (
    "Cycle64/ScopedCore.agda",
    "Cycle57/SubstitutionNaturality.agda",
    "Cycle62/ScopedRenamingShape.agda",
    "Cycle82/ClosedIota.agda",
    "Cycle83/UniverseConversion.agda",
    "Cycle85/PiSigmaIdentityJ.agda",
    "Cycle86/ConvertiblePiBinder.agda",
    "Cycle87/PiEta.agda",
    "Cycle88/JEndpointComputation.agda",
    "Cycle89/JAnchorComputation.agda",
    "Cycle90/JReflexivityEndpoint.agda",
    "Cycle91/JCarrierAlias.agda",
    "Cycle92/JProofAlias.agda",
    "Cycle116/LiftedVariableActions.agda",
    "Cycle119/ScopedLevelAction.agda",
    "Cycle120/SignatureExtension.agda",
    "Cycle121/PositiveDescriptions.agda",
    "Cycle122/FiniteRecursor.agda",
    "Cycle123/StructuralDescent.agda",
    "Cycle124/IndexedFormation.agda",
    "Cycle125/DependentInstances.agda",
    "Cycle72/GeneratedSyntax.agda",
)
PROOF_ENTRYPOINTS = (
    "Cycle64/ScopedCore.agda",
    "Cycle62/ScopedRenamingShape.agda",
    "Cycle82/ClosedIota.agda",
    "Cycle83/UniverseConversion.agda",
    "Cycle85/PiSigmaIdentityJ.agda",
    "Cycle86/ConvertiblePiBinder.agda",
    "Cycle87/PiEta.agda",
    "Cycle88/JEndpointComputation.agda",
    "Cycle89/JAnchorComputation.agda",
    "Cycle90/JReflexivityEndpoint.agda",
    "Cycle91/JCarrierAlias.agda",
    "Cycle92/JProofAlias.agda",
    "Cycle116/LiftedVariableActions.agda",
    "Cycle119/ScopedLevelAction.agda",
    "Cycle120/SignatureExtension.agda",
    "Cycle121/PositiveDescriptions.agda",
    "Cycle122/FiniteRecursor.agda",
    "Cycle123/StructuralDescent.agda",
    "Cycle124/IndexedFormation.agda",
    "Cycle125/DependentInstances.agda",
    "Cycle72/GeneratedSyntax.agda",
)


class AgdaProofSubmissionTests(unittest.TestCase):
    def test_generated_syntax_canaries_execute(self):
        agda = shutil.which("agda")
        node = shutil.which("node")
        if not agda:
            self.skipTest("Agda is unavailable; scoped syntax is unchecked")
        if not node:
            self.skipTest("Node.js is unavailable; scoped syntax cannot execute")

        data_result = subprocess.run(
            [agda, "--print-agda-dir"],
            check=True,
            capture_output=True,
            text=True,
            timeout=30,
        )
        primitive_library = Path(data_result.stdout.strip()) / "lib" / "prim"
        if not primitive_library.is_dir():
            self.skipTest("Agda primitive sources are unavailable")

        with tempfile.TemporaryDirectory(prefix="monadc-agda-scoped-core-") as name:
            temporary = Path(name)
            proof_root = temporary / "proofs"
            source = ROOT / "core" / "proofs" / "Cycle64" / "ScopedCore.agda"
            destination = proof_root / "Cycle64" / "ScopedCore.agda"
            destination.parent.mkdir(parents=True)
            shutil.copy2(source, destination)
            generated_source = (
                ROOT / "core" / "proofs" / "Cycle72" / "GeneratedSyntax.agda"
            )
            generated_destination = (
                proof_root / "Cycle72" / "GeneratedSyntax.agda"
            )
            generated_destination.parent.mkdir(parents=True)
            shutil.copy2(generated_source, generated_destination)
            js_root = temporary / "js"
            for entrypoint in (destination, generated_destination):
                compile_result = subprocess.run(
                    [
                        agda,
                        "--no-libraries",
                        "--without-K",
                        "--js",
                        f"--compile-dir={js_root}",
                        "-i",
                        str(primitive_library),
                        "-i",
                        str(proof_root),
                        str(entrypoint),
                    ],
                    cwd=temporary,
                    capture_output=True,
                    text=True,
                    timeout=180,
                    check=False,
                )
                self.assertEqual(
                    compile_result.returncode,
                    0,
                    f"{entrypoint}\n{compile_result.stdout}{compile_result.stderr}",
                )

            environment = os.environ.copy()
            environment["NODE_PATH"] = str(js_root)
            run_result = subprocess.run(
                [
                    node,
                    "-e",
                    (
                        "const syntax = require('jAgda.Cycle64.ScopedCore.js'); "
                        "const generated = require('jAgda.Cycle72.GeneratedSyntax.js'); "
                        "if (syntax['runtime-checks'] !== true || "
                        "generated['example-runtime-checks'] !== true) { "
                        "throw new Error('generated syntax canaries failed'); } "
                        "console.log('generated syntax canaries passed');"
                    ),
                ],
                cwd=temporary,
                env=environment,
                capture_output=True,
                text=True,
                timeout=30,
                check=False,
            )
            self.assertEqual(
                run_result.returncode,
                0,
                f"{run_result.stdout}{run_result.stderr}",
            )
            self.assertEqual(run_result.stdout.strip(), "generated syntax canaries passed")

    def test_submitted_proofs_typecheck(self):
        agda = shutil.which("agda")
        if not agda:
            self.skipTest("Agda is unavailable; the proof submission is unchecked")

        data_result = subprocess.run(
            [agda, "--print-agda-dir"],
            check=True,
            capture_output=True,
            text=True,
            timeout=30,
        )
        primitive_library = Path(data_result.stdout.strip()) / "lib" / "prim"
        if not primitive_library.is_dir():
            self.skipTest("Agda primitive sources are unavailable")

        with tempfile.TemporaryDirectory(prefix="monadc-agda-proof-") as name:
            temporary = Path(name)
            proof_root = temporary / "proofs"
            for relative in PROOF_SOURCES:
                source = ROOT / "core" / "proofs" / relative
                self.assertTrue(source.is_file(), f"missing proof source: {source}")
                destination = proof_root / relative
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(source, destination)

            data_root = temporary / "agda-data"
            temporary_primitive_library = data_root / "lib" / "prim"
            temporary_primitive_library.parent.mkdir(parents=True)
            shutil.copytree(
                primitive_library,
                temporary_primitive_library,
                ignore=shutil.ignore_patterns("_build"),
            )

            environment = os.environ.copy()
            environment["Agda_datadir"] = str(data_root)
            for relative in PROOF_ENTRYPOINTS:
                result = subprocess.run(
                    [
                        agda,
                        "--no-libraries",
                        "--safe",
                        "--without-K",
                        "-i",
                        str(temporary_primitive_library),
                        "-i",
                        str(proof_root),
                        str(proof_root / relative),
                    ],
                    cwd=temporary,
                    env=environment,
                    capture_output=True,
                    text=True,
                    timeout=180,
                    check=False,
                )
                self.assertEqual(
                    result.returncode, 0, f"{relative}\n{result.stdout}{result.stderr}"
                )


if __name__ == "__main__":
    unittest.main()
