"""Mission templates, StarCraft CHK constants, and fp: directive parser/validator for StarCraft FP Studio.
Mirrors src/fp_chk.h, src/fp_mission.h, src/fp_support.h, and src/fp_behavior.h."""
import re

CONTROLLERS = {
    0: "Inactive",
    1: "Computer (Game)",
    2: "Occupied",
    3: "Rescue Passive",
    5: "Computer",
    6: "Human",
    7: "Neutral",
}

RACES = {
    0: "Zerg",
    1: "Terran",
    2: "Protoss",
    5: "User Select",
    7: "Inactive",
}

TILESETS = [
    {"id": 0, "name": "Badlands"},
    {"id": 1, "name": "Space Platform"},
    {"id": 2, "name": "Installation"},
    {"id": 3, "name": "Ash World"},
    {"id": 4, "name": "Jungle"},
    {"id": 5, "name": "Desert"},
    {"id": 6, "name": "Ice"},
    {"id": 7, "name": "Twilight"},
]

CONDITIONS = [
    {"id": 22, "name": "Always", "fields": []},
    {"id": 23, "name": "Never", "fields": []},
    {"id": 3, "name": "Bring", "fields": ["group", "unit", "cmp", "count", "location"]},
    {"id": 2, "name": "Command", "fields": ["group", "unit", "cmp", "count"]},
    {"id": 15, "name": "Deaths", "fields": ["group", "unit", "cmp", "count"]},
    {"id": 5, "name": "Kill", "fields": ["group", "unit", "cmp", "count"]},
    {"id": 12, "name": "Elapsed Time", "fields": ["cmp", "count"]},
    {"id": 1, "name": "Countdown Timer", "fields": ["cmp", "count"]},
    {"id": 11, "name": "Switch", "fields": ["extra", "cmp"]},
    {"id": 4, "name": "Accumulate", "fields": ["group", "cmp", "count", "extra"]},
    {"id": 14, "name": "Opponents", "fields": ["group", "cmp", "count"]},
    {"id": 21, "name": "Score", "fields": ["group", "extra", "cmp", "count"]},
    {"id": 6, "name": "Command the Most", "fields": ["unit"]},
    {"id": 7, "name": "Command the Most At", "fields": ["unit", "location"]},
    {"id": 8, "name": "Most Kills", "fields": ["unit"]},
    {"id": 9, "name": "Highest Score", "fields": ["extra"]},
    {"id": 10, "name": "Most Resources", "fields": ["extra"]},
    {"id": 16, "name": "Command the Least", "fields": ["unit"]},
    {"id": 17, "name": "Command the Least At", "fields": ["unit", "location"]},
    {"id": 18, "name": "Least Kills", "fields": ["unit"]},
    {"id": 19, "name": "Lowest Score", "fields": ["extra"]},
    {"id": 20, "name": "Least Resources", "fields": ["extra"]},
]

ACTIONS = [
    {"id": 9, "name": "Display Text Message", "fields": ["text"]},
    {"id": 12, "name": "Set Mission Objectives", "fields": ["text"]},
    {"id": 47, "name": "Comment / fp: Directive", "fields": ["text"]},
    {"id": 1, "name": "Victory", "fields": []},
    {"id": 2, "name": "Defeat", "fields": []},
    {"id": 56, "name": "Draw", "fields": []},
    {"id": 3, "name": "Preserve Trigger", "fields": []},
    {"id": 4, "name": "Wait (ms)", "fields": ["time"]},
    {"id": 13, "name": "Set Switch", "fields": ["group2", "num"]},
    {"id": 14, "name": "Set Countdown Timer", "fields": ["num", "time"]},
    {"id": 54, "name": "Pause Timer", "fields": []},
    {"id": 55, "name": "Unpause Timer", "fields": []},
    {"id": 44, "name": "Create Unit", "fields": ["num", "extra", "group", "location"]},
    {"id": 46, "name": "Order", "fields": ["extra", "group", "location", "num", "group2"]},
    {"id": 22, "name": "Kill Unit", "fields": ["extra", "group"]},
    {"id": 23, "name": "Kill Unit At Location", "fields": ["num", "extra", "group", "location"]},
    {"id": 24, "name": "Remove Unit", "fields": ["extra", "group"]},
    {"id": 25, "name": "Remove Unit At Location", "fields": ["num", "extra", "group", "location"]},
    {"id": 38, "name": "Move Location", "fields": ["group2", "extra", "group", "location"]},
    {"id": 39, "name": "Move Unit", "fields": ["num", "extra", "group", "location", "group2"]},
    {"id": 48, "name": "Give Units to Player", "fields": ["num", "extra", "group", "group2", "location"]},
    {"id": 43, "name": "Set Invincibility", "fields": ["num", "extra", "group", "location"]},
    {"id": 49, "name": "Modify Unit Hit Points", "fields": ["num", "extra", "group", "group2", "location"]},
    {"id": 50, "name": "Modify Unit Energy", "fields": ["num", "extra", "group", "group2", "location"]},
    {"id": 51, "name": "Modify Unit Shield Points", "fields": ["num", "extra", "group", "group2", "location"]},
    {"id": 52, "name": "Modify Resource Amount", "fields": ["num", "group", "group2", "location"]},
    {"id": 53, "name": "Modify Unit Hangar Count", "fields": ["num", "extra", "group", "group2", "location"]},
    {"id": 26, "name": "Set Resources", "fields": ["group", "num", "group2", "extra"]},
    {"id": 27, "name": "Set Score", "fields": ["group", "num", "group2", "extra"]},
    {"id": 45, "name": "Set Deaths", "fields": ["group", "num", "group2", "extra"]},
    {"id": 57, "name": "Set Alliance Status", "fields": ["group", "extra"]},
    {"id": 15, "name": "Run AI Script", "fields": ["group2"]},
    {"id": 16, "name": "Run AI Script At Location", "fields": ["group2", "location"]},
    {"id": 28, "name": "Minimap Ping", "fields": ["location"]},
    {"id": 7, "name": "Transmission", "fields": ["extra", "location", "text", "time"]},
    {"id": 41, "name": "Set Next Scenario", "fields": ["text"]},
]

