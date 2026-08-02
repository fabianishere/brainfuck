#!/usr/bin/env python3
"""Regression test that runs the example brainfuck programs and compares
their output against known-good baselines stored in tests/expected/.

Usage:
    run_examples.py --binary <path-to-brainfuck-cli> --examples-dir <dir>
                     --expected-dir <dir> --manifest <file> [--update]

With --update, the captured output replaces the stored baseline instead of
being compared against it (use this to (re)generate baselines after an
intentional behavior change).
"""
import argparse
import subprocess
import sys
from pathlib import Path

TIMEOUT_SECONDS = 10


def run_example(binary: Path, example: Path) -> subprocess.CompletedProcess:
    return subprocess.run(
        [str(binary), str(example)],
        stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        timeout=TIMEOUT_SECONDS,
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--examples-dir", required=True, type=Path)
    parser.add_argument("--expected-dir", required=True, type=Path)
    parser.add_argument("--manifest", required=True, type=Path)
    parser.add_argument("--update", action="store_true",
                         help="write captured output as the new baseline")
    args = parser.parse_args()

    entries = [
        line.strip()
        for line in args.manifest.read_text().splitlines()
        if line.strip() and not line.strip().startswith("#")
    ]

    failures = []
    for entry in entries:
        example_path = args.examples_dir / entry
        expected_path = args.expected_dir / (entry + ".out")

        try:
            result = run_example(args.binary, example_path)
        except subprocess.TimeoutExpired:
            failures.append(f"{entry}: timed out after {TIMEOUT_SECONDS}s")
            continue

        if args.update:
            expected_path.parent.mkdir(parents=True, exist_ok=True)
            expected_path.write_bytes(result.stdout)
            print(f"updated {expected_path}")
            continue

        if not expected_path.exists():
            failures.append(f"{entry}: no baseline at {expected_path}")
            continue

        expected = expected_path.read_bytes()
        if result.stdout != expected:
            failures.append(
                f"{entry}: output mismatch (expected {len(expected)} bytes, "
                f"got {len(result.stdout)} bytes)"
            )

    if failures:
        print(f"{len(failures)}/{len(entries)} example(s) failed:", file=sys.stderr)
        for failure in failures:
            print(f"  - {failure}", file=sys.stderr)
        return 1

    if not args.update:
        print(f"all {len(entries)} example(s) matched their baseline")
    return 0


if __name__ == "__main__":
    sys.exit(main())
