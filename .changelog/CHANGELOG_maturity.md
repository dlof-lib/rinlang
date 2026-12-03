# Maturity pass

## Fixed
- `rin_cap_token_natives.cpp`, `rin_audit_natives.cpp`, `rin_message_natives.cpp` did not compile
  (written against an older `Value` API, outside `namespace rin`) and were never registered, so
  `token_*`, `audit_*`, `message*`, `as_message`, `banner`, `emit` did not exist in any build.
  Ported to the current `MapData`/`ArrayData` API, converted to `Interpreter` members, included at
  the end of `rin_interpreter.cpp` (like the other native files) and registered in `registerNatives()`.
- `as_message(value, level, body)` now accepts explicit level/body (used by `tests/print/token.rin`).

## Added
- `tests/run_all.sh`: one conformance runner (rintests + golden print tests) with a regression gate.
- `tests/KNOWN_FAILURES.txt`: every currently failing golden test with its reason.
- `STABILITY.md`: stability tiers, SemVer, deprecation and anti-bloat rules.
- CI: `linux-cli.yml` runs the gate.

## Result (this snapshot, Linux x86-64, g++ 23)
rintests 83/83; golden print tests 95 pass, 14 known failures, 0 regressions (was 93 pass / 16 fail).
