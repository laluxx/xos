"""Measure the local documentation site's HTTP delivery paths."""

from __future__ import annotations

import argparse
import json
import math
import statistics
import threading
import time
from http.server import ThreadingHTTPServer
from pathlib import Path
from urllib.request import Request, urlopen

from documentation.serve import DocumentationHandler


ROUTES = (
    ("Guide page", "/documentation/index.html"),
    ("Core page", "/documentation/core.html"),
    ("Source Desk", "/documentation/editor.html"),
    ("Settings page", "/documentation/settings.html"),
    ("Settings controller", "/documentation/settings.js"),
    ("Settings styles", "/documentation/settings.css"),
    ("Downloads page", "/documentation/downloads.html"),
    ("Downloads renderer", "/documentation/downloads.js"),
    ("Downloads styles", "/documentation/downloads.css"),
    ("Compiler status", "/__api/compiler-status"),
    ("Core symbol index", "/__api/symbols"),
    ("Core type search", "/__api/type-search?q=a%20%E2%86%92%20a"),
    ("Documentation reader", "/documentation/reader.html?manual=language%2Fbuilt-ins.html"),
    ("Documentation full-text search", "/__api/manual-search?q=dependent%20pairs"),
    ("Code widget runtime", "/documentation/code-widgets.js"),
    ("Sigma explorer module", "/documentation/sigma-explorer.js"),
    ("Pretext browser bundle", "/documentation/vendor/pretext/pretext.js"),
    ("Three.js renderer bundle", "/documentation/vendor/three/three.module.min.js"),
    ("Three.js core bundle", "/documentation/vendor/three/three.core.min.js"),
)


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        prog="./make benchmark web",
        description="Measure cold and warm HTTP delivery for the local documentation site.",
    )
    parser.add_argument("--repeat", type=int, default=12, help="measured requests per route (default: 12)")
    parser.add_argument("--warmup", type=int, default=2, help="discarded warmup requests per route (default: 2)")
    parser.add_argument("--timeout", type=float, default=10.0, help="request timeout in seconds (default: 10)")
    parser.add_argument("--json", type=Path, help="optional machine-readable report path")
    args = parser.parse_args(argv)
    if args.repeat < 1:
        parser.error("--repeat must be positive")
    if args.warmup < 0:
        parser.error("--warmup must be non-negative")
    if args.timeout <= 0:
        parser.error("--timeout must be positive")
    return args


def fetch(base_url: str, path: str, timeout: float) -> tuple[int, str, int, float]:
    request = Request(
        f"{base_url}{path}",
        headers={"Cache-Control": "no-cache", "Accept": "*/*"},
    )
    started = time.perf_counter_ns()
    with urlopen(request, timeout=timeout) as response:
        body = response.read()
        elapsed_ms = (time.perf_counter_ns() - started) / 1_000_000
        return response.status, response.headers.get_content_type(), len(body), elapsed_ms


def percentile95(values: list[float]) -> float:
    ordered = sorted(values)
    return ordered[max(0, math.ceil(0.95 * len(ordered)) - 1)]


def run(args: argparse.Namespace) -> list[dict[str, object]]:
    server = ThreadingHTTPServer(("127.0.0.1", 0), DocumentationHandler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base_url = f"http://127.0.0.1:{server.server_port}"
    rows: list[dict[str, object]] = []
    try:
        for label, path in ROUTES:
            status, content_type, size_bytes, cold_ms = fetch(base_url, path, args.timeout)
            samples = []
            for _ in range(args.warmup):
                warm_status, _, _, _ = fetch(base_url, path, args.timeout)
                if warm_status != status:
                    raise RuntimeError(f"{label}: status changed from {status} to {warm_status}")
            for _ in range(args.repeat):
                sample_status, _, _, elapsed_ms = fetch(base_url, path, args.timeout)
                if sample_status != status:
                    raise RuntimeError(f"{label}: status changed from {status} to {sample_status}")
                samples.append(elapsed_ms)
            rows.append(
                {
                    "route": label,
                    "path": path,
                    "status": status,
                    "content_type": content_type,
                    "bytes": size_bytes,
                    "cold_ms": round(cold_ms, 3),
                    "median_ms": round(statistics.median(samples), 3),
                    "p95_ms": round(percentile95(samples), 3),
                    "samples": len(samples),
                }
            )
    finally:
        server.shutdown()
        server.server_close()
        thread.join(timeout=2)
    return rows


def report(rows: list[dict[str, object]]) -> None:
    print("Local documentation HTTP benchmark · loopback only · no browser telemetry")
    print(f"{'Route':<25} {'Status':>6} {'Bytes':>10} {'Cold ms':>10} {'Median ms':>11} {'p95 ms':>9}")
    print("-" * 76)
    for row in rows:
        print(
            f"{row['route']:<25} {row['status']:>6} {row['bytes']:>10,} "
            f"{row['cold_ms']:>10.3f} {row['median_ms']:>11.3f} {row['p95_ms']:>9.3f}"
        )


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    rows = run(args)
    report(rows)
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(rows, indent=2) + "\n", encoding="utf-8")
        print(f"JSON report: {args.json}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
