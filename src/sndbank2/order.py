"""SndBank 2's 127 sounds in knob order, grouped by kind of instrument (not GM
order): ORDER[i] = (source, name), sound code i + 1 (0 = None). source = a GM
program number (instruments/gm.py) or the name of an own voice
(instruments/own.py); name = 3 characters shown on the knob.
"""

from __future__ import annotations

GROUPS = [
    ("Piano", [(1, "Pno"), (2, "BrP"), (3, "EGr"), (4, "Hnk"), (5, "EP1"), (6, "EP2"), (7, "Hps"), (8, "Clv"),
               ("Toy Piano", "Toy")]),
    ("Organ", [(17, "Drw"), (18, "PrO"), (19, "RkO"), (20, "Chr"), (21, "RdO"), (22, "Acc"), (24, "Tng")]),
    ("Guitar", [(25, "Nyl"), (26, "Stl"), (27, "Jaz"), (28, "Cln"), (29, "Mut"), (30, "Ovd"), (31, "Dst"),
                (32, "Hrm")]),
    ("Bass", [(33, "AcB"), (34, "FgB"), (35, "PkB"), (36, "FlB"), ("Moog Bass", "MgB"), ("Reese Bass", "RsB"), ("Organ Bass", "OrB"),
              (39, "Sy1"), (40, "Sy2"), ("Sub Bass", "Sub"), ("Acid Bass", "Acd"), ("Wobble Bass", "Wob"),
              ("FM Growl Bass", "Grl"), ("Square Bass", "SqB")]),
    ("Plucked", [(47, "Hrp"), (46, "Pzz"), (105, "Sit"), (106, "Bnj"), (107, "Shm"), (108, "Kot"), (109, "Kal")]),
    ("Tuned percussion", [(9, "Cls"), (10, "Gck"), (11, "Mbx"), (12, "Vib"), (13, "Mrm"), (14, "Xyl"), (15, "Tbl"),
                          (16, "Dlc"), ("Steel Pan", "Pan"), ("Tinkle Bell", "Tnk"), ("Ring Bell", "Rng"),
                          ("Agogo", "Ago"), ("Wood Tone", "Wod"), (48, "Tmp"), ("Melodic Tom", "Tom")]),
    ("Solo strings", [(41, "Vln"), (42, "Vla"), (43, "Vlc"), (44, "Cbs"), (45, "Trm"), (111, "Fdl")]),
    ("Ensembles", [(49, "St1"), (50, "St2"), (51, "SS1"), (52, "SS2")]),
    ("Voices", [(53, "Cho"), (54, "Ooh"), (55, "SyV"), (92, "PCh"), ("Choir Stab", "CSt"), (86, "VoL")]),
    ("Brass", [(57, "Tpt"), (58, "Tbn"), (59, "Tub"), (60, "MTp"), (61, "Hrn"), (62, "Brs"), (63, "SB1"),
               (64, "SB2")]),
    ("Reeds", [(65, "Sps"), (66, "Alt"), (67, "Ten"), (68, "Bsx"), (69, "Obo"), (70, "EnH"), (71, "Bsn"),
               (72, "Cla"), (110, "Bgp"), (112, "Shn")]),
    ("Flutes", [(73, "Pcc"), (74, "Flt"), (75, "Rec"), (79, "Whs"), (80, "Oca"), ("Tape Flute", "TpF")]),
    ("Synth lead", [(81, "Sqr"), (82, "Saw"), (83, "Cal"), (84, "Chf"), (85, "Chg"), (88, "BsL"), ("Zap Lead", "Zap"),
                    ("Chip Pluck", "Chp"), ("Hoover", "Hov"), ("Saw Pluck", "SwP"), ("Vowel Wah", "Wah")]),
    ("Synth pad", [(89, "NAg"), (90, "Wrm"), (91, "Ply"), (93, "Bwd"), (95, "Hlo"), (96, "Swe"), ("Glass Pad", "Gls"),
                   ("Hollow Pad", "Hol"), ("Glass Harmonica", "GlH"), ("Pulse Pad", "Pls")]),
    ("Atmosphere", [(97, "Rai"), (99, "Cry"), (100, "Atm"), (101, "Brt"), (103, "Ech"), (104, "Sci")]),
]
ORDER = [e for _, g in GROUPS for e in g]

if __name__ == "__main__":          # python -B order.py: the checks
    import sys
    from pathlib import Path
    here = Path(__file__).resolve().parent
    for d in (here / "instruments", here.parent / "sndbank", here.parent / "sndbank" / "instruments"):
        sys.path.insert(0, str(d))
    from gm import DROP, GM
    from own import OWN
    gm_want = ({n for n in range(1, 113) if n not in DROP} | {59, 68, 103}) - {37, 38}   # Slap Bass 1 / 2: clicks at bass notes, replaced by MgB / RsB
    own_want = {o[1] for o in OWN}
    names = [n for _, n in ORDER]
    srcs = [s for s, _ in ORDER]
    assert len(ORDER) == 127, len(ORDER)
    assert len(set(srcs)) == 127, "duplicate source"
    assert {s for s in srcs if isinstance(s, int)} == gm_want, (gm_want ^ {s for s in srcs if isinstance(s, int)})
    assert {s for s in srcs if isinstance(s, str)} == own_want, (own_want ^ {s for s in srcs if isinstance(s, str)})
    assert all(1 <= len(n) <= 3 and all(0x20 <= ord(c) < 0x7F for c in n) for n in names)
    assert len({n.lower() for n in names}) == 127, "duplicate name"
    code = 0
    for g, items in GROUPS:
        print(f"{g} ({len(items)}):  " + "  ".join(f"{code + i + 1}:{n}" for i, (_, n) in enumerate(items)))
        code += len(items)
    print("ok: 127 sounds, all sources used once, names unique")
