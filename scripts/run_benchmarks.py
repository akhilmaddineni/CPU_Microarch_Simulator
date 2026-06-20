#!/usr/bin/env python3

from __future__ import annotations

import argparse
import csv
import json
import subprocess
from pathlib import Path


def discover_benchmarks(root: Path) -> list[Path]:
    return sorted(root.glob("*/*.asm"))


def run_one(binary: Path, program: Path, mode: str, output_dir: Path) -> dict:
    output_dir.mkdir(parents=True, exist_ok=True)
    stats_path = output_dir / f"{program.stem}_{mode}.json"
    trace_path = output_dir.parent / "traces" / f"{program.stem}_{mode}.trace"
    trace_path.parent.mkdir(parents=True, exist_ok=True)

    cmd = [
        str(binary),
        "--program",
        str(program),
        "--mode",
        mode,
        "--stats",
        str(stats_path),
        "--trace",
        str(trace_path),
    ]
    completed = subprocess.run(cmd, check=True, capture_output=True, text=True)
    data = json.loads(stats_path.read_text())
    data["benchmark"] = program.stem
    print(f"completed {program.stem} [{mode}] in {data['cycles']} cycles")
    if completed.stderr.strip():
        print(completed.stderr.strip())
    return data


def main() -> int:
    parser = argparse.ArgumentParser(description="Run bundled CPU simulator benchmarks.")
    parser.add_argument("--binary", default="build/cpu_microarch", type=Path)
    parser.add_argument("--benchmarks", default="benchmarks", type=Path)
    parser.add_argument("--output", default="output/stats", type=Path)
    args = parser.parse_args()

    benchmarks = discover_benchmarks(args.benchmarks)
    if not benchmarks:
        raise SystemExit("no benchmarks found")

    rows = []
    for benchmark in benchmarks:
        for mode in ("inorder", "ooo"):
            rows.append(run_one(args.binary, benchmark, mode, args.output))

    summary_path = args.output / "summary.csv"
    with summary_path.open("w", newline="") as handle:
        writer = csv.DictWriter(
            handle,
            fieldnames=[
                "benchmark",
                "mode",
                "cycles",
                "committed_instructions",
                "ipc",
                "cpi",
                "branch_accuracy",
                "branch_mispredictions",
                "mpki",
                "amat",
            ],
        )
        writer.writeheader()
        for row in rows:
            writer.writerow({key: row.get(key) for key in writer.fieldnames})

    print(f"wrote {summary_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
