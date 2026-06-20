#!/usr/bin/env python3

from __future__ import annotations

import json
import sys
from collections import defaultdict
from pathlib import Path


def load_results(root: Path) -> dict[str, dict[str, dict]]:
    grouped: dict[str, dict[str, dict]] = defaultdict(dict)
    for path in sorted(root.glob("*.json")):
        data = json.loads(path.read_text())
        benchmark = path.stem.rsplit("_", 1)[0]
        mode = data["mode"]
        grouped[benchmark][mode] = data
    return grouped


def main() -> int:
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("output/stats")
    grouped = load_results(root)
    if not grouped:
        raise SystemExit("no stats files found")

    print("benchmark,inorder_ipc,ooo_ipc,speedup,inorder_cycles,ooo_cycles")
    for benchmark, modes in sorted(grouped.items()):
        if "inorder" not in modes or "ooo" not in modes:
            continue
        inorder = modes["inorder"]
        ooo = modes["ooo"]
        speedup = (inorder["cycles"] / ooo["cycles"]) if ooo["cycles"] else 0.0
        print(
            f"{benchmark},{inorder['ipc']:.4f},{ooo['ipc']:.4f},{speedup:.4f},"
            f"{inorder['cycles']},{ooo['cycles']}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
