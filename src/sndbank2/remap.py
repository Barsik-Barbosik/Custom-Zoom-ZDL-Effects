"""Old -> new sound codes: the first SndBank 2 (100 sounds, GM order without
DROP) to order.py's 127 (patches hold sound codes, so a saved song / melody
made with the old list needs its codes mapped).

    python -B remap.py          the table (old code, name, new code, name)
    from remap import OLD_TO_NEW   dict old code -> new code (1..100 -> 1..127)
"""
from __future__ import annotations

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
for _d in (HERE, HERE / "instruments", HERE.parent / "sndbank", HERE.parent / "sndbank" / "instruments"):
    if str(_d) not in sys.path:
        sys.path.insert(0, str(_d))
from gm import DROP, GM  # noqa: E402
from order import ORDER  # noqa: E402

OLD = [n for n in range(1, 113) if n not in DROP]                # old code i + 1 = GM program OLD[i]
NEW = {s: i + 1 for i, (s, _) in enumerate(ORDER) if isinstance(s, int)}
OLD_TO_NEW = {i + 1: NEW[n] for i, n in enumerate(OLD)}

if __name__ == "__main__":
    names = {s: n for s, n in ORDER}
    for old, new in OLD_TO_NEW.items():
        n = OLD[old - 1]
        print(f"{old:3d} {GM[n - 1][1]:26s} -> {new:3d} {names[n]}")