PLAYER_GROUPS = [
    {"id": 0, "name": "Player 1"}, {"id": 1, "name": "Player 2"}, {"id": 2, "name": "Player 3"},
    {"id": 3, "name": "Player 4"}, {"id": 4, "name": "Player 5"}, {"id": 5, "name": "Player 6"},
    {"id": 6, "name": "Player 7"}, {"id": 7, "name": "Player 8"},
    {"id": 13, "name": "Current Player"}, {"id": 14, "name": "Foes"}, {"id": 15, "name": "Allies"},
    {"id": 16, "name": "Neutral Players"}, {"id": 17, "name": "All Players"},
    {"id": 18, "name": "Force 1"}, {"id": 19, "name": "Force 2"}, {"id": 20, "name": "Force 3"}, {"id": 21, "name": "Force 4"},
]

COMPARISONS = [
    {"id": 0, "name": "At least"},
    {"id": 1, "name": "At most"},
    {"id": 10, "name": "Exactly"},
    {"id": 2, "name": "Is set"},
    {"id": 3, "name": "Is cleared"},
]

MODIFIERS = [
    {"id": 7, "name": "Set to"},
    {"id": 8, "name": "Add"},
    {"id": 9, "name": "Subtract"},
    {"id": 4, "name": "Set (Switch/Enable)"},
    {"id": 5, "name": "Clear (Switch/Disable)"},
    {"id": 6, "name": "Toggle"},
    {"id": 11, "name": "Randomize"},
]

TECHS = [
    {"id": 0, "name": "Stim Packs (Terran)"},
    {"id": 1, "name": "Lockdown (Terran)"},
    {"id": 2, "name": "EMP Shockwave (Terran)"},
    {"id": 3, "name": "Spider Mines (Terran)"},
    {"id": 5, "name": "Tank Siege Mode (Terran)"},
    {"id": 7, "name": "Irradiate (Terran)"},
    {"id": 8, "name": "Yamato Gun (Terran)"},
    {"id": 9, "name": "Cloaking Field (Wraith)"},
    {"id": 10, "name": "Personnel Cloaking (Ghost)"},
    {"id": 11, "name": "Burrowing (Zerg)"},
    {"id": 13, "name": "Spawn Broodlings (Zerg)"},
    {"id": 15, "name": "Plague (Zerg)"},
    {"id": 16, "name": "Consume (Zerg)"},
    {"id": 17, "name": "Ensnare (Zerg)"},
    {"id": 19, "name": "Psionic Storm (Protoss)"},
    {"id": 20, "name": "Hallucination (Protoss)"},
    {"id": 21, "name": "Recall (Protoss)"},
    {"id": 22, "name": "Stasis Field (Protoss)"},
    {"id": 25, "name": "Restoration (Medic)"},
    {"id": 27, "name": "Mind Control (Dark Archon)"},
    {"id": 30, "name": "Optical Flare (Medic)"},
    {"id": 31, "name": "Maelstrom (Dark Archon)"},
    {"id": 32, "name": "Lurker Aspect (Zerg)"},
]

