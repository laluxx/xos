# Cycle 46 — lower-latency global palette and motion sampling

Focused performance release candidate against the reconstructed Cycle 45 baseline (the original uploaded snapshot plus Cycles 38–45). It intentionally does not touch production QML, shell startup/reload, compositor bindings, saved settings or OLED styling. The independent reload repair is not present in the supplied baseline; use the source patch if that work has modified your tree.

## Global palette

- Build static action aliases once; normalize each row's text lazily, sharing the normalized name, name tokens and metadata between the literal and typo passes. Reuse prepared query words.
- Cache repeated edit-distance comparisons only within one query, with at most six word buckets and 512 tokens per bucket. No persistent index, saved search terms or stale cross-query result cache.
- Use a bounded diagonal-band edit-distance calculation for typo decisions, preserving adjacent transpositions and the prior tolerance. Keep the existing exact-distance API for other callers.
- Retain only the top distinct results per public source, instead of allocating and sorting every matching row. Keep the previous ranking order, tie policy, cross-source identity rules, recent bonuses, source quotas and dispatch rows. Scoped searches retain their existing collector.
- Add aliases for the existing application usage history (`screentime`) so `app usage`, `application activity`, `usage history` and `foreground activity` find it; `system usage` remains separate. Super+Shift+U and all Cycle 45 bindings remain unchanged. No debounce or artificial delay is added. Private clipboard and notification scopes remain explicit.

## Motion

Evaluate the x-coordinate of each cubic segment using precomputed polynomial coefficients and Horner's rule within the existing 22-step bracketed solver. Preserve the easing curves, endpoints, retarget contract, derivative calculation and reduced-motion behavior. No changes to animation timings, rendering options or native QML.

## Measurement

Run `make bench-palette BASELINE=/path/to/cycle45/quickshell` and `make bench-motion BASELINE=/path/to/cycle45/quickshell`. Both are CPU-only Node VM microbenchmarks, not Qt Quick or compositor frame timing. The palette benchmark checks full ranked result equality for its query corpus before timing.

Measured in this container, 3,000 synthetic application rows plus command and setting rows, 12 queries × 7 rounds: median 35.71 → 15.73 ms; p95 59.03 → 31.16 ms. Motion: median 69.72 → 48.67 ms per 10,000 independent segments; checksum unchanged to the reported precision. These numbers vary by machine, engine and workload. Do not interpret them as rendered FPS.

## Validation

`make test`: 492 JavaScript tests passed; 121 Python tests discovered, 120 passed, one optional skip. New tests include 32,258 bounded-distance comparisons, full-sort reference comparisons with duplicate and recency cases, memo bounds and stale-data/privacy checks, usage search, and 12,000 samples across the configured motion roles. An additional native Qt Quick test covers the new ranking path; it has not been run here.

`make check-headless` and `python3 scripts/native_check.py --required` were attempted, but missing Quickshell/Qt 6, Sway, bubblewrap and Qt Quick Test block native validation. The inherited six missing files and 18 unrelated inventory differences are not repaired. This release is not a verified fix for the existing reload failure. Run native checks before using the live shell. Prefer `git apply --check` followed by `git apply` for the accompanying source-only patch while independent repair work is active.
