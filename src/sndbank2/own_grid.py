"""Render the own voices of instruments/own.py (appended to gm.GM as programs
113..) on gm2_grid.py's phrase, same RMS for every file.

    python -B own_grid.py            all -> preview/own127/<nnn>_<name>.wav + index.txt
    python -B own_grid.py 113 120    these programs only
"""
from __future__ import annotations

import sys
from multiprocessing import Pool
from pathlib import Path

HERE = Path(__file__).resolve().parent
SNDBANK = HERE.parent / "sndbank"                # instruments/: engine.py, inst_lib.py
for _d in (HERE, HERE / "instruments", SNDBANK, SNDBANK / "instruments"):
    if str(_d) not in sys.path:
        sys.path.insert(0, str(_d))
import gm  # noqa: E402
from own import OWN  # noqa: E402

FIRST = len(gm.GM) + 1
if len(gm.GM) == 112:
    gm.GM.extend(OWN)                   # in every worker process too (this module is re-imported there)
import gm2_grid  # noqa: E402

OUT = HERE / "preview" / "own127"


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    want = [int(a) for a in sys.argv[1:]] or list(range(113, 113 + len(OWN)))
    with Pool() as pool:
        lines = pool.map(gm2_grid.job, [(n, OUT) for n in want])
    print("\n".join(lines))
    if len(sys.argv) == 1:
        (OUT / "index.txt").write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
