#!/usr/bin/env python3

from __future__ import annotations

import json
import sys
from pathlib import Path


def load_rows(root: Path) -> list[dict]:
    rows = []
    for path in sorted(root.glob("*.json")):
        data = json.loads(path.read_text())
        data["benchmark"] = path.stem.rsplit("_", 1)[0]
        rows.append(data)
    return rows


def main() -> int:
    stats_root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("output/stats")
    output_root = Path(sys.argv[2]) if len(sys.argv) > 2 else Path("output/plots")
    output_root.mkdir(parents=True, exist_ok=True)

    rows = load_rows(stats_root)
    if not rows:
        raise SystemExit("no stats files found")

    try:
        import matplotlib.pyplot as plt
    except ImportError as exc:
        fallback = output_root / "plot_fallback.txt"
        with fallback.open("w") as handle:
            handle.write("matplotlib unavailable; wrote metric summary instead.\n")
            for row in rows:
                handle.write(
                    f"{row['benchmark']},{row['mode']},ipc={row['ipc']:.4f},"
                    f"branch_accuracy={row['branch_accuracy']:.4f},mpki={row['mpki']:.4f}\n"
                )
        print(f"matplotlib unavailable ({exc}); wrote {fallback}")
        return 0

    benchmarks = sorted({row["benchmark"] for row in rows})
    modes = ["inorder", "ooo"]
    x_positions = range(len(benchmarks))
    width = 0.35

    for metric in ("ipc", "branch_accuracy", "mpki"):
        plt.figure(figsize=(10, 5))
        for offset, mode in enumerate(modes):
            values = []
            for benchmark in benchmarks:
                match = next(row for row in rows if row["benchmark"] == benchmark and row["mode"] == mode)
                values.append(match[metric])
            shifted = [position + (offset - 0.5) * width for position in x_positions]
            plt.bar(shifted, values, width=width, label=mode)
        plt.xticks(list(x_positions), benchmarks, rotation=20)
        plt.ylabel(metric)
        plt.title(f"{metric} by benchmark and mode")
        plt.legend()
        plt.tight_layout()
        plt.savefig(output_root / f"{metric}.png")
        plt.close()

    print(f"wrote plots to {output_root}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
