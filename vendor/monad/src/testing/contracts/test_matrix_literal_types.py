"""Matrix literals preserve reader grouping and infer each literal slot."""

import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]
MONAD = ROOT / "build/bin/monad"


class MatrixLiteralTypeTests(unittest.TestCase):
    def test_method_signature_preserves_numeric_shape_extent(self):
        source = """\
module ShapeSignatureProbe [triple]
type ShapeSignatureProbe :: {}

method triple :: Float -> 3[Float]
  value -> [value value value]

tests
  assert-eq (triple 2.5) [2.5 2.5 2.5] "fixed-shape method return"
"""
        with tempfile.TemporaryDirectory(prefix="monadc-shape-signature-") as name:
            directory = Path(name)
            home = directory / "home"
            home.mkdir()
            path = directory / "ShapeSignatureProbe.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(ROOT / "core")
            result = subprocess.run(
                [str(MONAD), "test", str(path)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("fixed-shape method return", result.stdout)

    def test_hash_vector_literal_indexing(self):
        with tempfile.TemporaryDirectory(prefix="monadc-vector-index-") as name:
            directory = Path(name)
            home = directory / "home"
            home.mkdir()
            empty_core = directory / "core"
            empty_core.mkdir()
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(empty_core)
            for source, expected in (
                ("#[10 20 30]", "[10 20 30]\n"),
                ("(#[10 20 30] 0)", "10\n"),
                ("(#[10 20 30] -1)", "30\n"),
                ("((lambda (i) (#[10 20 30] i)) -1)", "30\n"),
                ("(let ((v #[10 20 30])) (v 0))", "10\n"),
                ("((lambda (v) (v 0)) #[10 20 30])", "10\n"),
                ("(#[10 20 30 40] [1..2])", "[20 30]\n"),
                ("(#[10 20 30 40 50] [0,2..4])", "[10 30 50]\n"),
                ("(#[10 20 30 40 50] [4,2..0])", "[50 30 10]\n"),
                ("(#[10 20 30 40] [..2])", "[10 20 30]\n"),
                ("(#[10 20 30 40] [1..])", "[20 30 40]\n"),
                ("(#[10 20 30 40] [..])", "[10 20 30 40]\n"),
                ("(#[10 20 30 40] [2..1])", "[]\n"),
                ("((lambda (start end) (#[10 20 30 40] [start..end])) 1 2)",
                 "[20 30]\n"),
                ("((lambda (start next end) "
                 "(#[10 20 30 40 50] [start,next..end])) 0 2 4)",
                 "[10 30 50]\n"),
                ("(#[10 20 30 40] [-2..-1])", "[30 40]\n"),
            ):
                result = subprocess.run(
                    [str(MONAD), "eval", source],
                    cwd=ROOT,
                    env=env,
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    check=False,
                )
                self.assertEqual(
                    result.returncode, 0, f"{source}: {result.stdout}{result.stderr}"
                )
                self.assertEqual(result.stdout, expected)

            result = subprocess.run(
                [str(MONAD), "eval", "(#[10 20 30] 3)"],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
        self.assertNotEqual(result.returncode, 0, result.stdout)

        for source in (
            "(#[10 20 30] [0..3])",
            "(#[10 20 30] [1,1..2])",
            ("((lambda (start next end) (#[10 20 30] [start,next..end])) "
             "1 1 2)"),
        ):
            result = subprocess.run(
                [str(MONAD), "eval", source],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertNotEqual(result.returncode, 0, source)

    def test_heterogeneous_matrix_executes_through_jit(self):
        source = '[1 "text"\n0xA 0b10]'
        with tempfile.TemporaryDirectory(prefix="monadc-matrix-jit-") as name:
            directory = Path(name)
            home = directory / "home"
            home.mkdir()
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(ROOT / "core")
            result = subprocess.run(
                [str(MONAD), "eval", source],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout, '((1 "text") (10 2))\n')

    def test_matrix_values_are_callable_with_rank_reducing_indices(self):
        with tempfile.TemporaryDirectory(prefix="monadc-matrix-index-") as name:
            directory = Path(name)
            home = directory / "home"
            home.mkdir()
            empty_core = directory / "core"
            empty_core.mkdir()
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(empty_core)
            for source, expected in (
                ("((lambda (m) m[0,0]) [1 2\n3 4])", "1\n"),
                ("((lambda (m) m[-1,-1]) [1 2\n3 4])", "4\n"),
                ("([1 2\n3 4] 2)", "(3 4)\n"),
                ("([1 2\n3 4] 2 1)", "3\n"),
                ("([1 2\n3 4] -1 -1)", "4\n"),
                ("([1 2\n3 4\n5 6] [2..3])",
                 "((3 4) (5 6))\n"),
                ("([1 2\n3 4\n5 6] [-2..-1])",
                 "((3 4) (5 6))\n"),
                ("([1 2\n3 4\n5 6] [1,3..3])",
                 "((1 2) (5 6))\n"),
                ("([1 2\n3 4\n5 6] [3,1..1])",
                 "((5 6) (1 2))\n"),
                ("([1 2\n3 4\n5 6] [..2])",
                 "((1 2) (3 4))\n"),
                ("([1 2\n3 4\n5 6] [..])",
                 "((1 2) (3 4) (5 6))\n"),
                ("([1 2\n3 4] [1..2] 2 2)", "4\n"),
                ('([1 "text"\n3 4] [1..1] 1 2)', '"text"\n'),
                ("((lambda (m) (m [2..3])) [1 2\n3 4\n5 6])",
                 "((3 4) (5 6))\n"),
                ("(let ((m [1 2\n3 4\n5 6])) (m [2..3]))",
                 "((3 4) (5 6))\n"),
                ("((lambda (a b) ([1 2\n3 4] [a..b])) 2 2)",
                 "((3 4))\n"),
                ("([1 2\n3 4] [2..1])", "()\n"),
                ('([1 "text"\n3 4] 1 2)', '"text"\n'),
                ("((lambda (i) ([1 2\n3 4] i 2)) 2)", "4\n"),
                ("(let ((m [1 2\n3 4])) (m 2 1))", "3\n"),
                ('(let ((m [1 "text"\n3 4])) (m 1 2))', '"text"\n'),
                ("((lambda (m) (m 2 1)) [1 2\n3 4])", "3\n"),
                ("((lambda (m i) (m i 1)) [1 2\n3 4] 2)", "3\n"),
                ('((lambda (m) (m 1 2)) [1 "text"\n3 4])', '"text"\n'),
                ("((lambda (m) ((lambda (n) (n 2 1)) m)) [1 2\n3 4])", "3\n"),
                ("(let ((m [1 2\n3 4])) ((lambda (n) (n 2 1)) m))", "3\n"),
            ):
                result = subprocess.run(
                    [str(MONAD), "eval", source],
                    cwd=ROOT,
                    env=env,
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    check=False,
                )
                self.assertEqual(result.returncode, 0, f"{source}: {result.stdout}{result.stderr}")
                self.assertEqual(result.stdout, expected)

            for source in (
                "((lambda (m) m[2,0]) [1 2\n3 4])",
                "([1 2\n3 4] 0 1)",
                "([1 2\n3 4] 1 1 1)",
                "([1 2\n3 4] [0..1])",
                "([1 2\n3 4] [1,1..2])",
                '((lambda (a) ([1 "text"\n3 4] [a..2])) 1)',
            ):
                result = subprocess.run(
                    [str(MONAD), "eval", source],
                    cwd=ROOT,
                    env=env,
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    check=False,
                )
                self.assertNotEqual(result.returncode, 0, source)

            for source in (
                "((lambda (i) ([1 2\n3 4] i 1)) 3)",
                "((lambda (a) ([1 2\n3 4] [a..2])) 0)",
            ):
                result = subprocess.run(
                    [str(MONAD), "eval", source],
                    cwd=ROOT,
                    env=env,
                    text=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    check=False,
                )
                self.assertNotEqual(result.returncode, 0, source)

    def emit_json(self, source: str) -> subprocess.CompletedProcess[str]:
        with tempfile.TemporaryDirectory(prefix="monadc-matrix-reader-") as name:
            directory = Path(name)
            home = directory / "home"
            home.mkdir()
            path = directory / "Matrix.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(ROOT / "core")
            return subprocess.run(
                [str(MONAD), "--emit-json", str(path)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )

    def test_reader_preserves_rows_groups_and_planes(self):
        source = """\
[1 2  0xA 0b10  0o7 11
3 4  5 6  7 8

9 10  11 12  13 14
15 16  17 18  19 20]
"""
        with tempfile.TemporaryDirectory(prefix="monadc-matrix-reader-") as name:
            directory = Path(name)
            home = directory / "home"
            home.mkdir()
            path = directory / "Matrix.mon"
            path.write_text(source, encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(home)
            env["MONAD_CORE"] = str(ROOT / "core")
            result = subprocess.run(
                [str(MONAD), "--emit-json", str(path)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stdout)
            ast = json.loads(path.with_suffix(".json").read_text(encoding="utf-8"))
            matrix = ast[0]
            self.assertTrue(matrix["is_matrix"])
            self.assertEqual(len(matrix["elements"]), 2)
            first_plane, second_plane = matrix["elements"]
            self.assertEqual(len(first_plane["elements"]), 2)
            self.assertEqual(len(second_plane["elements"]), 2)
            first_row = first_plane["elements"][0]
            self.assertEqual(len(first_row["elements"]), 3)
            self.assertEqual(
                [len(group["elements"]) for group in first_row["elements"]],
                [2, 2, 2],
            )
            self.assertEqual(first_row["elements"][1]["elements"][0]["value"], "0xA")
            self.assertEqual(first_row["elements"][1]["elements"][1]["value"], "0b10")
            self.assertEqual(first_row["elements"][2]["elements"][0]["value"], "0o7")

    def test_flat_array_stays_flat_and_ragged_matrix_is_rejected(self):
        with tempfile.TemporaryDirectory(prefix="monadc-flat-array-") as name:
            path = Path(name) / "Matrix.json"
            # The emitted AST is stored beside the source file.
            source_path = path.with_suffix(".mon")
            source_path.write_text("[1 2 3]", encoding="utf-8")
            result = subprocess.run(
                [str(MONAD), "--emit-json", str(source_path)],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stdout)
            flat_ast = json.loads(path.read_text(encoding="utf-8"))
            self.assertFalse(flat_ast[0].get("is_matrix", False))

        ragged = self.emit_json("[1 2\n3]")
        self.assertNotEqual(ragged.returncode, 0)
        self.assertIn("matrix literal rows must have the same shape", ragged.stdout)

    def test_registered_monad_fixture_matches_its_ast_golden(self):
        fixture = ROOT / "tests/reader/language/matrix_grouped_literal.mon"
        expected_line = next(
            line
            for line in (ROOT / "src/testing/data/reader-atoms.golden.jsonl")
            .read_text(encoding="utf-8")
            .splitlines()
            if json.loads(line)["name"] == "matrix_grouped_literal"
        )
        expected = json.loads(expected_line)["json"]
        with tempfile.TemporaryDirectory(prefix="monadc-matrix-fixture-") as name:
            directory = Path(name)
            path = directory / fixture.name
            path.write_text(fixture.read_text(encoding="utf-8"), encoding="utf-8")
            env = os.environ.copy()
            env["HOME"] = str(directory / "home")
            Path(env["HOME"]).mkdir()
            env["MONAD_CORE"] = str(ROOT / "core")
            result = subprocess.run(
                [str(MONAD), "--emit-json", str(path)],
                cwd=ROOT,
                env=env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stdout)
            actual = json.loads(path.with_suffix(".json").read_text(encoding="utf-8"))
        self.assertEqual(actual, expected)

    def test_inference_preserves_heterogeneous_literal_types(self):
        source = r'''
#include "infer.h"
#include "reader.h"
#include "types.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static Type *matrix_slots(Type *type) {
    assert(type && type->kind == TYPE_APP);
    assert(type->app_constructor &&
           strcmp(type->app_constructor, "Matrix") == 0);
    assert(type->app_arg && type->app_arg->kind == TYPE_LIST);
    return type->app_arg;
}

int main(void) {
    InferEnv *environment = infer_env_create();
    assert(environment);
    infer_env_insert(environment, "True", scheme_mono(type_bool()));
    infer_env_insert(environment, "False", scheme_mono(type_bool()));
    InferCtx *ctx = infer_ctx_create(environment, NULL, "matrix-type-test");
    ASTList parsed = parse_all(
        "[1 2.5 \"text\" 'c' :key True nil\n"
        "./file 1/2 0xA 0b10 0o7 False nil]");
    assert(parsed.count == 1);
    AST *matrix = parsed.exprs[0];
    assert(matrix->type == AST_ARRAY && matrix->array.is_matrix);
    Type *type = infer_expr(ctx, matrix);
    Type *root = matrix_slots(type);
    assert(root->list_count == 2);
    Type *first_row = matrix_slots(root->list_types[0]);
    Type *second_row = matrix_slots(root->list_types[1]);
    assert(first_row->list_count == 7);
    assert(first_row->list_types[0]->kind == TYPE_INT);
    assert(first_row->list_types[1]->kind == TYPE_FLOAT);
    assert(first_row->list_types[2]->kind == TYPE_STRING);
    assert(first_row->list_types[3]->kind == TYPE_CHAR);
    assert(first_row->list_types[4]->kind == TYPE_KEYWORD);
    assert(first_row->list_types[5]->kind == TYPE_BOOL);
    assert(first_row->list_types[6]->kind == TYPE_NIL);
    assert(second_row->list_count == 7);
    assert(second_row->list_types[0]->kind == TYPE_PATH);
    assert(second_row->list_types[1]->kind == TYPE_RATIO);
    assert(second_row->list_types[2]->kind == TYPE_HEX);
    assert(second_row->list_types[3]->kind == TYPE_BIN);
    assert(second_row->list_types[4]->kind == TYPE_OCT);
    assert(second_row->list_types[5]->kind == TYPE_BOOL);
    assert(second_row->list_types[6]->kind == TYPE_NIL);
    type_free(type);
    ast_free(matrix);
    free(parsed.exprs);

    ASTList scalar = parse_all("0xA");
    assert(scalar.count == 1);
    Type *scalar_type = infer_expr(ctx, scalar.exprs[0]);
    assert(scalar_type->kind == TYPE_INT);
    type_free(scalar_type);
    ast_free(scalar.exprs[0]);
    free(scalar.exprs);

    ASTList indexed = parse_all("([1 \"text\"\n3 4] 1 2)");
    assert(indexed.count == 1);
    Type *indexed_type = infer_expr(ctx, indexed.exprs[0]);
    assert(indexed_type->kind == TYPE_STRING);
    type_free(indexed_type);
    ast_free(indexed.exprs[0]);
    free(indexed.exprs);

    ASTList lambda_matrix_indexed =
        parse_all("((lambda (m) (m 2 1)) [1 2\n3 4])");
    assert(lambda_matrix_indexed.count == 1);
    assert(lambda_matrix_indexed.exprs[0]->type == AST_LIST);
    assert(lambda_matrix_indexed.exprs[0]->list.items[0]->type == AST_LAMBDA);
    Type *lambda_matrix_type =
        infer_expr(ctx, lambda_matrix_indexed.exprs[0]);
    assert(infer_unify_all(ctx));
    assert(subst_apply(ctx->subst, lambda_matrix_type)->kind == TYPE_INT);
    type_free(lambda_matrix_type);
    ast_free(lambda_matrix_indexed.exprs[0]);
    free(lambda_matrix_indexed.exprs);

    ASTList bound_indexed =
        parse_all("(let ((m [1 \"text\"\n3 4])) (m 1 2))");
    assert(bound_indexed.count == 1);
    bound_indexed.exprs[0] = desugar_let_ast(bound_indexed.exprs[0]);
    Type *bound_indexed_type = infer_expr(ctx, bound_indexed.exprs[0]);
    assert(infer_unify_all(ctx));
    Type *solved_bound_indexed_type =
        subst_apply(ctx->subst, bound_indexed_type);
    assert(solved_bound_indexed_type->kind == TYPE_STRING);
    type_free(bound_indexed_type);
    ast_free(bound_indexed.exprs[0]);
    free(bound_indexed.exprs);

    ASTList vector = parse_all("#[0xA 0xB]");
    assert(vector.count == 1);
    assert(vector.exprs[0]->type == AST_ARRAY);
    assert(vector.exprs[0]->array.is_vector);
    InferCtx *vector_ctx =
        infer_ctx_create(environment, NULL, "vector-type-test");
    assert(vector_ctx);
    Type *vector_type = infer_expr(vector_ctx, vector.exprs[0]);
    assert(infer_unify_all(vector_ctx));
    Type *solved_vector_type =
        type_clone(subst_apply(vector_ctx->subst, vector_type));
    type_free(vector_type);
    assert(solved_vector_type->kind == TYPE_ARR);
    assert(solved_vector_type->arr_size == 2);
    assert(solved_vector_type->arr_element_type->kind == TYPE_HEX);
    type_free(solved_vector_type);
    ast_free(vector.exprs[0]);
    free(vector.exprs);
    infer_ctx_free(vector_ctx);

    ASTList slice_ast = parse_all("(#[10 20 30 40] [1..2])");
    assert(slice_ast.count == 1);
    assert(slice_ast.exprs[0]->type == AST_LIST);
    assert(slice_ast.exprs[0]->list.items[0]->type == AST_ARRAY);
    assert(slice_ast.exprs[0]->list.items[0]->array.is_vector);
    assert(slice_ast.exprs[0]->list.items[1]->type == AST_RANGE);
    assert(slice_ast.exprs[0]->list.items[1]->range.is_array);
    InferCtx *slice_ctx =
        infer_ctx_create(environment, NULL, "vector-slice-type-test");
    assert(slice_ctx);
    Type *slice_type = infer_expr(slice_ctx, slice_ast.exprs[0]);
    assert(slice_type->kind == TYPE_ARR);
    assert(infer_unify_all(slice_ctx));
    type_free(slice_type);
    ast_free(slice_ast.exprs[0]);
    free(slice_ast.exprs);
    infer_ctx_free(slice_ctx);

    infer_ctx_free(ctx);
    infer_env_free_owned_schemes(environment);
    return 0;
}
'''
        with tempfile.TemporaryDirectory(prefix="monadc-matrix-infer-") as name:
            directory = Path(name)
            harness = directory / "matrix_type_test.c"
            executable = directory / "matrix_type_test"
            harness.write_text(source, encoding="utf-8")
            archive = subprocess.run(
                ["./make", "libmonad-compiler.a"],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(archive.returncode, 0, archive.stdout)
            built = subprocess.run(
                [
                    "cc", "-std=c99", "-D_GNU_SOURCE", "-Wall", "-Wextra",
                    "-Werror", "-iquote", str(ROOT / "src"), str(harness),
                    str(ROOT / "build/lib/libmonad-compiler.a"), "-lm",
                    "-lreadline", "-lpthread", "-lgmp", "-L/usr/lib",
                    "-lLLVM-22", "-lclang", "-o", str(executable),
                ],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(built.returncode, 0, built.stdout)
            ran = subprocess.run(
                [str(executable)],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            self.assertEqual(ran.returncode, 0, ran.stdout)


if __name__ == "__main__":
    unittest.main()
