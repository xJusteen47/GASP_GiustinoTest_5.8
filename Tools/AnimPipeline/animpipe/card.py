"""Move card: the one data file per move (brief §4.1). Versions are cards, not scripts.

Schema (cards/<kit>/<kit>_<move>_vN.json, see cards/README.md):
  move, class (jab|tilt|smash -> move_sheets _classes), anim (UE asset the build writes), rig, fps (60; 62.5 only for old cards)
  timing_csv   frame data CSV (refs/ufd/*_timing.csv: frame,extension_pct,reach_px,active; 1-based game frames).
               The ONLY source of the windows: startup/active/hold/FAF are derived here, never typed.
  faf_game     0-based game frame of FAF when the CSV ends before it (owner rule: "fai 19 se parti da 0")
  poses        [{name, frame (anim), source: {file, frame} (owner's .casc/FBX step pose) | null, spacing?}]: the only
               keyed frames; `spacing` overrides the phase profile for the segment that starts at this pose
               ease_out (0-1, opt-in): a flat pose key followed by an unweighted segment eases out with this leave weight
  spacing      {phase: profile}: charge_long | arrive_1_2 | hold_recoil | limb_led_recovery
  part_delays  {chest, head, forearm, hand}: frames each part lags the pelvis
  exemptions   [{check, frames, why}]: declared, owner can override
  sheet_extra  extra move_sheets fields the checks read (hold_window, strike_limb, strike_side): overrides the derived ones
  edits        [{control, attr: Location|Rotation, frames, delta [x,y,z], why}]: targeted pose changes, added to the keys
  drop         [{control, attr, frames, why}]: keys removed on one control so it travels through (no stop) on those frames
  hitstop_blend [{frame, toward, amount 0-1, match: [control name fragments] | [] = all, why}]: the key at `frame` moves
               `amount` of the way to the key at `toward` on the matched controls (after `edits`). Fixes a pop out of a
               hitbox-active frame (check hitstop_snap): the travel moves before the hitbox opens or later in the recovery.
  approved     [{frames, parts, ref (card under cards/), by, date, why}]: poses the owner accepted; load() stops when the
               card's author poses at those frames/parts differ from `ref` (animpipe/locks.py, --unlock part@frame skips)
  manual       {file, by, date, channels, keys, parts: {part: [frames]}}: the owner's hand-keyed layer (`animpipe capture`); the build
               falls back to cards/<kit>/<file> when the sequence and the Saved backup are gone
  rules        {frame_0|knees_front|feet_side_by_side|villain_hand: thresholds}: README rules as checks (checks.py)
  poses[].source / origin  owner pose provenance, checked by animpipe/fidelity.py (source_fidelity, blocking)
  curve        "tangents" (default: sparse keys, flat weighted tangents per spacing profile; every bordering key stops) |
               "spline" (a key on every frame from a curve THROUGH the keys, animpipe/curves.py; `spacing` profiles and
               `ease_out` do not shape it). New variants get "spline" (verbs.v_variant). spline_mode: monotone | catmull_rom
  poses[].hold / poses[].impact (true)  the only keys that stop (flat tangent) in a "spline" build; `holds` [frames] same
  stop_and_go  {window: [a, b] anim frames (default the startup 0..first active), min_cm 3.5, max_ratio 4}: the gate of
               checks.py (blocking on "spline" cards, measure on "tangents" ones); declared holds are skipped, plus any
               `exemptions` frames of check "stop_and_go"
  hitstop_max_cm  per-bone limit of the hitstop_snap check (default 10 cm per anim frame); the check is on for every move
"""
import csv, json, os

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
from animpipe import config as _cfg
REFS = _cfg.DATA
GAME_HZ = 60.0     # the fixed simulation tick (exact 60 Hz since 2026-11-28; it was 62.5): game frames = 60 fps anim frames
PROFILES = {"charge_long", "arrive_1_2", "hold_recoil", "limb_led_recovery", "ease_from", "ease_into"}
CURVES = {"tangents", "spline"}
REQUIRED = ("move", "class", "anim", "fps", "timing_csv", "poses")


UNLOCK = set()    # {(part, frame)} set by `--unlock part@frame` in __main__: the approved guard skips those pairs