FP_CALLS = ("scan", "drop", "airstrike")


def validate_fp_directive(text, location_names=None):
    """Validate an fp: comment string against fp_support.h + fp_behavior.h syntax."""
    s = (text or "").strip()
    if not s.lower().startswith("fp:"):
        return {"is_fp": False, "valid": True, "directives": [], "errors": []}
    loc_set = set(location_names or [])
    rest = s[3:]
    parts = [p.strip() for p in re.split(r"[;\r\n]+", rest) if p.strip()]
    directives, errors = [], []
    for p in parts:
        toks = p.split()
        cmd = toks[0].lower()
        if cmd == "grant":
            if len(toks) not in (2, 3) or toks[1].lower() not in FP_CALLS:
                errors.append(f"Invalid grant: '{p}' (expected: grant scan|drop|airstrike [N])")
            elif len(toks) == 3 and not toks[2].lstrip("-").isdigit():
                errors.append(f"Invalid grant count in '{p}'")
            else:
                directives.append({"cmd": "grant", "call": toks[1].lower(), "n": int(toks[2]) if len(toks) == 3 else 1})
        elif cmd == "cooldown":
            if len(toks) != 3 or toks[1].lower() not in FP_CALLS or not toks[2].isdigit():
                errors.append(f"Invalid cooldown: '{p}' (expected: cooldown scan|drop|airstrike SECONDS)")
            else:
                directives.append({"cmd": "cooldown", "call": toks[1].lower(), "seconds": int(toks[2])})
        elif cmd in ("fire_rate", "range", "damage"):
            if len(toks) != 2 or not toks[1].isdigit():
                errors.append(f"Invalid {cmd}: '{p}' (expected: {cmd} PERCENT)")
            else:
                directives.append({"cmd": cmd, "percent": int(toks[1])})
        elif cmd == "heal":
            if len(toks) != 1:
                errors.append(f"Invalid heal: '{p}'")
            else:
                directives.append({"cmd": "heal"})
        elif cmd in ("hunt", "hold"):
            loc = p[len(toks[0]):].strip()
            if not loc:
                errors.append(f"Missing location in '{p}'")
            else:
                if location_names is not None and loc not in loc_set:
                    errors.append(f"Unknown location '{loc}' in '{p}'")
                directives.append({"cmd": cmd, "location": loc})
        else:
            errors.append(f"Unknown fp: directive '{p}'")
    return {"is_fp": True, "valid": len(errors) == 0, "directives": directives, "errors": errors}


