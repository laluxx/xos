import json
import re
import subprocess
import unittest
from pathlib import Path

from src.testing.monad_binary import resolve_monad_binary


MONAD = resolve_monad_binary()
ROOT = Path(__file__).resolve().parents[3]


class MonadLspContract(unittest.TestCase):
    def setUp(self):
        self.server = subprocess.Popen(
            [str(MONAD), "lsp"],
            cwd=ROOT,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        self.request_id = 0
        response = self.request(
            "initialize",
            {
                "processId": None,
                "rootUri": ROOT.as_uri(),
                "capabilities": {},
            },
        )
        self.assertIn("documentSymbolProvider", response["capabilities"])
        self.assertTrue(response["capabilities"]["experimental"]["monad"]["inspect"])
        self.assertNotIn("callHierarchyProvider", response["capabilities"])
        self.notify("initialized", {})

    def tearDown(self):
        if self.server.poll() is None:
            self.request("shutdown", None)
            self.notify("exit", {})
            try:
                self.server.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                self.server.kill()
                self.server.communicate(timeout=5)

    def send(self, message):
        body = json.dumps(message, separators=(",", ":")).encode()
        self.server.stdin.write(
            f"Content-Length: {len(body)}\r\n\r\n".encode() + body
        )
        self.server.stdin.flush()

    def receive(self):
        headers = {}
        while True:
            line = self.server.stdout.readline()
            if not line:
                raise AssertionError("LSP server closed stdout")
            if line in (b"\r\n", b"\n"):
                break
            name, value = line.decode("ascii").split(":", 1)
            headers[name.lower()] = value.strip()
        body = self.server.stdout.read(int(headers["content-length"]))
        return json.loads(body)

    def notify(self, method, params):
        self.send({"jsonrpc": "2.0", "method": method, "params": params})

    def request(self, method, params):
        self.request_id += 1
        request_id = self.request_id
        self.send(
            {
                "jsonrpc": "2.0",
                "id": request_id,
                "method": method,
                "params": params,
            }
        )
        while True:
            response = self.receive()
            if response.get("id") == request_id:
                return response["result"]

    def open_document(self, name, source):
        uri = (ROOT / "build" / name).as_uri()
        self.notify(
            "textDocument/didOpen",
            {
                "textDocument": {
                    "uri": uri,
                    "languageId": "monad",
                    "version": 1,
                    "text": source,
                }
            },
        )
        message = self.receive()
        self.assertEqual(message["method"], "textDocument/publishDiagnostics")
        return uri, message["params"]["diagnostics"]

    def test_syntax_diagnostics_and_semantic_navigation(self):
        _, diagnostics = self.open_document(
            "lsp-invalid.mon",
            "(module SyntaxProbe)\n"
            "(define (broken [x : Int] -> Int\n"
            "  (+ x 1))\n",
        )
        self.assertTrue(diagnostics)
        self.assertEqual(diagnostics[0]["source"], "monad")
        self.assertEqual(diagnostics[0]["code"], "MON-00236")
        self.assertEqual(diagnostics[0]["severity"], 1)
        self.assertEqual(diagnostics[0]["range"]["start"]["line"], 2)

        uri, diagnostics = self.open_document(
            "lsp-valid.mon", "(module Main)\n(define answer 42)\n"
        )
        self.assertEqual(diagnostics, [])
        text_document = {"textDocument": {"uri": uri}}
        symbols = self.request("textDocument/documentSymbol", text_document)
        answer = next(symbol for symbol in symbols if symbol["name"] == "answer")
        self.assertEqual(answer["detail"], "Int")
        self.assertEqual(answer["selectionRange"]["start"]["character"], 8)
        self.assertEqual(answer["selectionRange"]["end"]["character"], 14)

        position = {"line": 1, "character": 9}
        hover = self.request(
            "textDocument/hover",
            {**text_document, "position": position},
        )
        self.assertIn("answer : Int", hover["contents"]["value"])

        definitions = self.request(
            "textDocument/definition",
            {**text_document, "position": position},
        )
        self.assertEqual(definitions[0]["uri"], uri)
        self.assertEqual(
            definitions[0]["range"]["start"]["character"], 8
        )

        semantic_tokens = self.request(
            "textDocument/semanticTokens/full", text_document
        )["data"]
        decoded = []
        previous_line = 0
        previous_character = 0
        for offset in range(0, len(semantic_tokens), 5):
            delta_line, delta_character, length, token_type, _ = semantic_tokens[
                offset : offset + 5
            ]
            current_line = previous_line + delta_line
            current_character = (
                previous_character + delta_character
                if delta_line == 0
                else delta_character
            )
            decoded.append(
                (current_line, current_character, length, token_type)
            )
            previous_line = current_line
            previous_character = current_character
        self.assertIn((1, 15, 2, 19), decoded)

        hints = self.request(
            "textDocument/inlayHint",
            {
                **text_document,
                "range": {
                    "start": {"line": 1, "character": 0},
                    "end": {"line": 1, "character": 100},
                },
            },
        )
        self.assertTrue(any(hint["label"] == ": Int" for hint in hints), hints)

    def test_wisp_method_has_diagnostics_and_navigation(self):
        source = (
            "module LspMethodProbe [identity]\n"
            "\n"
            "method identity :: Int -> Int\n"
            "  value -> value\n"
            "\n"
            "(show (LspMethodProbe.identity 42))\n"
        )
        uri, diagnostics = self.open_document("lsp-method.mon", source)
        self.assertEqual(diagnostics, [], diagnostics)
        symbols = self.request(
            "textDocument/documentSymbol", {"textDocument": {"uri": uri}}
        )
        names = {symbol["name"] for symbol in symbols}
        self.assertIn("LspMethodProbe.identity", names)
        analysis = self.request(
            "monad/inspect", {"textDocument": {"uri": uri}}
        )
        self.assertTrue(analysis["analysis"]["parsed"])
        self.assertTrue(analysis["analysis"]["inferred"])
        self.assertEqual(analysis["analysis"]["diagnostics"], [])
        self.assertTrue(analysis["analysis"]["ast"])
        lines = source.splitlines()
        declaration = next(
            index for index, line in enumerate(lines)
            if line.startswith("method identity ")
        )
        use = next(index for index, line in enumerate(lines)
                   if "LspMethodProbe.identity" in line)
        definitions = self.request(
            "textDocument/definition",
            {"textDocument": {"uri": uri},
             "position": {
                 "line": use,
                 "character": lines[use].index("identity") + 2,
             }},
        )
        self.assertTrue(definitions, definitions)
        self.assertEqual(definitions[0]["uri"], uri)
        self.assertEqual(definitions[0]["range"]["start"]["line"], declaration)

    def test_imported_method_arities_are_available_to_wisp_parser(self):
        _, diagnostics = self.open_document(
            "lsp-imported-method.mon",
            "import Sequence\n"
            "(module ImportedMethodProbe)\n"
            "define count :: [Int] -> Int\n"
            "  values -> length values\n",
        )
        self.assertFalse(
            any(diagnostic["severity"] == 1 for diagnostic in diagnostics),
            diagnostics,
        )

    def test_vterm_parser_diagnostic_uses_a_valid_source_range(self):
        source = (ROOT / "how_to" / "Vterm.mon").read_text()
        _, diagnostics = self.open_document("lsp-vterm.mon", source)
        self.assertTrue(diagnostics)
        self.assertTrue(
            all(
                re.fullmatch(r"MON-\d{5}", diagnostic.get("code", ""))
                for diagnostic in diagnostics
            ),
            diagnostics,
        )
        parser_diagnostic = next(
            (
                diagnostic
                for diagnostic in diagnostics
                if diagnostic["code"] == "MON-00237"
            ),
            None,
        )
        self.assertIsNotNone(parser_diagnostic, diagnostics)
        self.assertEqual(parser_diagnostic["range"]["start"]["line"], 322)
        self.assertEqual(parser_diagnostic["range"]["start"]["character"], 0)

    def test_nested_wisp_applications_parse_with_local_arities(self):
        uri, diagnostics = self.open_document(
            "lsp-nested-application.mon",
            "import Data.Bool\n"
            "import Data.Char\n"
            "import Data.String\n"
            "import Numeric\n"
            "import Sequence\n"
            "import Text.Format\n"
            "import Text.Unicode\n"
            "import System.Posix.FileDescriptor\n"
            "import System.Posix.Process\n"
            "import System.Posix.Term\n"
            "module LspNestedProbe where\n"
            "  layout VTerm\n"
            "    [cursor-y :: Int]\n"
            "    [cursor-x :: Int]\n"
            "    [csi-count :: Int]\n"
            "    [dirty :: Int]\n"
            "  define current-cells :: Int -> *Int\n"
            "    value -> value\n"
            "  define csi-value :: Int -> Int -> Int -> Int\n"
            "    _ _ fallback -> fallback\n"
            "  define shift-row-right :: Int -> *Int -> Int -> Int -> Int -io-> Int\n"
            "    value _ _ _ _ -> value\n"
            "  define dispatch :: Int -> Int -> Int\n"
            "    value _ -> shift-row-right value (current-cells value) "
            "value.cursor-y value.cursor-x (csi-value value 0 1)\n"
            "  define dispatch-csi-ready :: Int -> Int -io-> Int\n"
            "    value 0x40 -> shift-row-right value (current-cells value) "
            "value.cursor-y value.cursor-x (csi-value value 0 1)\n"
            "    value _ -> value\n"
            "  define classify-many :: Int -> Int\n"
            "    23 -> 1\n"
            "    24 -> 2\n"
            "    25 -> 3\n"
            "    27 -> 4\n"
            "    28 -> 5\n"
            "    29 -> 6\n"
            "    55 -> 7\n"
            "    _ -> 0\n"
            "  define attr-italic 3\n"
            "  define attr-underline 4\n"
            "  define attr-blink 5\n"
            "  define attr-reverse 7\n"
            "  define attr-invisible 8\n"
            "  define attr-strike 9\n"
            "  define attr-overline 53\n"
            "  define sgr-disable-attribute :: Int -> Int\n"
            "    23 -> attr-italic\n"
            "    24 -> attr-underline\n"
            "    25 -> attr-blink\n"
            "    27 -> attr-reverse\n"
            "    28 -> attr-invisible\n"
            "    29 -> attr-strike\n"
            "    55 -> attr-overline\n"
            "    _ -> 0\n"
            "  define offset-check :: Int -> Int\n"
            "    index -> if (index + 5 < index.cursor-y) then 1 else 0\n"
            "  define color-space-check :: Int -> Int -> Int\n"
            "    vt index ->\n"
            "      def has-color-space (and (index + 5 < vt.csi-count) "
            "(= (csi-value vt (index + 2) 0) 0))\n"
            "      if (index + 4) >= vt.csi-count then 1 "
            "else if has-color-space then 2 else 0\n"
            "  define guarded-count :: Int -> Int -> Int\n"
            "    vt index | (>= index vt.csi-count) -> vt\n"
            "    vt index -> vt\n",
        )
        self.assertFalse(
            any(diagnostic["code"] in {"MON-00148", "MON-90011"}
                for diagnostic in diagnostics),
            diagnostics,
        )
        folds = self.request(
            "textDocument/foldingRange",
            {"textDocument": {"uri": uri}},
        )
        self.assertTrue(
            any(fold["startLine"] == 11 and fold["endLine"] > 11 for fold in folds),
            folds,
        )

    def test_lint_diagnostic_carries_its_lsp_quickfix(self):
        uri, diagnostics = self.open_document(
            "lsp-lint.mon",
            "define insert :: Int -> Expectations -> Expectations\n"
            "  code [NoExpectations] -> NoExpectations\n"
            "  code [Expected item name rest] | equal? code item -> rest\n"
            "  code [Expected item name rest] | before? code item -> Expected code name rest\n"
            "  code [Expected item name rest] -> Expected item name (insert code rest)\n",
        )
        diagnostic = next(
            item
            for item in diagnostics
            if item["code"] == "MON-02030"
        )
        actions = self.request(
            "textDocument/codeAction",
            {
                "textDocument": {"uri": uri},
                "range": diagnostic["range"],
                "context": {"diagnostics": [diagnostic]},
            },
        )
        quickfixes = [
            action for action in actions
            if action["kind"] == "quickfix"
            and "otherwise" in action["edit"]["changes"][uri][0]["newText"]
        ]
        self.assertTrue(quickfixes, (diagnostics, actions))
        quickfix = quickfixes[0]
        self.assertTrue(quickfix["isPreferred"])


if __name__ == "__main__":
    unittest.main()
