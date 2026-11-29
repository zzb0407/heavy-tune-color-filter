#!/usr/bin/env python3
"""Check C++ effect-parameter lookups against the OBS effect file.

Catches the motion-blur v1.0.4 release-blocking bug class: the C++
looked up one parameter name while the effect declared another. The
lookup failed, the pipeline was silently disabled, and the filter ran
a fallback — while the hand-written audit listed the wrong name,
because it compared the effect's own names instead of the C++ lookup
strings. This script reads both sides from the actual files, so that
error cannot recur.

Checks (all must pass):
  1. Every name passed to find_param(fx, "NAME", ...) in
     src/color-correction-filter.cpp must be declared as a uniform in
     data/color-correction.effect. (The bug class: lookup name missing
     from the effect.)
  2. Every uniform declared in the effect must actually be used by
     the shader code outside its own declaration line. (The reverse
     bug class: effect declares one name, the shader uses another.)

Comments are stripped BEFORE both checks. A name surviving only in a
// or /* */ comment counts as neither declared nor used; a
commented-out declaration is not a real declaration.

Note on ViewProj: it is declared in the effect and used by VSDefault,
but the C++ never looks it up — OBS sets it per draw. That is correct
and is NOT a mismatch: check 1 only requires lookups to be a subset of
declarations, and check 2 only requires declared names to be used.

Usage: python3 tools/check-effect-params.py [plugin-dir]
  plugin-dir defaults to the plugin directory containing this script.
Exit 0: all checks pass. Exit 1: any mismatch.
"""
import re
import sys
from pathlib import Path

CPP_FILE = "src/color-correction-filter.cpp"
FX_FILE = "data/color-correction.effect"


def main() -> int:
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else (
        Path(__file__).resolve().parent.parent
    )
    cpp_path = root / CPP_FILE
    fx_path = root / FX_FILE
    for path in (cpp_path, fx_path):
        if not path.is_file():
            print(f"ERROR: missing file: {path}")
            return 1

    cpp = cpp_path.read_text(encoding="utf-8")
    fx = fx_path.read_text(encoding="utf-8")

    lookups = sorted(set(
        re.findall(r'find_param\s*\(\s*fx\s*,\s*"([^"]+)"', cpp)))

    # v1.0.6 (item 4): strip comments BEFORE both checks, so a name
    # surviving only in a comment counts as neither declared nor
    # used. /* */ first (may span lines), then // to end of line.
    fx_code = re.sub(r'/\*.*?\*/', '', fx, flags=re.S)
    fx_code = re.sub(r'//.*$', '', fx_code, flags=re.M)

    declared = sorted(set(re.findall(
        r'^\s*uniform\s+(?:float4x4|float|texture2d)\s+(\w+)\s*;',
        fx_code, re.M)))

    print(f"C++ lookups ({len(lookups)}): {', '.join(lookups)}")
    print(f"Effect uniforms ({len(declared)}): {', '.join(declared)}")

    errors = []

    # Check 1: every C++ lookup must be declared in the effect.
    for name in lookups:
        if name not in declared:
            errors.append(
                f'LOOKUP MISSING: C++ looks up "{name}" but the '
                f"effect declares no such uniform")

    # Check 2: every declared uniform must be used by shader code.
    # Strip the declaration lines first so a name does not "use"
    # itself. Comments were already stripped above.
    body = re.sub(r'^\s*uniform\s+.*$', '', fx_code, flags=re.M)
    for name in declared:
        if not re.search(r'\b' + re.escape(name) + r'\b', body):
            errors.append(
                f'UNUSED UNIFORM: "{name}" is declared but never '
                f"used in the shader code")

    if errors:
        print(f"\nFAILED: {len(errors)} mismatch(es):")
        for error in errors:
            print(f"  - {error}")
        return 1

    print("\nPASSED: all C++ parameter lookups match effect uniforms, "
          "and all declared uniforms are used.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
