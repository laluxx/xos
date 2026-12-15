#!/usr/bin/env python3
"""Small deterministic JSON-line server for headless Emacs process tests.

This is NOT an implementation of the Monad compiler protocol.  It is a
fixture for process framing, Unicode and callback lifecycle only.
"""

import json
import sys

for line in sys.stdin:
    try:
        request = json.loads(line)
        response = {
            "id": request["id"],
            "result": {
                "method": request["method"],
                "params": request.get("params"),
            },
        }
    except (ValueError, KeyError, TypeError) as error:
        response = {"id": None, "error": str(error)}
    sys.stdout.write(json.dumps(response, ensure_ascii=False) + "\n")
    sys.stdout.flush()