def apply_template(spec, template_name):
    """Populate a blank map spec with a ready-to-play FP mission template."""
    tw = spec["meta"]["width_tiles"]
    th = spec["meta"]["height_tiles"]
    mw, mh = tw * 32, th * 32
    cx, cy = mw // 2, mh // 2

    if template_name == "spec_ops":
        spec["meta"]["name"] = "New Spec-Ops Raid"
        spec["meta"]["description"] = "Cloak past enemy guards, destroy the relay turret, and reach the evac zone."
        spec["players"][0] = {"slot": 0, "controller": 6, "race": 1, "force": 0}
        spec["players"][7] = {"slot": 7, "controller": 5, "race": 1, "force": 1}
        spec["researched"] = [[0, 10]]  # Personnel Cloaking
        ix, iy = max(160, cx - 420), min(mh - 160, cy + 360)
        ox, oy = min(mw - 200, cx + 380), max(160, cy - 280)
        ex, ey = min(mw - 160, cx + 380), min(mh - 160, cy + 360)
        spec["locations"] = [
            {"id": 1, "name": "FP Hero", "x0": ix - 48, "y0": iy - 48, "x1": ix + 48, "y1": iy + 48, "elevation": 0},
            {"id": 2, "name": "Outpost", "x0": ox - 192, "y0": oy - 192, "x1": ox + 192, "y1": oy + 192, "elevation": 0},
            {"id": 3, "name": "Evac", "x0": ex - 64, "y0": ey - 64, "x1": ex + 64, "y1": ey + 64, "elevation": 0},
        ]
        spec["units"] = [
            {"type": 1, "x": ix, "y": iy, "owner": 0, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 0, "x": cx, "y": cy, "owner": 7, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 0, "x": cx + 36, "y": cy + 20, "owner": 7, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 124, "x": (ox // 32) * 32, "y": (oy // 32) * 32, "owner": 7, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 0, "x": ox - 64, "y": oy + 64, "owner": 7, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 32, "x": ox + 64, "y": oy + 64, "owner": 7, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
        ]
        spec["triggers"] = [
            {
                "players": [0],
                "conditions": [{"type": 22, "location": 0, "group": 0, "count": 0, "unit": 0, "cmp": 0, "extra": 0, "flags": 0}],
                "actions": [
                    {"type": 9, "text": "Cloak (G) and scope (Z) to eliminate the enemy relay turret, then extract at Evac.", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                    {"type": 12, "text": "1. Destroy the Missile Turret\n2. Reach Evac", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                    {"type": 47, "text": "fp: grant scan 2; grant airstrike 1", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                ],
            },
            {
                "players": [0],
                "conditions": [{"type": 15, "location": 0, "group": 7, "count": 1, "unit": 124, "cmp": 0, "extra": 0, "flags": 0}],
                "actions": [
                    {"type": 9, "text": "Relay turret destroyed! Get to Evac.", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                    {"type": 47, "text": "fp: grant drop; heal", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                    {"type": 13, "text": "", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 4, "flags": 0},
                ],
            },
            {
                "players": [0],
                "conditions": [
                    {"type": 11, "location": 0, "group": 0, "count": 0, "unit": 0, "cmp": 2, "extra": 0, "flags": 0},
                    {"type": 3, "location": 3, "group": 13, "count": 1, "unit": 1, "cmp": 0, "extra": 0, "flags": 0},
                ],
                "actions": [
                    {"type": 9, "text": "Extraction complete!", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                    {"type": 1, "text": "", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                ],
            },
        ]
    elif template_name == "squad_assault":
        spec["meta"]["name"] = "New Squad Assault"
        spec["meta"]["description"] = "Lead your squad to destroy the Zerg Hatchery."
        spec["players"][0] = {"slot": 0, "controller": 6, "race": 1, "force": 0}
        spec["players"][7] = {"slot": 7, "controller": 5, "race": 0, "force": 1}
        spec["researched"] = [[0, 0]]  # Stim Packs
        lx, ly = max(192, cx - 420), min(mh - 192, cy + 320)
        bx, by = min(mw - 256, cx + 380), max(192, cy - 320)
        spec["locations"] = [
            {"id": 1, "name": "FP Hero", "x0": lx - 32, "y0": ly - 32, "x1": lx + 32, "y1": ly + 32, "elevation": 0},
            {"id": 2, "name": "FP Squad", "x0": lx - 140, "y0": ly - 140, "x1": lx + 140, "y1": ly + 140, "elevation": 0},
            {"id": 3, "name": "Spawn", "x0": bx - 64, "y0": by + 96, "x1": bx + 64, "y1": by + 192, "elevation": 0},
        ]
        spec["units"] = [
            {"type": 20, "x": lx, "y": ly, "owner": 0, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 0, "x": lx - 56, "y": ly + 24, "owner": 0, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 0, "x": lx + 56, "y": ly + 24, "owner": 0, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 0, "x": lx - 36, "y": ly - 48, "owner": 0, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 34, "x": lx + 36, "y": ly - 48, "owner": 0, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 131, "x": (bx // 32) * 32, "y": (by // 32) * 32 + 16, "owner": 7, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 37, "x": bx - 64, "y": by + 96, "owner": 7, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 37, "x": bx + 64, "y": by + 96, "owner": 7, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
            {"type": 38, "x": bx, "y": by + 112, "owner": 7, "hp": 100, "shields": 100, "energy": 100, "resources": 0, "flags": 0},
        ]
        spec["triggers"] = [
            {
                "players": [0],
                "conditions": [{"type": 22, "location": 0, "group": 0, "count": 0, "unit": 0, "cmp": 0, "extra": 0, "flags": 0}],
                "actions": [
                    {"type": 9, "text": "Lead your squad to destroy the Zerg Hatchery! Use C > 4 to command your squad.", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                    {"type": 12, "text": "Destroy the Zerg Hatchery\nHero must survive", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                    {"type": 47, "text": "fp: grant scan; grant drop; grant airstrike", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                ],
            },
            {
                "players": [0],
                "conditions": [{"type": 15, "location": 0, "group": 7, "count": 1, "unit": 131, "cmp": 0, "extra": 0, "flags": 0}],
                "actions": [
                    {"type": 9, "text": "Hatchery destroyed! Victory!", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                    {"type": 1, "text": "", "location": 0, "wav": 0, "time": 0, "group": 0, "group2": 0, "extra": 0, "num": 0, "flags": 0},
                ],
            },
        ]
    return spec