def load(path, unlock=None):
    if os.path.isabs(path) or os.path.exists(path):
        full = os.path.abspath(path)
    elif os.path.exists(os.path.join(TOOLS, path)):
        full = os.path.join(TOOLS, path)
    else:
        full = os.path.join(TOOLS, path)
    if not os.path.exists(full):
        import glob
        from animpipe import config as _cfg
        name = path[:-5] if path.endswith('.json') else path
        matches = glob.glob(os.path.join(_cfg.CARDS, '**', f'{name}.json'), recursive=True)
        if matches:
            full = matches[0]
    c = json.load(open(full))
    miss = [k for k in REQUIRED if k not in c]
    if miss:
        raise ValueError(f"card {path}: missing {miss}")
    bad = {p: v for p, v in c.get("spacing", {}).items() if v not in PROFILES}
    if bad:
        raise ValueError(f"card {path}: unknown spacing profiles {bad}")
    if c.get("curve", "tangents") not in CURVES:
        raise ValueError(f"card {path}: curve must be one of {sorted(CURVES)}")
    frames = [p["frame"] for p in c["poses"]]
    if frames != sorted(set(frames)):
        raise ValueError(f"card {path}: pose frames must be unique and ascending: {frames}")
    if c.get("approved"):
        from animpipe import locks
        locks.guard(c, path, UNLOCK if unlock is None else unlock)
    from animpipe import fidelity
    fidelity.guard(c, path)
    return c


def key_frames(c):
    return [p["frame"] for p in c["poses"]]


def hold_keys(c):
    """Key frames declared as held or impact poses (the only flat keys of a "spline" build)."""
    return sorted({int(p["frame"]) for p in c["poses"] if p.get("hold") or p.get("impact")} | {int(f) for f in c.get("holds", [])})


def holds_without_reason(c):
    """Declared holds with no written reason (owner 2026-11-24: a stop is a defect by default, accepted only as intended motion,
    exceptional and declared with its reason). Poses with "hold": true need "hold_reason"; card-level "holds" frames need an
    entry in "hold_reasons" {frame: why}. Impact keys are contact keys (hitstop is the game's), not holds. Returns frames."""
    hr = {str(k): v for k, v in (c.get("hold_reasons") or {}).items()}
    bad = [int(p["frame"]) for p in c["poses"] if p.get("hold") and not str(p.get("hold_reason") or p.get("why") or "").strip()]
    bad += [int(f) for f in c.get("holds", []) if not str(hr.get(str(int(f)), "")).strip()]
    return sorted(set(bad))


def g2k(c, g):
    """0-based game frame -> anim frame (the clip at c.fps samples the 60 Hz game; at 60 fps the map is identity)."""
    return int(round(g * float(c["fps"]) / GAME_HZ))


def windows(c):
    """{startup, active, faf} in 0-based game frames and anim frames, from the CSV."""
    rows = list(csv.DictReader(open(os.path.join(REFS, c["timing_csv"]))))
    act = [int(r["frame"]) - 1 for r in rows if r["active"] == "True"]
    faf = int(c.get("faf_game", len(rows)))
    g = {"startup": [0, act[0] - 1], "active": [act[0], act[-1]], "faf": faf}
    a = {"startup": [g2k(c, x) for x in g["startup"]], "active": [g2k(c, x) for x in g["active"]], "faf": g2k(c, faf)}
    if c.get("anim_active"):
        # owner-given hitbox frames (0-based anim frames) override the CSV: the owner times moves himself (02/11)
        a["active"] = [int(x) for x in c["anim_active"]]; a["startup"] = [0, a["active"][0] - 1]
    return {"game": g, "anim": a}


def to_move_sheet(c):
    """The move_sheets.json entry the checks read (generated, never hand-written)."""
    w = windows(c)["anim"]
    e = {"move": c["class"], "anim": c["anim"], "contact": w["active"], "faf": w["faf"], "hold_window": w["active"],
         "effector": c.get("effector", "middle_01_l"), "reference": c.get("reference", "")}
    e.update(c.get("sheet_extra", {}))
    for ex in c.get("exemptions", []):
        e[f"{ex['check']}_exempt_frames"] = ex["frames"]
    return e


def phase_of(c, f):
    """startup | active | recovery of an anim frame, from the CSV windows."""
    a = windows(c)["anim"]["active"]
    return "startup" if f < a[0] else ("active" if f <= a[1] else "recovery")


def segments(c):
    """[[f0, f1, profile]] for each pair of consecutive poses: the spacing profile of the phase the segment starts in."""
    fr = key_frames(c)
    sp = c.get("spacing", {})
    own = {p["frame"]: p["spacing"] for p in c["poses"] if p.get("spacing")}   # a pose may set the profile of the segment it starts
    return [[a, b, own.get(a) or sp.get(phase_of(c, a), "limb_led_recovery")] for a, b in zip(fr, fr[1:])]
