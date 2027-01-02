"""Build the 'level8' sub-mod: Legacy of the Silence 8th-level creatures for VCMI.

Usage: python3 -I build_level8_mod.py <LotS.pac> <AmeCre.snd> <zcrtrait.txt> <Creatures cfg dir> <root out dir> <vcmi repo> <hd-remastered content.zip> <tears-of-ashan2 content.zip>
                                      <vcmi repo dir> <hd-remastered content.zip>
Writes <root out>/mods/level8/{mod.json, content/...}.

The creatures are neutral for now; towns get their 8th-level dwellings later (see LOTS_BACKLOG.md in the fork).
Stats come from zcrtrait.txt (row id+35) and Data/Creatures/<id>.cfg, with the balance changes the user accepted.
Abilities VCMI has no bonus for (marked ENGINE below) are listed in the creature description for now.
"""
import colorsys
import json
import os
import re
import shutil
import struct
import sys
import tempfile

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from h3def import Def  # noqa: E402
import lod  # noqa: E402

VERSION = "0.5.0"
SPR = "lotsLevel8"

# LotS id -> (key, LotS town, stat changes, ENGINE ability notes (EN, PL))
CREATURES = {
    265: ("Majesty", "Castle", {}, None),
    266: ("QueenOfForest", "Rampart", {}, None),
    267: ("EscatonsCrystal", "Courtyard", {"spd": 0}, None),
    268: ("LordOfHell", "Inferno", {}, None),
    269: ("DeathLord", "Necropolis", {}, None),
    270: ("ElderDragon", "Dungeon", {"hp": 550, "dmin": 65, "dmax": 80}, None),
    271: ("MegaDragon", "Stronghold", {}, None),
    272: ("Crypted", "Fortress", {}, None),
    273: ("Oracle", "Conflux", {}, None),
    499: ("Judge", "Cathedral", {}, None),
    500: ("DruidLord", "Preserve", {}, None),
    501: ("SwordSaint", "Sanctuary", {}, None),
    502: ("MoonSlayer", "Grove", {}, None),
    503: ("SpectralDragon", "Death Valley", {}, None),
    504: ("ChaosBlader", "Asylum", {}, None),
    505: ("NagaTank", "Forge", {}, ("Regenerates and hits harder whenever a hero casts a spell.",
                                    "Regeneruje się i uderza mocniej, gdy bohater rzuca zaklęcie.")),
    506: ("Sasquatch", "Highlands", {"att": 40}, None),
    507: ("Colossus", "Tower", {}, None),
    508: ("Gynosphinx", "Pavilion", {}, None),
    509: ("EvilSorceress", "Cove", {}, None),
    511: ("Thetis", "Haven", {}, None),
    512: ("DarkLord", "Crypt", {}, None),
    513: ("IceDragon", "Glacier", {"spd": 18}, None),
    542: ("MasterHunter", "Ruins", {}, None),
    543: ("InfernalWitch", "Cetatea", {"spd": 18}, None),
    # Tartarus level 5 from LotS (the LotS Gelugons, renamed: Tartarus of VCMI has its own Gelugons on level 7)
    409: ("FrostSpawn", "Tartarus", {}, ("Steals the target's Speed on attack.",
                                         "Kradnie Szybkość celu przy ataku.")),
    410: ("DeadlySpawn", "Tartarus", {}, ("Steals the target's Flying ability and Speed on attack.",
                                          "Kradnie celowi Latanie i Szybkość przy ataku.")),
}
# creatures that are not of the 8th level: LotS id -> level; and LotS upgrades
LEVELS = {409: 5, 410: 5}
UPGRADES = {409: 410}


def creature_id(lid):
    """VCMI identifier of a ported LotS creature (8th level: lots8<Key>, others lots<level><Key>)."""
    return f"lots{LEVELS.get(lid, 8)}{CREATURES[lid][0]}"

NAMES_EN = {"Colossus": ("Thunderlord", "Thunderlords"), "EscatonsCrystal": ("Philosopher's Stone", "Philosopher's Stones"), "IceDragon": ("Ice Dragon", "Ice Dragons"),
            "FrostSpawn": ("Frost Spawn", "Frost Spawns"), "DeadlySpawn": ("Deadly Spawn", "Deadly Spawns")}
NAMES_PL = {
    "FrostSpawn": ("Mroźny Pomiot", "Mroźne Pomioty"), "DeadlySpawn": ("Śmiertelny Pomiot", "Śmiertelne Pomioty"),
    "Majesty": ("Majestat", "Majestaty"), "QueenOfForest": ("Królowa Lasu", "Królowe Lasu"),
    "EscatonsCrystal": ("Kamień Filozoficzny", "Kamienie Filozoficzne"), "LordOfHell": ("Władca Piekieł", "Władcy Piekieł"),
    "DeathLord": ("Władca Śmierci", "Władcy Śmierci"), "ElderDragon": ("Prastary Smok", "Prastare Smoki"),
    "MegaDragon": ("Megasmok", "Megasmoki"), "Crypted": ("Zakryptowany", "Zakryptowani"),
    "Oracle": ("Wyrocznia", "Wyrocznie"), "Judge": ("Sędzia", "Sędziowie"), "DruidLord": ("Władca Druidów", "Władcy Druidów"),
    "SwordSaint": ("Święty Miecza", "Święci Miecza"), "MoonSlayer": ("Pogromca Księżyca", "Pogromcy Księżyca"),
    "SpectralDragon": ("Widmowy Smok", "Widmowe Smoki"), "ChaosBlader": ("Ostrze Chaosu", "Ostrza Chaosu"),
    "NagaTank": ("Czołg Nagów", "Czołgi Nagów"), "Sasquatch": ("Sasquatch", "Sasquatche"), "Colossus": ("Gromowładny", "Gromowładni"),
    "Gynosphinx": ("Gynosfinks", "Gynosfinksy"), "EvilSorceress": ("Zła Czarodziejka", "Złe Czarodziejki"),
    "Thetis": ("Tetyda", "Tetydy"), "DarkLord": ("Czarny Pan", "Czarni Panowie"), "IceDragon": ("Lodowy Smok", "Lodowe Smoki"),
    "MasterHunter": ("Mistrz Łowów", "Mistrzowie Łowów"), "InfernalWitch": ("Piekielna Wiedźma", "Piekielne Wiedźmy"),
}

# H3 creature flags (CRTRAITS attributes)
F_DOUBLE, F_FLY, F_SHOOT, F_BREATH, F_ALIVE = 0x1, 0x2, 0x4, 0x8, 0x10
F_MIND, F_NOMELEE, F_DOUBLEATK, F_NORET, F_NOMORALE = 0x400, 0x1000, 0x8000, 0x10000, 0x20000
F_UNDEAD, F_ADJ, F_DRAGON = 0x40000, 0x80000, 0x80000000

EXTRA_ABIL = {
    # the enemy can retaliate (the user's list, item 93; the speed theft needs a new build)
    "FrostSpawn": {"return": {"type": "RETURN_AFTER_STRIKE"}, "stealSpeed": {"type": "LOTS_STEAL_SPEED", "val": 2}},
    "DeadlySpawn": {"return": {"type": "RETURN_AFTER_STRIKE"}, "stealSpeed": {"type": "LOTS_STEAL_SPEED", "val": 2},
                    "stealFlight": {"type": "LOTS_STEAL_FLIGHT"}},  # item 93
    "Majesty": {"retaliation": {"type": "UNLIMITED_RETALIATIONS"}, "firstStrike": {"type": "FIRST_STRIKE"}},
    # aimed mode: 3 shots at the chosen unit; second mode (the alternative action in battle): the volley spell,
    # 5 shots at random enemies; like the Bounty Hunter she answers shooters, before their shot
    "QueenOfForest": {"shootsThrice": {"type": "ADDITIONAL_ATTACK", "val": 2}, "firstStrike": {"type": "FIRST_STRIKE"},
                      "noDistance": {"type": "NO_DISTANCE_PENALTY"},
                      "rangedRetaliation": {"type": "RANGED_RETALIATION"},
                      "retaliation": {"type": "UNLIMITED_RETALIATIONS"},
                      "freeShooting": {"type": "FREE_SHOOTING"},
                      "noMelee": None,
                      "volley": {"type": "SPELLCASTER", "subtype": "spell.lotsQueenVolley", "val": 0},
                      "volleyCasts": {"type": "CASTS", "val": 99}},
    # Philosopher's Stone (was Escaton's Crystal): cannot move, shoots the target of every attacking ally
    "EscatonsCrystal": {"noDistance": {"type": "NO_DISTANCE_PENALTY"}, "resonance": {"type": "LOTS_JOINS_ALLY_ATTACKS"}},
    "DeathLord": {"fly": {"type": "FLYING", "subtype": "movementTeleporting"}, "age": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.age", "val": 100, "addInfo": [2, 0]}},
    # absolute magic protection, and no damage from spells (the user's list, item 22)
    "ElderDragon": {"immune": {"type": "LEVEL_SPELL_IMMUNITY", "val": 5, "addInfo": 1},
                    "spellProof": {"type": "SPELL_DAMAGE_REDUCTION", "subtype": "spellSchool.any", "val": 100}},
    # three hexes in front like the Cerberus, and the breath to the second hex like dragons
    # breath reaching 3 hexes (item 23): the 2 hexes behind the target too
    "MegaDragon": {"threeHeads": {"type": "THREE_HEADED_ATTACK"},
                   "breath": {"type": "MULTIHEX_UNIT_ATTACK", "addInfo": ["FF", "FFF"],
                              "description": "{Zionięcie}\nZionięcie trafia też dwa pola za celem."},
                   # Devour Ally (the user, 20.12): walks up to a living ally, eats it (no corpse) and heals by its
                   # whole health, raising its own fallen (like Sacrifice); takes the turn
                   "devourAlly": {"type": "SPELLCASTER", "subtype": "spell.lotsDevourAlly", "val": 0},
                   "devourAllyCasts": {"type": "CASTS", "val": 99},
                   "devourAllyApproach": {"type": "LOTS_APPROACH_CAST", "subtype": "spell.lotsDevourAlly", "hidden": True}},
    "Oracle": {"noDistance": {"type": "NO_DISTANCE_PENALTY"}, "fly": {"type": "FLYING", "subtype": "movementTeleporting"},
               # item 31: summons 15 elementals of the chosen kind per Oracle, 2 summons per battle in all (shared
               # limit, addInfo group 31), takes the turn
               "summonPower": {"type": "CREATURE_SPELL_POWER", "val": 1500, "hidden": True},
               **{f"summon{k}": {"type": "SPELLCASTER", "subtype": f"spell.lotsOracleSummon{k}", "val": 0} for k in ("Fire", "Water", "Earth", "Air")},
               **{f"summon{k}Limit": {"type": "LOTS_SPELL_CASTS_LIMIT", "subtype": f"spell.lotsOracleSummon{k}", "val": 2, "addInfo": 31, "hidden": True}
                  for k in ("Fire", "Water", "Earth", "Air")},
               # strike at any hex: every enemy within 3 hexes takes one shot of the Oracle; no limit
               "strike": {"type": "SPELLCASTER", "subtype": "spell.lotsOracleStrike", "val": 0},
               "strikeCasts": {"type": "CASTS", "val": 99}},
    # the first 3 hits of a battle deal no damage; defending gives back 2 charges (fork: LOTS_HIT_SHIELD)
    "Crypted": {"hitShield": {"type": "LOTS_HIT_SHIELD", "val": 3}, "hitShieldDefend": {"type": "LOTS_HIT_SHIELD_DEFEND", "val": 1}},  # item 29: defending gives back 1 charge
    # Mark of Hell after every attack: the target takes 25% more damage for 3 turns
    "LordOfHell": {"hellMark": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.lotsHellMark", "val": 100,
                                "addInfo": [0, 0, -1]}},
    "SpectralDragon": {"fly": {"type": "FLYING"}, "raise": {"type": "LOTS_RAISE_KILLED"}},
    "Judge": {"execute": {"type": "LOTS_EXECUTE", "val": 20}},
    # Infernal Witch: chain attack (3 more stacks, half damage each jump); bleeding targets burn for their bleeding
    "InfernalWitch": {"chain": {"type": "LOTS_CHAIN_ATTACK", "val": 3}, "burningBlood": {"type": "LOTS_BLEED_FIRE"}},
    # Thetis: shield equal to the damage it deals, absorbing damage; can give the shield to an ally without
    # losing its turn
    "Thetis": {"guardianShield": {"type": "LOTS_SHIELD_FROM_DAMAGE", "val": 100},
               "shieldTransfer": {"type": "SPELLCASTER", "subtype": "spell.lotsShieldTransfer", "val": 0},
               "shieldTransferCasts": {"type": "CASTS", "val": 99}},
    "DruidLord": {f"nature{n}": {"type": "LOTS_RANDOM_SPELL_AFTER_SHOT", "subtype": f"spell.lotsNature{n}", "val": 0}
                  for n in ("Strike", "Meteor", "Burst", "Lightning")} | {
                  f"power{n}": {"type": "SPECIFIC_SPELL_POWER", "subtype": f"spell.lotsNature{n}", "val": v}
                  for n, v in (("Strike", 400), ("Meteor", 200), ("Burst", 150), ("Lightning", 50))},
    "SwordSaint": {"summon": {"type": "SPELLCASTER", "subtype": "spell.lotsSummonSwords", "val": 0},
                   "summonCasts": {"type": "CASTS", "val": 99},
                   "summonPower": {"type": "CREATURE_SPELL_POWER", "val": 100},
                   "swordsJoin": {"type": "LOTS_SUMMONS_JOIN_ATTACK", "subtype": "creature.lotsSpiritSword"}},
    "MoonSlayer": {"volley": {"type": "LOTS_ALLIED_VOLLEY"}},
    "ChaosBlader": {"extraTargets": {"type": "LOTS_RANDOM_EXTRA_TARGETS", "val": 2},
                    "rangedRetaliation": {"type": "RANGED_RETALIATION"},
                    # Asylum: every creature of the faction has neutral morale and is immune to mind spells
                    "noMorale": {"type": "NO_MORALE"}, "noMind": {"type": "MIND_IMMUNITY"}},
    "NagaTank": {"jousting": {"type": "JOUSTING", "val": 5}},
    "Sasquatch": {"ignoreDefense": {"type": "ENEMY_DEFENCE_REDUCTION", "val": 100},
                  "stun": {"type": "LOTS_NO_RETALIATION_AFTER_HIT"},
                  "alwaysRetaliates": {"type": "LOTS_IGNORES_RETALIATION_BLOCK"}},
    # Thunderlord: Chain Lightning (expert) after every melee and ranged attack, and as his own spell; his side is
    # immune to Chain Lightning, so the chain jumps over allies and hits only enemies
    "Colossus": {"ignoreDefense": None,
                 "chainAfterAttack": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.lotsThunderChain", "val": 100,
                                      "addInfo": [3, 0, -1]},
                 "chainCaster": {"type": "SPELLCASTER", "subtype": "spell.chainLightning", "val": 3},
                 "chainCasts": {"type": "CASTS", "val": 3},
                 "spellPower": {"type": "CREATURE_SPELL_POWER", "val": 300},
                 "alliesImmune": {"type": "SPELL_IMMUNITY", "subtype": "spell.chainLightning",
                                  "propagator": "BATTLE_WIDE", "propagationUpdater": "BONUS_OWNER_UPDATER",
                                  "limiters": ["noneOf", "OPPOSITE_SIDE"],
                                  "description": "All units on the Thunderlord's side are immune to Chain Lightning."},
                 "alliesImmuneWeak": {"type": "SPELL_IMMUNITY", "subtype": "spell.lotsThunderChain",
                                      "propagator": "BATTLE_WIDE", "propagationUpdater": "BONUS_OWNER_UPDATER",
                                      "limiters": ["noneOf", "OPPOSITE_SIDE"], "hidden": True},
                 # the Thunderlord itself (the propagated immunity did not always cover it; the user saw it hurt)
                 "selfImmune": {"type": "SPELL_IMMUNITY", "subtype": "spell.chainLightning", "hidden": True},
                 "selfImmuneWeak": {"type": "SPELL_IMMUNITY", "subtype": "spell.lotsThunderChain", "hidden": True}},
    # Gynosphinx: berserk on attack, double damage while berserk; can put itself in berserk for its next turn
    "Gynosphinx": {"berserk": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.berserk", "val": 100, "addInfo": [1, 0]},
                   "berserkFury": {"type": "LOTS_BERSERK_DAMAGE", "val": 100},
                   "selfBerserk": {"type": "SPELLCASTER", "subtype": "spell.lotsSelfBerserk", "val": 0},
                   "selfBerserkCasts": {"type": "CASTS", "val": 99}},
    # once per turn, when hit: leaves a clone and moves to a random place (fork: LOTS_HIT_CLONE)
    "EvilSorceress": {"hitClone": {"type": "LOTS_HIT_CLONE"}, "poison": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.poison", "val": 100, "addInfo": [2, 0]}},
    "DarkLord": {"retaliation": {"type": "UNLIMITED_RETALIATIONS"}, "drain": {"type": "LIFE_DRAIN", "val": 100}},
    # Ice Dragon: marks a place (without losing its turn); after each of its actions a blizzard strikes there
    # (enemies within 2 hexes, 50 damage per Ice Dragon)
    "IceDragon": {"immune": {"type": "LEVEL_SPELL_IMMUNITY", "val": 3},  # spells of levels 1-3 only (item 73)
                  "blizzardMark": {"type": "SPELLCASTER", "subtype": "spell.lotsBlizzardMark", "val": 0},
                  "blizzardMarkCasts": {"type": "CASTS", "val": 99},
                  "blizzard": {"type": "LOTS_STORM_ON_ACTION", "subtype": "spell.lotsBlizzardStorm", "val": 0},
                  "blizzardPower": {"type": "SPECIFIC_SPELL_POWER", "subtype": "spell.lotsBlizzardStorm", "val": 50}},
    # Master Hunter: every shot also kills one target creature per 4 Master Hunters
    "MasterHunter": {"noDistance": {"type": "NO_DISTANCE_PENALTY"}, "noWall": {"type": "NO_WALL_PENALTY"},
                     "precision": {"type": "LOTS_PRECISION_KILL", "val": 25}},
}
TELEPORTERS = {"DeathLord", "Oracle"}  # LotS teleport: flying is the closest VCMI ability


def snd_entries(path):
    with open(path, "rb") as f:
        n = struct.unpack("<I", f.read(4))[0]
        out = {}
        for _ in range(n):
            e = f.read(48)
            name = e[:40].split(b"\0")[0].decode("latin-1")
            off, size = struct.unpack("<II", e[40:48])
            out[name.lower()] = (name, off, size)
        return out


def snd_extract(path, entries, name, dst):
    e = entries.get(name.lower())
    if not e:
        return False
    with open(path, "rb") as f:
        f.seek(e[1])
        data = f.read(e[2])
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "wb") as o:
        o.write(data)
    return True


def read_cfg(path):
    out = {}
    if not os.path.exists(path):  # LotS has no cfg for most creatures of levels 1-7: plain living creature
        return {"Flags": str(F_ALIVE)}
    for line in open(path, encoding="latin-1"):
        if "=" in line:
            k, v = line.strip().split("=", 1)
            out[k.strip()] = v.strip()
    return out


def icy_palette_def(src, dst, hue=0.55):
    """Copy a DEF with its palette shifted towards ice blue, or another hue (indices 0-7 are special and kept)."""
    data = bytearray(open(src, "rb").read())
    for i in range(8, 256):
        o = 16 + i * 3
        r, g, b = data[o] / 255, data[o + 1] / 255, data[o + 2] / 255
        h, light, s = colorsys.rgb_to_hls(r, g, b)
        h = hue
        s = min(1.0, s * 0.7 + 0.1)
        light = min(1.0, light * 1.08 + 0.05)
        nr, ng, nb = colorsys.hls_to_rgb(h, light, s)
        data[o:o + 3] = bytes((int(nr * 255), int(ng * 255), int(nb * 255)))
    open(dst, "wb").write(data)


def icy_image(img, hue=0.55):
    a = np.array(img.convert("RGBA")).astype(np.float32) / 255
    out = a.copy()
    for y in range(a.shape[0]):
        for x in range(a.shape[1]):
            r, g, b, al = a[y, x]
            h, light, s = colorsys.rgb_to_hls(r, g, b)
            nr, ng, nb = colorsys.hls_to_rgb(hue, min(1, light * 1.08 + 0.05), min(1, s * 0.7 + 0.1))
            out[y, x, :3] = (nr, ng, nb)
    return Image.fromarray((out * 255).astype(np.uint8))


def def_shift_x(path, dx):
    """Moves every frame of a DEF by dx pixels (the left margin of each frame header)."""
    import struct
    b = bytearray(open(path, "rb").read())
    nb = struct.unpack_from("<I", b, 12)[0]
    o, offs = 16 + 768, set()
    for _ in range(nb):
        cnt = struct.unpack_from("<I", b, o + 4)[0]
        o += 16 + 13 * cnt
        offs.update(struct.unpack_from(f"<{cnt}I", b, o))
        o += 4 * cnt
    for f in offs:
        lm = struct.unpack_from("<I", b, f + 24)[0]
        struct.pack_into("<I", b, f + 24, max(0, lm + dx))
    open(path, "wb").write(bytes(b))


def key_cyan(img):
    a = np.array(img.convert("RGBA"))
    cyan = (a[..., 0] == 0) & (a[..., 1] == 255) & (a[..., 2] == 255)
    a[cyan, 3] = 0
    return Image.fromarray(a)


# core town -> (creature key, LotS town index for building names)
CORE_TOWNS = {
    "castle": ("Majesty", 0),
    "rampart": ("QueenOfForest", 1),
    "inferno": ("LordOfHell", 3),
    "necropolis": ("DeathLord", 4),
    "dungeon": ("ElderDragon", 5),
    "conflux": ("Oracle", 8),
}
BUILDING_EN = {0: "General's Statue", 1: "Guardian of Souls", 3: "Eye of Hell", 4: "Prison of Souls",
               5: "Earth Guardian", 8: "Aurora"}
BUILDING_PL = {0: "Pomnik Generała", 1: "Strażnik Dusz", 3: "Oko Piekła", 4: "Więzienie Dusz",
               5: "Strażnik Ziemi", 8: "Zorza"}
DWELLING8_COST = {"gold": 30000, "wood": 40, "ore": 40, "mercury": 25, "sulfur": 25, "crystal": 25, "gems": 25}  # the user, 26.12 (was 50000 / 60 / 30)
# hall icon animations: core name and the Tears of Ashan replacement
HALL_ICONS = {"castle": ["HALLCSTL", "town-screen/castle/HALLCSTL", "town-screen/castle/ALTHALLCSTL"],
              "rampart": ["HALLRAMP", "town-screen/rampart/ALTHALLRMT"],
              "inferno": ["HALLINFR", "town-screen/inferno/ALTHALLINFR"],
              "necropolis": ["HALLNECR", "town-screen/necropolis/ALTHALLNECR"],
              "dungeon": ["HALLDUNG", "town-screen/dungeon/AltHallDung"],
              "conflux": ["HALLELEM", "town-screen/conflux/AltHallElem"]}
# levels where Tears of Ashan 2 adds an alternative dwelling "dwellingLvl<n>B"
# (its conflux.json is not valid JSON, so VCMI skips it and Conflux stays as in core)
TOA_ALT_LEVELS = {"castle": [7], "rampart": [4], "inferno": [5, 6], "necropolis": [4], "dungeon": [5], "conflux": []}
# where the 8th-level dwelling goes in the hall: (row, band) - the 8th-level dwelling is added at the end of
# that 1-based row; band = (source town background, source row) pasted over that row of the town's hall
# background, so the painted frames match the new number of slots.
# Inferno has no free slot: the Cages go into the Kennels slot (as the user asked) and the dwelling takes theirs.
HALL_PLACE = {"castle": (3, ("fortress", 3)), "rampart": (5, ("rampart", 4)), "necropolis": (5, ("necropolis", 4)),
              "dungeon": (3, ("dungeon", 4)), "conflux": (5, ("dungeon", 4)), "inferno": ("horde2", None)}
# towns whose own hall background can't be used (Conflux: Tears of Ashan 2 skips it) take the one of a
# town with the same rows (Dungeon: 4, 4, 3, 4, 4 slots), with the band pasted as above
HALL_BASE_BG = {"conflux": "dungeon"}
HALL_ROW_Y = lambda r: 30 + 104 * (r - 1)  # noqa: E731  top of a hall row band in an 800x600 background


def load_vcmi_json(path):
    return load_vcmi_text(open(path, encoding="utf-8-sig").read())


def load_vcmi_text(t):
    t = t.lstrip("\ufeff")
    res, i, ins = [], 0, False
    while i < len(t):
        c = t[i]
        if ins:
            res.append(c)
            if c == "\\":
                res.append(t[i + 1])
                i += 1
            elif c == '"':
                ins = False
        elif c == '"':
            ins = True
            res.append(c)
        elif t.startswith("//", i):
            j = t.find("\n", i)
            i = len(t) if j < 0 else j
            continue
        elif t.startswith("/*", i):
            i = t.find("*/", i) + 2
            continue
        else:
            res.append(c)
        i += 1
    return json.loads(re.sub(r",(\s*[}\]])", r"\1", "".join(res)), strict=False)


# 8th-level dwellings for the other towns, one sub-mod each that depends on the town's mod (so it is off when
# the town is). The engine of the LotS fork does the rest: requirements ("lotsRequiresAllDwellings"), hall slot,
# town-screen picture (in place of the grail) and hall icon (grail icon with the creature's portrait).
# sub-mod -> (town mod, faction, creature as "scope:id", LotS creature key or None, extra dependencies)
GENERIC_TOWNS = {
    "cathedral": ("cathedral-town", "cathedral", None, "Judge", []),
    "preserve": ("preserve-town", "preserve", None, "DruidLord", []),
    "sanctuary": ("retreat-town", "retreat", None, "SwordSaint", []),
    "grove": ("grove", "grove", None, "MoonSlayer", []),
    "deathvalley": ("death-valley-town", "deathvalley", None, "SpectralDragon", []),
    "asylum": ("asylum-town", "asylum", None, "ChaosBlader", []),
    "pavilion": ("new-pavilion", "pavilion", None, "Gynosphinx",
                 ["new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh"]),
    "cove": ("hota.cove", "cove", None, "EvilSorceress", []),
    "haven": ("haven-town", "haven", None, "Thetis", []),
    "crypt": ("legacy-of-the-silence.crypt", "lotsCrypt", None, "DarkLord", []),
    "glacier": ("ark-town", "ark", None, "IceDragon", []),
    "ruins": ("ruins-town", "ruins", None, "MasterHunter", []),
    "courtyard": ("courtyard", "courtyard", None, "EscatonsCrystal", []),
    "kremlin": ("kremlin-town2", "kremlin", "kremlin-town2:rusVolot", None, []),
    "cradle": ("cradle-town", "cradle", "cradle-town:cradle_lvl8", None, []),
    "abyss": ("abyss-town", "abyss", "abyss-town:abKrakken", None, []),  # "Czerwie głębinowe"
    # the upgraded dragons of the dwelling the town no longer uses (level 7 has the Juggernauts)
    "farriery": ("farriery-town", "farriery", "farriery-town:falv7up", None, ["new-monsters-pack.extra-creature-pack"]),  # "Hydrauliczne smoki"
    "fairy": ("fairy-town", "fairy", "new-monsters-pack.flugel:flugel", None, ["new-monsters-pack.flugel", "retreat-town"]),  # Latawica; Sanctuary deer models
    "nevermore": ("nevermore-town", "nevermore", "new-monsters-pack.axolotl-creatures-pack:shadowLord", None,
                  ["new-monsters-pack.axolotl-creatures-pack"]),
    # Dragon Mech of the Tears of Ashan Forge (vcmi-mods/tears-of-ashan, mods/toa-forge-town), defined by this sub-mod
    "forge": ("forge", "forge", "lotsDragonMech", None, []),
    "bulwark": ("hota.bulwark", "bulwark", "new-monsters-pack.axolotl-creatures-pack:centamonthHunter", None,
                ["new-monsters-pack.axolotl-creatures-pack"]),
}
GENERIC_NAMES = {  # (English, Polish) dwelling names for the VCMI creatures
    "kremlin": ("Volot Hill", "Wzgórze Wołotów"),
    "cradle": ("Throne of the Stars", "Tron Gwiazd"),
    "abyss": ("Abyssal Rift", "Rozpadlina Czerwi"),
    "farriery": ("Great Hydraulic Hangar", "Wielki Hangar Hydrauliczny"),
    "fairy": ("Sky Kite Spire", "Iglica Latawic"),
    "nevermore": ("Hall of Shadows", "Sala Cieni"),
    "bulwark": ("Hunting Grounds", "Tereny Łowieckie"),
}


# Tartarus as the user wants it: level 5 the LotS creatures, the old levels 5 and 6 one level up, the Beelzebubs
# (old upgraded level 7) on level 8; the Ice Barons are no longer used. Stats accepted by the user; costs of tiers
# 6-7 brought to the other towns (accepted 19.12; tier 7 with crystal, the Tartarus silo resource).
TARTARUS_STATS = {
    "tartarc9": {"cost": {"gold": 850}, "level": 6, "attack": 15, "defense": 13, "hitPoints": 85, "damage": {"min": 10, "max": 25}, "speed": 7, "growth": 2},
    "tartarc10": {"cost": {"gold": 1100}, "level": 6, "attack": 18, "defense": 14, "hitPoints": 90, "damage": {"min": 15, "max": 25}, "speed": 9, "growth": 2},
    "tartarca": {"cost": {"gold": 2500, "crystal": 1}, "level": 7, "attack": 20, "defense": 18, "hitPoints": 160, "damage": {"min": 30, "max": 40}, "speed": 10, "growth": 1},
    "tartarcab": {"cost": {"gold": 3500, "crystal": 2}, "level": 7, "attack": 24, "defense": 20, "hitPoints": 200, "damage": {"min": 35, "max": 45}, "speed": 13, "growth": 1},
    "tartarcd": {"level": 8, "attack": 32, "defense": 30, "hitPoints": 480, "damage": {"min": 50, "max": 65}, "speed": 15, "growth": 1},
}


def write_tartarus(base, scope):
    d = os.path.join(base, "mods", "tartarus")
    cfg = os.path.join(d, "content", "config", "lots", "level8tartarus")
    os.makedirs(cfg, exist_ok=True)
    t5 = [f"{scope}:{creature_id(409)}", f"{scope}:{creature_id(410)}"]
    towns = {"tartarus-town:tartarus": {"town": {
        "creatures": {
            "modify@5": t5,  # VCMI indexes are 1-based
            "modify@6": ["tartarc9", "tartarc10"],
            "modify@7": ["tartarca", "tartarcab"],
            "append": ["tartarcd"],  # one more level, like the other towns' 8th-level patches
        },
        "buildings": {"dwellingLvl8": {
            "name": "Heart of Coldness", "description": "Allows you to recruit Beelzebubs.",
            "cost": DWELLING8_COST, "lotsRequiresAllDwellings": True,
        }},
    }}}
    crs = {f"tartarus-town:{k}": dict(v) for k, v in TARTARUS_STATS.items()}
    crs["tartarus-town:tartarcd"]["abilities"] = BEELZEBUB_ABILITIES
    json.dump(BEELZEBUB_SPELLS, open(os.path.join(cfg, "spells.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    for lid in (409, 410):
        crs[f"{scope}:{creature_id(lid)}"] = {"faction": "tartarus"}
    texts_pl = {}
    apply_town_lineup("tartarus", scope, "tartarus", crs, towns["tartarus-town:tartarus"]["town"], texts_pl)
    json.dump(towns, open(os.path.join(cfg, "towns.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    json.dump(crs, open(os.path.join(cfg, "creatures.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    json.dump({**texts_pl, f"building.{scope}.tartarus.tartarus.dwellingLvl8.name": "Serce Zimna",
               f"building.{scope}.tartarus.tartarus.dwellingLvl8.description": "Pozwala rekrutować Beelzebuby.",
               f"spell.{scope}.tartarus.lotsBeelzebubPull.name": "Przyciągnięcie",
               **{f"spell.{scope}.tartarus.lotsBeelzebubPull.description.{lv}":
                  "Wybrany wróg zostaje przeniesiony przed Beelzebuba, który go atakuje (bez kontrataku)."
                  for lv in ("none", "basic", "advanced", "expert")},
               "creatures.tartarus-town.tartarcd.bonus.blizzard":
                   "{Śnieżyca}\nOd początku bitwy wszyscy wrogowie mają -2 do szybkości, a wrodzy strzelcy zadają o 50% mniejsze obrażenia."},
              open(os.path.join(cfg, "polish.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    json.dump({
        "name": "Tartarus: LotS levels 5-8",
        "description": "Tartarus with the LotS creatures on level 5, the old levels 5 and 6 one level up and the "
                       "Beelzebubs on level 8 (needs the LotS fork of VCMI).",
        "polish": {"name": "Tartar: poziomy 5-8 jak w LotS",
                   "description": "Tartar z jednostkami LotS na 5. poziomie, dawnymi poziomami 5 i 6 o poziom wyżej "
                                  "i Beelzebubami na 8. poziomie (wymaga wersji VCMI z LotS).",
                   "translations": ["config/lots/level8tartarus/polish.json"]},
        "version": VERSION, "author": "Port of Legacy of the Silence (kongsuni)", "modType": "Creatures",
        "depends": ["tartarus-town"],
        "softDepends": LATE_PATCHERS,
        "factions": ["config/lots/level8tartarus/towns.json"],
        "creatures": ["config/lots/level8tartarus/creatures.json"],
        "spells": ["config/lots/level8tartarus/spells.json"],
        "heroes": ["config/lots/level8tartarus/heroes.json"],
    }, open(os.path.join(d, "mod.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    json.dump(TOWN_LINEUPS["tartarus"]["heroes"], open(os.path.join(cfg, "heroes.json"), "w", encoding="utf-8"),
              ensure_ascii=False, indent="\t")


# Beelzebub (LotS): picks an enemy, which is teleported in front of it and struck without retaliation (no limit);
# Blizzard (the user's idea): from the start of the battle all enemies -2 Speed, enemy shooters deal 50% less damage
BEELZEBUB_ABILITIES = {
    "lotsPull": {"type": "SPELLCASTER", "subtype": "spell.lotsBeelzebubPull", "val": 0},
    "lotsPullCasts": {"type": "CASTS", "val": 99},
    # its Summon Gelugon stays: once per battle, on any terrain (the snow-only cast is removed)
    "spellpointsSnow": None,
    "gelugonOnce": {"type": "LOTS_SPELL_CASTS_LIMIT", "subtype": "spell.tarability9", "val": 1},
    "blizzard": {"type": "GENERAL_DAMAGE_REDUCTION", "subtype": "damageTypeRanged", "val": 50,
                 "propagator": "BATTLE_WIDE", "propagationUpdater": "BONUS_OWNER_UPDATER",
                 "limiters": ["noneOf", "OPPOSITE_SIDE"],
                 "description": "{Blizzard}\nFrom the start of the battle all enemies have -2 Speed and enemy shooters deal 50% less damage."},
    "blizzardSpeed": {"type": "STACKS_SPEED", "val": -2, "propagator": "BATTLE_WIDE",
                      "propagationUpdater": "BONUS_OWNER_UPDATER", "limiters": ["OPPOSITE_SIDE"], "hidden": True},
}
BEELZEBUB_SPELLS = {"lotsBeelzebubPull": {
    "type": "ability", "name": "Pull", "targetType": "CREATURE", "level": 0, "power": 1,
    "school": {"air": False, "earth": False, "fire": False, "water": False},
    "defaultGainChance": 0, "gainChance": {}, "animation": {}, "sounds": {"cast": "TELPTOUT"},
    "graphics": {"iconEffect": "lotsSpellIcons/lotsBeelzebubPull"}, "flags": {"negative": True, "damage": True}, "targetCondition": {},
    "levels": {"base": {"range": "0", "power": 0, "cost": 0,
                        "description": "The chosen enemy is teleported in front of the Beelzebub, which strikes it (no retaliation).",
                        "battleEffects": {"pull": {"type": "core:lotsPull"}}},
               "none": {}, "basic": {}, "advanced": {}, "expert": {}},
}}


LATE_PATCHERS = ["tears-of-ashan2", "hota", "hirki-plus-patch", "legacy-of-the-silence.town-tweaks"]
ASSETS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets", "level8")

# Towns whose mod put a second level-7 creature in the 8th slot (Factory: Dreadnoughts, Highlands: Amazons).
# That dwelling becomes an alternative level-7 dwelling, excluding the original one (only one of the two can be
# built: a town has one slot per level), and the 8th slot gets the real 8th-level creature.
# Ids 50/57 are the level-7 dwellings of upgrade index 2/3, so they give creatures 3 and 4 of level 7.
ALT8_TOWNS = {
    "factory": {
        "mod": "hota.factory", "faction": "factory", "extra": ["new-monsters-pack.extra-creature-pack"],
        "level7": ["hotaCouatl", "crimsonCouatl", "hotaDreadnought", "hotaJuggernaut"],
        "level7req": ["allOf", ["dwellingLvl5"], ["mageGuild1"]],
        "alt": ("Gantry", "Suwnica", "Dreadnoughts", "Dreadnoughty", {"gold": 10000, "ore": 20, "crystal": 20}, ["dwellingLvl6"]),
        "altUp": ("Upg. Gantry", "Ulepszona Suwnica", "Juggernauts", "Juggernauty", {"gold": 15000, "ore": 10, "crystal": 20}, ["marketplace"]),
        "struct": {"animation": "hota/factory/town/buildings/TBFadw_7", "area": "hota/factory/town-screen/buildings-area/TZFadw_7",
                   "border": "hota/factory/town-screen/buildings-border/TOFadw_7", "x": 427, "y": 181, "z": 2},
        "structUp": {"animation": "hota/factory/town/buildings/TBFaup_7", "area": "hota/factory/town-screen/buildings-area/TZFaup_7",
                     "border": "hota/factory/town-screen/buildings-border/TOFaup_7", "x": 427, "y": 162, "z": 2},
        "row5": [["dwellingLvl5", "dwellingUpLvl5"], ["dwellingLvl6", "dwellingUpLvl6"], ["dwellingLvl7", "dwellingUpLvl7"]],
        "level8": ("new-monsters-pack.extra-creature-pack:expTRex", None, ("Tyrant Lair", "Legowisko Tyrana", "T-Rexes", "T-Reksy")),
        # hall icons: the old 8th-level frames for the new ids, and frame 150 the grail with the new creature
        "icons": "hota/factory/town/townhall/town-hall",
        "iconAlt": {"defFile": "hota/factory/town/townhall/town-hall.def", "frames": (150, 151)},
        "grail": "factory-grail.png", "portrait": "trex-small.png",
        "hallBg": ("factory-hallbg.png", None, None),
    },
    "highlands": {
        "mod": "highlands-town", "faction": "highlands", "extra": [],
        "level7": ["bsfafnir", "demonicfafnir", "amazonHigh", "valkyrieHigh"],
        "level7req": ["allOf", ["mageGuild1"], ["dwellingLvl5"]],
        "alt": ("Hall of Valhalla", "Sala Walhalli", "Amazons", "Amazonki", {"gems": 15, "ore": 10, "gold": 15000},
                ["allOf", ["dwellingLvl6"], ["blacksmith"]]),
        "altUp": ("Upg. Hall of Valhalla", "Ulepszona Sala Walhalli", "Valkyries", "Walkirie",
                  {"wood": 10, "gems": 15, "ore": 10, "gold": 15000}, None),
        "struct": {"animation": "highlands/town-screen/buildings/TBFGdw_6E", "area": "highlands/town-screen/buildings-area/TZFGdw_6E",
                   "border": "highlands/town-screen/buildings-border/TOFGdw_6E", "x": 0, "y": 0},
        "structUp": {"animation": "highlands/town-screen/buildings/TBFGup_6E", "area": "highlands/town-screen/buildings-area/TZFGup_6E",
                     "border": "highlands/town-screen/buildings-border/TOFGup_6E", "x": 0, "y": 0},
        "row5": [["dwellingLvl5", "dwellingUpLvl5"], ["dwellingLvl6", "dwellingUpLvl6"], ["dwellingLvl7", "dwellingUpLvl7"]],
        "level8": (None, "Sasquatch", ("Sasquatch Cave", "Jaskinia Sasquatchy", "Sasquatches", "Sasquatche")),
        "icons": "highlands/town-hall",
        "iconAlt": {"files": ("highlands/town-hall/VAL01.png", "highlands/town-hall/VAL02.png")},
        "grail": "highlands-grail.png", "portrait": None,
        # the 8th-level dwelling goes to the third row (4 slots): its painted frames are taken from the fourth row
        "hallBg": ("highlands-hallbg.png", 4, [2]),  # row 2 has 4 slots (Circle of Runes); no 8th level any more
    },
    # Cetatea (the user's plan): levels 1-7 as now, plus an exclusive level-7 alternative with the LotS level 7
    # (Arbiters / Proxies, LotS creatures 540/541, defined by this sub-mod), level 8 the LotS Infernal Witch
    "cetatea": {
        "mod": "cetatea-town", "faction": "cetatea", "extra": [], "after": ["legacy-of-the-silence.town-tweaks.cetatea-lineup"],
        "level7": ["cetatea-town:neutralZotz", "cetatea-town:neutralCamazotz", "lotsArbiter", "lotsProxy"],
        "level7req": ["allOf", ["dwellingLvl6"], ["fort"], ["mageGuild2"]],
        "alt": ("Court of Blood", "Dwór Krwi", "Arbiters", "Arbitrzy", {"gold": 10000, "ore": 30, "gems": 20},
                ["allOf", ["dwellingLvl6"], ["fort"], ["mageGuild2"]]),
        "altUp": ("Upg. Court of Blood", "Ulepszony Dwór Krwi", "Proxies", "Pełnomocnicy",
                  {"ore": 30, "gold": 20000, "gems": 20}, ["allOf", ["dwellingUpLvl4"], ["mageGuild3"], ["fort"]]),
        "struct": {"animation": "cetatea/town-screen/buildings/TBRMDW_6.def", "x": 0, "y": 0, "z": 0,
                   "border": "cetatea/town-screen/buildings-border/TORDR1AA.bmp",
                   "area": "cetatea/town-screen/buildings-area/TZRDR1AA.bmp"},
        "structUp": {"animation": "cetatea/town-screen/buildings/TBRMUP_6.def", "x": 0, "y": 0, "z": 0,
                     "border": "cetatea/town-screen/buildings-border/TORDR2AA.bmp",
                     "area": "cetatea/town-screen/buildings-area/TZRDR2AA.bmp"},
        "row5": [["dwellingLvl5", "dwellingUpLvl5"], ["dwellingLvl6", "dwellingUpLvl6"], ["dwellingLvl7", "dwellingUpLvl7"]],
        "level8": (None, "InfernalWitch", ("Witch's Pyre", "Stos Wiedźm", "Infernal Witches", "Piekielne Wiedźmy")),
        "append8": True,  # the town had no 8th level
        # LotS Torture Room in place of Zamolxes' Treasure: the visiting hero forgets chosen secondary skills
        # (click the building; free and unlimited, as in LotS; needs the fork: "lotsForgetSkill")
        "extraBuildings": {"special3": {
            "name": "Torture Room", "type": None, "manualHeroVisit": True,
            "description": "The hero visiting the town can forget any of their secondary skills here, free of charge "
                           "and as often as they like. Click the building to use it.",
            "configuration": {
                "visitMode": "unlimited", "selectMode": "selectPlayer", "canRefuse": True, "rewards": [],
                "onSelectMessage": "{Torture Room}\n\nThe torturers can tear a skill out of your hero's memory. "
                                   "Which one should be forgotten?",
                "lotsForgetSkill": {"message": "{Torture Room}\n\nThe torturers can tear this skill out of your "
                                               "hero's memory."},
                "onEmptyMessage": "{Torture Room}\n\nYour hero has no secondary skills to forget.",
            }}},
        "extraPolish": {
            "building.cetatea-town.cetatea.special3.name": "Sala Tortur",
            "building.cetatea-town.cetatea.special3.description":
                "Bohater odwiedzający miasto może tu zapomnieć dowolne ze swoich umiejętności drugorzędnych, "
                "za darmo i bez limitu. Kliknij budynek, aby z niego skorzystać.",
            "building.cetatea-town.cetatea.special3.onSelect":
                "{Sala Tortur}\n\nOprawcy mogą wyrwać z pamięci Twojego bohatera jedną umiejętność. Którą ma zapomnieć?",
            "building.cetatea-town.cetatea.special3.lotsForgetSkill":
                "{Sala Tortur}\n\nOprawcy mogą wyrwać tę umiejętność z pamięci Twojego bohatera.",
            "building.cetatea-town.cetatea.special3.onEmpty":
                "{Sala Tortur}\n\nTwój bohater nie ma żadnych umiejętności drugorzędnych do zapomnienia.",
        },
        "icons": "cetatea/town-hall",
        "iconAlt": {"defFile": "cetatea/town-hall.def", "frames": (36, 43)},
        "grail": None, "portrait": None,
        # H3 Fortress hall: the last row and the 3rd row (8th-level dwelling) get the 4-slot frames of the 4th row
        "hallBg": ("cetatea-hallbg-src.png", 4, [5]),  # no 8th level any more: row 3 keeps 3 frames
    },
}


def write_alt8_towns(base, scope, spr_root):
    for sub, t in ALT8_TOWNS.items():
        d = os.path.join(base, "mods", sub)
        cfg = os.path.join(d, "content", "config", "lots", "level8" + sub)
        os.makedirs(cfg, exist_ok=True)
        cid, key, (n8_en, n8_pl, c8_en, c8_pl) = t["level8"]
        if key:
            cid = f"{scope}:lots8{key}"
            crpatch = {cid: {"faction": t["faction"]}}
        else:
            crpatch = {cid: {"level": 8, "faction": t["faction"]}}  # the town's creature from now on
        if sub in OTHER_CREATURE_ABILITIES:
            crpatch[cid]["abilities"] = OTHER_CREATURE_ABILITIES[sub]
        crpatch[cid].update(OTHER_CREATURE_STATS.get(sub, {}))
        crpatch.update(ALT8_NEW_CREATURES.get(sub, {}))
        alt, up = t["alt"], t["altUp"]
        buildings = {
            "dwellingLvl7": {"requires": t["level7req"] + [["noneOf", ["lotsDwellingLvl7B"]]]},
            "lotsDwellingLvl7B": {"id": 50, "name": alt[0], "description": f"Allows you to recruit {alt[2]}.",
                                  "cost": alt[4], "requires": ["allOf", alt[5], ["noneOf", ["dwellingLvl7"]]]},
            "lotsDwellingUpLvl7B": {"id": 57, "name": up[0], "description": f"Allows you to recruit {up[2]}.",
                                    "cost": up[4], "upgrades": "lotsDwellingLvl7B"},
            "dwellingLvl8": {"name": n8_en, "description": f"Allows you to recruit {c8_en}.", "cost": DWELLING8_COST,
                             "lotsRequiresAllDwellings": True},
            "dwellingUpLvl8": None,
        }
        if up[5]:
            buildings["lotsDwellingUpLvl7B"]["requires"] = up[5]
        buildings.update(t.get("extraBuildings", {}))
        if t.get("append8"):
            buildings["dwellingLvl8"]["requires"] = None
        towns = {f"{t['mod']}:{t['faction']}": {"town": {
            "creatures": ({"modify@7": t["level7"], "append": [cid]} if t.get("append8") else
                          {"modify@7": t["level7"], "modify@8": [cid]}),  # VCMI indexes are 1-based
            "buildings": buildings,
            "structures": {"lotsDwellingLvl7B": t["struct"], "lotsDwellingUpLvl7B": t["structUp"],
                           "dwellingLvl8": None, "dwellingUpLvl8": None},
            "hallSlots": {"modify@5": t["row5"] + [["lotsDwellingLvl7B", "lotsDwellingUpLvl7B"]]},
        }}}
        bscope = f"building.{scope}.{sub}.{t['faction']}"  # buildings added here: scope of this sub-mod
        oscope = bscope if t.get("append8") else f"building.{t['mod']}.{t['faction']}"  # who defined dwellingLvl8
        pl = {f"{bscope}.lotsDwellingLvl7B.name": alt[1], f"{bscope}.lotsDwellingLvl7B.description": f"Pozwala rekrutować: {alt[3]}.",
              f"{bscope}.lotsDwellingUpLvl7B.name": up[1], f"{bscope}.lotsDwellingUpLvl7B.description": f"Pozwala rekrutować: {up[3]}.",
              f"{oscope}.dwellingLvl8.name": n8_pl, f"{oscope}.dwellingLvl8.description": f"Pozwala rekrutować: {c8_pl}."}
        pl.update(t.get("extraPolish", {}))
        apply_town_lineup(sub, scope, t["faction"], crpatch, towns[f"{t['mod']}:{t['faction']}"]["town"], pl)
        for ncid, (s_pl, p_pl) in ALT8_NEW_CREATURES_PL.get(sub, {}).items():
            pl[f"creatures.{scope}.{sub}.{ncid}.name.singular"] = s_pl
            pl[f"creatures.{scope}.{sub}.{ncid}.name.plural"] = p_pl
        # hall icons (no grail picture: the engine shows the town's grail with the creature's portrait)
        if t["grail"]:
            grail = Image.open(os.path.join(ASSETS, t["grail"])).convert("RGBA")
            face = Image.open(os.path.join(ASSETS, t["portrait"]) if t["portrait"] else
                              os.path.join(spr_root, "creatures", f"{key}-small.png")).convert("RGBA")
            frame = Image.new("RGBA", (face.width + 4, face.height + 4), (200, 170, 60, 255))
            frame.paste(face, (2, 2), face)
            grail.paste(frame, (grail.width - frame.width - 2, 2))
            icon_dir = os.path.join(d, "content", "sprites", SPR, "halls")
            os.makedirs(icon_dir, exist_ok=True)
            grail.save(os.path.join(icon_dir, f"{sub}.png"))
        ia = t["iconAlt"]
        if "defFile" in ia:
            alt_frames = [{"frame": 50, "defFile": ia["defFile"], "defFrame": ia["frames"][0]},
                          {"frame": 57, "defFile": ia["defFile"], "defFrame": ia["frames"][1]}]
        else:
            alt_frames = [{"frame": 50, "file": ia["files"][0]}, {"frame": 57, "file": ia["files"][1]}]
        anim = os.path.join(d, "content", "sprites", t["icons"] + ".json")
        extra_frames = [{"frame": 150, "file": f"{SPR}/halls/{sub}.png"}] if t["grail"] else []
        merge_sprite_json(anim, alt_frames + extra_frames)
        if t.get("hallBg"):
            src, row_from, row_to = t["hallBg"]
            bg = Image.open(os.path.join(ASSETS, src)).convert("RGBA")
            if row_from:
                y0 = HALL_ROW_Y(row_from)
                band = bg.crop((0, y0, 800, y0 + 104))
                for row in (row_to if isinstance(row_to, list) else [row_to]):
                    bg.paste(band, (0, HALL_ROW_Y(row)))
            # arrow between the two exclusive level-7 dwellings (slots 3 and 4 of the last row), as in
            # Tears of Ashan 2: a row of 4 has its slots at x = 32 + 194 * column, 154 px wide
            arrow = Image.open(os.path.join(ASSETS, "alt-arrow.png")).convert("RGBA")
            bg.paste(arrow, (32 + 194 * 2 + 154, 35 + 104 * 4 + 29), arrow)
            dst = os.path.join(d, "content", "data", SPR, "halls", f"{sub}HallBg.png")
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            bg.save(dst)
            towns[f"{t['mod']}:{t['faction']}"]["town"]["hallBackground"] = f"{SPR}/halls/{sub}HallBg.png"
        json.dump(towns, open(os.path.join(cfg, "towns.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        json.dump(crpatch, open(os.path.join(cfg, "creatures.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        json.dump(pl, open(os.path.join(cfg, "polish.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        json.dump({
            "name": f"8th-level dwelling: {t['faction']}",
            "description": f"{t['faction']}: the second level-7 dwelling becomes an alternative excluding the first; "
                           "the 8th slot gets the 8th-level creature (needs the LotS fork of VCMI).",
            "polish": {"name": f"Siedlisko 8. poziomu: {t['faction']}",
                       "description": f"{t['faction']}: drugie siedlisko 7. poziomu staje się alternatywą wykluczającą "
                                      "pierwsze; slot 8 dostaje jednostkę 8. poziomu (wymaga wersji VCMI z LotS).",
                       "translations": [f"config/lots/level8{sub}/polish.json"]},
            "version": VERSION, "author": "Port of Legacy of the Silence (kongsuni)", "modType": "Creatures",
            "depends": [t["mod"]] + t["extra"],
            "softDepends": LATE_PATCHERS + t.get("after", []),
            "factions": [f"config/lots/level8{sub}/towns.json"],
            "creatures": [f"config/lots/level8{sub}/creatures.json"],
            **({"heroes": [f"config/lots/level8{sub}/heroes.json"]} if TOWN_LINEUPS.get(sub, {}).get("heroes") else {}),
        }, open(os.path.join(d, "mod.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        if TOWN_LINEUPS.get(sub, {}).get("heroes"):
            json.dump(TOWN_LINEUPS[sub]["heroes"], open(os.path.join(cfg, "heroes.json"), "w", encoding="utf-8"),
                      ensure_ascii=False, indent="\t")


# LotS creatures for the exclusive level-7 alternatives, written by write_lots_alt_creatures (sub -> {id: def})
ALT8_NEW_CREATURES = {}
# ability icons of the Cetatea bleeding (town-tweaks.cetatea-wolf-bleeding)
_ICON_BLEED = "lots/spells/bleedBonus.png"
_ICON_JUDGEMENT = "lots/spells/heavyBleedEffect.png"
ALT8_LOTS = {
    # sub: [(LotS id, key, (singular PL, plural PL), upgrade key or None, abilities)]
    "cetatea": [
        # the Arbiter inflicts bleeding, only the Proxy has the Blood Judgement (the user's list, item 55)
        (540, "Arbiter", ("Arbiter", "Arbitrzy"), "Proxy",
         {"fly": {"type": "FLYING"}, "bleed": {"type": "LOTS_INFLICT_BLEED", "val": 50, "icon": _ICON_BLEED}}),
        (541, "Proxy", ("Pełnomocnik", "Pełnomocnicy"), None,
         {"fly": {"type": "FLYING"}, "bleed": {"type": "LOTS_INFLICT_BLEED", "val": 50, "icon": _ICON_BLEED},
          "bloodJudgement": {"type": "LOTS_STRIKE_ALL_BLEEDING", "val": 50, "icon": _ICON_JUDGEMENT}}),
    ],
}


ALT8_COST = {"Arbiter": {"gold": 2000, "mercury": 1}, "Proxy": {"gold": 4000, "mercury": 2}}  # the user's wish


def write_lots_alt_creatures(base, files, lines, sounds, twc, cps):
    """LotS creatures of the exclusive level-7 alternatives, with their LotS stats and graphics, in the sub-mods."""
    for sub, entries in ALT8_LOTS.items():
        d = os.path.join(base, "mods", sub, "content")
        cdir = os.path.join(d, "sprites", SPR, "creatures")
        sdir = os.path.join(d, "sounds", SPR)
        os.makedirs(cdir, exist_ok=True)
        os.makedirs(sdir, exist_ok=True)
        defs = {}
        for lid, key, names_pl, upgrade, abilities in entries:
            f = lines[lid + 35].split("\t")
            hp, spd, att, dfn, dmin, dmax = (int(x) for x in f[13:19])
            shutil.copyfile(files[f"cr{lid}.def"], os.path.join(cdir, f"{key}.def"))
            shutil.copyfile(files[f"avwcr{lid}.def"], os.path.join(cdir, f"{key}-map.def"))
            twc.image(twc.groups[0][lid + 2], transparent=False).convert("RGBA").save(os.path.join(cdir, f"{key}-large.png"))
            key_cyan(cps.image(cps.groups[0][lid + 2], transparent=False)).save(os.path.join(cdir, f"{key}-small.png"))
            sound = {}
            for k, suf in {"attack": "ATTK", "defend": "DFND", "killed": "KILL", "move": "MOVE", "wince": "WNCE"}.items():
                if snd_extract(SND_PATH[0], sounds, f"s{lid}{suf}", os.path.join(sdir, f"{key}{suf}.wav")):
                    sound[k] = f"{SPR}/{key}{suf}"
            cid = f"lots{key}"
            defs[cid] = {
                "name": {"singular": f[0], "plural": f[1]}, "faction": ALT8_TOWNS[sub]["faction"], "level": 7,
                "cost": {"gold": int(f[8]), **({"gems": int(f[7])} if int(f[7]) else {})},
                "attack": att, "defense": dfn, "hitPoints": hp, "speed": spd, "damage": {"min": dmin, "max": dmax},
                "growth": int(f[11]) or 1, "hordeGrowth": int(f[12]), "fightValue": int(f[9]), "aiValue": int(f[10]),
                "advMapAmount": {"min": 1, "max": 4}, "doubleWide": "DOUBLE_WIDE" in f[-1],
                "abilities": abilities,
                "graphics": {"animation": f"{SPR}/creatures/{key}.def", "map": f"{SPR}/creatures/{key}-map.def",
                             "iconLarge": f"{SPR}/creatures/{key}-large", "iconSmall": f"{SPR}/creatures/{key}-small",
                             "timeBetweenFidgets": 1.0, "animationTime": {"walk": 1.0, "attack": 1.0, "idle": 10.0}},
                "sound": sound, "description": f[23],
            }
            if upgrade:
                defs[cid]["upgrades"] = [f"lots{upgrade}"]
            if key in ALT8_COST:
                defs[cid]["cost"] = ALT8_COST[key]
            ALT8_NEW_CREATURES.setdefault(sub, {})[cid] = defs[cid]
            ALT8_NEW_CREATURES_PL.setdefault(sub, {})[cid] = names_pl


ALT8_NEW_CREATURES_PL = {}


# Tower, Stronghold and Fortress (Tears of Ashan 2 + the LotS town-tweaks) used the 8th slot for a second
# creature of a lower level. Those dwellings move to their own level (as exclusive alternatives, or the levels
# shift down, Fortress), and the 8th slot gets the LotS 8th-level creature. Buildings are re-keyed with explicit
# ids: a dwelling of level L and upgrade index k gives creature k of level L.
L_UP = lambda level, k: ([30, 37, 44, 51, 58, 65][k] + level - 1) if k <= 5 else (1000 + (k - 6) * 10 + level - 1)  # noqa: E731

MOVED_TOWNS = {
    "tower": {
        "key": "Colossus", "grail": "tower-grail.png", "icons": "town-screen/tower/AltHallTowr",
        "tt": "tt-tower-town.json", "tweak": "toa2-tower",
        # old building -> (new building, id): the Dragon Factory joins level 7 next to the Cloud Temple
        "move": {"dwellingLvl8": ("lotsDwellingLvl7D", L_UP(7, 3)), "dwellingUpLvl8": ("lotsDwellingUpLvl7D", L_UP(7, 4)),
                 "dwellingUp2Lvl8": ("lotsDwellingUp2Lvl7D", L_UP(7, 5))},
        "creatures": {7: ["core:giant", "core:titan", "tears-of-ashan2:colossusAU", "tears-of-ashan2:mdtDrakeGolem",
                          "tears-of-ashan2:rfgcDragolemUp", "tears-of-ashan2:mdtDragonGolem"]},
        "frames": {L_UP(7, 3): "town-screen/tower/frames/TPTTit2Alt.png", L_UP(7, 4): "town-screen/tower/frames/TPTTit2upAlt.png",
                   L_UP(7, 5): "town-screen/tower/frames/TPTTit2upAlt.png"},
        "polish": {"lotsDwellingLvl7D": "Fabryka Smoków", "lotsDwellingUpLvl7D": "Ulepszona Fabryka Smoków",
                   "lotsDwellingUp2Lvl7D": "Ulepszona Fabryka Smoków"},
    },
    "stronghold": {
        "key": "MegaDragon", "grail": "stronghold-grail.png", "icons": "town-screen/stronghold/HALLSTRNALT",
        "tt": "tt-stronghold-town.json", "tweak": "toa2-stronghold-lvl6-choice",
        # the Ziggurat joins level 6 next to the Cyclops Cave (5 cyclopes + 2 couatls)
        "move": {"dwellingLvl8": ("lotsDwellingLvl6C", L_UP(6, 5)), "dwellingUpLvl8": ("lotsDwellingUpLvl6C", L_UP(6, 6))},
        "creatures": {6: ["core:cyclop", "core:cyclopKing", "tears-of-ashan2:bloodEyedCyclopsAU",
                          "tears-of-ashan2:kurekcyclopswarrior", "tears-of-ashan2:kurekBloodeyedCyclops",
                          "tears-of-ashan2:mdtCouatl", "tears-of-ashan2:mdtQuetzalcouatl"]},
        "upgradeOf": {"lotsDwellingUpLvl6C": "lotsDwellingLvl6C"},
        "frames": {L_UP(6, 5): "town-screen/stronghold/frames/TbStDA_5.png",
                   L_UP(6, 6): "town-screen/stronghold/frames/TbStUA_5.png"},
        "polish": {"lotsDwellingLvl6C": "Zigurat", "lotsDwellingUpLvl6C": "Ulepszony Zigurat"},
        # the Ziggurat next to the Cyclops Cave, where the background draws the "either" arrow
        "lastRow": ["dwellingLvl5", "dwellingLvl6", "lotsDwellingLvl6C", "dwellingLvl7"],
    },
    # town-tweaks (always on, it is a compatibility part) has level 5 Swamp Hut (Troll Hags, Witches, Trolls) or
    # level 6 Gorgon Lair, 7 Wyverns, 8 Hydras. The user's plan: 5 Trolls or Gorgons, 6 Wyverns, 7 Hydras, 8 Crypted.
    "fortress": {
        "key": "Crypted", "grail": "fortress-grail.png", "icons": "town-screen/fortress/hallfortAlt",
        "tt": "tt-fortress-town.json", "tweak": "toa2-fortress",
        "move": {"dwellingLvl6": ("lotsDwellingLvl5G", L_UP(5, 3)), "dwellingUpLvl6": ("lotsDwellingUpLvl5G", L_UP(5, 4)),
                 "dwellingUp2Lvl6": ("lotsDwellingUp2Lvl5G", L_UP(5, 5)), "dwellingUp3Lvl6": ("lotsDwellingUp3Lvl5G", L_UP(5, 6)),
                 "dwellingLvl7": ("dwellingLvl6", None), "dwellingUpLvl7": ("dwellingUpLvl6", None),
                 "dwellingUp2Lvl7": ("dwellingUp2Lvl6", None),
                 "dwellingLvl8": ("dwellingLvl7", None), "dwellingUpLvl8": ("dwellingUpLvl7", None),
                 "dwellingUp2Lvl8": ("dwellingUp2Lvl7", None), "dwellingUp3Lvl8": ("dwellingUp3Lvl7", None)},
        "shift": True,
        "frames": {L_UP(5, 3): "town-screen/fortress/lots/hallGorgonLair.png",
                   L_UP(5, 4): "town-screen/fortress/lots/hallGorgonLairUpg.png",
                   L_UP(5, 5): "town-screen/fortress/lots/hallGorgonLairUpg.png",
                   L_UP(5, 6): "town-screen/fortress/lots/hallGorgonLairUpg.png",
                   35: "town-screen/fortress/lots/hallWyvernNest.png", 42: "town-screen/fortress/lots/hallWyvernNestUpg.png",
                   49: "town-screen/fortress/lots/hallWyvernNestUpg.png",
                   36: "town-screen/fortress/lots/hallHydraPond.png", 43: "town-screen/fortress/lots/hallHydraPondUpg.png",
                   50: "town-screen/fortress/lots/hallHydraPondUpg.png", 57: "town-screen/fortress/lots/hallHydraPondUpg.png"},
        "polish": {"lotsDwellingLvl5G": "Leże Gorgon", "lotsDwellingUpLvl5G": "Ulepszone Leże Gorgon",
                   "lotsDwellingUp2Lvl5G": "Ulepszone Leże Gorgon", "lotsDwellingUp3Lvl5G": "Ulepszone Leże Gorgon"},
        # standard buildings that now hold other creatures: their texts belong to the core town
        "polishCore": {"dwellingLvl6": "Gniazdo Wiwern", "dwellingUpLvl6": "Ulepszone Gniazdo Wiwern",
                       "dwellingUp2Lvl6": "Ulepszone Gniazdo Wiwern", "dwellingLvl7": "Staw Hydr",
                       "dwellingUpLvl7": "Ulepszony Staw Hydr", "dwellingUp2Lvl7": "Ulepszony Staw Hydr",
                       "dwellingUp3Lvl7": "Ulepszony Staw Hydr"},
    },
}
# creature abilities as spells (needs the fork: the effect core:lotsVolley)
_VOLLEY_DESC = "Fires 5 shots at random enemy units (one unit can be hit several times)."
SPELLS = {
    "lotsQueenVolley": {
        "type": "ability", "name": "Volley", "targetType": "CREATURE", "level": 0, "power": 1,
        "school": {"air": False, "earth": False, "fire": False, "water": False},
        "defaultGainChance": 0, "gainChance": {},
        "animation": {}, "sounds": {"cast": f"{SPR}/QueenOfForestSHOT"}, "graphics": {},
        "flags": {"negative": True, "damage": True},
        "targetCondition": {},
        "levels": {
            "base": {"range": "0", "power": 1, "cost": 0, "description": _VOLLEY_DESC,
                     "battleEffects": {"volley": {"type": "core:lotsVolley", "shots": 5}}},
            "none": {}, "basic": {}, "advanced": {}, "expert": {},
        },
    },
}
# the Thunderlord's Chain Lightning after an attack: Chain Lightning at half strength (base power 40 -> 20,
# level power 25/25/50/100 -> 13/13/25/50); not in mage guilds or scrolls
_CHAIN_LEVELS = {"base": {"range": "0", "cost": 0, "power": 13, "description": "",
                          "targetModifier": {"smart": True},
                          "battleEffects": {"directDamage": {"type": "core:damage", "chainFactor": 0.5, "chainLength": 4}}},
                 "none": {"power": 13}, "basic": {"power": 13},
                 "advanced": {"power": 25, "battleEffects": {"directDamage": {"chainLength": 5}}},
                 "expert": {"power": 50, "battleEffects": {"directDamage": {"chainLength": 5}}}}
SPELLS["lotsThunderChain"] = {
    "type": "combat", "name": "Thunderlord's Lightning", "targetType": "CREATURE", "level": 4, "power": 20,
    "school": {"air": True, "earth": False, "fire": False, "water": False},
    "defaultGainChance": 0, "gainChance": {},
    "animation": {"affect": [{"defName": "C03SPA0", "verticalPosition": "bottom"}, "C11SPA1"]},
    "sounds": {"cast": "CHAINLTE"}, "graphics": {},
    "flags": {"damage": True, "negative": True, "special": True},
    "levels": _CHAIN_LEVELS,
}
for _lv in ("none", "basic", "advanced", "expert"):
    _CHAIN_LEVELS[_lv]["description"] = ("Chain Lightning at half strength, cast by the Thunderlord "
                                         "after his attacks.")
SPELLS["lotsOracleStrike"] = {
    "type": "ability", "name": "Oracle's Strike", "targetType": "LOCATION", "level": 0, "power": 1,
    "school": {"air": False, "earth": False, "fire": False, "water": False},
    "defaultGainChance": 0, "gainChance": {},
    "animation": {"hit": ["C13SPF"]}, "sounds": {"cast": f"{SPR}/OracleSHOT"}, "graphics": {},
    "flags": {"negative": True, "damage": True},
    "targetCondition": {},
    "levels": {
        # the user's list, item 31: the strike spreads from the chosen hex as an X to the battlefield edges
        "base": {"range": "0", "power": 1, "cost": 0, "targetModifier": {"smart": True},
                 "description": "Strikes the chosen hex: the blast spreads from it in an X to the edges of the "
                                "battlefield, and every enemy unit on those lines takes one shot of the Oracle.",
                 "battleEffects": {"strike": {"type": "core:lotsVolley", "area": True, "cross": True}}},
        "none": {}, "basic": {}, "advanced": {}, "expert": {},
    },
}
for _k, _cre, _snd in (("Fire", "fireElemental", "SUMNELM"), ("Water", "waterElemental", "SUMNELM"),
                       ("Earth", "earthElemental", "SUMNELM"), ("Air", "airElemental", "SUMNELM")):
    SPELLS[f"lotsOracleSummon{_k}"] = {
        "type": "ability", "name": f"Summon {_k} Elementals", "targetType": "NO_TARGET", "level": 0, "power": 0,
        "school": {"air": False, "earth": False, "fire": False, "water": False},
        "defaultGainChance": 0, "gainChance": {}, "animation": {}, "sounds": {"cast": _snd}, "graphics": {},
        "flags": {"indifferent": True}, "targetCondition": {},
        "levels": {"base": {"range": "X", "power": 1, "cost": 0,
                            "description": f"The Oracle summons 15 {_k} Elementals per Oracle (2 summons per battle "
                                           "of any kind).",
                            "battleEffects": {"summon": {"type": "core:summon", "id": f"core:{_cre}",
                                                         "exclusive": False, "permanent": False}}},
                   "none": {}, "basic": {}, "advanced": {}, "expert": {}}}
SPELLS["lotsHellMark"] = {
    "type": "ability", "name": "Mark of Hell", "targetType": "CREATURE", "level": 0, "power": 1,
    "school": {"air": False, "earth": False, "fire": False, "water": False},
    "defaultGainChance": 0, "gainChance": {},
    "animation": {"affect": ["C04SPW"]}, "sounds": {"cast": "CURSE"}, "graphics": {},
    "flags": {"negative": True},
    "targetCondition": {},
    "levels": {
        "base": {"range": "0", "power": 1, "cost": 0,
                 "description": "The unit takes 25% more damage for 3 turns.",
                 "battleEffects": {"mark": {"type": "core:timed", "bonus": {"takesMore": {
                     "type": "GENERAL_DAMAGE_REDUCTION", "subtype": "damageTypeAll", "val": -25,
                     "duration": "N_TURNS", "turns": 3}}}}},
        "none": {}, "basic": {}, "advanced": {}, "expert": {},
    },
}
SPELLS_PL = {**{f"lotsOracleSummon{k}": (f"Przyzwanie: {pl}", f"Wyrocznia przyzywa 15 {pl2} na każdą Wyrocznię "
                                                                "(2 przyzwania na bitwę, dowolnego rodzaju).")
                for k, pl, pl2 in (("Fire", "Żywiołaki Ognia", "Żywiołaków Ognia"),
                                   ("Water", "Żywiołaki Wody", "Żywiołaków Wody"),
                                   ("Earth", "Żywiołaki Ziemi", "Żywiołaków Ziemi"),
                                   ("Air", "Żywiołaki Powietrza", "Żywiołaków Powietrza"))},
             "lotsDisarm": ("Rozbrojenie", "Oddział ma o 30% mniejszy atak przez 2 tury."),
             "lotsDevourAlly": ("Pożarcie Sojusznika", "Megasmok podchodzi do sojuszniczego oddziału i go pożera: oddział znika "
                                                       "(bez ciała), a Megasmok odzyskuje tyle zdrowia, ile miał zjedzony oddział, "
                                                       "wskrzeszając swoich poległych."),
             "lotsOracleStrike": ("Uderzenie Wyroczni", "Uderza w wybrane pole: wybuch rozchodzi się z niego w kształcie "
                                                       "litery X do krawędzi pola bitwy, a każdy wrogi oddział na tych "
                                                       "liniach otrzymuje obrażenia jak od strzału Wyroczni."),
             "lotsHellMark": ("Piętno Piekieł", "Oddział otrzymuje o 25% większe obrażenia przez 3 tury."),
             "lotsThunderChain": ("Błyskawica Gromowładnego", "Łańcuch błyskawic o połowie siły, rzucany przez "
                                                             "Gromowładnego po jego atakach."),
             "lotsQueenVolley": ("Salwa", "Oddaje 5 strzałów w losowe oddziały wroga (jeden oddział może zostać trafiony "
                                          "kilka razy).")}

# 8th-level creatures defined by a generic sub-mod; their files are in assets/level8/<asset dir>
_MECH = f"{SPR}/dragonMech"
NEW_CREATURES_EXTRA = {
    # summoned by the Deep Worm (Spawn): a tier 5 Dragonfish ("Smokoryby" of the New Creatures pack, its graphics
    # and sounds; the user's wish), one per killed worm
    "abyss": ("lotsWormling", ("Smokoryba", "Smokoryby"), {
        "name": {"singular": "Dragonfish", "plural": "Dragonfishes"},
        "faction": "abyss", "level": 5, "special": True,
        # the pack's level 6 Dragonfish has 17/21, 130 HP, 20-25, speed 7; brought down to tier 5
        "attack": 13, "defense": 15, "hitPoints": 60, "damage": {"min": 12, "max": 16}, "speed": 7,
        "growth": 1, "aiValue": 1300, "fightValue": 1100, "cost": {"gold": 0},
        "advMapAmount": {"min": 1, "max": 1}, "doubleWide": False,
        "abilities": {"dragonNature": {"type": "DRAGON_NATURE"},
                      "canFly": {"type": "FLYING", "subtype": "movementFlying"},
                      "waterImmunity": {"type": "SPELL_DAMAGE_REDUCTION", "subtype": "spellSchool.water", "val": 100}},
        "graphics": {"animation": "battle/dragonFish/KrakkenLow", "map": "map/dragonFish/KrakkenLowAdv",
                     "iconSmall": "iconsSmall/dragonFish/FaceSmalllow", "iconLarge": "iconsBig/dragonFish/FaceBiglow",
                     "timeBetweenFidgets": 1, "animationTime": {"walk": 1.5, "attack": 0.6, "idle": 4}},
        "sound": {"attack": "dragonFish/DRAatak", "defend": "dragonFish/DRAdefend", "killed": "dragonFish/DRAkill",
                  "move": "dragonFish/DRAmove", "wince": "dragonFish/DRAwnce"},
        "description": "Freed from the body of a Deep Worm.",
    }),
}

NEW_CREATURES = {
    "forge": ("dragonMech", "lotsDragonMech", ("Smoczy Mech", "Smocze Mechy"), {
        # Tears of Ashan had it as a level 10 unit (60/60, 1500 hp, 80-100, speed 20, 40000 gold + 15 mercury
        # + 15 sulfur); weakened to the other 8th levels as the user accepted
        "name": {"singular": "Dragon Mech", "plural": "Dragon Mechs"},
        "faction": "forge", "level": 8,
        "attack": 32, "defense": 30, "shots": 24, "damage": {"min": 60, "max": 85}, "hitPoints": 700, "speed": 13,
        "growth": 1, "aiValue": 26300, "fightValue": 18250,
        "cost": {"gold": 10000, "mercury": 4},
        "advMapAmount": {"min": 1, "max": 3}, "doubleWide": True,
        "abilities": {
            "king3": {"type": "KING", "val": 3, "valueType": "ADDITIVE_VALUE"},
            "mechanical": {"type": "MECHANICAL"},
            "nonLiving": {"type": "NON_LIVING"},  # every Forge creature but tier 1 (the user's wish)
            "shooter": {"type": "SHOOTER"},
            "noMeleePenalty": {"type": "NO_MELEE_PENALTY"},
            "noDistancePenalty": {"type": "NO_DISTANCE_PENALTY"},
            "noWallPenalty": {"type": "NO_WALL_PENALTY"},
            "castsDisruptingRay": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.disruptingRay", "val": 100,
                                   "addInfo": [3, 0]},
        },
        "graphics": {
            "animation": f"{_MECH}/battle/dragonMech.json", "map": f"{_MECH}/map/dragonMech.json",
            "mapMask": ["VVV", "VAV"],
            "iconSmall": f"{_MECH}/small.png", "iconLarge": f"{_MECH}/large.png",
            "animationTime": {"attack": 1, "idle": 10, "walk": 1}, "timeBetweenFidgets": 1,
            "missile": {
                "attackClimaxFrame": 5, "frameAngles": [90, 72, 45, 27, 0, -27, -45, -72, -90, 0, 0, 0],
                "ray": [{"start": [140, 30, 10, 255], "end": [140, 30, 10, 64]},
                        {"start": [210, 120, 120, 255], "end": [210, 120, 120, 128]},
                        {"start": [255, 20, 20, 255], "end": [255, 20, 20, 255]},
                        {"start": [210, 120, 120, 255], "end": [210, 120, 120, 128]},
                        {"start": [140, 30, 10, 255], "end": [140, 30, 10, 64]}],
                "offset": {"lowerX": 43, "lowerY": -24, "middleX": 50, "middleY": -24, "upperX": 44, "upperY": -22},
            },
        },
        "sound": {k: f"{SPR}/dragonMech/{v}" for k, v in
                  {"attack": "attack", "shoot": "shoot", "defend": "defend", "killed": "death", "move": "move",
                   "wince": "hit"}.items()},
    }),
}


def copy_new_creature_assets(asset_dir, content):
    src = os.path.join(ASSETS, asset_dir)
    spr = os.path.join(content, "sprites", SPR, asset_dir)
    for part in ("battle", "map"):
        os.makedirs(os.path.join(spr, part), exist_ok=True)
        shutil.copytree(os.path.join(src, part, asset_dir), os.path.join(spr, part, asset_dir), dirs_exist_ok=True)
        # VCMI JSON (not strict): only the base path changes
        text = open(os.path.join(src, part, asset_dir + ".json"), encoding="utf-8").read()
        text = re.sub(r'"basepath"\s*:\s*"[^"]*"', f'"basepath" : "{SPR}/{asset_dir}/{part}/{asset_dir}/"', text)
        open(os.path.join(spr, part, asset_dir + ".json"), "w", encoding="utf-8").write(text)
    for icon in ("large.png", "small.png"):
        shutil.copyfile(os.path.join(src, icon), os.path.join(spr, icon))
    snd = os.path.join(content, "sounds", SPR, asset_dir)
    os.makedirs(snd, exist_ok=True)
    for f in os.listdir(os.path.join(src, "sounds")):
        shutil.copyfile(os.path.join(src, "sounds", f), os.path.join(snd, f))


# abilities added to 8th-level creatures of other mods
# stats changed on 8th-level creatures of other mods (accepted by the user)
OTHER_CREATURE_STATS = {
    # Lord of the Stars: defense 16 -> 28, damage 30-40 -> 40-55
    "cradle": {"defense": 28, "damage": {"min": 45, "max": 60}},  # 45-60 (the user, 20.12: slightly more)
    # Centamonth Hunter (made as a 7th level): 18/18, 180 hp, 36-46, speed 7 -> 8th-level stats
    # T-Rex: 24/27, 250 hp, 32-45, speed 7; Deep Worm: 19/21, 300 hp, 30-50, speed 9 (made as 7th levels)
    "factory": {"attack": 32, "defense": 30, "hitPoints": 700, "damage": {"min": 55, "max": 75}, "speed": 10},
    "abyss": {"attack": 30, "defense": 28, "hitPoints": 650, "damage": {"min": 45, "max": 65}, "speed": 11},
    # Shadow Lord: 29/34, 375 hp, 37-52, speed 7
    "nevermore": {"attack": 30, "defense": 32, "hitPoints": 600, "damage": {"min": 45, "max": 65}, "speed": 11},
    "bulwark": {"attack": 30, "defense": 32, "hitPoints": 650, "damage": {"min": 50, "max": 70}, "speed": 10},
}

OTHER_CREATURE_ABILITIES = {
    # Shadow Lord (Nevermore): no more automatic mass Clone; Shadow dodge 25%; twice per battle clones an enemy unit
    # (the clone fights on its side)
    "nevermore": {"castsClone": None,
                  "casts": {"type": "CASTS", "val": 2},
                  "lotsEvade": {"type": "LOTS_EVADE", "val": 25},
                  "lotsShadowClone": {"type": "SPELLCASTER", "subtype": "spell.lotsShadowClone", "val": 3}},
    # T-Rex (Factory): Swallow, Tail swipe (50%), Roar (once per battle), Predator's hunger (+15% per hit, up to 60%);
    # its spell immunity 1-2 is removed
    "factory": {"spellImmunity": None,
                "lotsSwallow": {"type": "LOTS_SWALLOW"},
                "lotsTail": {"type": "LOTS_TAIL_SWIPE", "val": 50},
                "lotsHunger": {"type": "LOTS_HUNGER", "val": 15, "addInfo": 60},
                "lotsRoar": {"type": "SPELLCASTER", "subtype": "spell.lotsTyrantRoar", "val": 0},
                "lotsRoarCasts": {"type": "CASTS", "val": 1}},
    # Deep Worm (Abyss): burrows instead of flying (emerging hurts adjacent enemies by 50% and stops their
    # retaliation for a turn with 25% chance), acid blood (20% back, -2 Defense), killed worms leave Wormlings
    # (1 per worm); instead of ignoring 50% of Defense it lowers the attackers' Attack by 30%
    "abyss": {"canFly": {"type": "FLYING", "subtype": "movementTeleporting"},
              "reduceDefence": None,
              "lotsAttackReduction": {"type": "ENEMY_ATTACK_REDUCTION", "val": 30},
              "lotsBurrow": {"type": "LOTS_BURROW_EMERGE", "subtype": "spell.lotsWormEmerge", "val": 50, "addInfo": 25},
              "lotsAcid": {"type": "LOTS_ACID_BLOOD", "val": 20, "addInfo": 2},
              # killed worms leave Dragonfish ("Smokoryby", New Creatures pack; the user's wish), 1 per worm
              "lotsSpawn": {"type": "LOTS_SPAWN_ON_DEATH",
                            "subtype": "creature.lotsWormling", "val": 100}},
    # Centamonth Hunter (Bulwark): Trample - enemies next to its charge take 50% of its damage; Hunter's runes -
    # switches Frost/Fire/Stone without losing its turn
    "bulwark": {"lotsTrample": {"type": "LOTS_TRAMPLE", "val": 50},
                "lotsRunes": {"type": "SPELLCASTER", "subtype": "spell.lotsHunterRunes", "val": 0},
                "lotsRunesCasts": {"type": "CASTS", "val": 99}},
    # Lord of the Stars (Cradle): Star absorber - every enemy hero spell gives back one Starfall cast and +10% damage
    # for the battle; Starfall 3 times per battle (was 2)
    "cradle": {"lotsStarAbsorb": {"type": "LOTS_STAR_ABSORB", "val": 10},
               "castsCount": {"type": "CASTS", "val": 3},
               # item 38 (the user, 20.12): no melee penalty; Zone of Silence - enemies within 2 hexes lose their
               # active abilities and cannot cast spells
               "noMeleePenalty": {"type": "NO_MELEE_PENALTY"},
               "lotsSilence": {"type": "LOTS_SILENCE_ZONE", "val": 2}},
    # Volot (Kremlin 8th level): throws an allied single-hex unit standing next to it at an enemy (no limit);
    # the ally strikes with +25% damage, without retaliation (its own abilities stay)
    "kremlin": {"lotsThrow": {"type": "SPELLCASTER", "subtype": "spell.lotsThrowAlly", "val": 0},
                "lotsThrowCasts": {"type": "CASTS", "val": 99},
                # first walks up to the ally and swings at it (no damage), as the Whipper (fork: LOTS_WHIP_STRIKE)
                "lotsThrowStrike": {"type": "LOTS_WHIP_STRIKE", "subtype": "spell.lotsThrowAlly", "hidden": True}},
    # Latawica (Fairy 8th level): the abilities of the LotS Arcana - charm and death stare (it already flies)
    "fairy": {"lotsCharm": {"type": "LOTS_CHARM", "val": 200, "addInfo": 1000},
              "lotsDeathStare": {"type": "DEATH_STARE", "subtype": "deathStareGorgon", "val": 10}},
    # Hydraulic Dragon: the abilities of the LotS Naga Tank (without jousting); 2 retaliations (it already has
    # first strike, regeneration and is non-living)
    # the user, 28.12: an enemy hero spell heals 50 HP per dragon and raises the fallen (like the Trolls); no breath
    "farriery": {"lotsSpellSurge": {"type": "LOTS_SPELL_EMPOWER", "val": 50},
                 "lotsHydraulicRecovery": {"type": "LOTS_ENEMY_SPELL_REGEN", "val": 50},
                 "fireBreath": None,
                 "lotsRetaliations": {"type": "ADDITIONAL_RETALIATION", "val": 1},
                 "lotsFirstStrike": {"type": "FIRST_STRIKE"}},
}

# Polish texts of abilities with their own description (auras)
BONUS_PL = {"Colossus": {"alliesImmune": "Wszystkie oddziały po stronie Gromowładnego są odporne na Łańcuch błyskawic."}}

# battle animations of LotS used by the spells below (Data/LotS.pac)
EFFECT_DEFS = ["meffect074", "meffect143", "meffect149", "meffect243", "gateinf",
               "mtart01", "mtart02", "mtart03", "mtart04"]  # MTart01-04: the Furies' ice barrier (LotS force field)
# LotS animations of abilities (the fork plays sprites/lotsAbilities/<bonus type>.def when the ability works)
ABILITY_ANIMS = {
    "LOTS_EVADE": "meffect189",             # Phantoms: fleeing green spirits
    "LOTS_REVENGE": "cathsp3",              # Nightmares
    "LOTS_CORPSE_EXPLOSION": "meffect225",  # Grim Reaper
    "LOTS_SUMMON_WHEN_HIT": "meffect228",   # Bone / Ghost Golems
    "LOTS_BOMBARD": "meffect271",           # Stingers / Demolishers
    "LOTS_ROW_BOMBARD": "meffect271",       # Dreadnoughts / Juggernauts
    "LOTS_ECHO_HERO_SPELL": "meffect014",   # Night / Shadow Mages
    "LOTS_ROUND_SPELL_ALLIES": "meffect167",  # Blue / White Dragons: divine energy
    "LOTS_ATTACK_SPELL_ENEMIES": "meffect241",  # White Dragon: corrupt energy
}


def _ability_spell(name, target, desc, effects, anim, sound="", flags=None, extra=None):
    base = {"range": "0", "power": 0, "cost": 0, "description": desc, "battleEffects": effects}
    base.update(extra or {})
    return {
        "type": "ability", "name": name, "targetType": target, "level": 0, "power": 1,
        "school": {"air": False, "earth": False, "fire": False, "water": False},
        "defaultGainChance": 0, "gainChance": {}, "animation": anim, "sounds": {"cast": sound}, "graphics": {},
        "flags": flags or {"negative": True, "damage": True}, "targetCondition": {},
        "levels": {"base": base, "none": {}, "basic": {}, "advanced": {}, "expert": {}},
    }


# Druid Lord: after every shot one of these, at random (damage per Druid Lord = SPECIFIC_SPELL_POWER, as in LotS:
# one target 400, a target and its neighbours 200 or 150, every enemy 50)
_DMG = {"damage": {"type": "core:damage"}}
SPELLS["lotsNatureStrike"] = _ability_spell("Wrath of Nature", "CREATURE", "Strikes one enemy unit.", _DMG,
                                            {"affect": [f"{SPR}/effects/meffect074"]}, "LIGHTBLT")
SPELLS["lotsNatureMeteor"] = _ability_spell("Falling Star", "CREATURE", "Strikes an enemy unit and the enemies next to it.",
                                            _DMG, {"hit": ["C08SPE0"]}, "METEOR", extra={"range": "0-1",
                                            "targetModifier": {"smart": True}})
SPELLS["lotsNatureBurst"] = _ability_spell("Thorn Burst", "CREATURE", "Strikes an enemy unit and the enemies next to it.",
                                           _DMG, {"affect": [f"{SPR}/effects/meffect149"]}, "FIREBLST", extra={"range": "0-1",
                                           "targetModifier": {"smart": True}})
SPELLS["lotsNatureLightning"] = _ability_spell("Nature's Lightning", "NO_TARGET", "Strikes every enemy unit.", _DMG,
                                               {"affect": [f"{SPR}/effects/meffect143"]}, "LIGHTBLT",
                                               extra={"range": "X", "targetModifier": {"smart": True}})
# Sword Saint: summons Spirit Swords (one per Sword Saint) next to a chosen hex
SPELLS["lotsSummonSwords"] = _ability_spell(
    "Summon Spirit Swords", "LOCATION", "Summons one Spirit Sword per Sword Saint next to the chosen hex.",
    {"summon": {"type": "core:summon", "id": "lotsSpiritSword", "permanent": False, "exclusive": False,
                "summonSameUnit": False, "atTarget": True}},
    {"affect": [f"{SPR}/effects/meffect243"]}, "SUMMELEM", flags={"positive": True},
    extra={"targetModifier": {"clearAffected": True}})
SPELLS["lotsSelfBerserk"] = _ability_spell(
    "Own Berserk", "NO_TARGET", "The Gynosphinx falls into berserk until the end of its next turn.",
    {"berserk": {"type": "core:timed", "self": True, "bonus": {"berserk": {
        "type": "ATTACKS_NEAREST_CREATURE", "duration": "N_TURNS", "turns": 2}}}},
    {"affect": ["C01SPF"]}, "BERSERK", flags={"positive": True})
# the user, 28.12: putting itself into berserk does not cost the turn - it attacks at once
SPELLS["lotsSelfBerserk"]["canCastWithoutSkip"] = True
SPELLS["lotsShieldTransfer"] = _ability_spell(
    "Give Shield", "CREATURE", "Gives all the Thetis' shield to the chosen allied unit (does not end the turn).",
    {"transfer": {"type": "core:lotsShieldTransfer"}}, {"affect": ["C13SPE0"]}, "PROTECTA", flags={"positive": True})
SPELLS["lotsShieldTransfer"]["canCastWithoutSkip"] = True
for _n in (3, 5):
    SPELLS[f"lotsArmorBreak{_n}"] = _ability_spell(
        "Armor Break", "CREATURE", f"The attacked enemy has -{_n} Defense until its next turn.",
        {"timed": {"type": "core:timed", "bonus": {"armorBreak": {
            "type": "PRIMARY_SKILL", "subtype": "primarySkill.defence", "val": -_n, "duration": "N_TURNS", "turns": 1}}}},
        {}, "", flags={"negative": True})
# Heavy Tank (Farriery, the user's list, item 68): Remove Obstacle (as the expert spell) without losing its turn
SPELLS["lotsRemoveObstacle"] = _ability_spell(
    "Clear the Way", "OBSTACLE", "Removes an obstacle from the battlefield (also spell obstacles). Does not end the turn.",
    {"removeObstacle": {"optional": False, "type": "core:removeObstacle", "removeUsual": True,
                        "removeAllSpells": True}},
    {"cast": [2]}, "REMOVEOB", flags={"indifferent": True})
SPELLS["lotsRemoveObstacle"]["canCastWithoutSkip"] = True
# Olgoi-Khorkhoi (HotA, the user's wish 19.12): goes to a corpse within its movement range and devours it; its next
# attack strikes 2 more times (HotA: 1). The animation: the creature's special group (fork)
SPELLS["lotsDevour"] = _ability_spell(
    "Devour Corpse", "CREATURE", "Goes to a corpse within movement range and devours it: the next attack strikes 2 more times.",
    {"devour": {"type": "core:lotsDevour", "strikes": 2}}, {}, "hota/factory/creatures/sandworm/WORMSPEC",
    flags={"indifferent": True})
# the Stun of the Courtyard Granite Cupid (the user's wish, 19.12): loses its turns and can't retaliate for 2 rounds,
# until it is attacked; not on undead, non-living or mind-immune units
SPELLS["lotsStun"] = _ability_spell(
    "Stun", "CREATURE", "The struck unit is stunned: it can't act or retaliate for 2 rounds, until it is attacked.",
    {"notActive": {"type": "core:timed", "bonus": {
        "notActive": {"type": "NOT_ACTIVE", "val": 0, "duration": ["N_TURNS", "UNTIL_BEING_ATTACKED"], "turns": 2},
        "noRetaliation": {"type": "NO_RETALIATION", "val": 0, "duration": ["N_TURNS", "UNTIL_BEING_ATTACKED"],
                          "turns": 2}}}},
    {"affect": ["courtyard/spells/Stun/Stun.def"]}, "courtyard/spells/SPELLSTUN.wav", flags={"negative": True},
    extra={"targetModifier": {"smart": True}})
SPELLS["lotsStun"]["targetCondition"] = {"noneOf": {"bonus.UNDEAD": "absolute", "bonus.NON_LIVING": "absolute",
                                                    "bonus.GARGOYLE": "absolute", "bonus.MIND_IMMUNITY": "absolute"}}
SPELLS["lotsAnubisMark"] = _ability_spell(
    "Mark of Anubis", "CREATURE", "Marks an enemy unit (does not end the turn). If the marked unit is destroyed, "
    "it rises as Mummies on the side of its killer.",
    {"mark": {"type": "core:timed", "bonus": {"anubisMark": {
        "type": "LOTS_ANUBIS_MARKED", "subtype": "creature.mummy", "duration": "ONE_BATTLE", "val": 1}}}},
    {"affect": ["C07SPE0"]}, "CURSE", flags={"negative": True}, extra={"targetModifier": {"smart": True}})
SPELLS["lotsAnubisMark"]["canCastWithoutSkip"] = True
SPELLS["lotsThrowAlly"] = _ability_spell(
    "Throw Ally", "CREATURE",
    "Walks up to an allied single-hex unit it can reach this turn, swings at it and throws it at an enemy: it lands "
    "next to the enemy and strikes it with 25% more damage, without retaliation.",
    {"throw": {"type": "core:lotsThrow", "bonus": 25}}, {}, "TELPTOUT", flags={"positive": True})
SPELLS["lotsHunterRunes"] = _ability_spell(
    "Hunter's Runes", "NO_TARGET",
    "Switches to the next rune: Frost (attacks slow the target by 2), Fire (+30% damage, -5 Defense), "
    "Stone (+50% Defense, -2 Speed). Does not end the turn.",
    {"rune": {"type": "core:lotsRuneCycle"}}, {"affect": ["C01SPE0"]}, "PROTECTA", flags={"positive": True})
SPELLS["lotsHunterRunes"]["canCastWithoutSkip"] = True
SPELLS["lotsChastenMark"] = _ability_spell(
    "Mark for Chastening", "CREATURE",
    "Marks an enemy unit: whenever the Chastener attacks in melee, the marked unit also takes the damage it would "
    "deal to it. Only one enemy can be marked; does not end the turn.",
    {"mark": {"type": "core:timed", "cumulative": False,
              "bonus": {"mark": {"type": "LOTS_CHASTENED", "duration": "ONE_BATTLE"}}}},
    {"affect": ["C07SPE0"]}, "CURSE", flags={"negative": True})
SPELLS["lotsChastenMark"]["canCastWithoutSkip"] = True
# Ruins: the LotS sand swamp (a quicksand patch that can be seen) and the Wendigo's step into it
_SWAMP_SIDE = {"animation": "C17SPE1", "appearAnimation": "C17SPE0", "appearSound": "QUIKSAND", "offsetY": -42}
SPELLS["lotsSandSwamp"] = _ability_spell(
    "Sand Swamp", "LOCATION", "Creates a sand swamp on the chosen free hex: a unit entering it must stop.",
    {"obstacle": {"type": "core:obstacle", "hidden": False, "passable": True, "trap": True, "turnsRemaining": -1,
                  "attacker": _SWAMP_SIDE, "defender": _SWAMP_SIDE}},
    {}, "QUIKSAND", flags={"indifferent": True})
SPELLS["lotsSandSwamp"]["canCastWithoutSkip"] = True
SPELLS["lotsSwampStep"] = _ability_spell(
    "Swamp Step", "LOCATION", "Moves to a free hex with a sand swamp (does not end the turn).",
    {"step": {"type": "core:lotsSwampStep", "swamps": ["lotsSandSwamp", "quicksand"]}},
    {}, "TELPTOUT", flags={"positive": True})
SPELLS["lotsSwampStep"]["canCastWithoutSkip"] = True
# Abyss: the Sea Snakes' swamps (2 rounds, the user's wish) and the Storm Aurelia's target
SPELLS["lotsSandSwampShort"] = _ability_spell(
    "Swamp", "LOCATION", "A swamp on the chosen free hex for 2 rounds: a unit entering it must stop.",
    {"obstacle": {"type": "core:obstacle", "hidden": False, "passable": True, "trap": True, "turnsRemaining": 2,
                  "attacker": _SWAMP_SIDE, "defender": _SWAMP_SIDE}},
    {}, "QUIKSAND", flags={"indifferent": True})
SPELLS["lotsDevourAlly"] = _ability_spell(
    "Devour Ally", "CREATURE",
    "The Mega Dragon walks up to an allied unit and devours it: the ally vanishes (no corpse) and the Mega Dragon heals "
    "by its whole health, raising its own fallen.",
    {"devour": {"type": "core:lotsDevourAlly"}}, {"affect": ["C14SPE0"]}, "SACRIF1", flags={"positive": True})
SPELLS["lotsDisarm"] = _ability_spell(
    "Disarm", "CREATURE", "The unit has 30% less Attack for 2 turns.",
    {"disarm": {"type": "core:timed", "cumulative": False, "ignoreImmunity": True, "bonus": {
        "attack": {"type": "PRIMARY_SKILL", "subtype": "primarySkill.attack", "val": -30, "valueType": "PERCENT_TO_ALL",
                   "duration": "N_TURNS", "turns": 2}}}},
    {"affect": ["C04SPW"]}, "WEAKNESS", flags={"negative": True, "nonMagical": True})
SPELLS["lotsDesignateTarget"] = _ability_spell(
    "Designate Target", "CREATURE",
    "Designates an enemy unit: whenever the unit moves, it shoots the designated one. Does not end the turn.",
    {"mark": {"type": "core:timed", "cumulative": False, "ignoreImmunity": True,
              "bonus": {"mark": {"type": "LOTS_DESIGNATED", "duration": "ONE_BATTLE"}}}},
    # a mechanic, not a spell (the user): no resistance or immunity; the Bombardier's crosshair animation (LotS)
    {"affect": ["lotsAbilities/LOTS_BOMBARD"]}, "CURSE", flags={"negative": True, "nonMagical": True})
SPELLS["lotsDesignateTarget"]["canCastWithoutSkip"] = True
SPELLS["lotsTyrantRoar"] = _ability_spell(
    "Tyrant's Roar", "NO_TARGET", "Enemies within 3 hexes get -3 Morale and -2 Speed for 2 turns.",
    {"roar": {"type": "core:timed", "aroundCaster": 3, "bonus": {
        "morale": {"type": "MORALE", "val": -3, "duration": "N_TURNS", "turns": 2},
        "speed": {"type": "STACKS_SPEED", "val": -2, "duration": "N_TURNS", "turns": 2}}}},
    {"affect": ["C14SPE0"]}, "SORROW")
SPELLS["lotsWormEmerge"] = _ability_spell(
    "Emerging", "NO_TARGET", "The Deep Worm bursts out of the ground.", {}, {"affect": ["C17SPE0"]}, "ERTHQUAK",
    flags={"indifferent": True})
SPELLS["lotsBlizzardMark"] = _ability_spell(
    "Blizzard Target", "LOCATION", "Chooses the place where the Ice Dragon's blizzard strikes after each of its actions "
    "(does not end the turn).", {"mark": {"type": "core:lotsMarkHex"}}, {"affect": ["C07SPW"]}, "FROSTING",
    flags={"indifferent": True})
SPELLS["lotsBlizzardMark"]["canCastWithoutSkip"] = True
SPELLS["lotsBlizzardStorm"] = _ability_spell(
    "Blizzard", "LOCATION", "Strikes the enemies within 2 hexes of the place.", _DMG, {"hit": ["C07SPW"]}, "FROSTING",
    extra={"range": "0-2", "targetModifier": {"smart": True}})
SPELLS["lotsShadowClone"] = _ability_spell(
    "Shadow Clone", "CREATURE",
    "Creates a shadow clone of an enemy unit; the clone fights on the Shadow Lord's side and dies from any damage.",
    {"clone": {"type": "core:clone", "maxTier": 1000}}, {"affect": ["C01SPE0"]}, "CLONE",
    flags={"negative": True})
# Pavilion: the Whipper / Overseer whips an ally (LotS: attack an ally): +4 Attack and Speed, -4 Defense
# Forge: the upgraded Biomutant repairs a non-living ally (LotS Cyborg; restores per Biomutant SPECIFIC_SPELL_POWER)
SPELLS["lotsRepair"] = _ability_spell(
    "Repair", "CREATURE", "Repairs an allied non-living unit, also bringing back destroyed creatures.",
    {"heal": {"type": "core:heal", "healLevel": "resurrect", "healPower": "permanent"}},
    {"affect": [f"{SPR}/effects/gateinf"]}, "CURE", flags={"positive": True})
SPELLS["lotsRepair"]["targetCondition"] = {"anyOf": {"bonus.NON_LIVING": "absolute", "bonus.MECHANICAL": "absolute",
                                                     "bonus.GARGOYLE": "absolute"}}
SPELLS["lotsWhip"] = _ability_spell(
    "Whip", "CREATURE", "Walks up to an allied unit it can reach this turn and whips it (no damage): +4 Attack and "
    "Speed, -4 Defense until the end of the round. An Ammut acts at once.",
    {"whip": {"type": "core:timed", "cumulative": False, "bonus": {
        "attack": {"type": "PRIMARY_SKILL", "subtype": "primarySkill.attack", "val": 4, "duration": "N_TURNS", "turns": 1},
        "speed": {"type": "STACKS_SPEED", "val": 4, "duration": "N_TURNS", "turns": 1},
        "defence": {"type": "PRIMARY_SKILL", "subtype": "primarySkill.defence", "val": -4, "duration": "N_TURNS",
                    "turns": 1}}}},
    {}, "", flags={"positive": True})  # the strike itself is the animation
# Tartarus: the Fury's ice barrier (an impassable wall of 3 hexes for 2 rounds, like the Force Field)
# LotS graphics: MTart03/04 (wide, attacker side) and MTart01/02 (narrow, defender side), appear + standing loop
_ICE_WALL = {"range": [[""]], "animation": SPR + "/effects/mtart04", "appearAnimation": SPR + "/effects/mtart03"}
SPELLS["lotsIceBarrier"] = _ability_spell(
    "Ice Barrier", "LOCATION", "Raises an impassable wall of ice for 2 rounds. Once per battle, and only by a stack of "
    "at least 10 Furies.",
    {"obstacle": {"type": "core:obstacle", "hidden": False, "passable": False, "trap": False, "turnsRemaining": 2,
                  "attacker": dict(_ICE_WALL, shape=[[""], ["TR"], ["TR", "TL"]]),
                  "defender": dict(_ICE_WALL, shape=[[""], ["TL"], ["TL", "TR"]], animation=SPR + "/effects/mtart02",
                                   appearAnimation=SPR + "/effects/mtart01")}},
    {}, "FORCEFLD", flags={"indifferent": True}, extra={"targetModifier": {"clearAffected": True}})
SPELLS_PL.update({
    "lotsWhip": ("Bicz", "Podchodzi do sojuszniczego oddziału, do którego dojdzie w tej turze, i smaga go (bez obrażeń): "
                         "+4 do ataku i szybkości, -4 do obrony do końca rundy. Ammut od razu wykonuje ruch."),
    "lotsIceBarrier": ("Lodowa Bariera", "Wznosi nieprzekraczalną ścianę lodu na 2 rundy. Raz na bitwę i tylko oddział "
                                         "liczący co najmniej 10 Furii."),
})
SPELLS_PL.update({
    "lotsShadowClone": ("Klon Cienia", "Tworzy cienistego klona wrogiego oddziału; klon walczy po stronie Pana Cieni "
                                       "i ginie od dowolnych obrażeń."),
    "lotsBlizzardMark": ("Cel Zamieci", "Wyznacza miejsce, w które uderza zamieć Lodowego Smoka po każdej jego akcji "
                                        "(nie kończy tury)."),
    "lotsBlizzardStorm": ("Zamieć", "Uderza we wrogów w promieniu 2 pól od wybranego miejsca."),
    "lotsWormEmerge": ("Wyłonienie się", "Czerw głębinowy wyłania się spod ziemi."),
    "lotsTyrantRoar": ("Ryk Tyrana", "Wrogowie w promieniu 3 pól mają -3 do morale i -2 do szybkości przez 2 tury."),
    "lotsChastenMark": ("Naznaczenie do skarcenia", "Naznacza wrogi oddział: za każdym razem, gdy Karciciel atakuje wręcz, "
                        "naznaczony oddział także otrzymuje obrażenia, jakie Karciciel by mu zadał. Naznaczony może być "
                        "tylko jeden wróg; nie kończy tury."),
    "lotsSandSwampShort": ("Bagno", "Bagno na wybranym wolnym polu przez 2 rundy: jednostka, która na nie wejdzie, musi się zatrzymać."),
    "lotsRepair": ("Naprawa", "Naprawia sojuszniczą jednostkę nieożywioną, przywracając też zniszczone jednostki."),
    "lotsDesignateTarget": ("Wskazanie celu", "Wskazuje wrogi oddział: za każdym razem, gdy jednostka się porusza, strzela "
                            "do niego. Nie kończy tury."),
    "lotsSandSwamp": ("Piaskowe bagno", "Tworzy piaskowe bagno na wybranym wolnym polu: jednostka, która na nie wejdzie, "
                      "musi się zatrzymać."),
    "lotsSwampStep": ("Krok przez bagno", "Przenosi się na wolne pole z piaskowym bagnem (nie kończy tury)."),
    "lotsHunterRunes": ("Runy Łowcy", "Zmienia runę na następną: Mróz (ataki spowalniają cel o 2), Ogień (+30% obrażeń, "
                                      "-5 obrony), Kamień (+50% obrony, -2 szybkości). Nie kończy tury."),
    "lotsThrowAlly": ("Rzut Sojusznikiem", "Wołot podchodzi do sojuszniczego oddziału jednopolowego, do którego dojdzie "
                                           "w tej turze, bierze zamach i rzuca nim we wroga: oddział ląduje obok wroga "
                                           "i atakuje go z obrażeniami większymi o 25%, bez kontrataku."),
    "lotsShieldTransfer": ("Przekazanie Tarczy", "Przekazuje całą tarczę Tetydy wybranemu sojuszniczemu oddziałowi "
                                                 "(nie kończy tury)."),
    "lotsArmorBreak3": ("Rozbicie pancerza", "Zaatakowany wróg ma -3 do obrony do swojej następnej tury."),
    "lotsArmorBreak5": ("Rozbicie pancerza", "Zaatakowany wróg ma -5 do obrony do swojej następnej tury."),
    "lotsDevour": ("Pożarcie ciała", "Przechodzi do ciała w zasięgu ruchu i je pożera: następny atak uderza 2 razy więcej."),
    "lotsRemoveObstacle": ("Utorowanie drogi", "Usuwa przeszkodę z pola bitwy (również przeszkody z czarów). "
                                                "Nie kończy tury."),
    "lotsStun": ("Ogłuszenie", "Trafiona jednostka zostaje ogłuszona: przez 2 rundy nie może działać ani oddawać, dopóki nie zostanie zaatakowana."),
    "lotsAnubisMark": ("Znak Anubisa", "Naznacza oddział wroga (nie kończy tury). Jeśli naznaczony oddział zostanie "
                                       "zniszczony, powstaje jako Mumie po stronie zabójcy."),
    "lotsSelfBerserk": ("Własny szał", "Gynosfinks wpada w szał do końca swojej następnej tury."),
    "lotsNatureStrike": ("Gniew Natury", "Uderza w jeden oddział wroga."),
    "lotsNatureMeteor": ("Spadająca Gwiazda", "Uderza w oddział wroga i wrogów obok niego."),
    "lotsNatureBurst": ("Wybuch Cierni", "Uderza w oddział wroga i wrogów obok niego."),
    "lotsNatureLightning": ("Błyskawica Natury", "Uderza we wszystkie oddziały wroga."),
    "lotsSummonSwords": ("Przywołanie Duchowych Mieczy", "Przywołuje jeden Duchowy Miecz na każdego Świętego Miecza "
                                                         "obok wybranego pola."),
})


def write_spirit_sword(files, lines, sounds, twc, cps, spr, sdir, creatures, pl, scope):
    """LotS creature 279, summoned by the Sword Saint (stats of zcrtrait row 279)."""
    lid, key = 279, "SpiritSword"
    f = lines[lid + 35].split("\t")
    hp, spd, att, dfn, dmin, dmax = (int(x) for x in f[13:19])
    cdir = os.path.join(spr, "creatures")
    shutil.copyfile(files["cr279.def"], os.path.join(cdir, f"{key}.def"))
    twc.image(twc.groups[0][lid + 2], transparent=False).convert("RGBA").save(os.path.join(cdir, f"{key}-large.png"))
    key_cyan(cps.image(cps.groups[0][lid + 2], transparent=False)).save(os.path.join(cdir, f"{key}-small.png"))
    sound = {}
    for k, suf in {"attack": "ATTK", "defend": "DFND", "killed": "KILL", "move": "MOVE", "wince": "WNCE"}.items():
        if snd_extract(SND_PATH[0], sounds, f"s{lid}{suf}", os.path.join(sdir, f"{key}{suf}.wav")):
            sound[k] = f"{SPR}/{key}{suf}"
    creatures["lotsSpiritSword"] = {
        "name": {"singular": "Spirit Sword", "plural": "Spirit Swords"},
        "faction": "neutral", "level": 1, "special": True,
        "cost": {"gold": 0}, "attack": att, "defense": dfn, "hitPoints": hp, "speed": spd,
        "damage": {"min": dmin, "max": dmax}, "growth": 1, "fightValue": int(f[9]), "aiValue": int(f[10]),
        "advMapAmount": {"min": 1, "max": 1}, "doubleWide": False,
        "abilities": {"twice": {"type": "ADDITIONAL_ATTACK", "val": 1}, "noRetaliation": {"type": "BLOCKS_RETALIATION"}},
        "graphics": {"animation": f"{SPR}/creatures/{key}.def", "map": f"{SPR}/creatures/SwordSaint-map.def",
                     "iconLarge": f"{SPR}/creatures/{key}-large", "iconSmall": f"{SPR}/creatures/{key}-small",
                     "timeBetweenFidgets": 1.0, "animationTime": {"walk": 1.0, "attack": 1.0, "idle": 10.0}},
        "sound": sound,
        "description": "Summoned by the Sword Saint; strikes together with it.",
    }
    pl[f"creatures.{scope}.lotsSpiritSword.name.singular"] = "Duchowy Miecz"
    pl[f"creatures.{scope}.lotsSpiritSword.name.plural"] = "Duchowe Miecze"
    pl[f"creatures.{scope}.lotsSpiritSword.description"] = "Przywoływany przez Świętego Miecza; uderza razem z nim."


SND_PATH = [None]

STD_IDS = {}  # standard building ids, for hall icons of moved buildings
for _lv in range(1, 8):
    for _k, _n in enumerate(["dwellingLvl%d", "dwellingUpLvl%d", "dwellingUp2Lvl%d", "dwellingUp3Lvl%d",
                             "dwellingUp4Lvl%d", "dwellingUp5Lvl%d"]):
        STD_IDS[_n % _lv] = L_UP(_lv, _k)
for _k, _n in enumerate(["dwellingLvl8", "dwellingUpLvl8", "dwellingUp2Lvl8", "dwellingUp3Lvl8"]):
    STD_IDS[_n] = 150 + _k


def rename(node, names):
    if isinstance(node, str):
        return names.get(node, node)
    if isinstance(node, list):
        return [rename(x, names) for x in node]
    if isinstance(node, dict):
        return {k: rename(v, names) for k, v in node.items()}
    return node


def write_moved_towns(base, scope, spr_root, toa_zip):
    import zipfile
    toa = zipfile.ZipFile(toa_zip)
    for town, m in MOVED_TOWNS.items():
        d = os.path.join(base, "mods", town)
        cfg = os.path.join(d, "content", "config", "lots", "level8" + town)
        os.makedirs(cfg, exist_ok=True)
        # the town as it is after Tears of Ashan 2 and the town-tweaks
        toa_town = load_vcmi_text(toa.read(f"config/town-screen/{town}.json").decode("utf-8"))[f"core:{town}"]["town"]
        # ... and as the town-tweaks part leaves it (a compatibility part: always on with Tears of Ashan 2)
        tt = json.load(open(os.path.join(ASSETS, m["tt"]), encoding="utf-8"))["core:" + town]["town"]
        buildings = {k: (dict(v) if isinstance(v, dict) else v) for k, v in toa_town["buildings"].items()}
        for k, v in tt.get("buildings", {}).items():
            if v is None or not isinstance(buildings.get(k), dict):
                buildings[k] = dict(v) if isinstance(v, dict) else v
            else:
                buildings[k].update(v)
        structures = dict(toa_town.get("structures", {}))
        structures.update(tt.get("structures", {}))
        hall = tt.get("hallSlots") or toa_town["hallSlots"]
        creatures = tt.get("creatures") or toa_town["creatures"]

        names = {old: new for old, (new, _) in m["move"].items()}
        new_b, new_s = {}, {}
        moved_from = set(names)
        for old, (new, bid) in m["move"].items():
            b = rename(buildings.get(old) or {}, names)
            if bid is not None:
                b["id"] = bid
            new_b[new] = b
            st = structures.get(old)
            if st:
                new_s[new] = rename(st, names)
        for old in moved_from - set(names.values()):
            new_b[old] = None
            new_s[old] = None
        for k, up in m.get("upgradeOf", {}).items():
            new_b[k]["upgrades"] = up
        for k, req in m.get("requires", {}).items():
            new_b.setdefault(k, {})["requires"] = req
        # buildings that stay but name a moved one
        for k, v in buildings.items():
            if k not in names and k not in new_b and isinstance(v, dict) and json.dumps(v) != json.dumps(rename(v, names)):
                new_b[k] = rename(v, names)
        for k, v in structures.items():
            if k not in names and k not in new_s and isinstance(v, dict) and json.dumps(v) != json.dumps(rename(v, names)):
                new_s[k] = rename(v, names)
        new_b["dwellingLvl8"] = {"name": "", "description": "", "cost": DWELLING8_COST, "lotsRequiresAllDwellings": True}
        if m["move"]:  # the old 8th-level building: drop what it had
            new_b["dwellingLvl8"].update({"upgrades": None, "mode": None, "requires": None})

        # only the levels that change (VCMI indexes are 1-based); the others stay as the other mods made them
        cr = {}
        if m.get("shift"):
            lv = [list(c) for c in creatures]
            cr = {"modify@5": lv[4] + lv[5], "modify@6": lv[6], "modify@7": lv[7]}
        for level, lst in m.get("creatures", {}).items():
            cr[f"modify@{level}"] = lst
        if any(k == "dwellingLvl8" for k in m["move"]):
            cr["modify@8"] = [f"{scope}:lots8{m['key']}"]  # the 8th level existed: replace it
        else:
            cr["append"] = [f"{scope}:lots8{m['key']}"]
        hall_new = rename(hall, names)
        hall_new = [[box for box in row if box and box[0] != "dwellingLvl8"] for row in hall_new]
        if m.get("lastRow"):
            boxes = {box[0]: box for box in hall_new[-1]}
            hall_new[-1] = [boxes[k] for k in m["lastRow"]]

        town_patch = {"creatures": cr, "buildings": new_b, "structures": new_s}
        if m["move"]:
            town_patch["hallSlots"] = hall_new
        towns = {f"core:{town}": {"town": town_patch}}
        # hall icons: the moved buildings keep their pictures under their new ids; frame 150 the grail with the
        # creature's portrait
        frames = [{"frame": f, "file": path} for f, path in m["frames"].items()]
        grail = Image.open(os.path.join(ASSETS, m["grail"])).convert("RGBA")
        face = Image.open(os.path.join(spr_root, "creatures", f"{m['key']}-small.png")).convert("RGBA")
        fr = Image.new("RGBA", (face.width + 4, face.height + 4), (200, 170, 60, 255))
        fr.paste(face, (2, 2), face)
        grail.paste(fr, (grail.width - fr.width - 2, 2))
        icon_dir = os.path.join(d, "content", "sprites", SPR, "halls")
        os.makedirs(icon_dir, exist_ok=True)
        grail.save(os.path.join(icon_dir, f"{town}.png"))
        frames.append({"frame": 150, "file": f"{SPR}/halls/{town}.png"})
        anim = os.path.join(d, "content", "sprites", m["icons"] + ".json")
        os.makedirs(os.path.dirname(anim), exist_ok=True)
        json.dump({"basepath": "", "images": frames}, open(anim, "w"), indent="\t")

        key = m["key"]
        name_en = f"{NAMES_EN.get(key, (key, key + 's'))[1]} Dwelling"
        new_b["dwellingLvl8"]["name"] = name_en
        new_b["dwellingLvl8"]["description"] = f"Allows you to recruit {NAMES_EN.get(key, (key, key + 's'))[1]}."
        json.dump(towns, open(os.path.join(cfg, "towns.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        json.dump({f"{scope}:lots8{key}": {"faction": town}},
                  open(os.path.join(cfg, "creatures.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        # dwellingLvl8 already exists in these towns (Tears of Ashan 2 / town-tweaks): its texts keep their scope,
        # the moved buildings are new ones of this sub-mod
        pl = {}
        # the 8th-level building is the one of Tears of Ashan 2 (Tower, Stronghold) or of town-tweaks (Fortress)
        own = (f"building.legacy-of-the-silence.town-tweaks.{m['tweak']}.{town}" if town == "fortress"
               else f"building.tears-of-ashan2.{town}")
        pl[f"{own}.dwellingLvl8.name"] = "Siedlisko: " + NAMES_PL[key][1]
        for k in list(pl):
            pl[k.replace(".name", ".description")] = "Pozwala rekrutować: " + NAMES_PL[key][1] + "."
        json.dump(pl, open(os.path.join(cfg, "polish.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        for k, v in m.get("polish", {}).items():
            pl[f"building.{scope}.{town}.{town}.{k}.name"] = v
        for k, v in m.get("polishCore", {}).items():
            pl[f"building.core.{town}.{k}.name"] = v
        json.dump(pl, open(os.path.join(cfg, "polish.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        json.dump({
            "name": f"8th-level dwelling: {town}",
            "description": f"{town}: the creature that Tears of Ashan 2 put in the 8th slot goes back to its own level "
                           "(as an exclusive alternative), and the 8th slot gets the LotS 8th-level creature "
                           "(needs the LotS fork of VCMI).",
            "polish": {"name": f"Siedlisko 8. poziomu: {town}",
                       "description": f"{town}: jednostka, którą Tears of Ashan 2 umieścił w slocie 8, wraca na swój "
                                      "poziom (jako wykluczająca się alternatywa), a slot 8 dostaje jednostkę 8. poziomu "
                                      "z LotS (wymaga wersji VCMI z LotS).",
                       "translations": [f"config/lots/level8{town}/polish.json"]},
            "version": VERSION, "author": "Port of Legacy of the Silence (kongsuni)", "modType": "Creatures",
            "depends": ["tears-of-ashan2", f"legacy-of-the-silence.town-tweaks.{m['tweak']}"],
            "softDepends": LATE_PATCHERS,
            "factions": [f"config/lots/level8{town}/towns.json"],
            "creatures": [f"config/lots/level8{town}/creatures.json"],
            **({"heroes": [f"config/lots/level8{town}/heroes.json"]} if TOWN_LINEUPS.get(town, {}).get("heroes") else {}),
        }, open(os.path.join(d, "mod.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")


# Per-town creature changes (the user's guidelines, LOTS_BACKLOG.md): creatures that work "as in LotS" get their LotS
# stats and abilities (VCMI-only abilities removed), new LotS creatures are added with their LotS graphics
# (recoloured when they are an alternative of a creature that looks the same). Written into the town's level8 sub.
_SPEED_IMMUNE = {"immuneSlow": {"type": "SPELL_IMMUNITY", "subtype": "spell.slow"},
                 "immuneHaste": {"type": "SPELL_IMMUNITY", "subtype": "spell.haste"}}
def _coral_tier(desc, gold, n, classes):
    """One choice of the Magic Coral: the cost (limiter + paid) and a random artifact of the classes."""
    cost = {"gold": gold, "mercury": n, "sulfur": n, "crystal": n, "gems": n}
    return {"description": desc, "limiter": {"resources": cost},
            "resources": {k: -v for k, v in cost.items()},
            "artifacts": [{"class": classes}],
            "message": "{Magiczny Koral}\n\nKoral tworzy artefakt."}


# LotS plant units (the user's list, item 17): a marker with the description, +50% damage from fire spells and
# -50% from water spells (hidden, the marker explains them)
def plant(extra=None):
    ab = {"lotsPlant": {"type": "LOTS_PLANT"},
          "lotsPlantFire": {"type": "SPELL_DAMAGE_REDUCTION", "subtype": "spellSchool.fire", "val": -50, "hidden": True},
          "lotsPlantWater": {"type": "SPELL_DAMAGE_REDUCTION", "subtype": "spellSchool.water", "val": 50, "hidden": True}}
    ab.update(extra or {})
    return {"abilities": ab}


# icons of the LotS ability spells (the unit's cast button and effect icons): a frame of the original SpellInt
# (HD Remastered pngs, 48x36), by the id of the original spell it resembles; frame = spell id + 1
SPELL_ICON_FROM = {
    "lotsThunderChain": 19, "lotsOracleStrike": 57, "lotsHellMark": 42, "lotsNatureStrike": 17, "lotsNatureMeteor": 23,
    "lotsNatureBurst": 21, "lotsNatureLightning": 26, "lotsSummonSwords": 55, "lotsSelfBerserk": 59,
    "lotsShieldTransfer": 27, "lotsAnubisMark": 52, "lotsThrowAlly": 63, "lotsHunterRunes": 44, "lotsChastenMark": 42,
    "lotsSandSwamp": 10, "lotsSwampStep": 10, "lotsSandSwampShort": 10, "lotsDesignateTarget": 44,
    "lotsTyrantRoar": 50, "lotsWormEmerge": 14, "lotsBlizzardMark": 20, "lotsBlizzardStorm": 20,
    "lotsDevourAlly": 38, "lotsDisarm": 45, "lotsOracleSummonFire": 66, "lotsOracleSummonEarth": 67, "lotsOracleSummonWater": 68, "lotsOracleSummonAir": 69,
    "lotsShadowClone": 65, "lotsRepair": 37, "lotsRemoveObstacle": 64, "lotsStun": 62, "lotsArmorBreak3": 45, "lotsArmorBreak5": 45, "lotsWhip": 43, "lotsIceBarrier": 12, "lotsBeelzebubPull": 63,
}


def write_spell_icons(hd_zip, base, spells):
    import zipfile
    hd = zipfile.ZipFile(hd_zip)
    names = {n.lower(): n for n in hd.namelist()}
    out = os.path.join(base, "content", "sprites", "lotsSpellIcons")
    os.makedirs(out, exist_ok=True)
    for sid, spell in spells.items():
        if spell.get("graphics", {}).get("iconEffect"):
            continue
        # own icons (assets/spellIcons): Designate Target = the Bombardier's crosshair (the user, 20.12)
        own = os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets", "spellIcons", sid + ".png")
        if os.path.isfile(own):
            shutil.copyfile(own, os.path.join(out, f"{sid}.png"))
            spell.setdefault("graphics", {})["iconEffect"] = f"lotsSpellIcons/{sid}"
            continue
        frame = SPELL_ICON_FROM.get(sid, 41) + 1  # default: Bless
        src = names.get(f"sprites/spellint/0_{frame}.png")
        if not src:
            continue
        open(os.path.join(out, f"{sid}.png"), "wb").write(hd.read(src))
        spell.setdefault("graphics", {})["iconEffect"] = f"lotsSpellIcons/{sid}"


# changes of creatures of the base game and of mods without their own sub-mod here (always loaded)
CORE_PATCH = {
    # Grand Elf: 10% chance that a shot knocks the target 1 hex back (the user's wish, 19.12); keeps the double shot
    "core:grandElf": {"abilities": {"lotsKnockback": {"type": "LOTS_KNOCKBACK", "val": 10}}},
    # Zombie (item 20): no disease, a weakness aura instead (adjacent enemies -2 Attack and Defense)
    "core:zombieLord": {"abilities": {"castDisease": None, "lotsWeakAura": {"type": "LOTS_WEAKNESS_AURA", "val": 2}}},
    "core:dendroidGuard": plant(),
    "core:dendroidSoldier": plant(),
}

TOWN_LINEUPS = {
    # Factory tier 5 upgrade Olgoi-Khorkhoi (HotA, the user's wish 19.12): devours corpses for 2 extra strikes
    "factory": {
        "patch": {"hota.factory:olgoiKhorkhoi": {"abilities": {
            "lotsDevour": {"type": "SPELLCASTER", "subtype": "spell.lotsDevour", "val": 0},
            "lotsDevourCasts": {"type": "CASTS", "val": 50},
            # attacking from a hex with a corpse eats it at once and strikes 2 more times (the user, 20.12); the spell
            # above stays for eating a corpse when there is nobody to attack (takes the turn)
            "lotsDevourOnAttack": {"type": "LOTS_DEVOUR_ON_ATTACK", "val": 2},
            "castsymMeditation": None, "castsCount": None}}},  # no Larva summoning (the user, 19.12)
    },
    # Pavilion (the user's plan): tiers 1-2 as in LotS (Wadjets on 1, Whippers on 2), tier 3 as in VCMI, tiers 4-6 as
    # in LotS (the Devouring Ammut keeps its VCMI Life Eater instead of ignoring defense), tier 7 VCMI plus the LotS
    # Divine Anubis as an alternative upgrade with the model of the Anubian Blade Master (New Monsters Pack)
    "pavilion": {
        "patch": {
            "new-pavilion:wadjet": {"level": 1, "hitPoints": 5, "speed": 5, "attack": 4, "defense": 5,
                                    "damage": {"min": 1, "max": 3}, "cost": {"gold": 60}, "growth": 14},
            "new-pavilion:venomousWadjet": {
                "level": 1, "hitPoints": 6, "speed": 7, "attack": 6, "defense": 5, "damage": {"min": 2, "max": 3},
                "cost": {"gold": 75}, "growth": 14,
                # the user, 2.01: 20% chance of basic Poison instead of the preemptive retaliation
                "abilities": {"poisonous": None, "lotsPoison": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.poison", "val": 20, "addInfo": [1, 0]}}},
            "new-pavilion:whipper": {
                "upgrades": ["new-pavilion:overseer", "lotsDesertGuard"],
                "level": 2, "hitPoints": 12, "speed": 4, "attack": 6, "defense": 3, "damage": {"min": 2, "max": 4},
                "cost": {"gold": 100}, "growth": 9,
                "abilities": {"tribute1": None, "tribute2": None,
                              "whip": {"type": "SPELLCASTER", "subtype": "spell.lotsWhip", "val": 0},
                              "whipCasts": {"type": "CASTS", "val": 99},
                              # walks up to the ally and strikes it without damage, as in LotS (fork)
                              "whipStrike": {"type": "LOTS_WHIP_STRIKE", "subtype": "spell.lotsWhip", "hidden": True}}},
            "new-pavilion:overseer": {
                "level": 2, "hitPoints": 15, "speed": 6, "attack": 7, "defense": 5, "damage": {"min": 2, "max": 4},
                "cost": {"gold": 140}, "growth": 9,
                "abilities": {"tribute1": None, "tribute2": None,
                              "whip": {"type": "SPELLCASTER", "subtype": "spell.lotsWhip", "val": 0},
                              "whipCasts": {"type": "CASTS", "val": 99},
                              # walks up to the ally and strikes it without damage, as in LotS (fork)
                              "whipStrike": {"type": "LOTS_WHIP_STRIKE", "subtype": "spell.lotsWhip", "hidden": True}}},
            "new-pavilion:sekhmet": {
                "hitPoints": 30, "speed": 5, "attack": 10, "defense": 8, "damage": {"min": 6, "max": 9}, "shots": 12,
                "cost": {"gold": 350}, "growth": 4,
                "abilities": {"healPower": None, "spellPoints": None, "healLife": None,
                              "cureAll": {"type": "LOTS_ALLY_SPELL_ON_SHOT", "subtype": "spell.cure", "val": 20}}},
            "new-pavilion:sekhmetPriestess": {
                "hitPoints": 35, "speed": 7, "attack": 10, "defense": 10, "damage": {"min": 7, "max": 10}, "shots": 24,
                "cost": {"gold": 425}, "growth": 4,
                "abilities": {"healPower": None, "spellPoints": None, "healLife": None,
                              "cureAll": {"type": "LOTS_ALLY_SPELL_ON_SHOT", "subtype": "spell.cure", "val": 20},
                              "shieldAll": {"type": "LOTS_ALLY_SPELL_ON_SHOT", "subtype": "spell.shield", "val": 20}}},
            "new-pavilion:ammut": {
                "hitPoints": 50, "speed": 6, "attack": 12, "defense": 7, "damage": {"min": 12, "max": 16},
                "cost": {"gold": 500}, "growth": 3,
                "abilities": {"noRetaliate": None,
                              "whipped": {"type": "LOTS_ACT_AGAIN_WHEN_WHIPPED", "subtype": "spell.lotsWhip"}}},
            "new-pavilion:sunAmmut": {
                "hitPoints": 50, "speed": 8, "attack": 13, "defense": 10, "damage": {"min": 12, "max": 16},
                "cost": {"gold": 600}, "growth": 3,
                "abilities": {"noRetaliate": None,  # keeps its VCMI Life Eater (the user's wish)
                              "whipped": {"type": "LOTS_ACT_AGAIN_WHEN_WHIPPED", "subtype": "spell.lotsWhip"}}},
            "new-pavilion:sphinx": {
                "hitPoints": 100, "speed": 8, "attack": 14, "defense": 14, "damage": {"min": 15, "max": 22},
                "cost": {"gold": 1000}, "growth": 2,
                "abilities": {"magicResistance": None, "rowGaze": {"type": "LOTS_BLOCK_ROW_SHOOTING", "val": 0}}},
            "new-pavilion:elderSphinx": {
                "hitPoints": 100, "speed": 12, "attack": 17, "defense": 14, "damage": {"min": 18, "max": 24},
                "cost": {"gold": 1300}, "growth": 2,
                "abilities": {"magicResistance": None, "buffNegation": None, "spellDuration": None,
                              "rowGaze": {"type": "LOTS_BLOCK_ROW_SHOOTING", "val": 1}}},
            # tier 7: the Anubian can also be upgraded to the LotS Divine Anubis (same cost as the Divine Anubian)
            "new-pavilion:anubis": {"upgrades": ["new-pavilion:anubisWarrior", "lotsDivineAnubis"]},
            # tier 6 (the user's list, item 115, stats approved 19.12): the Horuses of the New Monsters Pack (Pavilion
            # Pharaoh) become an exclusive alternative to the Sphinxes, own dwelling; only the new abilities (the user):
            # Executioner (+50% / +100% against units below half of their starting number) and Vigilance (the first
            # attack on them each round -25% / -50%)
            "new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh:horus": {
                "level": 6, "cost": {"gold": 1000}, "attack": 15, "defense": 12, "hitPoints": 90, "speed": 10,
                "damage": {"min": 16, "max": 22}, "growth": 2, "fightValue": 1500, "aiValue": 1800, "spellPoints": 0,
                "upgrades": ["new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh:divinehorus"],
                "description": "{Horus}\n\nFalcon-headed winged warriors of the desert.\n\n+50% damage against units with fewer than half of their starting number. The first attack against it each round deals 25% less damage.",
                "abilities": {"magicResistance": None, "deathStare": None,
                              "fly": {"type": "FLYING"},
                              "executioner": {"type": "LOTS_EXECUTIONER", "val": 50},
                              "vigilance": {"type": "LOTS_FIRST_HIT_GUARD", "val": 25}}},
            "new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh:divinehorus": {
                "level": 6, "cost": {"gold": 1300}, "attack": 18, "defense": 14, "hitPoints": 100, "speed": 13,
                "damage": {"min": 18, "max": 26}, "growth": 2, "fightValue": 1900, "aiValue": 2300, "spellPoints": 0,
                "description": "{Divine Horus}\n\nThe higher caste of the falcon warriors.\n\n+100% damage against units with fewer than half of their starting number. The first attack against it each round deals 50% less damage.",
                "abilities": {"magicResistance": None, "deathStare": None, "RANDOMSPELLCASTER": None,
                              "ADDITIONALATTACK": None, "spellpoints": None, "spellsLength": None,
                              "fly": {"type": "FLYING"},
                              "executioner": {"type": "LOTS_EXECUTIONER", "val": 100},
                              "vigilance": {"type": "LOTS_FIRST_HIT_GUARD", "val": 50}}},
        },
        "new": {"lotsDesertGuard": ({
            # tier 2 alternative upgrade of the Whipper (the user's wish, 19.12): the Desert Guard of the New
            # Monsters Pack (Pavilion Pharaoh), stats as the Overseer's (approved)
            "name": {"singular": "Desert Guard", "plural": "Desert Guards"}, "faction": "pavilion", "level": 2,
            "cost": {"gold": 140}, "attack": 7, "defense": 6, "hitPoints": 16, "speed": 6,
            "damage": {"min": 2, "max": 4}, "growth": 9, "fightValue": 330, "aiValue": 370,
            "advMapAmount": {"min": 12, "max": 25},
            "abilities": {"ImmuneToCharge": {"type": "CHARGE_IMMUNITY"}, "noRetaliate": {"type": "BLOCKS_RETALIATION"}},
            "graphics": {"animation": "bastion/battle/creatures/Overseer.def", "map": "bastion/map/creatures/OverseerMap.def",
                         "iconSmall": "bastion/iconsSmall/creatures/OverseerSmall.bmp",
                         "iconLarge": "bastion/iconsBig/creatures/Overseer.bmp",
                         "timeBetweenFidgets": 1, "animationTime": {"walk": 1.1, "idle": 10.0, "attack": 1.0}},
            "sound": {"attack": "bastion/overAtt.wav", "defend": "bastion/wippDef.wav", "killed": "bastion/wippDie.wav",
                      "move": "bastion/wippWalk.wav", "wince": "bastion/wippHit.wav"},
            "description": "No enemy retaliation. Immune to charge bonus damage.",
        }, ("Pustynny Strażnik", "Pustynni Strażnicy")),
                "lotsDivineAnubis": ({
            "name": {"singular": "Divine Anubis", "plural": "Divine Anubises"}, "faction": "pavilion", "level": 7,
            "cost": {"gold": 4000, "mercury": 2},  # as the Divine Anubian
            # between the LotS Divine Anubis (25/25, 250 HP, 30-50, 18) and the Divine Anubian (30/20, 250, 40-45, 14)
            "attack": 27, "defense": 23, "hitPoints": 250, "speed": 15, "damage": {"min": 35, "max": 48},
            "growth": 1, "fightValue": 3800, "aiValue": 5000, "advMapAmount": {"min": 1, "max": 3},
            "abilities": {
                "fly": {"type": "FLYING"},
                "noRetaliation": {"type": "BLOCKS_RETALIATION"},
                "petrify": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.stoneGaze", "val": 20},
                # the mark is placed by hand (the user's wish): a free ability, then the Anubis can still act
                "markSpell": {"type": "SPELLCASTER", "subtype": "spell.lotsAnubisMark", "val": 3},
                "markCasts": {"type": "CASTS", "val": 99}},
            "graphics": {"animation": "bastion/battle/creatures/AnubisWarrior.def",
                         "map": "bastion/map/creatures/AnubisWarriorMap.def",
                         "iconSmall": "bastion/iconsSmall/creatures/AnubisWarriorSmall.bmp",
                         "iconLarge": "bastion/iconsBig/creatures/AnubisWarrior.bmp",
                         "timeBetweenFidgets": 1, "animationTime": {"walk": 1.0, "idle": 10.0, "attack": 1.0}},
            "sound": {"attack": "bastion/anubAtt.wav", "defend": "bastion/anubDef.wav", "killed": "bastion/anubDie.wav",
                      "move": "DEVLMOVE.wav", "wince": "bastion/anubHit.wav"},
            "description": "Flying. No enemy retaliation. 20% chance to petrify on attack. Its attacks mark the target: "
                           "a marked stack that is annihilated rises as Mummies on the Anubis' side.",
        }, ("Boski Anubis", "Boscy Anubisowie"))},
        "creatures": {"modify@1": ["new-pavilion:wadjet", "new-pavilion:venomousWadjet"],
                      "modify@2": ["new-pavilion:whipper", "new-pavilion:overseer", "lotsDesertGuard"],
                      "modify@6": ["new-pavilion:sphinx", "new-pavilion:elderSphinx", "new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh:horus",
                                   "new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh:divinehorus"],
                      "modify@7": ["new-pavilion:anubis", "new-pavilion:anubisWarrior", "lotsDivineAnubis"]},
        "buildings": {
            "dwellingLvl1": {"name": "Wadjet Nests", "description": "Allows you to recruit Wadjets."},
            "dwellingUpLvl1": {"name": "Upg. Wadjet Nests", "description": "Allows you to recruit Venomous Wadjets."},
            "dwellingLvl2": {"name": "Settlement", "description": "Allows you to recruit Whippers."},
            "dwellingUpLvl2": {"name": "Upg. Settlement", "description": "Allows you to recruit Overseers."},
            "dwellingUp2Lvl2": {
                "name": "Guard Post", "description": "Allows you to recruit Desert Guards.",
                "mode": "auto", "upgrades": "dwellingLvl2", "requires": ["dwellingUpLvl2"]},
            # the Horuses: an exclusive alternative to the Sphinx Barracks (same costs), in its place on the town screen
            "dwellingLvl6": {"requires": ["allOf", ["mageGuild1"], ["dwellingLvl4"], ["noneOf", ["lotsDwellingLvl6H"]]]},
            "lotsDwellingLvl6H": {"id": L_UP(6, 2), "name": "Shrine of Falcons", "description": "Allows you to recruit Horuses.",
                                  "cost": {"gold": 4000, "ore": 10, "sulfur": 4},
                                  "requires": ["allOf", ["mageGuild1"], ["dwellingLvl4"], ["noneOf", ["dwellingLvl6"]]]},
            "lotsDwellingUpLvl6H": {"id": L_UP(6, 3), "name": "Upg. Shrine of Falcons",
                                    "description": "Allows you to recruit Divine Horuses.",
                                    "cost": {"gold": 3000, "ore": 10, "gems": 5},
                                    "requires": ["allOf", ["fort"]], "upgrades": "lotsDwellingLvl6H"},
            "dwellingUp2Lvl7": {
                "name": "Upg. Ancient Tomb", "description": "Allows you to recruit Divine Anubises.",
                "mode": "auto", "upgrades": "dwellingLvl7", "requires": ["dwellingUpLvl7"]},
        },
        # the nests and the settlement change places on the town screen and in the hall
        "structures": {
            "dwellingLvl1": {"animation": "towndefsPavilion/30-dwelling-1", "area": "town-screenPavilion/buildings-area/30-dwelling-1",
                             "border": "town-screenPavilion/buildings-border/30-dwelling-1", "x": 575, "y": 258, "z": 4},
            "dwellingUpLvl1": {"animation": "towndefsPavilion/37-dwelling-upgrade-1",
                               "area": "town-screenPavilion/buildings-area/37-dwelling-upgrade-1",
                               "border": "town-screenPavilion/buildings-border/37-dwelling-upgrade-1", "x": 575, "y": 258, "z": 4},
            "dwellingLvl2": {"animation": "towndefsPavilion/31-dwelling-2", "area": "town-screenPavilion/buildings-area/31-dwelling-2",
                             "border": "town-screenPavilion/buildings-border/31-dwelling-2", "x": 0, "y": 94, "z": -4},
            # the Horuses use the Sphinx building on the town screen (the user, 20.12): the two dwellings exclude each other
            "lotsDwellingLvl6H": {"animation": "towndefsPavilion/34-dwelling-5", "area": "town-screenPavilion/buildings-area/34-dwelling-5",
                                  "border": "town-screenPavilion/buildings-border/34-dwelling-5", "x": 0, "y": 209, "z": 4},
            "lotsDwellingUpLvl6H": {"animation": "towndefsPavilion/41-dwelling-upgrade-5",
                                    "area": "town-screenPavilion/buildings-area/41-dwelling-upgrade-5",
                                    "border": "town-screenPavilion/buildings-border/41-dwelling-upgrade-5", "x": 0, "y": 209, "z": 4},
            "dwellingUpLvl2": {"animation": "towndefsPavilion/38-dwelling-upgrade-2",
                               "area": "town-screenPavilion/buildings-area/38-dwelling-upgrade-2",
                               "border": "town-screenPavilion/buildings-border/38-dwelling-upgrade-2", "x": 0, "y": 91, "z": -4},
        },
        "hallPngs": {"anim": "town-hallPavilion", "dir": "pavilionHall",
                     "frames": {30: "pavilionHall30.png", 31: "pavilionHall31.png", 37: "pavilionHall37.png",
                                38: "pavilionHall38.png", L_UP(6, 2): "pavilionHall49.png",
                                L_UP(6, 3): "pavilionHall56.png"}},
        # the free fourth place of the hall's third row
        "hallSlots": {"modify@3": [["special3"], ["workshop"], ["horde1"], ["lotsDwellingLvl6H", "lotsDwellingUpLvl6H"]]},
        "hallRowFrames": {"2": 0},  # that row drawn with the 4 frames of the first
        "townImages": {"pavilionHorus/horusShrineSmall.png": "horusShrineSmall", "pavilionHorus/horusShrineSmallUp.png": "horusShrineSmallUp"},
        "files": {"pavilionHorus/horusShrineSmall-area.png": "sprites/lotsLevel8/town/horusShrineSmall-area.png",
                  "pavilionHorus/horusShrineSmall-border.png": "sprites/lotsLevel8/town/horusShrineSmall-border.png"},
        "polish": {"lotsDwellingLvl6H": ("Świątynia Sokołów", "Pozwala rekrutować: Horusy."),
                   "lotsDwellingUpLvl6H": ("Ul. Świątynia Sokołów", "Pozwala rekrutować: Boskie Horusy."),
                   "dwellingUp2Lvl7": ("Ul. Starożytny Grobowiec", "Pozwala rekrutować: Boscy Anubisowie."),
                   "dwellingUp2Lvl2": ("Posterunek Straży", "Pozwala rekrutować: Pustynni Strażnicy.")},
        "polishRaw": {
            "creatures.new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh.horus.name.singular": "Horus", "creatures.new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh.horus.name.plural": "Horusy",
            "creatures.new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh.divinehorus.name.singular": "Boski Horus",
            "creatures.new-monsters-pack.kurek-creatures.new-content-for-pavilion.pavilionpharaoh.divinehorus.name.plural": "Boskie Horusy",
            "building.new-pavilion.pavilion.dwellingLvl1.name": "Gniazda Uadżetów",
            "building.new-pavilion.pavilion.dwellingLvl1.description": "Gniazda Uadżetów pozwalają rekrutować Uadżety.",
            "building.new-pavilion.pavilion.dwellingUpLvl1.name": "Ul. Gniazda Uadżetów",
            "building.new-pavilion.pavilion.dwellingUpLvl1.description": "Ul. Gniazda Uadżetów pozwalają rekrutować Jadowite Uadżety.",
            "building.new-pavilion.pavilion.dwellingLvl2.name": "Osada",
            "building.new-pavilion.pavilion.dwellingLvl2.description": "Osada pozwala rekrutować Biczowników.",
            "building.new-pavilion.pavilion.dwellingUpLvl2.name": "Ul. Osada",
            "building.new-pavilion.pavilion.dwellingUpLvl2.description": "Ul. Osada pozwala rekrutować Nadzorców.",
        },
    },
    # Highlands (the user's plan): tier 1 as in LotS, 2 VCMI, 3 LotS, 4 VCMI, 5 LotS + immune to fire spells,
    # 6 VCMI plus an exclusive alternative dwelling with the LotS Rune Priests (LotS model), 7 VCMI
    "highlands": {
        "patch": {
            "highlands-town:bdefender": {"hitPoints": 10, "speed": 3, "attack": 3, "defense": 5,
                                         "damage": {"min": 2, "max": 3}, "cost": {"gold": 50}, "growth": 12},
            "highlands-town:bmountainguard": {
                "hitPoints": 12, "speed": 4, "attack": 4, "defense": 6, "damage": {"min": 2, "max": 3},
                "cost": {"gold": 70}, "growth": 12,
                "abilities": {"damageReduction": None, "defenseStance": None,
                              "guardStance": {"type": "LOTS_GUARD_STANCE", "val": 10}}},
            "highlands-town:bbrute": {
                "hitPoints": 22, "speed": 5, "attack": 7, "defense": 2, "damage": {"min": 2, "max": 5},
                "cost": {"gold": 200}, "growth": 8,
                "abilities": {"fearless": None, "twice": {"type": "ADDITIONAL_ATTACK", "val": 1},
                              "berserkFury": {"type": "LOTS_BERSERK_DAMAGE", "val": 100}}},
            "highlands-town:bberserker": {
                "hitPoints": 25, "speed": 7, "attack": 8, "defense": 2, "damage": {"min": 2, "max": 5},
                "cost": {"gold": 250}, "growth": 8,
                "abilities": {"fearless": None, "castsCount": None, "barbarity": None, "extraAttack": None,
                              "twice": {"type": "ADDITIONAL_ATTACK", "val": 1},
                              "berserkFury": {"type": "LOTS_BERSERK_DAMAGE", "val": 100},
                              "selfBerserk": {"type": "SPELLCASTER", "subtype": "spell.lotsSelfBerserk", "val": 0},
                              "selfBerserkCasts": {"type": "CASTS", "val": 99}}},
            "highlands-town:bgladiator": {
                "hitPoints": 65, "speed": 4, "attack": 11, "defense": 14, "damage": {"min": 12, "max": 16},
                "cost": {"gold": 525}, "growth": 3,
                "abilities": {"fireImmune": {"type": "SPELL_SCHOOL_IMMUNITY", "subtype": "spellSchool.fire"}}},
            "highlands-town:bflameglad": {
                "hitPoints": 65, "speed": 5, "attack": 11, "defense": 16, "damage": {"min": 12, "max": 16},
                "cost": {"gold": 600}, "growth": 3,
                "abilities": {"threeHeads": None, "noRetaliation": None,
                              "fireImmune": {"type": "SPELL_SCHOOL_IMMUNITY", "subtype": "spellSchool.fire"},
                              "flameRune": {"type": "LOTS_RUNE_OF_FLAME", "val": 10}}},
            # Rune Priests / Patriarchs ride boars: 2 hexes (the user's list, item 96)
            "lotsRunePriest": {"upgrades": ["lotsRunePatriarch"], "doubleWide": True},
            "lotsRunePatriarch": {"doubleWide": True},
        },
        "lots": [
            (397, "RunePriest", ("Kapłan Run", "Kapłani Run"), 6, None, {
                "shooter": {"type": "SHOOTER"}, "lightningRune": {"type": "LOTS_RUNE_OF_LIGHTNING", "val": 15}}, None),
            (398, "RunePatriarch", ("Patriarcha Run", "Patriarchowie Run"), 6, None, {
                "shooter": {"type": "SHOOTER"}, "noMeleePenalty": {"type": "NO_MELEE_PENALTY"},
                "lightningRune": {"type": "LOTS_RUNE_OF_LIGHTNING", "val": 15}}, None),
        ],
        "creatures": {"modify@6": ["highlands-town:bmammoth", "highlands-town:bmammothlord", "lotsRunePriest",
                                   "lotsRunePatriarch"]},
        "buildings": {
            "dwellingLvl6": {"requires": ["allOf", ["dwellingLvl4"], ["noneOf", ["lotsDwellingLvl6R"]]]},
            "lotsDwellingLvl6R": {"id": L_UP(6, 2), "name": "Circle of Runes", "description": "Allows you to recruit Rune Priests.",
                                  "cost": {"gold": 4000, "ore": 15, "gems": 5, "crystal": 5, "mercury": 5},
                                  "requires": ["allOf", ["dwellingLvl4"], ["noneOf", ["dwellingLvl6"]]]},
            "lotsDwellingUpLvl6R": {"id": L_UP(6, 3), "name": "Upg. Circle of Runes",
                                    "description": "Allows you to recruit Rune Patriarchs.",
                                    "cost": {"gold": 4000, "ore": 10, "sulfur": 5, "crystal": 3, "mercury": 3},
                                    "upgrades": "lotsDwellingLvl6R"},
        },
        # the same place on the town screen as the Hall of Clan (only one of the two can be built)
        "structures": {
            "lotsDwellingLvl6R": {"animation": "highlands/town-screen/buildings/TBFGdw_5",
                                  "area": "highlands/town-screen/buildings-area/TZFGdw_5",
                                  "border": "highlands/town-screen/buildings-border/TOFGdw_5", "x": 0, "y": 0, "z": 2},
            "lotsDwellingUpLvl6R": {"animation": "highlands/town-screen/buildings/TBFGup_5",
                                    "area": "highlands/town-screen/buildings-area/TZFGup_5",
                                    "border": "highlands/town-screen/buildings-border/TOFGup_5", "x": 0, "y": 0, "z": 2},
        },
        "hallSlots": {"modify@2": [["marketplace", "resourceSilo"], ["mageGuild1", "mageGuild2", "mageGuild3", "mageGuild4"],
                                   ["special1"], ["lotsDwellingLvl6R", "lotsDwellingUpLvl6R"]]},
        "hallIcons": {"anim": "highlands/town-hall", "def": "HALLTPFG.def", "frames": {L_UP(6, 2): 35, L_UP(6, 3): 42}},
        "polish": {"lotsDwellingLvl6R": ("Krąg Run", "Pozwala rekrutować: Kapłani Run."),
                   "lotsDwellingUpLvl6R": ("Ulepszony Krąg Run", "Pozwala rekrutować: Patriarchowie Run.")},
    },
    # Tartarus (the user's plan): tier 1 as in LotS (Owls, LotS model), tier 2 Ice Golems or (exclusive) the LotS
    # Uroxes, tier 3 as in LotS (Stygains / Furies; the ice barrier once per battle, by at least 10 Furies)
    "tartarus": {
        "patch": {
            # Supreme Gelugon (the user's list, item 94): 3 casts, Taste of Pain +30% damage (was 15%)
            "tartarus-town:tartarcab": {"abilities": {
                "castsAmount": {"type": "CASTS", "val": 3},
                "combatEvent": {"type": "ON_COMBAT_EVENT", "subtype": "combatEventAfterAttacked", "hidden": True,
                                "addInfo": {"effect": [{"action": "bonus", "targetEnemy": False, "bonus": {
                                    "type": "CREATURE_DAMAGE", "subtype": "creatureDamageBoth", "val": 30,
                                    "valueType": "PERCENT_TO_ALL", "duration": ["UNTIL_OWN_ATTACK"]}}]}}}},
            "lotsOwl": {"upgrades": ["lotsSilence"]},
            "lotsUrox": {"upgrades": ["lotsBizmoth"]},
            "lotsStygain": {"upgrades": ["lotsFury"]},
        },
        "lots": [
            # haste when hit: only the Silence (the user's list, item 91)
            (401, "Owl", ("Sowa", "Sowy"), 1, None, {"fly": {"type": "FLYING"}}, None),
            (402, "Silence", ("Cisza", "Cisze"), 1, None, {
                "fly": {"type": "FLYING"}, "haste": {"type": "LOTS_SPELL_WHEN_HIT", "subtype": "spell.haste", "val": 1},
                "toShooter": {"type": "LOTS_TELEPORT_TO_SHOOTER"}}, None),
            (403, "Urox", ("Uroks", "Uroksy"), 2, None, {"jousting": {"type": "JOUSTING", "val": 5}}, None),
            (404, "Bizmoth", ("Bizmot", "Bizmoty"), 2, None, {
                "jousting": {"type": "JOUSTING", "val": 5}, "block": {"type": "LOTS_DEFEND_BLOCK"}}, None),
            (405, "Stygain", ("Stygijka", "Stygijki"), 3, None, {"shooter": {"type": "SHOOTER"}}, None),
            (406, "Fury", ("Furia Lodu", "Furie Lodu"), 3, None, {
                "shooter": {"type": "SHOOTER"},
                "iceBarrier": {"type": "SPELLCASTER", "subtype": "spell.lotsIceBarrier", "val": 3},
                "iceBarrierCasts": {"type": "CASTS", "val": 99},
                "oncePerBattle": {"type": "LOTS_SPELL_CASTS_LIMIT", "subtype": "spell.lotsIceBarrier", "val": 1},
                "tenFuries": {"type": "LOTS_SPELL_MIN_COUNT", "subtype": "spell.lotsIceBarrier", "val": 10}},
             ("Ice Fury", "Ice Furies")),
        ],
        # starting armies: tier 1 and 3 units replaced by ours (the user's wish, 19.12)
        "heroes": {"tartarus-town:tarhero01": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "lotsOwl", "min": 20, "max": 25}, {"creature": "lotsOwl", "min": 20, "max": 25}]}, "tartarus-town:tarhero02": {"army": [{"creature": "lotsOwl", "min": 30, "max": 40}, {"creature": "tartarus-town:tartarc3", "min": 8, "max": 12}, {"creature": "lotsStygain", "min": 5, "max": 10}]}, "tartarus-town:tarhero03": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero04": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero05": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero06": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero07": {"army": [{"creature": "tartarus-town:tartarc3", "min": 7, "max": 9}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}]}, "tartarus-town:tarhero08": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "core:ballista", "min": 1, "max": 1}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero09": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero10": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "tartarus-town:tartarc7", "min": 2, "max": 4}]}, "tartarus-town:tarhero11": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "lotsStygain", "min": 4, "max": 5}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero12": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero13": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero14": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero15": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}, "tartarus-town:tarhero16": {"army": [{"creature": "lotsOwl", "min": 20, "max": 30}, {"creature": "tartarus-town:tartarc3", "min": 5, "max": 8}, {"creature": "lotsStygain", "min": 3, "max": 5}]}},
        "creatures": {"modify@1": ["lotsOwl", "lotsSilence"],
                      "modify@2": ["tartarus-town:tartarc3", "tartarus-town:tartarc4", "lotsUrox", "lotsBizmoth"],
                      "modify@3": ["lotsStygain", "lotsFury"]},
        "buildings": {
            "dwellingLvl1": {"name": "Owl Crags", "description": "Allows you to recruit Owls."},
            "dwellingUpLvl1": {"name": "Upg. Owl Crags", "description": "Allows you to recruit Silences."},
            "dwellingLvl2": {"requires": ["allOf", ["dwellingLvl1"], ["noneOf", ["lotsDwellingLvl2U"]]]},
            "lotsDwellingLvl2U": {"id": L_UP(2, 2), "name": "Urox Pastures", "description": "Allows you to recruit Uroxes.",
                                  "cost": {"gold": 1000, "ore": 5},
                                  "requires": ["allOf", ["dwellingLvl1"], ["noneOf", ["dwellingLvl2"]]]},
            "lotsDwellingUpLvl2U": {"id": L_UP(2, 3), "name": "Upg. Urox Pastures",
                                    "description": "Allows you to recruit Bizmoths.",
                                    "cost": {"gold": 1000, "ore": 5, "mercury": 3}, "upgrades": "lotsDwellingLvl2U"},
            "dwellingLvl3": {"name": "Stygian Crags", "description": "Allows you to recruit Stygains."},
            "dwellingUpLvl3": {"name": "Upg. Stygian Crags", "description": "Allows you to recruit Ice Furies."},
            # the Teleport Zone sends the visiting hero to a random place, like the Asylum's Dimensional Ship (the user, 20.12)
            "special2": {"type": None, "lotsRandomTeleport": True,
                         "description": "Can send visiting heroes to a random location on the map."},
        },
        # the same place on the town screen as the Frozen Tower (only one of the two can be built)
        "structures": {
            "lotsDwellingLvl2U": {"animation": "tartarus/town-screen/buildings/TBTAdw_1",
                                  "area": "tartarus/town-screen/buildings-area/TZTAdw_1",
                                  "border": "tartarus/town-screen/buildings-border/TOTAdw_1", "x": 0, "y": 0, "z": 1},
            "lotsDwellingUpLvl2U": {"animation": "tartarus/town-screen/buildings/TBTAup_1",
                                    "area": "tartarus/town-screen/buildings-area/TZTAup_1",
                                    "border": "tartarus/town-screen/buildings-border/TOTAup_1", "x": 0, "y": 0, "z": 1},
        },
        "hallSlots": {"modify@3": [["special2"], ["horde2", "horde2Upgr"], ["horde1", "horde1Upgr"],
                                   ["lotsDwellingLvl2U", "lotsDwellingUpLvl2U"]]},
        "hallRowFrames": {"2": 3},  # the third row (now 4 slots) drawn with the frames of the fourth
        "hallIcons": {"anim": "tartarus/town-hall", "def": "HALLTART.def", "frames": {L_UP(2, 2): 31, L_UP(2, 3): 38}},
        "polish": {"lotsDwellingLvl2U": ("Pastwiska Uroksów", "Pozwala rekrutować: Uroksy."),
                   "lotsDwellingUpLvl2U": ("Ulepszone Pastwiska Uroksów", "Pozwala rekrutować: Bizmoty.")},
        "polishRaw": {
            "building.tartarus-town.tartarus.dwellingLvl1.name": "Sowie Turnie",
            "building.tartarus-town.tartarus.dwellingLvl1.description": "Pozwala rekrutować: Sowy.",
            "building.tartarus-town.tartarus.dwellingUpLvl1.name": "Ul. Sowie Turnie",
            "building.tartarus-town.tartarus.dwellingUpLvl1.description": "Pozwala rekrutować: Cisze.",
            "building.tartarus-town.tartarus.dwellingLvl3.name": "Stygijskie Urwisko",
            "building.tartarus-town.tartarus.dwellingLvl3.description": "Pozwala rekrutować: Stygijki.",
            "building.tartarus-town.tartarus.dwellingUpLvl3.name": "Ul. Stygijskie Urwisko",
            "building.tartarus-town.tartarus.dwellingUpLvl3.description": "Pozwala rekrutować: Furie Lodu.",
            "building.tartarus-town.tartarus.special2.description": "Strefa Teleportacji może wysłać odwiedzającego bohatera w losowe miejsce na mapie.",
        },
    },
    # Grove (the user's plan): tier 1 as in VCMI, tier 2 the LotS Scouts / Assassins (LotS model), tiers 3-5 as in
    # LotS (the VCMI Moon Hunters / Slayers move up to tier 3 as the LotS Moon Keepers / Moon Hunters; the Dryads
    # leave the town, as in LotS), tier 6 VCMI, tier 7 the VCMI crystal dragons with the LotS dragon abilities
    "grove": {
        "files": {**{f"groveRogue/{f}": f"sprites/lotsLevel8/grove/{f}" for f in
                     ("rogue.def", "rogue-map.def", "rogue-large.png", "rogue-small.png")},
                  **{f"groveRogue/thug{x}.wav": f"sounds/lotsLevel8/thug{x}.wav" for x in
                     ("attack", "defend", "kill", "move", "wince")},
                  **{f"groveAssassin/{f}": f"sprites/lotsLevel8/grove/{f}" for f in
                     ("assassin.def", "assassin-map.def", "assassin-large.png", "assassin-small.png")},
                  # portraits on the Grove moonlit background, as the other Grove units (the user, 19.12)
                  **{f"groveIcons/{f}-large.png": f"sprites/lotsLevel8/grove/{f}-moon-large.png" for f in
                     ("rogue", "assassin", "moonslayer8")}},
        "patch": {
            "grove:treebeard": plant(),
            "legacy-of-the-silence.level8:lots8MoonSlayer": {
                "graphics": {"iconLarge": "lotsLevel8/grove/moonslayer8-moon-large"}},
            # tier 2 models (the user's wish): the Scout gets the darkened Thug ("Łotr", New Monsters Pack), the
            # Assassin the Assassin of Neutral Rats Demo
            "lotsScout": {"upgrades": ["lotsAssassin"],
                          "graphics": {"animation": "lotsLevel8/grove/rogue.def", "map": "lotsLevel8/grove/rogue-map.def",
                                       "iconLarge": "lotsLevel8/grove/rogue-moon-large", "iconSmall": "lotsLevel8/grove/rogue-small",
                                       "timeBetweenFidgets": 1, "animationTime": {"walk": 1.5, "attack": 1, "idle": 10}},
                          "sound": {"attack": "lotsLevel8/thugattack", "defend": "lotsLevel8/thugdefend",
                                    "killed": "lotsLevel8/thugkill", "move": "lotsLevel8/thugmove",
                                    "wince": "lotsLevel8/thugwince"}},
            "lotsAssassin": {"graphics": {"animation": "lotsLevel8/grove/assassin.def", "map": "lotsLevel8/grove/assassin-map.def",
                                          "iconLarge": "lotsLevel8/grove/assassin-moon-large", "iconSmall": "lotsLevel8/grove/assassin-small",
                                          "timeBetweenFidgets": 1, "animationTime": {"walk": 1, "attack": 1, "idle": 10}},
                             "sound": {"attack": "RoguAttk", "defend": "RoguDfnd", "killed": "RoguKill",
                                       "move": "RoguMove", "wince": "RoguWnce"}},
            "grove:moonhunter": {
                "name": {"singular": "Moon Keeper", "plural": "Moon Keepers"},
                # damage 3-4 for both tier 3 (the user, 20.12)
                "level": 3, "hitPoints": 22, "speed": 7, "attack": 10, "defense": 6, "damage": {"min": 3, "max": 4},
                "shots": 12, "cost": {"gold": 250}, "growth": 6,
                "abilities": {"noMeleePenalty": None, "devenseStance": None,
                              "volleyOnMove": {"type": "LOTS_SHOOT_ON_MOVE", "subtype": "spell.lotsDesignateTarget"},
                              "designate": {"type": "SPELLCASTER", "subtype": "spell.lotsDesignateTarget", "val": 3},
                              "designateCasts": {"type": "CASTS", "val": 99}}},
            "grove:moonslayer": {
                "name": {"singular": "Moon Hunter", "plural": "Moon Hunters"},
                "level": 3, "hitPoints": 22, "speed": 9, "attack": 11, "defense": 8, "damage": {"min": 3, "max": 4},
                "shots": 24, "cost": {"gold": 280}, "growth": 6,
                "abilities": {"noMeleePenalty": None, "devenseStance": None, "spellPoison": None,
                              "noDistancePenalty": {"type": "NO_DISTANCE_PENALTY"},
                              "volleyOnMove": {"type": "LOTS_SHOOT_ON_MOVE", "subtype": "spell.lotsDesignateTarget"},
                              "designate": {"type": "SPELLCASTER", "subtype": "spell.lotsDesignateTarget", "val": 3},
                              "designateCasts": {"type": "CASTS", "val": 99}}},
            "grove:nightdruid": {"hitPoints": 35, "speed": 8, "attack": 10, "defense": 10, "damage": {"min": 6, "max": 9},
                                 "cost": {"gold": 350}, "growth": 4, "abilities": {"petrify": None}},
            "grove:elderdruid": {"hitPoints": 35, "speed": 11, "attack": 10, "defense": 10, "damage": {"min": 6, "max": 9},
                                 "cost": {"gold": 450}, "growth": 4,
                                 "abilities": {"petrify": None, "actTwice": {"type": "LOTS_ACT_TWICE"}}},
            "grove:basiliskrider": {"hitPoints": 55, "speed": 7, "attack": 14, "defense": 12, "damage": {"min": 12, "max": 16},
                                    "cost": {"gold": 500}, "growth": 3,
                                    "abilities": {"reduceDefence": None, "jousting": {"type": "JOUSTING", "val": 5}}},
            "grove:basiliskchampion": {
                "hitPoints": 65, "speed": 11, "attack": 16, "defense": 14, "damage": {"min": 12, "max": 18},
                "cost": {"gold": 700}, "growth": 3,
                "abilities": {"reduceDefence": None, "fearless": None, "shield": None,
                              "jousting": {"type": "JOUSTING", "val": 5},
                              "returnAfterStrike": {"type": "RETURN_AFTER_STRIKE"}}},
            # tier 7: VCMI stats and model, the abilities of the LotS Sapphire / Emerald Dragons
            "grove:quartzdragon": {"upgrades": ["grove:amethystdragon", "grove:saphiredragon"], "abilities": {
                "magicResistance": {"val": 50},
                "harden": {"type": "LOTS_HARDEN", "val": 20}}},
            "grove:amethystdragon": {"upgrades": ["grove:saphiredragon"], "abilities": {
                "magicResistance": {"val": 75},
                "harden": {"type": "LOTS_HARDEN", "val": 30}}},
            "grove:saphiredragon": {"upgrades": ["grove:amethystdragon"], "abilities": {  # keeps its VCMI 90% magic damage reduction
                "harden": {"type": "LOTS_HARDEN", "val": 30}}},
        },
        "lots": [
            (333, "Scout", ("Zwiadowca", "Zwiadowcy"), 2, None, {"noRetaliation": {"type": "BLOCKS_RETALIATION"},
                                                                  "backstab": {"type": "LOTS_BACKSTAB", "val": 50}}, None),
            (334, "Assassin", ("Skrytobójca", "Skrytobójcy"), 2, None, {
                "stun": {"type": "LOTS_NO_RETALIATION_AFTER_HIT"}, "backstab": {"type": "LOTS_BACKSTAB", "val": 50}},
             ("Assassin", "Assassins")),
        ],
        "creatures": {"modify@2": ["lotsScout", "lotsAssassin"], "modify@3": ["grove:moonhunter", "grove:moonslayer"]},
        # starting armies (the user, 19.12): the old tier 2 (Moon Hunters) -> Scouts, the old tier 3 (Grove Guards,
        # no longer in the town) -> Moon Keepers (now tier 3)
        "heroes": {"grove:artehel": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:09jabress": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:01kyorlin": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:16olath": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:05phindara": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:08sargh": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:03shebali": {"army": [{"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "lotsScout", "min": 4, "max": 7}]}, "grove:07sithyrr": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "core:ballista", "min": 1, "max": 1}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:14ssin": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:10suliss": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:tuidhana": {"army": [{"creature": "grove:faun", "min": 20, "max": 30}, {"creature": "lotsScout", "min": 8, "max": 10}, {"creature": "grove:moonhunter", "min": 4, "max": 6}]}, "grove:04ultrin": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:13velkyn": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:15velve": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:12vlos": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "core:firstAidTent", "min": 1, "max": 1}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}, "grove:11wanre": {"army": [{"creature": "grove:faun", "min": 10, "max": 20}, {"creature": "lotsScout", "min": 4, "max": 7}, {"creature": "grove:moonhunter", "min": 2, "max": 4}]}},
        # tier 3 with the LotS Moon Keeper / Moon Hunter models (the centaur archers, the user's list, item 46)
        "regraphics": {"grove:moonhunter": 335, "grove:moonslayer": 336},
        "regraphicsIcons": True,
        # the centaurs stand further right than other one-hex creatures: cut off in the recruit window (the user, 19.12)
        "regraphicsShift": {"grove:moonhunter": -15, "grove:moonslayer": -15},
        # their portraits: the Grove's own centaurs (Grove Guards / Keepers), on the Grove background
        "regraphicsPortraits": {"grove:moonhunter": ("grove/iconsBig/CPrL283G.bmp", "grove/iconsSmall/CPrS283G.bmp"),
                                "grove:moonslayer": ("grove/iconsBig/CPrL284G.bmp", "grove/iconsSmall/CPrS284G.bmp")},
        "buildings": {
            "dwellingLvl2": {"description": "The Hunters Guild allows you to recruit Scouts."},
            "dwellingUpLvl2": {"description": "The Upg. Hunters Guild allows you to recruit Assassins."},
            "dwellingLvl3": {"description": "The Redwood Spires allow you to recruit Moon Keepers."},
            "dwellingUpLvl3": {"description": "The Upg. Redwood Spires allow you to recruit Moon Hunters."},
            # the LotS buildings on the same pictures (the user, 20.12): the old effects are dropped
            "special1": {"name": "Mark of Fear", "cost": {"gold": 1000, "wood": 5}, "configuration": None, "requires": ["fort"],
                         "description": "When defending a siege, enemy creatures cannot move during the first turn.",
                         "lotsSiegeFear": True},
            "special2": {"name": "Lunar Haven", "cost": {"gold": 1000, "sulfur": 4}, "bonuses": None,
                         "description": "A hero who ends the day in the town keeps the unused movement for the next day.",
                         "lotsKeepMovement": True},
            "special3": {"name": "Dimensional Communicator", "cost": {"gold": 1500}, "type": None, "requires": ["fort"],
                         "description": "Can summon a selected allied hero to the town (once a day).",
                         "lotsSummonHero": True},
        },
        # modify@ counts rows from 1: the third row
        "hallSlots": {"modify@3": [["special1"], ["special2"], ["special3"], ["horde1", "horde1Upgr"]]},
        "hallRowFrames": {"2": 3},  # the third row (now 4 slots) drawn with the frames of the fourth
        "polishRaw": {
            "building.grove.grove.special1.name": "Znak Strachu", "building.grove.grove.special1.description": "W obronie oblężonego miasta wrogie istoty nie mogą się ruszać w pierwszej rundzie.", "building.grove.grove.special2.name": "Księżycowa Przystań", "building.grove.grove.special2.description": "Bohater, który kończy dzień w mieście, zachowuje niewykorzystany ruch na następny dzień.", "building.grove.grove.special3.name": "Komunikator Wymiarów", "building.grove.grove.special3.description": "Raz dziennie może przywołać do miasta wybranego bohatera gracza.",
            "creatures.grove.moonhunter.name.singular": "Strażnik Księżyca",
            "creatures.grove.moonhunter.name.plural": "Strażnicy Księżyca",
            "creatures.grove.moonslayer.name.singular": "Księżycowy Łowca",
            "creatures.grove.moonslayer.name.plural": "Księżycowi Łowcy",
            "building.grove.grove.dwellingLvl2.description": "Gildia łowców pozwala rekrutować Zwiadowców.",
            "building.grove.grove.dwellingUpLvl2.description": "Ul. Gildia łowców pozwala rekrutować Skrytobójców.",
            "building.grove.grove.dwellingLvl3.description": "Sekwojowe wieże pozwalają rekrutować Strażników Księżyca.",
            "building.grove.grove.dwellingUpLvl3.description": "Ul. Sekwojowe wieże pozwalają rekrutować Księżycowych Łowców.",
        },
    },
    # Asylum (the user's plan): neutral morale and mind immunity for the whole faction; tiers 1-2 VCMI, tier 3 LotS
    # (same model), tier 4 LotS (a clone at most twice per battle), tier 5 VCMI, tier 6 LotS (the upgrade keeps the VCMI Eye of
    # Terror), tier 7 LotS; the Apparitions stay undead; VCMI models and names everywhere
    "asylum": {
        "patch": {
            "asylum-town:shadowhunter": {"hitPoints": 15, "speed": 6, "attack": 9, "defense": 6,
                                         "damage": {"min": 4, "max": 5}, "shots": 12, "cost": {"gold": 250}, "growth": 7},
            "asylum-town:phantomhunter": {
                "hitPoints": 20, "speed": 8, "attack": 10, "defense": 6, "damage": {"min": 4, "max": 6}, "shots": 24,
                "cost": {"gold": 280}, "growth": 7,
                # no full-range shot (the user's list, item 35)
                "abilities": {"longShot": {"type": "LOTS_LONG_SHOT", "val": 5}, "noDistancePenalty": None}},
            "asylum-town:sadphanton": {
                "hitPoints": 30, "speed": 9, "attack": 9, "defense": 9, "damage": {"min": 6, "max": 8},
                "cost": {"gold": 300}, "growth": 4,
                "abilities": {"noMorale": {"type": "NO_MORALE"}, "noMind": {"type": "MIND_IMMUNITY"},
                              "moveClone": {"type": "LOTS_MOVE_CLONE", "val": 2}}},
            "asylum-town:sorrowphanton": {
                "hitPoints": 35, "speed": 11, "attack": 10, "defense": 10, "damage": {"min": 7, "max": 9},
                "cost": {"gold": 375}, "growth": 4,
                "abilities": {"caster": None, "noMorale": {"type": "NO_MORALE"}, "noMind": {"type": "MIND_IMMUNITY"},
                              "moveClone": {"type": "LOTS_MOVE_CLONE", "val": 2}}},
            "asylum-town:asnightmare": {
                "hitPoints": 90, "speed": 7, "attack": 15, "defense": 14, "damage": {"min": 14, "max": 25},
                "cost": {"gold": 850}, "growth": 2,
                "abilities": {"revenge": {"type": "LOTS_REVENGE", "val": 100}}},
            "asylum-town:shadowmare": {
                "hitPoints": 110, "speed": 10, "attack": 17, "defense": 17, "damage": {"min": 14, "max": 25},
                "cost": {"gold": 1050}, "growth": 2,
                "abilities": {"summons40HP": None, "resurrects": None, "castsAmount": None,
                              "revenge": {"type": "LOTS_REVENGE", "val": 100}}},
            "asylum-town:plwalker": {
                "hitPoints": 180, "speed": 11, "attack": 17, "defense": 17, "damage": {"min": 30, "max": 60},
                "cost": {"gold": 2500, "sulfur": 1, "crystal": 0}, "growth": 1,
                "abilities": {"expertSlayer": None, "FLYING_ARMY": None, "blockRetaliation": None,
                              "drain": {"type": "LOTS_RESISTANCE_DRAIN", "val": 40},
                              "echo": {"type": "LOTS_ECHO_HERO_SPELL"},
                              "power": {"type": "CREATURE_SPELL_POWER", "val": 100}}},
            "asylum-town:voidwalker": {
                "hitPoints": 250, "speed": 17, "attack": 24, "defense": 21, "damage": {"min": 30, "max": 60},
                "cost": {"gold": 4500, "sulfur": 2, "crystal": 0}, "growth": 1,
                "abilities": {"FLYING_ARMY": None, "blockRetaliation": None, "drainsLife": None,
                              "drain": {"type": "LOTS_RESISTANCE_DRAIN", "val": 80},
                              "echo": {"type": "LOTS_ECHO_HERO_SPELL"},
                              "power": {"type": "CREATURE_SPELL_POWER", "val": 200}}},
        },
        # the LotS buildings on the same pictures (the user, 20.12): the Shipyard and the Crystal of Sorcery give way
        "buildings": {
            "dock": {"name": "Dimensional Ship", "cost": {"gold": 8000, "crystal": 5}, "lotsRandomTeleport": True,  # as the Tartarus Teleport Zone
                     "description": "Can send visiting heroes to a random location on the map."},
            "special2": {"name": "Mana Crystal", "cost": {"gold": 2500, "ore": 5}, "bonuses": None,
                         "description": "Once per day, can restore a visiting hero's mana up to 75%.",
                         "configuration": {"visitMode": "once", "resetParameters": {"period": 1, "visitors": True},
                                           "rewards": [{"manaPercentage": 75,
                                                        "message": "The Mana Crystal fills you with magic (mana up to 75%)."}],
                                           "onVisitedMessage": "The Mana Crystal has already been used today."}},
        },
        "polishRaw": {"building.asylum-town.asylum.dock.name": "Statek Wymiarów", "building.asylum-town.asylum.dock.description": "Może wysłać odwiedzającego bohatera w losowe miejsce na mapie.", "building.asylum-town.asylum.special2.name": "Kryształ Many", "building.asylum-town.asylum.special2.description": "Raz dziennie może przywrócić manę odwiedzającego bohatera do 75%.",
                      "building.asylum-town.asylum.special2.rewards.0": "Kryształ Many napełnia cię magią (mana do 75%).",
                      "building.asylum-town.asylum.special2.onVisitedMessage": "Kryształu Many użyto już dzisiaj."},
    },
    # Death Valley (the user's plan): tiers 1-3 VCMI; tier 4 VCMI plus the LotS Phantom as an alternative upgrade of
    # the Shade (recoloured LotS model); tier 5 as in LotS (Necromancers on the witch models); tiers 6 and 7 VCMI plus
    # the LotS Grim Reaper / Ghost Golem as alternative upgrades (recoloured LotS models). The alternatives cost the
    # same as the VCMI upgrades, stats brought close to them (table shown to the user for approval)
    "deathvalley": {
        "patch": {
            # tier 4 Shade / Banshee: 20% chance to evade an attack (the user's list, item 40)
            "death-valley-town:gghost": {"upgrades": ["death-valley-town:cghost", "lotsPhantom"],
                                         "abilities": {"lotsEvade": {"type": "LOTS_EVADE", "val": 20}}},
            "death-valley-town:cghost": {"abilities": {"lotsEvade": {"type": "LOTS_EVADE", "val": 20}}},
            "lotsPhantom": {"cost": {"gold": 400}, "hitPoints": 30, "speed": 9, "attack": 10, "defense": 10,
                            "damage": {"min": 5, "max": 8}, "growth": 4},
            "death-valley-town:banshee": {
                "hitPoints": 30, "speed": 6, "attack": 15, "defense": 10, "damage": {"min": 12, "max": 16}, "shots": 8,
                "cost": {"gold": 550}, "growth": 3,
                "abilities": {"castWeakness": None, "deathMark": {"type": "LOTS_DEATH_MARK", "val": 2}}},
            "death-valley-town:ebanshee": {
                "hitPoints": 40, "speed": 8, "attack": 15, "defense": 10, "damage": {"min": 14, "max": 18}, "shots": 16,
                "cost": {"gold": 650}, "growth": 3,
                "abilities": {"castWeakness": None, "resurrection20hp": None, "resurrects": None, "spellpoints": None,
                              "deathMark": {"type": "LOTS_DEATH_MARK", "val": 3}}},
            "death-valley-town:reaper1": {"upgrades": ["death-valley-town:reaper2", "lotsGrimReaper"]},
            "lotsGrimReaper": {"doubleWide": True, "cost": {"gold": 1300}, "hitPoints": 90, "speed": 11, "attack": 19, "defense": 14,
                               "damage": {"min": 15, "max": 25}, "growth": 2},
            "death-valley-town:bonegolem": {"upgrades": ["death-valley-town:ghostgolem", "lotsGhostGolem"]},
            "lotsGhostGolem": {"doubleWide": True, "cost": {"gold": 3400, "mercury": 1}, "hitPoints": 200, "speed": 8, "attack": 20,
                               "defense": 20, "damage": {"min": 30, "max": 45}, "growth": 1},
        },
        "lots": [
            (352, "Phantom", ("Fantom", "Fantomy"), 4, 0.33, {
                "undead": {"type": "UNDEAD"}, "fly": {"type": "FLYING"}, "evade": {"type": "LOTS_EVADE", "val": 50}}, None),
            (356, "GrimReaper", ("Krwawy Żniwiarz", "Krwawi Żniwiarze"), 6, 0.0, {
                "undead": {"type": "UNDEAD"}, "fly": {"type": "FLYING"},
                "explode": {"type": "LOTS_CORPSE_EXPLOSION", "val": 25},  # 25% (the user's wish)
                "reaping": {"type": "LOTS_DESTROY_CORPSES"}}, ("Blood Reaper", "Blood Reapers")),
            (358, "GhostGolem", ("Widmowy Golem", "Widmowe Golemy"), 7, 0.78, {
                "undead": {"type": "UNDEAD"}, "fly": {"type": "FLYING"},
                "spellResist": {"type": "SPELL_DAMAGE_REDUCTION", "subtype": "spellSchool.any", "val": 95},
                # LotS: 5 skeletons per golem; sometimes stronger undead
                "summonA": {"type": "LOTS_SUMMON_WHEN_HIT", "subtype": "creature.skeleton", "val": 500},
                "summonB": {"type": "LOTS_SUMMON_WHEN_HIT", "subtype": "creature.skeleton", "val": 500},
                "summonC": {"type": "LOTS_SUMMON_WHEN_HIT", "subtype": "creature.skeleton", "val": 500},
                "summonD": {"type": "LOTS_SUMMON_WHEN_HIT", "subtype": "creature.skeletonWarrior", "val": 500},
                "summonE": {"type": "LOTS_SUMMON_WHEN_HIT", "subtype": "creature.skeletonWarrior", "val": 500},
                "summonF": {"type": "LOTS_SUMMON_WHEN_HIT", "subtype": "creature.zombie", "val": 250},
                "summonG": {"type": "LOTS_SUMMON_WHEN_HIT", "subtype": "creature.wight", "val": 166},
                "summonH": {"type": "LOTS_SUMMON_WHEN_HIT", "subtype": "creature.wraith", "val": 166},
                "summonI": {"type": "LOTS_SUMMON_WHEN_HIT", "subtype": "creature.lich", "val": 100}},
             ("Spectral Golem", "Spectral Golems")),
        ],
        "creatures": {"modify@4": ["death-valley-town:gghost", "death-valley-town:cghost", "lotsPhantom"],
                      "modify@6": ["death-valley-town:reaper1", "death-valley-town:reaper2", "lotsGrimReaper"],
                      "modify@7": ["death-valley-town:bonegolem", "death-valley-town:ghostgolem", "lotsGhostGolem"]},
        # one upgrade building gives both upgrades: the second one's building is automatic and free
        "buildings": {
            "dwellingUp2Lvl4": {"name": "Upg. Haunted Tower", "description": "Allows you to recruit Phantoms.",
                                "mode": "auto", "upgrades": "dwellingLvl4", "requires": ["dwellingUpLvl4"]},
            "dwellingUp2Lvl6": {"name": "Upg. Hall of Darkness", "description": "Allows you to recruit Blood Reapers.",
                                "mode": "auto", "upgrades": "dwellingLvl6", "requires": ["dwellingUpLvl6"]},
            "dwellingUp2Lvl7": {"name": "Upg. Bone Laboratory", "description": "Allows you to recruit Spectral Golems.",
                                "mode": "auto", "upgrades": "dwellingLvl7", "requires": ["dwellingUpLvl7"]},
            # the LotS Monument of Sorrow on the floating island (the user, 20.12; the Artifact Merchants give way)
            "special1": {"name": "Monument of Sorrow", "cost": {"gold": 1000}, "marketModes": None, "requires": ["fort"],
                         "description": "Removes the enemy Catapult during siege battles.", "lotsSiegeNoCatapult": True},
            # the Death Knight Statue (the user, 20.12, option B): Black Knights defend the town
            "special2": {"name": "Death Knight Statue", "manualHeroVisit": False, "configuration": None,
                         "description": "When the town is besieged, Black Knights join the defenders: one for every 2 levels of the garrison hero (at least one).",
                         "lotsSiegeSummon": {"creature": "blackKnight", "count": 1, "perHeroLevels": 2}},
        },
        "polishRaw": {"building.death-valley-town.deathvalley.special1.name": "Pomnik Smutku", "building.death-valley-town.deathvalley.special1.description": "W bitwie o oblężone miasto wróg nie ma Katapulty.", "building.death-valley-town.deathvalley.special2.name": "Statua Rycerza Śmierci", "building.death-valley-town.deathvalley.special2.description": "W obronie oblężonego miasta do bitwy dołączają Czarni Rycerze: jeden na każde 2 poziomy bohatera w garnizonie (co najmniej jeden)."},
        "polish": {"dwellingUp2Lvl4": ("Ul. Nawiedzona Wieża", "Pozwala rekrutować: Fantomy."),
                   "dwellingUp2Lvl6": ("Ul. Sala Ciemności", "Pozwala rekrutować: Krwawi Żniwiarze."),
                   "dwellingUp2Lvl7": ("Ul. Kościane Laboratorium", "Pozwala rekrutować: Widmowe Golemy.")},
    },
    # Forge (the user's plan): every creature but tier 1 is non-living; tier 1 VCMI plus the Great Shield; tiers 2-4
    # VCMI, the upgraded Biomutant repairs non-living allies (LotS); tier 5 as in LotS; tier 6 VCMI; tier 7 as in LotS
    # (Juggernaut = LotS Dreadnought, Dreadnought = LotS Juggernaut); level 8 the Dragon Mech
    "forge": {
        "patch": {
            "forge:recruit": {"abilities": {"greatShield": {"type": "LOTS_ARROW_SHIELD_AURA", "val": 30}}},
            # Elite Shieldmen: no own reduction of ranged damage, only the aura (the user's list, item 59)
            "forge:militian": {"abilities": {"greatShield": {"type": "LOTS_ARROW_SHIELD_AURA", "val": 30},
                                             "immuneToArrow": None}},
            # Thugs / Mercenaries: the attacked enemy has -3 / -5 Defense (until its next turn; item 60)
            "forge:thug": {"abilities": {"nonLiving": {"type": "NON_LIVING"},
                                         "lotsArmorBreak": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.lotsArmorBreak3",
                                                            "val": 100}}},
            "forge:mercenary": {"abilities": {"nonLiving": {"type": "NON_LIVING"},
                                              "lotsArmorBreak": {"type": "SPELL_AFTER_ATTACK",
                                                                 "subtype": "spell.lotsArmorBreak5", "val": 100}}},
            # Pyromaniacs: -50% / -100% damage from fire spells (item 61)
            # Heating Up (the user, 20.12): +10% damage for every turn in a row with an attack, up to 30% / 50%
            "forge:pyro": {"abilities": {"nonLiving": {"type": "NON_LIVING"},
                                         "lotsFireProof": {"type": "SPELL_DAMAGE_REDUCTION", "subtype": "spellSchool.fire",
                                                           "val": 50},
                                         "lotsHeatUp": {"type": "LOTS_HEAT_UP", "val": 10, "addInfo": 30}}},
            "forge:pyromaniac": {"abilities": {"nonLiving": {"type": "NON_LIVING"},
                                               "lotsFireProof": {"type": "SPELL_DAMAGE_REDUCTION",
                                                                 "subtype": "spellSchool.fire", "val": 100},
                                               "lotsHeatUp": {"type": "LOTS_HEAT_UP", "val": 10, "addInfo": 50}}},
            "forge:bionicTrooper": {"abilities": {"nonLiving": {"type": "NON_LIVING"}}},
            "forge:mdtCyborg": {"abilities": {
                "nonLiving": {"type": "NON_LIVING"}, "spellPoints": {"type": "CASTS", "val": 99},
                "overloadOnce": {"type": "LOTS_SPELL_CASTS_LIMIT", "subtype": "spell.overload", "val": 1},
                "repair": {"type": "SPELLCASTER", "subtype": "spell.lotsRepair", "val": 3},
                # 15 health per Cyborg (the user's list, item 62)
                "repairPower": {"type": "SPECIFIC_SPELL_POWER", "subtype": "spell.lotsRepair", "val": 15}}},
            "forge:brainSucker": {"abilities": {"nonLiving": {"type": "NON_LIVING"}}},
            "forge:soulSucker": {"abilities": {"nonLiving": {"type": "NON_LIVING"}}},
            "forge:stinger": {
                "hitPoints": 50, "speed": 6, "attack": 12, "defense": 11, "damage": {"min": 10, "max": 14}, "shots": 8,
                "cost": {"gold": 550}, "growth": 3,
                "abilities": {"slayer": None, "nonLiving": {"type": "NON_LIVING"}, "bombard": {"type": "LOTS_BOMBARD", "val": 10}}},
            "forge:bruiser": {
                "hitPoints": 60, "speed": 7, "attack": 13, "defense": 11, "damage": {"min": 11, "max": 15}, "shots": 16,
                "cost": {"gold": 700}, "growth": 3,
                "abilities": {"slayer": None, "nonLiving": {"type": "NON_LIVING"}, "bombard": {"type": "LOTS_BOMBARD", "val": 10}}},
            "forge:jumpSoldier": {"abilities": {"nonLiving": {"type": "NON_LIVING"}}},
            "forge:jumpTrooper": {"abilities": {"nonLiving": {"type": "NON_LIVING"}}},
            "forge:juggernaut": {
                "hitPoints": 200, "speed": 7, "attack": 18, "defense": 20, "damage": {"min": 30, "max": 45},
                "cost": {"gold": 1500, "sulfur": 1}, "growth": 1,
                "abilities": {"expSlayer": None, "HPregenerate": None, "nonLiving": {"type": "NON_LIVING"},
                              "rowBombard": {"type": "LOTS_ROW_BOMBARD", "val": 30}}},
            "forge:dreadnought": {
                "hitPoints": 300, "speed": 9, "attack": 22, "defense": 24, "damage": {"min": 35, "max": 50},
                "cost": {"gold": 3000, "sulfur": 2}, "growth": 1,
                "abilities": {"expSlayer": None, "HPregenerate": None, "special": None, "nonLiving": {"type": "NON_LIVING"},
                              "rowBombard": {"type": "LOTS_ROW_BOMBARD", "val": 30, "addInfo": 1}}},
        },
    },
    # Haven (the user's plan): tier 1 VCMI; tier 2 (Divers / Deep Ones, shown as Wererats with Fixes and Spices) gets
    # the LotS ability (speed doubled in a swamp) and the Rat Grenadier (Neutral Rats model, copied) as an
    # alternative upgrade at the Ragers' cost; tiers 3-5 VCMI; tier 6 turtles with the LotS abilities, the mage
    # upgrade as in VCMI; tier 7 VCMI
    "haven": {
        "patch": {
            # Turtles (the user's list, item 83): -15% / -30% damage from attacks; the Dragon Turtle without breath
            "haven-town:havC11": {"abilities": {"retaliateTwice": {"type": "ADDITIONAL_RETALIATION", "val": 1},
                                                "shield": {"type": "GENERAL_DAMAGE_REDUCTION",
                                                           "subtype": "damageTypeAll", "val": 15}}},
            "haven-town:havC12": {"abilities": {"shield": {"type": "GENERAL_DAMAGE_REDUCTION",
                                                           "subtype": "damageTypeAll", "val": 30},
                                                "fireBreath": None,
                                                # retaliates twice to each attack, and keeps 1 extra retaliation
                                                "lotsRetaliation": {"type": "ADDITIONAL_RETALIATION", "val": 1},
                                                "doubleRetaliation": {"type": "LOTS_DOUBLE_RETALIATION"}}},
            # upgraded Wererat: casts disease, 20% chance (the user's list, item 21); when attacked it casts basic
            # Bloodlust on itself (item 82)
            "haven-town:havC02": {"abilities": {
                # the user, 2.01: only the disease (no Bloodlust when hit)
                "lotsDisease": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.disease", "val": 20}}},
            "haven-town:havC03": {"upgrades": ["haven-town:havC04", "lotsRatGrenadier"],
                                  "abilities": {"swampSpeed": {"type": "STACKS_SPEED", "val": 100, "valueType": "PERCENT_TO_ALL", "limiters": [{"type": "CREATURE_TERRAIN_LIMITER", "terrain": "swamp"}]}}},
            # Wererat Ragers: also Bloodlust on itself when hit (the user, 20.12)
            "haven-town:havC04": {"abilities": {"lotsRage": {"type": "LOTS_SPELL_WHEN_HIT", "subtype": "spell.bloodlust", "val": 1}, "swampSpeed": {"type": "STACKS_SPEED", "val": 100, "valueType": "PERCENT_TO_ALL", "limiters": [{"type": "CREATURE_TERRAIN_LIMITER", "terrain": "swamp"}]}}},
        },
        "new": {"lotsRatGrenadier": ({
            "name": {"singular": "Rat Grenadier", "plural": "Rat Grenadiers"}, "faction": "haven", "level": 2,
            "cost": {"gold": 160},  # as the Ragers (Deep Ones)
            # close to the Deep Ones (14 HP, 8/6, 3-4, speed 6), but a thrower; approved 2026-12-13
            "attack": 8, "defense": 5, "hitPoints": 12, "speed": 6, "damage": {"min": 2, "max": 4}, "shots": 8,
            "growth": 8, "fightValue": 160, "aiValue": 210, "advMapAmount": {"min": 10, "max": 20},
            "abilities": {
                "shooter": {"type": "SHOOTER"},
                "range": {"type": "LIMITED_SHOOTING_RANGE", "val": 8},  # throws at most 8 hexes (the user's wish)
                "grenade": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.fireball", "val": 20, "addInfo": [0, 1]},
                "grenadeDamage": {"type": "SPECIFIC_SPELL_POWER", "subtype": "spell.fireball", "val": 5},
                "swampSpeed": {"type": "STACKS_SPEED", "val": 100, "valueType": "PERCENT_TO_ALL", "limiters": [{"type": "CREATURE_TERRAIN_LIMITER", "terrain": "swamp"}]}},
            "graphics": {"animation": "lotsLevel8/ratGrenadier/NRatG-B.def", "map": "lotsLevel8/ratGrenadier/NRatG-M.def",
                         "iconSmall": "lotsLevel8/ratGrenadier/NRatG-S.bmp", "iconLarge": "lotsLevel8/ratGrenadier/NRatG-B.png",
                         "mapAttackFromRight": "lotsLevel8/ratGrenadier/manragXR",
                         "mapAttackFromLeft": "lotsLevel8/ratGrenadier/manragXL",
                         "timeBetweenFidgets": 1, "animationTime": {"walk": 1, "idle": 10, "attack": 1},
                         "missile": {"projectile": "lotsLevel8/ratGrenadier/Nratgranade.def", "attackClimaxFrame": 12,
                                     "offset": {"upperX": 48, "upperY": -65, "middleX": 50, "middleY": -52,
                                                "lowerX": 21, "lowerY": -30},
                                     "frameAngles": [90, 72, 45, 27, 0, -27, -45, -72, -90, 0, 0, 0]}},
            "sound": {"attack": "lotsLevel8/ratgrenAttack", "defend": "lotsLevel8/ratgrenDefend",
                      "killed": "lotsLevel8/ratgrenDeath", "move": "lotsLevel8/ratgrenMove",
                      "wince": "lotsLevel8/ratgrenWince", "shoot": "lotsLevel8/ratgrenThrow2"},
            "description": "Throws grenades up to 8 hexes. 20% chance that a grenade explodes like a Fireball. Speed doubled in a swamp.",
        }, ("Szczurzy Grenadier", "Szczurzy Grenadierzy"))},
        "files": {**{f"havenGrenadier/{f}": f"sprites/lotsLevel8/ratGrenadier/{f}" for f in
                     ("NRatG-B.def", "NRatG-M.def", "NRatG-S.bmp", "NRatG-B.png", "Nratgranade.def", "manragXL.bmp",
                      "manragXR.bmp")},
                  **{f"havenGrenadier/ratgren{x}.wav": f"sounds/lotsLevel8/ratgren{x}.wav" for x in
                     ("Attack", "Death", "Defend", "Move", "Wince", "Throw2")}},
        "creatures": {"modify@2": ["haven-town:havC03", "haven-town:havC04", "lotsRatGrenadier"]},
        "buildings": {
            "dwellingUp2Lvl2": {"name": "Upg. Reef Alley", "description": "Allows you to recruit Rat Grenadiers.",
                                "mode": "auto", "upgrades": "dwellingLvl2", "requires": ["dwellingUpLvl2"]},
        },
        "polish": {"dwellingUp2Lvl2": ("Ul. Aleja rafowa", "Pozwala rekrutować: Szczurzy Grenadierzy.")},
        # the user, 2.01: the town is called Pirate Bay in Polish
        "polishRaw": {"faction.haven-town.modern.haven.name": "Zatoka Piratów", "faction.haven-town.haven.name": "Zatoka Piratów"},
    },
    # Sanctuary / Ostoja (retreat-town; the user's plan): only base + upgrade (the third versions leave the town and
    # become neutral); tiers 1-2 VCMI; tiers 3 and 4 swap places as in LotS (Dhuta = LotS Mace Soldiers on tier 3,
    # working as in LotS; the Cultivators on tier 4 keep their VCMI abilities, LotS Martial Artist stats); tiers 5-7
    # the LotS creatures with their models; level 8 the LotS Sword Saint
    "sanctuary": {
        "patch": {
            "retreat-town:amHuluFlower": {"upgrades": []},
            "retreat-town:amMonkeyElder": {"upgrades": []},
            "retreat-town:amDhutaWalker": {
                "level": 3, "hitPoints": 25, "speed": 5, "attack": 10, "defense": 3, "damage": {"min": 4, "max": 6},
                "cost": {"gold": 200}, "growth": 7,
                "abilities": {"suck": None, "defencing": None, "sunder": {"type": "LOTS_SUNDER", "val": 2}}},
            "retreat-town:amDhutaSeeker": {
                "level": 3, "upgrades": [], "hitPoints": 30, "speed": 6, "attack": 10, "defense": 3, "shots": 0,
                "damage": {"min": 4, "max": 6}, "cost": {"gold": 240}, "growth": 7,
                "abilities": {"forgetMe": None, "defencing": None, "sunder": {"type": "LOTS_SUNDER", "val": 4}}},
            # tier 4 (the user, 20.12): the Cultivator retaliates first; the Sword Cultivator flies but no longer
            # shoots, and Disarms (-30% Attack for 2 turns) whom it attacks
            "retreat-town:amCultivator": {"level": 4, "hitPoints": 30, "speed": 6, "attack": 10, "defense": 9,
                                           "damage": {"min": 6, "max": 8}, "cost": {"gold": 400}, "growth": 4,
                                           "abilities": {"firstStrike": {"type": "FIRST_STRIKE", "subtype": "damageTypeMelee"}}},
            "retreat-town:amSwordCultivator": {"level": 4, "upgrades": [], "hitPoints": 35, "speed": 7, "attack": 11,
                                                "defense": 9, "damage": {"min": 6, "max": 8}, "cost": {"gold": 450},
                                                "growth": 4, "shots": 0,
                                                "abilities": {"canShoot": None, "noMeleePenalty": None,
                                                              "disarm": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.lotsDisarm",
                                                                         "val": 100, "addInfo": [0, 0, -1],
                                                                         "description": "{Rozbrojenie}\nZaatakowany wróg ma -30% ataku przez 2 tury."}}},
            "retreat-town:amDeerFairy": {"upgrades": []},
            "retreat-town:amSnakeBearer": {"upgrades": []},
            "retreat-town:amJadeDragon": {"upgrades": []},
            # the third versions stay in the game as neutral creatures
            **{f"retreat-town:{c}": {"faction": "neutral"} for c in
               ("amHuluVine", "amMonkeyLeader", "amGoldenCoreCultivator", "amDhutaVenerable", "amJueRu", "amJiuYing",
                "amYingLong")},
            "lotsYaksha": {"upgrades": ["lotsKubera"]},
            "lotsTortoiseBeast": {"upgrades": ["lotsXuanwu"]},
            "lotsBlueDragon": {"upgrades": ["lotsWhiteDragon"]},
        },
        "lots": [
            (325, "Yaksha", ("Jaksza", "Jakszowie"), 5, None, {
                "poison": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.poison", "val": 30, "addInfo": [0, 2]}}, None),
            (326, "Kubera", ("Kubera", "Kuberowie"), 5, None, {
                "poison": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.poison", "val": 30, "addInfo": [0, 2]},
                "acid": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.acidBreath", "val": 30}}, None),
            (327, "TortoiseBeast", ("Żółwia Bestia", "Żółwie Bestie"), 6, None, {
                "shooter": {"type": "SHOOTER"}, "noMeleePenalty": {"type": "NO_MELEE_PENALTY"},
                "immune": {"type": "LEVEL_SPELL_IMMUNITY", "val": 3}}, ("Tortoise Shell Beast", "Tortoise Shell Beasts")),
            (328, "Xuanwu", ("Xuanwu", "Xuanwu"), 6, None, {
                "shooter": {"type": "SHOOTER"}, "noMeleePenalty": {"type": "NO_MELEE_PENALTY"},
                "immune": {"type": "LEVEL_SPELL_IMMUNITY", "val": 4},
                # Shell (item 78): every attack on it gives +5 Defense until its next turn
                "shell": {"type": "LOTS_SHELL_HARDEN", "val": 5}}, None),
            # divine energy: Anti-Magic, Prayer and Haste on the adjacent allies every round (basic level)
            (329, "BlueDragon", ("Błękitny Smok", "Błękitne Smoki"), 7, None, {
                "fly": {"type": "FLYING"}, "dragon": {"type": "DRAGON_NATURE"},
                "divineA": {"type": "LOTS_ROUND_SPELL_ALLIES", "subtype": "spell.antiMagic", "val": 1},
                "divineB": {"type": "LOTS_ROUND_SPELL_ALLIES", "subtype": "spell.prayer", "val": 1},
                "divineC": {"type": "LOTS_ROUND_SPELL_ALLIES", "subtype": "spell.haste", "val": 1},
                "duration": {"type": "CREATURE_ENCHANT_POWER", "val": 1}}, None),
            # plus corrupt energy: Curse, Weakness and Slow on the adjacent enemies after attacking (advanced level)
            (330, "WhiteDragon", ("Biały Smok", "Białe Smoki"), 7, None, {
                "fly": {"type": "FLYING"}, "dragon": {"type": "DRAGON_NATURE"},
                "divineA": {"type": "LOTS_ROUND_SPELL_ALLIES", "subtype": "spell.antiMagic", "val": 1},
                "divineB": {"type": "LOTS_ROUND_SPELL_ALLIES", "subtype": "spell.prayer", "val": 1},
                "divineC": {"type": "LOTS_ROUND_SPELL_ALLIES", "subtype": "spell.haste", "val": 1},
                "corruptA": {"type": "LOTS_ATTACK_SPELL_ENEMIES", "subtype": "spell.curse", "val": 2},
                "corruptB": {"type": "LOTS_ATTACK_SPELL_ENEMIES", "subtype": "spell.weakness", "val": 2},
                "corruptC": {"type": "LOTS_ATTACK_SPELL_ENEMIES", "subtype": "spell.slow", "val": 2},
                "duration": {"type": "CREATURE_ENCHANT_POWER", "val": 2}}, None),
        ],
        "creatures": {"modify@1": ["retreat-town:amHuluLeaf", "retreat-town:amHuluFlower"],
                      "modify@2": ["retreat-town:amMonkey", "retreat-town:amMonkeyElder"],
                      "modify@3": ["retreat-town:amDhutaWalker", "retreat-town:amDhutaSeeker"],
                      "modify@4": ["retreat-town:amCultivator", "retreat-town:amSwordCultivator"],
                      "modify@5": ["lotsYaksha", "lotsKubera"],
                      "modify@6": ["lotsTortoiseBeast", "lotsXuanwu"],
                      "modify@7": ["lotsBlueDragon", "lotsWhiteDragon"]},
        "buildings": {
            **{f"dwellingUp2Lvl{n}": None for n in range(1, 8)}, "horde1Upgr2": None,
            "dwellingLvl3": {"name": "Wall of Carvings", "description": "The Wall of Carvings allows to recruit Dhuta Walkers."},
            "dwellingUpLvl3": {"name": "Adv. Wall of Carvings", "description": "The Wall of Carvings allows to recruit Dhuta Seekers."},
            "dwellingLvl4": {"name": "Hall of Trials", "description": "The Hall of Trials allows to recruit Cultivators."},
            "dwellingUpLvl4": {"name": "Adv. Hall of Trials", "description": "The Hall of Trials allows to recruit Sword Cultivators."},
            "dwellingLvl5": {"description": "The Deep Woods allow to recruit Yakshas."},
            "dwellingUpLvl5": {"description": "The Deep Woods allow to recruit Kuberas."},
            "dwellingLvl6": {"description": "The Statue of the Goddess allows to recruit Tortoise Shell Beasts."},
            "dwellingUpLvl6": {"description": "The Statue of the Goddess allows to recruit Xuanwu."},
            "dwellingLvl7": {"description": "The Mark of Eminence allows to recruit Blue Dragons."},
            "dwellingUpLvl7": {"description": "The Mark of Eminence allows to recruit White Dragons."},
            # the user, 20.12: the Lake Pavilion gives +1 to all primary skills; the LotS Pavilion (Sword Saint defends
            # sieges) is its upgrade on the same picture
            "special2": {"cost": {"gold": 1500, "wood": 5, "mercury": 5, "ore": 5, "sulfur": 5, "crystal": 5, "gems": 5},
                         "description": "The Lake Pavilion increases all primary skills of any visiting hero by +1.",
                         "configuration": {"visitMode": "hero", "rewards": [{
                             "message": "The Lake Pavilion teaches you new ways of war and magic (+1 to all primary skills)",
                             "primary": {"attack": 1, "defence": 1, "spellpower": 1, "knowledge": 1}}]}},
            # a separate building (the user, 20.12), shown with the Lake Pavilion's picture
            "lotsSwordPavilion": {"id": 61, "name": "Pavilion", "cost": {"gold": 8000}, "requires": ["fort"],
                                  "description": "Sword Saint joins the battle when defending a siege.",
                                  "lotsSiegeSummon": {"creature": "legacy-of-the-silence.level8:lots8SwordSaint", "count": 1}},
        },
        "polish": {"lotsSwordPavilion": ("Pawilon Mistrza Miecza", "W obronie oblężonego miasta do bitwy dołącza Święty Miecza.")},
        # the Wall of Carvings and the Hall of Trials change places on the town screen and in the hall
        "structures": {**{f"dwellingUp2Lvl{n}": None for n in range(1, 8)}, "horde1Upgr2": None,
                       "lotsSwordPavilion": {"animation": "retreat/town-screen/buildings/TBELext6.def", "x": 386, "y": 275, "z": 2,
                                             "border": "retreat/town-screen/buildings-border/TOELext6.bmp",
                                             "area": "retreat/town-screen/buildings-area/TZELext6.bmp"},
                       "dwellingLvl3": {'animation': 'retreat/town-screen/buildings/TBELdw_4.def', 'x': 712, 'y': 171, 'z': 0, 'border': 'retreat/town-screen/buildings-border/TOELdw_4.bmp', 'area': 'retreat/town-screen/buildings-area/TZELdw_4.bmp'}, "dwellingUpLvl3": {'animation': 'retreat/town-screen/buildings/TBELup_4.def', 'x': 712, 'y': 171, 'z': 0, 'border': 'retreat/town-screen/buildings-border/TOELup_4.bmp', 'area': 'retreat/town-screen/buildings-area/TZELup_4.bmp'},
                       "dwellingLvl4": {'animation': 'retreat/town-screen/buildings/TBELdw_3.def', 'x': 335, 'y': 133, 'z': 1, 'border': 'retreat/town-screen/buildings-border/TOELdw_3.bmp', 'area': 'retreat/town-screen/buildings-area/TZELdw_3.bmp'}, "dwellingUpLvl4": {'animation': 'retreat/town-screen/buildings/TBELup_3.def', 'x': 335, 'y': 133, 'z': 1, 'border': 'retreat/town-screen/buildings-border/TOELup_3.bmp', 'area': 'retreat/town-screen/buildings-area/TZELup_3.bmp'}},
        "hallSlots": [[["villageHall", "townHall", "cityHall", "capitol"], ["fort", "citadel", "castle"], ["tavern"],
                       ["blacksmith"]],
                      [["marketplace", "resourceSilo"], ["mageGuild1", "mageGuild2", "mageGuild3", "mageGuild4",
                                                         "mageGuild5"], ["shipyard"]],
                      [["special2"], ["lotsSwordPavilion"], ["special1"], ["horde1", "horde1Upgr"]],
                      [["dwellingLvl1", "dwellingUpLvl1"], ["dwellingLvl2", "dwellingUpLvl2"],
                       ["dwellingLvl3", "dwellingUpLvl3"], ["dwellingLvl4", "dwellingUpLvl4"]],
                      [["dwellingLvl5", "dwellingUpLvl5"], ["dwellingLvl6", "dwellingUpLvl6"],
                       ["dwellingLvl7", "dwellingUpLvl7"]]],
        "hallRowFrames": {"2": 3},  # the third row (now 4 slots) drawn with the frames of the fourth
        "hallPngs": {"anim": "retreat/town-hall", "dir": "sanctuaryHall",
                     "frames": {32: "sanctuaryHall33.png", 33: "sanctuaryHall32.png", 39: "sanctuaryHall40.png",
                                40: "sanctuaryHall39.png", 61: "sanctuaryHall61.png"}},
        "polishRaw": {
            "building.retreat-town.retreat.special2.description": "Pawilon Jeziora zwiększa wszystkie umiejętności podstawowe odwiedzającego bohatera o +1.",
            "building.retreat-town.retreat.special2.rewards.0": "Pawilon Jeziora uczy cię nowych sposobów walki i magii (+1 do wszystkich umiejętności podstawowych)",
            "building.retreat-town.retreat.dwellingLvl3.name": "Ściana Rzeźb",
            "building.retreat-town.retreat.dwellingLvl3.description": "Ściana Rzeźb pozwala rekrutować Wędrowców Dhuta.",
            "building.retreat-town.retreat.dwellingUpLvl3.name": "Ul. Ściana Rzeźb",
            "building.retreat-town.retreat.dwellingUpLvl3.description": "Ściana Rzeźb pozwala rekrutować Poszukiwaczy Dhuta.",
            "building.retreat-town.retreat.dwellingLvl4.name": "Sala Prób",
            "building.retreat-town.retreat.dwellingLvl4.description": "Sala Prób pozwala rekrutować Kultywatorów.",
            "building.retreat-town.retreat.dwellingUpLvl4.name": "Ul. Sala Prób",
            "building.retreat-town.retreat.dwellingUpLvl4.description": "Sala Prób pozwala rekrutować Kultywatorów Miecza.",
            "building.retreat-town.retreat.dwellingLvl5.description": "Głęboki Las pozwala rekrutować Jakszów.",
            "building.retreat-town.retreat.dwellingUpLvl5.description": "Głęboki Las pozwala rekrutować Kuberów.",
            "building.retreat-town.retreat.dwellingLvl6.description": "Posąg Bogini pozwala rekrutować Żółwie Bestie.",
            "building.retreat-town.retreat.dwellingUpLvl6.description": "Posąg Bogini pozwala rekrutować Xuanwu.",
            "building.retreat-town.retreat.dwellingLvl7.description": "Znak Eminencji pozwala rekrutować Błękitne Smoki.",
            "building.retreat-town.retreat.dwellingUpLvl7.description": "Znak Eminencji pozwala rekrutować Białe Smoki.",
        },
    },
    "cathedral": {
        "patch": {
            # tier 4: LotS Couatl / Bloody Couatl (VCMI: Gourmand / Glutton, same model)
            "cathedral-town:cthCouatl": {
                "hitPoints": 35, "speed": 8, "attack": 10, "defense": 10, "damage": {"min": 6, "max": 9},
                "cost": {"gold": 300}, "growth": 4,
                "abilities": {"castDisease": None, "fearless": None, **_SPEED_IMMUNE}},
            "cathedral-town:cthBloodyCouatl": {
                "hitPoints": 40, "speed": 10, "attack": 12, "defense": 11, "damage": {"min": 7, "max": 10},
                "cost": {"gold": 450}, "growth": 4,
                "abilities": {"castDisease": None, "fearless": None, "immuneToMind": None, "dispellHelpful": None,
                              **_SPEED_IMMUNE, "storeDamage": {"type": "LOTS_STORE_DAMAGE", "val": 20}}},
            # tier 5: LotS Sexton / Cantor
            "cathedral-town:cthSexton": {
                "hitPoints": 40, "speed": 6, "attack": 12, "defense": 10, "damage": {"min": 9, "max": 16},
                "shots": 8, "cost": {"gold": 400}, "growth": 3},
            "cathedral-town:cthCantor": {
                "hitPoints": 40, "speed": 7, "attack": 12, "defense": 10, "damage": {"min": 12, "max": 16},
                "shots": 16, "cost": {"gold": 600}, "growth": 3,
                "abilities": {"cantorShot": None,  # keeps its VCMI mind immunity (the user's wish)
                              "breakWard": {"type": "LOTS_DISPEL_ON_SHOT", "subtype": "spell.antiMagic"}}},
            # tier 7: the Punisher can also be upgraded (exclusively) to the LotS Chastener
            "cathedral-town:cthPunisher": {"upgrades": ["cathedral-town:cthChasteners", "lotsWrathChastener"]},
            # same cost as the VCMI Chastener (the user's wish)
            "lotsWrathChastener": {"cost": {"gold": 4800, "sulfur": 3},
                                   "damage": {"min": 40, "max": 60}, "speed": 18},  # approved 2026-12-12
        },
        "lots": [
            # (LotS id, key, (singular PL, plural PL), level, recolour hue or None, abilities, name EN override)
            (302, "WrathChastener", ("Gniewny Karciciel", "Gniewni Karciciele"), 7, 0.08, {
                "teleport": {"type": "FLYING", "subtype": "movementTeleporting"},
                "mindImmune": {"type": "MIND_IMMUNITY"},
                "deathStare": {"type": "DEATH_STARE", "subtype": "deathStareGorgon", "val": 10},
                "chasten": {"type": "LOTS_CHASTEN", "subtype": "spell.lotsChastenMark"},
                "chastenCaster": {"type": "SPELLCASTER", "subtype": "spell.lotsChastenMark", "val": 3},
                "chastenCasts": {"type": "CASTS", "val": 99},
            }, ("Wrathful Chastener", "Wrathful Chasteners")),
        ],
        "creatures": {"modify@7": ["cathedral-town:cthPunisher", "cathedral-town:cthChasteners", "lotsWrathChastener"]},
        # one upgrade building gives both upgrades (the user's wish): the second upgrade's building is built
        # automatically, free, together with the Upg. Shrine of Judgement; it has no picture or hall slot
        "buildings": {
            "dwellingUp2Lvl7": {
                "name": "Upg. Shrine of Judgement", "description": "Allows you to recruit Wrathful Chasteners.",
                "mode": "auto", "upgrades": "dwellingLvl7", "requires": ["dwellingUpLvl7"]},
        },
        "polish": {"dwellingUp2Lvl7": ("Ulepszona Świątynia Sądu", "Pozwala rekrutować: Gniewni Karciciele.")},
    },
    "ruins": {
        "patch": {
            # tier 1: LotS Gnomes replace the Wild Men in the town; the Wild Gnome's sand swamp works once per battle
            "lotsGnome": {"upgrades": ["lotsWildGnome"]},
            # tiers 2-3: LotS Cockatrices and Trackers (same models)
            "ruins-town:rn_creature_lvl2": {
                "hitPoints": 15, "speed": 6, "attack": 5, "defense": 5, "damage": {"min": 2, "max": 4},
                "cost": {"gold": 110}, "growth": 9,
                "abilities": {"petrify": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.stoneGaze", "val": 20}}},
            "ruins-town:rn_creature_lvl2_up": {
                "hitPoints": 15, "speed": 8, "attack": 7, "defense": 7, "damage": {"min": 3, "max": 5}, "shots": 0,
                "cost": {"gold": 140}, "growth": 9,
                "abilities": {"petrify": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.stoneGaze", "val": 20}}},
            "ruins-town:rn_creature_lvl3": {
                "hitPoints": 22, "speed": 5, "attack": 7, "defense": 2, "damage": {"min": 3, "max": 6}, "shots": 12,
                "cost": {"gold": 200}, "growth": 8, "abilities": {"hunter": None}},
            "ruins-town:rn_creature_lvl3_up": {
                "hitPoints": 22, "speed": 7, "attack": 8, "defense": 3, "damage": {"min": 3, "max": 6}, "shots": 24,
                "cost": {"gold": 250}, "growth": 8,
                "abilities": {"hunter": None, "trapper": None, "pointBlank": {"type": "LOTS_POINT_BLANK", "val": 100}}},
            # tier 5: the Perytons keep their VCMI stats and abilities and get the LotS sand swamp
            "ruins-town:rn_creature_lvl5": {"abilities": {
                "sandSwamp": {"type": "LOTS_SWAMP_ON_HIT", "subtype": "spell.lotsSandSwamp", "val": 1}}},
            "ruins-town:rn_creature_lvl5_up": {"abilities": {
                "sandSwamp": {"type": "LOTS_SWAMP_ON_HIT", "subtype": "spell.lotsSandSwamp", "val": 2}}},
            # tier 6: VCMI Wendigos plus the LotS abilities
            "ruins-town:rn_creature_lvl6": {"abilities": {
                "swampStep": {"type": "SPELLCASTER", "subtype": "spell.lotsSwampStep", "val": 3},
                "swampStepCasts": {"type": "CASTS", "val": 99}}},
            "ruins-town:rn_creature_lvl6_up": {"abilities": {
                "swampStep": {"type": "SPELLCASTER", "subtype": "spell.lotsSwampStep", "val": 3},
                "swampStepCasts": {"type": "CASTS", "val": 99},
                "grounding": {"type": "LOTS_GROUNDS_TARGET"}}},
            # tier 7: the Walking Stones can be upgraded to the VCMI Colossus or to the LotS Gar'kangtua
            "ruins-town:rn_creature_lvl7": {"upgrades": ["ruins-town:rn_creature_lvl7_up", "lotsGarkangtua"]},
            # Colossus: 20% less damage from all attacks, not only ranged (item 89)
            "ruins-town:rn_creature_lvl7_up": {"abilities": {"resistance": {
                "type": "GENERAL_DAMAGE_REDUCTION", "subtype": "damageTypeAll", "val": 20}}},
            # Priestess: the force field only with at least 3 in the stack (item 88)
            "ruins-town:rn_creature_alternate_up": {"abilities": {"lotsMinCount": {
                "type": "LOTS_SPELL_MIN_COUNT", "subtype": "spell.forceField", "val": 3}}},
        },
        "lots": [
            (514, "Gnome", ("Gnom", "Gnomy"), 1, None, {"shooter": {"type": "SHOOTER"}}, None),
            (515, "WildGnome", ("Dziki Gnom", "Dzikie Gnomy"), 1, None, {
                "shooter": {"type": "SHOOTER"},
                "sandSwamp": {"type": "SPELLCASTER", "subtype": "spell.lotsSandSwamp", "val": 3},
                "sandSwampCasts": {"type": "CASTS", "val": 1},
            }, None),
        ],
        # LotS Gar'kangtua with the model of the Stone Lord (axolotl creatures pack, New Monsters Pack)
        "new": {"lotsGarkangtua": ({
            "name": {"singular": "Gar'kangtua", "plural": "Gar'kangtuas"}, "faction": "ruins", "level": 7,
            "cost": {"ore": 3, "gems": 1, "gold": 3000},  # as the Colossus (the user's wish)
            # speed 7, ignores 50% of the enemy's Attack (the user's list, item 90)
            "attack": 22, "defense": 32, "hitPoints": 300, "speed": 7, "damage": {"min": 30, "max": 55},
            "growth": 1, "fightValue": 4300, "aiValue": 5800, "advMapAmount": {"min": 1, "max": 3}, "doubleWide": True,
            "abilities": {
                "ignoreAttack": {"type": "ENEMY_ATTACK_REDUCTION", "val": 50},
                "stoneSkin": {"type": "LOTS_STONE_SKIN", "val": 50}},
            "graphics": {"animation": "battle/stoneLord/Ismahigh", "map": "map/stoneLord/Adv-Ismahigh",
                         "iconLarge": "iconsBig/stoneLord/FaceHigh-Big2", "iconSmall": "iconsSmall/stoneLord/FaceHigh-small2",
                         "timeBetweenFidgets": 1, "animationTime": {"attack": 0.6, "idle": 4, "walk": 2.3}},
            "sound": {"attack": "stoneLord/ismatack", "defend": "stoneLord/ismdefend", "killed": "stoneLord/ismkill",
                      "move": "stoneLord/ismmove", "wince": "stoneLord/ismwnce"},
            "description": "Ignores 50% of the enemy's Attack. Attacks do not hurt it at once: the damage is stored and "
                           "taken after it acts (half of it if it defends).",
        }, ("Gar'kangtua", "Gar'kangtuy"))},
        "creatures": {"modify@1": ["lotsGnome", "lotsWildGnome"],
                      "modify@7": ["ruins-town:rn_creature_lvl7", "ruins-town:rn_creature_lvl7_up", "lotsGarkangtua"]},
        "buildings": {
            "dwellingLvl1": {"name": "Gnome Village", "description": "Allows you to recruit Gnomes."},
            "dwellingUpLvl1": {"name": "Upg. Gnome Village", "description": "Allows you to recruit Wild Gnomes."},
            "dwellingUp2Lvl7": {
                "name": "Upg. Mountain Nexus", "description": "Allows you to recruit Gar'kangtuas.",
                "mode": "auto", "upgrades": "dwellingLvl7", "requires": ["dwellingUpLvl7"]},
            # LotS Cave (Ruins building 21): a skill drawn each week can be learned there (basic level, free),
            # once a week by each hero; click the building (LotS town-screen picture RUI21) with a hero in town
            "special2": {
                "name": "Cave", "description": "A randomly selected skill can be learned each week.",
                "cost": {"gold": 1000}, "manualHeroVisit": True,
                "configuration": {
                    "visitMode": "hero", "selectMode": "selectFirst", "canRefuse": True,
                    "onVisitedMessage": "{Jaskinia}\n\nTwój bohater był tu już w tym tygodniu.",
                    "onEmptyMessage": "{Jaskinia}\n\nTwój bohater zna już umiejętność tego tygodnia albo nie ma "
                                      "miejsca na nową umiejętność.",
                    "resetParameters": {"period": 7, "visitors": True, "rewards": True},
                    "variables": {"secondarySkill": {"caveSkill": {}}},
                    "rewards": [{
                        "limiter": {"canLearnSkills": True, "noneOf": [{"secondary": {"@caveSkill": 1}}]},
                        "secondary": {"@caveSkill": 1},
                        "message": "{Jaskinia}\n\nW głębi jaskini Twój bohater może w tym tygodniu nauczyć się "
                                   "tej umiejętności."}]}},
        },
        "hallSlots": {"modify@3": [["hordeLvl1", "hordeUpLvl1"], ["hordeLvl6", "hordeUpLvl6"], ["special2"]]},
        # the mod's hall has 2 frames in the third row: a copy with 3 there (made from its own frames)
        "files": {"ruinsHall/hall.png": "data/ruins/town/hall.png"},
        "hallIcons": {"anim": "ruins/townhall", "def": "HALLRUIN.def", "frames": {21: 21}},
        "townDefs": {"RUI21.def": "ruinsCave.def"},
        "structures": {"special2": {"animation": "lotsLevel8/town/ruinsCave.def", "x": 462, "y": 262, "z": 1}},
        "polish": {"dwellingUp2Lvl7": ("Ul. Górski Nexus", "Pozwala rekrutować: Gar'kangtuy."),
                   "special2": ("Jaskinia", "Co tydzień można się tu nauczyć losowo wybranej umiejętności.")},
        "polishRaw": {
            "building.ruins-town.ruins.dwellingLvl1.name": "Wioska gnomów",
            "building.ruins-town.ruins.dwellingLvl1.description": "Wioska gnomów pozwala rekrutować Gnomy.",
            "building.ruins-town.ruins.dwellingUpLvl1.name": "Ul. Wioska gnomów",
            "building.ruins-town.ruins.dwellingUpLvl1.description": "Ul. Wioska gnomów pozwala rekrutować Dzikie Gnomy.",
        },
    },
    # two towns were called "Kuźnia" (the user's list, item 58): the Farriery keeps its own name
    "farriery": {
        "patch": {
            # Great Hydraulic Dragon on level 8: tier-8 stats (approved 19.12, item 69); abilities kept
            "farriery-town:falv7up": {"hitPoints": 500, "attack": 34,
                                      "defense": 34, "damage": {"min": 50, "max": 75}, "speed": 13},
            "farriery-town:falv6up": {"abilities": {
                "lotsClearWay": {"type": "SPELLCASTER", "subtype": "spell.lotsRemoveObstacle", "val": 3},
                "lotsClearWayCasts": {"type": "CASTS", "val": 99}}},
            # tier 1 (the user, 20.12): Barrage - once per round a free shot at an enemy that ends its move next to an
            # ally within 2 hexes of the soldiers
            "farriery-town:falv1": {"abilities": {"lotsBarrage": {"type": "LOTS_BARRAGE"}}},
            "farriery-town:falv1up": {"abilities": {"lotsBarrage": {"type": "LOTS_BARRAGE"}}},
            # tier 3 (the user, 20.12): Purification - removes one random / all positive spells, +50% against undead,
            # non-living and plants
            # tier 2 (the user, 20.12): Combat Adaptation - every attack of a given unit gives 5% / 10% resistance to
            # that unit's next attacks, up to 50%
            "farriery-town:falv2": {"abilities": {"lotsAdaptation": {"type": "LOTS_ADAPTATION", "val": 5, "addInfo": 50}}},
            "farriery-town:falv2up": {"abilities": {"lotsAdaptation": {"type": "LOTS_ADAPTATION", "val": 10, "addInfo": 50}}},
            "farriery-town:falv3": {"abilities": {"lotsPurge": {"type": "LOTS_PURGE", "val": 0, "addInfo": 50}}},
            "farriery-town:falv3up": {"abilities": {"lotsPurge": {"type": "LOTS_PURGE", "val": 1, "addInfo": 50}}},
            # tier 5 (the user's plan, 12.12 / 20.12): the Daleks instead of the Jumpers, which leave the game; the Daleks
            # get tier-5 stats (approved 20.12); a random module every round instead of the life drain (x1, the upgrade x2)
            "new-monsters-pack.extra-creature-pack:expDalek": {"faction": "farriery", "level": 5,
                    "attack": 12, "defense": 12, "hitPoints": 55, "damage": {"min": 12, "max": 16}, "speed": 6,
                    "shots": 12, "growth": 3, "cost": {"gold": 600}, "fightValue": 850, "aiValue": 850,
                    "abilities": {"drainsLife": None, "lotsModule": {"type": "LOTS_RANDOM_MODULE", "val": 1}}},
            "new-monsters-pack.extra-creature-pack:expGroundDalek": {"faction": "farriery", "level": 5,
                    "attack": 13, "defense": 14, "hitPoints": 60, "damage": {"min": 13, "max": 18}, "speed": 7,
                    "shots": 16, "growth": 3, "cost": {"gold": 750}, "fightValue": 1000, "aiValue": 1000,
                    "abilities": {"drainsLife": None, "lotsModule": {"type": "LOTS_RANDOM_MODULE", "val": 2}}},
            "farriery-town:falv5": {"special": True},
            "farriery-town:falv5up": {"special": True},
        },
        "creatures": {"modify@5": ["new-monsters-pack.extra-creature-pack:expDalek", "new-monsters-pack.extra-creature-pack:expGroundDalek"]},
        "buildings": {"dwellingLvl5": {"description": "Allows you to recruit Daleks."},
                      "dwellingUpLvl5": {"description": "Allows you to recruit Ground Daleks."}},
        # the Polish Neuromancy texts said 10/20/30%, the skill gives 5/10/15% (the user's list, item 70)
        "polishRaw": {"creatures.new-monsters-pack.extra-creature-pack.expDalek.name.singular": "Dalek",
                      "creatures.new-monsters-pack.extra-creature-pack.expDalek.name.plural": "Daleki",
                      "creatures.new-monsters-pack.extra-creature-pack.expGroundDalek.name.singular": "Naziemny Dalek",
                      "creatures.new-monsters-pack.extra-creature-pack.expGroundDalek.name.plural": "Naziemne Daleki",
                      "building.farriery-town.farriery.dwellingLvl5.description": "Pozwala rekrutować: Daleki.",
                      "building.farriery-town.farriery.dwellingUpLvl5.description": "Pozwala rekrutować: Naziemne Daleki.",
                      "faction.farriery-town.farriery.name": "Farriery", "skill.farriery-town.neuromancy.description.basic": "{Neuromancja - poziom podstawowy}\n\nPozwala wskrzesić w postaci cybernieumarłych {5%} stworzeń poległych w walce.", "skill.farriery-town.neuromancy.description.advanced": "{Neuromancja - poziom zaawansowany}\n\nPozwala wskrzesić w postaci cybernieumarłych {10%} stworzeń poległych w walce.", "skill.farriery-town.neuromancy.description.expert": "{Neuromancja - poziom ekspercki}\n\nPozwala wskrzesić w postaci cybernieumarłych {15%} stworzeń poległych w walce."},
    },
    # Nevermore (the user's list, items 74, 76): Horror / Terror +1 speed; Dark Proteus drains 25% of the damage
    "nevermore": {
        "patch": {
            "nevermore-town:n_5lvl_horror": {"speed": 4},
            "nevermore-town:n_5lvl_horror_up": {"speed": 5},
            "nevermore-town:n_7lvl_protei_up": {"abilities": {"drainsLife": {"type": "LIFE_DRAIN", "val": 25}}},
            # Empaths (item 75): +20% damage against living units not immune to mind spells
            "nevermore-town:n_6lvl_empat": {"abilities": {"lotsEmpathy": {"type": "LOTS_EMPATHY", "val": 20}}},
            "nevermore-town:n_6lvl_empat_up": {"abilities": {"lotsEmpathy": {"type": "LOTS_EMPATHY", "val": 20}}},
        },
    },
    # Glacier (the user's list, item 71): the Argali gets one extra retaliation instead of unlimited ones, and a
    # 20% chance to stun (the struck unit loses its next turn)
    "glacier": {
        "patch": {
            "ark-town:ark_ram_lvl3_up": {"abilities": {
                "Counterattack": None, "extraRetaliation": {"type": "ADDITIONAL_RETALIATION", "val": 1},
                "lotsStun": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.lotsStun", "val": 20}}},
        },
    },
    # Preserve tier 3 White Tiger: Lone Predator (the user's wish, 19.12)
    "preserve": {
        "patch": {"preserve-town:misfortuneeye": {"abilities": {"lotsLone": {"type": "LOTS_LONE_PREDATOR", "val": 3}}}},
    },
    # Cradle tier 2 upgrade: a better Polish name than "Brodawka" (the user's list, item 36; it already is immune
    # to spells of levels 1-2)
    "cradle": {
        # upgraded tiers 3, 6, 7 (the user's choice, 20.12): Ill Omen, Lament, Phases of the Moon
        "patch": {"cradle-town:cradle_lvl3up": {"abilities": {"lotsOmen": {"type": "LOTS_ILL_OMEN", "val": 2}}},
                  "cradle-town:cradle_lvl6up": {"abilities": {"lotsLament": {"type": "LOTS_LAMENT", "val": 10, "addInfo": 50}}},
                  "cradle-town:cradle_lvl7up": {"abilities": {"lotsMoon": {"type": "LOTS_MOON_PHASES"}}}},
        "polishRaw": {"creatures.cradle-town.cradle_lvl2up.name.singular": "Strażnik Noktr",
                      "creatures.cradle-town.cradle_lvl2up.name.plural": "Strażnicy Noktr"},
    },
    # Kremlin (Gród): the two trees are plants; upgraded Leshiy and Baba Yaga +10 health (the user's list, items 17, 48)
    "kremlin": {
        "patch": {
            "kremlin-town2:rusMeadowGuard": plant(),
            "kremlin-town2:rusForestProtector": plant(),
            "kremlin-town2:tumleshiy": {"hitPoints": 40},
            "kremlin-town2:rusYaga": {"hitPoints": 35},
            # Druzhinnik (item 47): Shield Wall instead of Ferocity
            "kremlin-town2:rusDruginnik": {"abilities": {"battleRage": None,
                                                         "lotsShieldWall": {"type": "LOTS_SHIELD_WALL", "val": 5}}},
        },
    },
    # Courtyard salamanders (the user's list, items 33-34): enemy fire spells don't hurt the Salamander (friendly
    # fire spells can still be cast on it); fire spells heal and resurrect the Shiny Salamander instead
    "courtyard": {
        "patch": {
            "courtyard:fireNewt": {"abilities": {
                "fireImmune": None,
                "lotsFireProof": {"type": "SPELL_DAMAGE_REDUCTION", "subtype": "spellSchool.fire", "val": 100}}},
            "courtyard:mandrake": plant(),
            "courtyard:regalMandrake": plant(),
            "courtyard:tangleVine": plant(),
            "courtyard:strangleVine": plant(),
            "courtyard:salamander": {"abilities": {
                "fireImmune": None,
                "lotsFireHeal": {"type": "LOTS_SPELL_SCHOOL_HEAL", "subtype": "spellSchool.fire"}}},
        },
    },
    "fairy": {
        "patch": {
            # the LotS Elk looks like the VCMI Deer: a Sanctuary deer model instead (backlog), 2-hex as it is.
            # Stats near the Sun Deer (proposal, 19.12), the same cost
            "fairy-town:ftMoonDeer1": {"upgrades": ["fairy-town:ftMoonDeer2", "lotsMoonElk"]},
            "lotsMoonElk": {"doubleWide": True, "cost": {"gold": 240}, "hitPoints": 22, "attack": 9, "defense": 6,
                            "damage": {"min": 4, "max": 6}, "speed": 7, "growth": 7, "graphics": {
                "animation": "retreat/battle/CR225.def", "map": "retreat/map/AVW224.def",
                "iconLarge": "retreat/iconsBig/CPrL225", "iconSmall": "retreat/iconsSmall/CPrS225",
                "timeBetweenFidgets": 1, "animationTime": {"attack": 1, "idle": 10, "walk": 1}}},
            "lotsNymph": {"upgrades": ["lotsNymphQueen"]},
            "lotsSybil": {"upgrades": ["lotsEnchantress"]}, "lotsIris": {"upgrades": ["lotsAurora", "fairy-town:ftIris2"]},
            # the VCMI Aurora: expert Cure instead of the Sacred Cure (with the Fairy Gift it resurrects the Fairy
            # creatures), the Aurora's cost (alternatives cost the same)
            "fairy-town:ftIris2": {"name": {"singular": "Healing Aurora", "plural": "Healing Auroras"},
                                   "cost": {"gold": 4500, "crystal": 2}, "abilities": {
                "resurrection40hp": None, "resurrects": None,
                # summons the Moon Deer, as the Iris (the user, 19.12)
                "summon": {"type": "LOTS_ROUND_SUMMON", "subtype": "fairy-town:creature.ftMoonDeer1", "val": 200, "addInfo": 2},
                "cure": {"type": "SPELLCASTER", "subtype": "spell.cure", "val": 3}, "spellpoints": {"type": "CASTS", "val": 3}}},
            # tier 2 upgrade: Leprechauns always have positive luck (the user's wish)
            # LotS: both Leprechauns always have positive luck. A real +1 LUCK bonus as well, so the Fairy mod's
            # "doubles luck" (100% of LUCK, only with another LUCK bonus) works on it: +2 luck in the end
            "fairy-town:ftClauricorn1": {"abilities": {"lotsMinLuck": {"type": "LOTS_MIN_LUCK", "val": 1},
                                                       "lotsLuck": {"type": "LUCK", "val": 1}}},
            # the HotA neutral Leprechaun duplicates the town one: hidden (special) (the user's wish)
            "hota.neutralcreatures:leprechaun": {"special": True},
            "fairy-town:ftClauricorn2": {"abilities": {"lotsMinLuck": {"type": "LOTS_MIN_LUCK", "val": 2},
                                                       "lotsLuck": {"type": "LUCK", "val": 1}}},
        },
        # LotS faction ability (backlog): Cure cast on a Fairy creature also resurrects with the same power (fork)
        "cureResurrect": ["fairy-town:" + c for n in ("Fae", "Clauricorn", "MoonDeer", "NobleSprite")
                          for c in (f"ft{n}1", f"ft{n}2")] + ["new-monsters-pack.flugel:flugel"] +
                         ["lots" + k for k in ("MoonElk", "Nymph", "NymphQueen", "Sybil", "Enchantress", "Iris", "Aurora")] +
                         ["fairy-town:ftIris2"],
        # the user's plan (backlog): tiers 1, 2, 6 as in VCMI; tier 3 the VCMI Moon / Sun Deer or (exclusive dwelling)
        # the LotS Moon / Sun Elks; tiers 4, 5, 7 as in LotS (Nymphs, Sybils, Irises), LotS stats and models
        "lots": [
            # alternative upgrade of the Moon Deer (the user, 19.12): Moon Elk with the Sun Elk abilities
            (448, "MoonElk", ("Księżycowy Łoś", "Księżycowe Łosie"), 3, None, {
                "resDrain": {"type": "LOTS_RESISTANCE_DRAIN", "val": 40},
                "blind": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.blind", "val": 20, "addInfo": [3, 0]}},
             ("Moon Elk", "Moon Elks")),
            (449, "Nymph", ("Nimfa", "Nimfy"), 4, None, {
                "fly": {"type": "FLYING"}, "shooters": {"type": "LOTS_RETALIATE_SHOOTERS"}}, None),
            (450, "NymphQueen", ("Królowa Nimf", "Królowe Nimf"), 4, None, {
                "fly": {"type": "FLYING"}, "shooters": {"type": "LOTS_RETALIATE_SHOOTERS"},
                "airShield": {"type": "ENCHANTED", "subtype": "spell.airShield", "val": 1}}, None),
            (451, "Sybil", ("Sybilla", "Sybille"), 5, None, {
                "shooter": {"type": "SHOOTER"}, "cure": {"type": "SPELLCASTER", "subtype": "spell.cure", "val": 2},
                "casts": {"type": "CASTS", "val": 3}}, None),
            (452, "Enchantress", ("Zaklinaczka", "Zaklinaczki"), 5, None, {
                "shooter": {"type": "SHOOTER"}, "cure": {"type": "SPELLCASTER", "subtype": "spell.cure", "val": 3},
                "casts": {"type": "CASTS", "val": 3}}, None),  # expert Cure: on all allies
            (455, "Iris", ("Irys", "Irysy"), 7, None, {
                "teleport": {"type": "FLYING", "subtype": "movementTeleporting"},
                "summon": {"type": "LOTS_ROUND_SUMMON", "subtype": "fairy-town:creature.ftMoonDeer1", "val": 200, "addInfo": 2}}, None),
            (456, "Aurora", ("Zorza", "Zorze"), 7, None, {
                "teleport": {"type": "FLYING", "subtype": "movementTeleporting"},
                "noRetaliation": {"type": "BLOCKS_RETALIATION"},
                "summon": {"type": "LOTS_ROUND_SUMMON", "subtype": "fairy-town:creature.ftMoonDeer2", "val": 200, "addInfo": 2},
                "stealBuffs": {"type": "LOTS_STEAL_BUFFS"}}, None),
        ],
        # tier 3: Moon Deer -> Sun Deer or (alternative upgrade) Moon Elk; tier 7: Iris -> Aurora (LotS, summons Sun
        # Deer) or the VCMI Aurora with expert Cure (with the Fairy Gift: mass resurrection of Fairy creatures)
        "creatures": {"modify@3": ["fairy-town:ftMoonDeer1", "fairy-town:ftMoonDeer2", "lotsMoonElk"],
                      "modify@4": ["lotsNymph", "lotsNymphQueen"], "modify@5": ["lotsSybil", "lotsEnchantress"],
                      "modify@7": ["lotsIris", "lotsAurora", "fairy-town:ftIris2"]},
        "hallRowFrames": {"2": 3},  # the third row (4 slots with the special buildings) drawn with the frames of the fourth
        # LotS Return Ship (the flower bed, LotS building 21 = VCMI special2, same TBFLSPE2 picture and hall
        # frame): clicking it brings a chosen own hero from the adventure map into the town, unless the hero is
        # on a boat. It replaces the Miracle Seeds, which only start the Miracle Flowers chain (still does).
        "buildings": {
            # LotS Return Ship: summons an own hero from the adventure map, once per day (fork), not a hero on a boat
            "special2": {"name": "Return Ship", "description": "Can summon a selected allied hero to the town once per day.",
                         "cost": {"wood": 5, "gold": 1000}, "lotsSummonHero": True},
            # alternative upgrades: free, automatic with the upgraded dwelling, no hall slot (the user's rule)
            "dwellingUp2Lvl3": {"name": "Elk Glade", "description": "Allows you to recruit Moon Elks.", "mode": "auto",
                                "upgrades": "dwellingLvl3", "requires": ["dwellingUpLvl3"]},
            "dwellingUp2Lvl7": {"name": "Sacred Garden", "description": "Allows you to recruit Auroras.", "mode": "auto",
                                "upgrades": "dwellingLvl7", "requires": ["dwellingUpLvl7"]},
            # the user (20.12): no Miracle Flowers / Rainbow Flower crystal chain on top of the Return Ship
            "special3": None, "special4": None,
        },
        "structures": {"special3": None, "special4": None},
        "hallSlots": {"modify@3": [["special1"], ["special2"], ["horde2", "horde2Upgr"],
                                   ["horde1", "horde1Upgr"]],
},
        "polish": {"special2": ("Statek Powrotny", "Raz dziennie pozwala przywołać do miasta wybranego bohatera z mapy przygody (nie dotyczy bohaterów na łodziach)."),
                   "dwellingUp2Lvl3": ("Polana Łosi", "Pozwala rekrutować: Księżycowe Łosie."),
                   "dwellingUp2Lvl7": ("Święty Ogród", "Pozwala rekrutować: Zorze Uzdrowicielki.")},
        "polishRaw": {"building.fairy-town.fairy.dwellingLvl4.description": "Pozwala rekrutować: Nimfy.",
                      "building.fairy-town.fairy.dwellingUpLvl4.description": "Pozwala rekrutować: Królowe Nimf.",
                      "building.fairy-town.fairy.dwellingLvl5.description": "Pozwala rekrutować: Sybille.",
                      "building.fairy-town.fairy.dwellingUpLvl5.description": "Pozwala rekrutować: Zaklinaczki.",
                      "building.fairy-town.fairy.dwellingLvl7.description": "Pozwala rekrutować: Irysy.",
                      "building.fairy-town.fairy.dwellingUpLvl7.description": "Pozwala rekrutować: Zorze.",
                      "creatures.fairy-town.ftIris2.name.singular": "Zorza Uzdrowicielka",
                      "creatures.fairy-town.ftIris2.name.plural": "Zorze Uzdrowicielki",
                      "building.fairy-town.fairy.special2.name": "Statek Powrotny",
                      "building.fairy-town.fairy.special2.description": "Raz dziennie pozwala przywołać do miasta wybranego bohatera z mapy przygody (nie dotyczy bohaterów na łodziach)."},
    },
    "abyss": {
        "patch": {
            # tier 1: VCMI Ornias, the lightning chance drops to 5%
            "abyss-town:tbirdelectric": {"abilities": {
                "spellAfterAttack": {"type": "SPELL_AFTER_ATTACK", "subtype": "spell.lightningBolt", "val": 5}}},
            # tiers 2-4 as in LotS (same models; the Seahorses get the LotS models, which can shoot)
            "abyss-town:abyssSandCrab": {"upgrades": ["abyss-town:abyssAbyssalCrab", "lotsGiantCrab"],
                "hitPoints": 20, "speed": 4, "attack": 4, "defense": 7, "damage": {"min": 2, "max": 4},
                "cost": {"gold": 125}, "growth": 8,
                "abilities": {"airShield": None, "absorbAdjacent": {"type": "LOTS_ABSORB_ADJACENT"}}},
            "abyss-town:abyssAbyssalCrab": {
                "hitPoints": 20, "speed": 6, "attack": 5, "defense": 9, "damage": {"min": 2, "max": 4},
                "cost": {"gold": 175}, "growth": 8,
                "abilities": {"airShield": None, "extraAttack": None, "absorbAdjacent": {"type": "LOTS_ABSORB_ADJACENT"},
                              "noRetaliation": {"type": "BLOCKS_RETALIATION"}}},
            "abyss-town:abyssSeahorse": {
                "hitPoints": 15, "speed": 7, "attack": 8, "defense": 6, "damage": {"min": 2, "max": 5}, "shots": 12,
                "cost": {"gold": 200}, "growth": 5, "hordeGrowth": 3,
                "abilities": {"lucky": None, "flying": {"type": "FLYING"}, "shooter": {"type": "SHOOTER"}}},
            "abyss-town:abyssHyppocamph": {
                "hitPoints": 15, "speed": 8, "attack": 9, "defense": 8, "damage": {"min": 2, "max": 5}, "shots": 24,
                "cost": {"gold": 275}, "growth": 5, "hordeGrowth": 3,
                "abilities": {"lucky": None, "spellAfterAttack": None, "flying": {"type": "FLYING", "subtype": "movementFlying"},
                              "shooter": {"type": "SHOOTER"}, "actTwice": {"type": "LOTS_ACT_TWICE"}}},
            "abyss-town:abyssDeepwaterJellyfish": {
                "hitPoints": 30, "speed": 7, "attack": 9, "defense": 9, "damage": {"min": 5, "max": 9}, "shots": 12,
                "cost": {"gold": 300}, "growth": 4,
                "abilities": {"flying": {"type": "FLYING"}, "jointVolley": {"type": "LOTS_JOIN_ADJACENT_SHOT"}}},
            "abyss-town:abyssAbyssalJellyfish": {
                "hitPoints": 30, "speed": 9, "attack": 10, "defense": 10, "damage": {"min": 5, "max": 9}, "shots": 24,
                "cost": {"gold": 375}, "growth": 4,
                # only flying, no melee penalty (its own) and the joint volley (the user's list, item 52)
                "abilities": {"castlightningBolt": None, "flying": {"type": "FLYING"},
                              "jointVolley": {"type": "LOTS_JOIN_ADJACENT_SHOT"}}},
            # tier 7 as in LotS (Sea Snake / Aphroditois on the Sea Worm models); the swamps last 2 rounds
            "abyss-town:abyssSeaWorm": {
                "hitPoints": 160, "speed": 11, "attack": 20, "defense": 20, "damage": {"min": 45, "max": 55},
                "cost": {"gold": 2700, "mercury": 1}, "growth": 1,
                "abilities": {"basicSlayer": None, "waterImmunity": None,
                              "flying": {"type": "FLYING", "subtype": "movementTeleporting"},
                              # the user, 1.01: no attack and return
                              "swampLair": {"type": "LOTS_SWAMP_AROUND_START", "subtype": "spell.lotsSandSwampShort"}}},
            "abyss-town:abyssOceanWorm": {
                "hitPoints": 240, "speed": 16, "attack": 27, "defense": 24, "damage": {"min": 45, "max": 55},
                "cost": {"gold": 4500, "mercury": 2}, "growth": 1,
                "abilities": {"basicSlayer": None, "waterImmunity": None, "binds": None, "iceLanceAfterAttack": None,
                              "iceLanceSpellPower": None,
                              "flying": {"type": "FLYING", "subtype": "movementTeleporting"},
                              "noRetaliation": None,  # the user, 1.01: no attack and return
                              "swampLair": {"type": "LOTS_SWAMP_AROUND_START", "subtype": "spell.lotsSandSwampShort"},
                              "swampTrail": {"type": "LOTS_SWAMP_AROUND_MOVE", "subtype": "spell.lotsSandSwampShort"}}},
        },
        # LotS battle models (with shooting) for the Seahorses: creature id -> LotS creature number
        "regraphics": {"abyss-town:abyssSeahorse": 489, "abyss-town:abyssHyppocamph": 490},
        # buildings (the user's wish): the Guardian Light (+2 morale) is replaced by the LotS Magic Coral
        # (a random artifact once a day, for the hero visiting the town; clicked on the town screen), and the LotS Seashell Pile (1 random resource each day) is added as special4
        "buildings": {
            "dwellingUp2Lvl2": {
                "name": "Giant Shell", "description": "Allows you to recruit Giant Crabs.",
                "mode": "auto", "upgrades": "dwellingLvl2", "requires": ["dwellingUpLvl2"]},
            "special2": {
                "name": "Magic Coral", "description": "Allows crafting a random artifact once a day.",
                "cost": {"ore": 5, "gold": 2500}, "requires": None, "bonuses": None, "upgradeReplacesBonuses": None,
                "manualHeroVisit": True,
                # as in LotS: the hero chooses a tier and pays for it (1 / 3 / 10 of each rare resource)
                "configuration": {
                    "visitMode": "once", "selectMode": "selectPlayer", "canRefuse": True,
                    "resetParameters": {"period": 1, "visitors": True, "rewards": True},
                    "onSelectMessage": "{Magiczny Koral}\n\nKtóry artefakt chcesz stworzyć?\n\n"
                                       "{Pomniejszy}: 3000 złota i po 1 rtęci, siarki, kryształów, klejnotów\n"
                                       "{Pomniejszy lub większy}: 5000 złota i po 3 każdego z nich\n"
                                       "{Większy lub relikt}: 15000 złota i po 10 każdego z nich\n\n"
                                       "Artefakty od lewej: od najtańszego. Nie widać tych, na które Cię nie stać.",
                    "onVisitedMessage": "{Magiczny Koral}\n\nDziś stworzono tu już artefakt. Wróć jutro.",
                    "onEmptyMessage": "{Magiczny Koral}\n\nNie masz dość surowców, by stworzyć artefakt.",
                    "rewards": [_coral_tier(desc, gold, n, classes) for desc, gold, n, classes in (
                        ("Pomniejszy (3000 złota i po 1 rtęci, siarki, kryształów, klejnotów)", 3000, 1, ["MINOR"]),
                        ("Pomniejszy lub większy (5000 złota i po 3 rtęci, siarki, kryształów, klejnotów)", 5000, 3,
                         ["MINOR", "MAJOR"]),
                        ("Większy lub relikt (15000 złota i po 10 rtęci, siarki, kryształów, klejnotów)", 15000, 10,
                         ["MAJOR", "RELIC"]))]}},
            "special4": {
                "name": "Seashell Pile", "description": "Generates 1 random resource each day.",
                "cost": {"wood": 5, "ore": 5, "gold": 1000}, "lotsRandomResource": 1},
        },
        # town-screen pictures as in LotS (the user's choice): the Abyss mod gave the LotS Magic Coral picture
        # (TBDNEXT2) to its Seaweeds of Harmony and the LotS Seashell Pile picture (TBDNHRD2) to its Artifact
        # Merchant; they go back to the LotS buildings. The Artifact Merchant gets the light rays of the removed
        # Guardian Light, the Seaweeds of Harmony keep only the seaweed painted in the background (they are
        # visited on entering the town, so they need no picture to click)
        "structures": {
            "special1": {"animation": "abyss/town-screen/buildings/TBDNEXT1",
                         "area": "abyss/town-screen/buildings-area/TZDPORTA",
                         "border": "abyss/town-screen/buildings-border/TODPORTA", "x": 0, "y": 0, "z": -4},
            "special2": {"animation": "abyss/town-screen/buildings/TBDNEXT2",
                         "area": "abyss/town-screen/buildings-area/TZDACAD",
                         "border": "abyss/town-screen/buildings-border/TODACAD", "x": 257, "y": 78, "z": -3},
            "special3": None,
            "special4": {"animation": "abyss/town-screen/buildings/TBDNHRD2",
                         "area": "abyss/town-screen/buildings-area/TZDNHRD2",
                         "border": "abyss/town-screen/buildings-border/TBDNHRD2", "x": 216, "y": 282, "z": 2},
        },
        # hall pictures moved the same way (taken from the Abyss hall pictures, assets/abyssHall)
        # hall background with 4 frames in every row (the mod's has 3 in rows 2, 3 and 5; we use 4 everywhere)
        "files": {"abyssHall/hallBackground.png": "Data/abyss/town-screen/hallBackground.png"},
        "hallPngs": {"anim": "abyss/abyss-town-hall", "dir": "abyssHall",
                     "frames": {17: "abyssHall17.png", 21: "abyssHall21.png", 22: "abyssHall22.png",
                                23: "abyssHall23.png"}},
        "hallSlots": {"modify@2": [["marketplace", "resourceSilo"],
                                   ["mageGuild1", "mageGuild2", "mageGuild3", "mageGuild4", "mageGuild5"],
                                   ["special1"], ["special4"]],
                      "modify@3": [["special2"], ["special3"], ["horde1", "horde1Upgr"], ["horde2", "horde2Upgr"]]},
        # tier 2 alternative upgrade of the Sand Crab (the user's wish, 19.12): the Enormous Crab of the New Monsters
        # Pack, stats close to the Abyssal Crab (approved); -20% damage from attacks. Its pincer grip needs a new build
        "new": {"lotsGiantCrab": ({
            "name": {"singular": "Giant Crab", "plural": "Giant Crabs"}, "faction": "abyss", "level": 2,
            "cost": {"gold": 175}, "attack": 5, "defense": 9, "hitPoints": 22, "speed": 5,
            "damage": {"min": 2, "max": 4}, "growth": 8, "fightValue": 300, "aiValue": 360, "doubleWide": True,
            "advMapAmount": {"min": 10, "max": 20},
            "abilities": {"shell": {"type": "GENERAL_DAMAGE_REDUCTION", "subtype": "damageTypeAll", "val": 20},
                          # pincer grip: the attacked unit is held (can't move) while the crab lives next to it
                          # (the user, 19.12): both the crab and its target stay in place until one of them dies
                          "pincers": {"type": "LOTS_PINCERS"}},
            "graphics": {"animation": "battle/EnormCrab.def", "map": "map/EnormCrabS.def",
                         "iconSmall": "iconsSmall/EnormCrab.png", "iconLarge": "iconsBig/EnormCrab.png",
                         "timeBetweenFidgets": 1, "animationTime": {"walk": 1.23, "attack": 1, "idle": 10}},
            "sound": {"attack": "ecrbattk.wav", "defend": "ecrbdfnd.wav", "killed": "ecrbkill.wav",
                      "move": "ecrbmove.wav", "wince": "ecrbwnce.wav"},
            "description": "Takes 20% less damage from attacks.",
        }, ("Olbrzymi Krab", "Olbrzymie Kraby"))},
        "creatures": {"modify@2": ["abyss-town:abyssSandCrab", "abyss-town:abyssAbyssalCrab", "lotsGiantCrab"]},
        "polish": {"special4": ("Stos Muszli", "Codziennie daje 1 losowy surowiec."),
                   "dwellingUp2Lvl2": ("Olbrzymia Skorupa", "Pozwala rekrutować: Olbrzymie Kraby.")},
        "polishRaw": {"building.abyss-town.abyss.special2.name": "Magiczny Koral",
                      "building.abyss-town.abyss.special2.description": "Raz dziennie pozwala stworzyć losowy artefakt."},
    },
}

# the user, 28.12: natures. Farriery tiers 2, 5, 6, 7 and 8 are mechanical; Forge tiers 2, 3 (alternative line),
# 4, 5, 6 and 7 are living, the alternative tier 3 (Biomutants, Cyborgs) and the upgraded tier 7 also mechanical
_mech = {"type": "MECHANICAL"}
for _cid in ("farriery-town:falv2", "farriery-town:falv2up", "new-monsters-pack.extra-creature-pack:expDalek",
             "new-monsters-pack.extra-creature-pack:expGroundDalek", "farriery-town:falv6", "farriery-town:falv6up",
             "farriery-town:falv7", "farriery-town:falv7up"):
    TOWN_LINEUPS["farriery"]["patch"].setdefault(_cid, {}).setdefault("abilities", {})["lotsMechanical"] = dict(_mech)
# the user, 1.01: the Forge Pyromaniacs are living too, both tier 7 mechanical; Farriery Robo Griffins mechanical
for _cid in ("farriery-town:expRoboGriffon", "farriery-town:expRoboGriffAssu"):
    TOWN_LINEUPS["farriery"]["patch"].setdefault(_cid, {}).setdefault("abilities", {})["lotsMechanical"] = dict(_mech)
for _cid in ("pyro", "pyromaniac", "thug", "mercenary", "bionicTrooper", "mdtCyborg", "brainSucker", "soulSucker", "stinger", "bruiser",
             "jumpSoldier", "jumpTrooper", "juggernaut", "dreadnought"):
    _ab = TOWN_LINEUPS["forge"]["patch"].setdefault("forge:" + _cid, {}).setdefault("abilities", {})
    _ab["nonLiving"] = None
    if _cid in ("bionicTrooper", "mdtCyborg", "juggernaut", "dreadnought"):
        _ab["lotsMechanical"] = dict(_mech)
        _ab["lotsLiving"] = {"type": "LIVING"}  # a mechanical unit that still counts as living
TOWN_LINEUP_NEW = {}
TOWN_LINEUP_PL = {}


def merge_sprite_json(path, images):
    """Writes the frame overrides of an animation, keeping those written before by other parts (full paths)."""
    old = []
    if os.path.exists(path):
        data = json.load(open(path))
        for im in data.get("images", []):
            im = dict(im)
            if "file" in im:
                im["file"] = data.get("basepath", "") + im["file"]
            old.append(im)
    frames = {im["frame"] for im in images}
    os.makedirs(os.path.dirname(path), exist_ok=True)
    json.dump({"basepath": "", "images": [im for im in old if im["frame"] not in frames] + images},
              open(path, "w"), indent="\t")


LINEUP_FACTIONS = {"highlands": "highlands", "tartarus": "tartarus", "factory": "factory"}  # lineups of towns outside GENERIC_TOWNS


def write_lineup_creatures(base, files, lines, sounds, twc, cps):
    """LotS creatures added to towns by TOWN_LINEUPS, with LotS stats and (optionally recoloured) graphics."""
    for sub, t in TOWN_LINEUPS.items():
        d = os.path.join(base, "mods", sub, "content")
        cdir = os.path.join(d, "sprites", SPR, "creatures")
        sdir = os.path.join(d, "sounds", SPR)
        os.makedirs(cdir, exist_ok=True)
        os.makedirs(sdir, exist_ok=True)
        faction = GENERIC_TOWNS[sub][1] if sub in GENERIC_TOWNS else LINEUP_FACTIONS[sub]
        for lid, key, names_pl, level, hue, abilities, names_en in t.get("lots", []):
            f = lines[lid + 35].split("\t")
            hp, spd, att, dfn, dmin, dmax = (int(x) for x in f[13:19])
            if hue is None:
                shutil.copyfile(files[f"cr{lid}.def"], os.path.join(cdir, f"{key}.def"))
                shutil.copyfile(files[f"avwcr{lid}.def"], os.path.join(cdir, f"{key}-map.def"))
                large = twc.image(twc.groups[0][lid + 2], transparent=False).convert("RGBA")
                small = key_cyan(cps.image(cps.groups[0][lid + 2], transparent=False))
            else:
                icy_palette_def(files[f"cr{lid}.def"], os.path.join(cdir, f"{key}.def"), hue)
                icy_palette_def(files[f"avwcr{lid}.def"], os.path.join(cdir, f"{key}-map.def"), hue)
                large = icy_image(twc.image(twc.groups[0][lid + 2], transparent=False).convert("RGBA"), hue)
                small = icy_image(key_cyan(cps.image(cps.groups[0][lid + 2], transparent=False)), hue)
            large.save(os.path.join(cdir, f"{key}-large.png"))
            small.save(os.path.join(cdir, f"{key}-small.png"))
            sound = {}
            for k, suf in {"attack": "ATTK", "defend": "DFND", "killed": "KILL", "move": "MOVE", "wince": "WNCE"}.items():
                if snd_extract(SND_PATH[0], sounds, f"s{lid}{suf}", os.path.join(sdir, f"{key}{suf}.wav")):
                    sound[k] = f"{SPR}/{key}{suf}"
            res = ["wood", "mercury", "ore", "sulfur", "crystal", "gems"]
            cost = {"gold": int(f[8])}
            cost.update({r: int(f[2 + i]) for i, r in enumerate(res) if int(f[2 + i])})
            cdef = {
                "name": {"singular": (names_en or f)[0], "plural": (names_en or f)[1]}, "faction": faction,
                "level": level, "cost": cost,
                "attack": att, "defense": dfn, "hitPoints": hp, "speed": spd, "damage": {"min": dmin, "max": dmax},
                "growth": int(f[11]) or 1, "hordeGrowth": int(f[12]), "fightValue": int(f[9]), "aiValue": int(f[10]),
                "advMapAmount": {"min": 1, "max": 4}, "doubleWide": "DOUBLE_WIDE" in f[-1],
                "abilities": abilities,
                "graphics": {"animation": f"{SPR}/creatures/{key}.def", "map": f"{SPR}/creatures/{key}-map.def",
                             "iconLarge": f"{SPR}/creatures/{key}-large", "iconSmall": f"{SPR}/creatures/{key}-small",
                             "timeBetweenFidgets": 1.0, "animationTime": {"walk": 1.0, "attack": 1.0, "idle": 10.0}},
                "sound": sound, "description": f[23],
            }
            if int(f[19]):
                cdef["shots"] = int(f[19])
                if f"shot{lid}.def" in files:
                    shutil.copyfile(files[f"shot{lid}.def"], os.path.join(cdir, f"{key}-shot.def"))
                    cdef["graphics"]["missile"] = {
                        "projectile": f"{SPR}/creatures/{key}-shot.def", "attackClimaxFrame": 7,
                        "frameAngles": [90, 72, 45, 27, 0, -27, -45, -72, -90],
                        "offset": {"upperX": 38, "upperY": -65, "middleX": 36, "middleY": -59, "lowerX": 21, "lowerY": -50}}
            TOWN_LINEUP_NEW.setdefault(sub, {})[f"lots{key}"] = cdef
            TOWN_LINEUP_PL.setdefault(sub, {})[f"lots{key}"] = names_pl
        for cid, lid in t.get("regraphics", {}).items():
            # own file names: "moonslayer" was the Grove 8th level's Moon Slayer sprite too (VCMI ignores case)
            key = "regfx-" + cid.split(":")[-1]
            shutil.copyfile(files[f"cr{lid}.def"], os.path.join(cdir, f"{key}.def"))
            g = {"animation": f"{SPR}/creatures/{key}.def"}
            if cid in t.get("regraphicsShift", {}):
                def_shift_x(os.path.join(cdir, f"{key}.def"), t["regraphicsShift"][cid])
            if t.get("regraphicsIcons"):  # the LotS map sprite too (the portraits stay the town mod's)
                shutil.copyfile(files[f"avwcr{lid}.def"], os.path.join(cdir, f"{key}-map.def"))
                g["map"] = f"{SPR}/creatures/{key}-map.def"
                # the LotS portraits too: the Grove ones show its moon elves, not these centaurs (the user, 19.12)
                twc.image(twc.groups[0][lid + 2], transparent=False).convert("RGBA").save(
                    os.path.join(cdir, f"{key}-large.png"))
                key_cyan(cps.image(cps.groups[0][lid + 2], transparent=False)).save(os.path.join(cdir, f"{key}-small.png"))
                g["iconLarge"] = f"{SPR}/creatures/{key}-large"
                g["iconSmall"] = f"{SPR}/creatures/{key}-small"
            if cid in t.get("regraphicsPortraits", {}):
                g["iconLarge"] = t["regraphicsPortraits"][cid][0]  # the small ones stay the LotS ones, without background
                print("regfx", cid, lines[lid + 35].split("\t")[:2], lines[lid + 35].split("\t")[-1].strip())
            if f"shot{lid}.def" in files:
                shutil.copyfile(files[f"shot{lid}.def"], os.path.join(cdir, f"{key}-shot.def"))
                g["missile"] = {"projectile": f"{SPR}/creatures/{key}-shot.def", "attackClimaxFrame": 7,
                                "frameAngles": [90, 72, 45, 27, 0, -27, -45, -72, -90],
                                "offset": {"upperX": 38, "upperY": -65, "middleX": 36, "middleY": -59,
                                           "lowerX": 21, "lowerY": -50}}
                if cid in t.get("regraphicsShift", {}):  # the arrow leaves the moved bow
                    for k in ("upperX", "middleX", "lowerX"):
                        g["missile"]["offset"][k] += t["regraphicsShift"][cid]
            TOWN_LINEUP_PL.setdefault(sub, {})
            TOWN_LINEUPS[sub]["patch"].setdefault(cid, {})["graphics"] = g
        for src, dst in t.get("townDefs", {}).items():
            tdir = os.path.join(d, "sprites", SPR, "town")
            os.makedirs(tdir, exist_ok=True)
            shutil.copyfile(files[src.lower()], os.path.join(tdir, dst))
        # ready-made files (tools/assets/<dir>/...) copied into the sub-mod's content folder
        for src, dst in t.get("files", {}).items():
            out = os.path.join(d, dst)
            os.makedirs(os.path.dirname(out), exist_ok=True)
            shutil.copyfile(os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets", src), out)
        # ready-made pictures (tools/assets) as one-frame town-screen animations
        for png, name in t.get("townImages", {}).items():
            tdir = os.path.join(d, "sprites", SPR, "town")
            os.makedirs(tdir, exist_ok=True)
            shutil.copyfile(os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets", png),
                            os.path.join(tdir, os.path.basename(png)))
            json.dump({"basepath": f"{SPR}/town/", "images": [{"frame": 0, "file": os.path.basename(png)}]},
                      open(os.path.join(tdir, name + ".json"), "w"), indent="\t")
        hp = t.get("hallPngs")
        if hp:
            hdir = os.path.join(d, "sprites", SPR, "halls")
            os.makedirs(hdir, exist_ok=True)
            for frame, png in hp["frames"].items():
                shutil.copyfile(os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets", hp["dir"], png),
                                os.path.join(hdir, png))
            merge_sprite_json(os.path.join(d, "sprites", hp["anim"] + ".json"),
                              [{"frame": f, "file": f"{SPR}/halls/{png}"} for f, png in hp["frames"].items()])
        hi = t.get("hallIcons")
        if hi:
            hdef = Def(files[hi["def"].lower()] if hi["def"].lower() in files else files[hi["def"]])
            hdir = os.path.join(d, "sprites", SPR, "halls")
            os.makedirs(hdir, exist_ok=True)
            images = []
            for frame, src in hi["frames"].items():
                name = f"{sub}Hall{frame}.png"
                hdef.image(hdef.groups[0][src]).convert("RGBA").save(os.path.join(hdir, name))
                images.append({"frame": frame, "file": f"{SPR}/halls/{name}"})
            merge_sprite_json(os.path.join(d, "sprites", hi["anim"] + ".json"), images)


def apply_town_lineup(sub, scope, faction, crpatch, town, texts_pl):
    """Adds the TOWN_LINEUPS changes of the town to the sub-mod's creature and town patches."""
    t = TOWN_LINEUPS.get(sub)
    if not t:
        return
    crpatch.update(TOWN_LINEUP_NEW.get(sub, {}))
    for cid, (cdef, (s_pl, p_pl)) in t.get("new", {}).items():
        crpatch[cid] = dict(cdef)
        texts_pl[f"creatures.{scope}.{sub}.{cid}.name.singular"] = s_pl
        texts_pl[f"creatures.{scope}.{sub}.{cid}.name.plural"] = p_pl
    texts_pl.update(t.get("polishRaw", {}))
    for cid, patch in t.get("patch", {}).items():
        crpatch.setdefault(cid, {}).update(patch)
    for cid in t.get("cureResurrect", []):
        crpatch.setdefault(cid, {}).setdefault("abilities", {})["lotsFairyGift"] = {"type": "LOTS_CURE_RESURRECT"}
    for cid, (s_pl, p_pl) in TOWN_LINEUP_PL.get(sub, {}).items():
        texts_pl[f"creatures.{scope}.{sub}.{cid}.name.singular"] = s_pl
        texts_pl[f"creatures.{scope}.{sub}.{cid}.name.plural"] = p_pl
    if "creatures" in t:
        town["creatures"].update(t["creatures"])
        # the user's list, items 14-15: an upgraded creature can be upgraded into the other upgrades of the same
        # base (never back into the base); found from the bases' upgrade lists set here
        for level in t["creatures"].values():
            for base in level:
                ups = [u for u in crpatch.get(base, {}).get("upgrades", []) if u in level]
                if len(ups) < 2:
                    continue
                for u in ups:
                    others = [o for o in ups if o != u]
                    entry = crpatch.setdefault(u, {})
                    entry["upgrades"] = list(dict.fromkeys(entry.get("upgrades", []) + others))
    town["buildings"].update(t.get("buildings", {}))
    if "structures" in t:
        town.setdefault("structures", {}).update(t["structures"])
    if "hallSlots" in t:
        if isinstance(t["hallSlots"], dict) and isinstance(town.get("hallSlots"), dict):
            town["hallSlots"].update(t["hallSlots"])
        else:
            town["hallSlots"] = t["hallSlots"]
    if "hallRowFrames" in t:
        town["lotsHallRowFrames"] = t["hallRowFrames"]
    for b, (name_pl, desc_pl) in t.get("polish", {}).items():
        texts_pl[f"building.{scope}.{sub}.{faction}.{b}.name"] = name_pl
        texts_pl[f"building.{scope}.{sub}.{faction}.{b}.description"] = desc_pl


def write_generic_towns(base, creatures, scope):
    for sub, (town_mod, faction, cid, key, extra) in GENERIC_TOWNS.items():
        d = os.path.join(base, "mods", sub)
        cfg = os.path.join(d, "content", "config", "lots", "level8" + sub)
        os.makedirs(cfg, exist_ok=True)
        if key:
            cid = f"{scope}:lots8{key}"
            en_pl = creatures["lots8" + key]["name"]["plural"]
            name_en, name_pl = f"{en_pl} Dwelling", "Siedlisko: " + NAMES_PL[key][1]
            desc_en, desc_pl = f"Allows you to recruit {en_pl}.", "Pozwala rekrutować: " + NAMES_PL[key][1] + "."
            crpatch = {cid: {"faction": faction}}
        elif sub in NEW_CREATURES:
            asset_dir, cid, (s_pl, p_pl), cdef = NEW_CREATURES[sub]
            name_en, desc_en = f"{cdef['name']['plural']} Dwelling", f"Allows you to recruit {cdef['name']['plural']}."
            name_pl, desc_pl = "Siedlisko: " + p_pl, "Pozwala rekrutować: " + p_pl + "."
            crpatch = {cid: cdef}
            copy_new_creature_assets(asset_dir, os.path.join(d, "content"))
        else:
            name_en, name_pl = GENERIC_NAMES[sub]
            desc_en, desc_pl = "8th-level dwelling.", "Siedlisko 8. poziomu."
            crpatch = {cid: {"level": 8, "faction": faction}}  # the town's creature from now on
            if sub in OTHER_CREATURE_ABILITIES:
                crpatch[cid]["abilities"] = OTHER_CREATURE_ABILITIES[sub]
            crpatch[cid].update(OTHER_CREATURE_STATS.get(sub, {}))
        if sub in NEW_CREATURES_EXTRA:
            xid, _, xdef = NEW_CREATURES_EXTRA[sub]
            crpatch[xid] = xdef
        town_scope = town_mod
        towns = {f"{town_scope}:{faction}": {"town": {
            "creatures": {"append": [cid]},
            "buildings": {"dwellingLvl8": {
                "name": name_en, "description": desc_en, "cost": DWELLING8_COST,
                "lotsRequiresAllDwellings": True,
            }},
        }}}
        # the building is added by this sub-mod, so its texts use the sub-mod's scope
        texts_pl = {f"building.{scope}.{sub}.{faction}.dwellingLvl8.name": name_pl,
                    f"building.{scope}.{sub}.{faction}.dwellingLvl8.description": desc_pl}
        apply_town_lineup(sub, scope, faction, crpatch, towns[f"{town_scope}:{faction}"]["town"], texts_pl)
        json.dump(towns, open(os.path.join(cfg, "towns.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        json.dump(crpatch, open(os.path.join(cfg, "creatures.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        if sub in NEW_CREATURES_EXTRA:
            xid, (s_pl, p_pl), _ = NEW_CREATURES_EXTRA[sub]
            texts_pl[f"creatures.{scope}.{sub}.{xid}.name.singular"] = s_pl
            texts_pl[f"creatures.{scope}.{sub}.{xid}.name.plural"] = p_pl
        if sub in NEW_CREATURES:
            _, ncid, (s_pl, p_pl), _ = NEW_CREATURES[sub]
            texts_pl[f"creatures.{scope}.{sub}.{ncid}.name.singular"] = s_pl
            texts_pl[f"creatures.{scope}.{sub}.{ncid}.name.plural"] = p_pl
        json.dump(texts_pl,
                  open(os.path.join(cfg, "polish.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        json.dump({
            "name": f"8th-level dwelling: {faction}",
            "description": f"8th-level dwelling for the town {faction} (needs the LotS fork of VCMI).",
            "polish": {"name": f"Siedlisko 8. poziomu: {faction}",
                       "description": f"Siedlisko 8. poziomu dla miasta {faction} (wymaga wersji VCMI z LotS).",
                       "translations": [f"config/lots/level8{sub}/polish.json"]},
            "version": VERSION, "author": "Port of Legacy of the Silence (kongsuni)", "modType": "Creatures",
            "depends": [town_mod] + extra,
            # load after the mods that rebuild towns (they replace the creature list, losing our 8th level)
            "softDepends": LATE_PATCHERS,
            "factions": [f"config/lots/level8{sub}/towns.json"],
            "creatures": [f"config/lots/level8{sub}/creatures.json"],
            **({"heroes": [f"config/lots/level8{sub}/heroes.json"]} if TOWN_LINEUPS.get(sub, {}).get("heroes") else {}),
        }, open(os.path.join(d, "mod.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
        if TOWN_LINEUPS.get(sub, {}).get("heroes"):
            json.dump(TOWN_LINEUPS[sub]["heroes"], open(os.path.join(cfg, "heroes.json"), "w", encoding="utf-8"),
                      ensure_ascii=False, indent="\t")


def toa_town(toa, town):
    """Town config of Tears of Ashan 2, or None if it has none (or VCMI can't parse it)."""
    try:
        d = load_vcmi_text(toa.read(f"config/town-screen/{town}.json").decode("utf-8"))
        return d[f"core:{town}"]["town"]
    except Exception:  # noqa: BLE001 - VCMI skips such a file too
        return None


def town_patches(vcmi_dir, hd_zip, toa_zip, spr_root, pl, scope, creatures, sub_content):
    import io
    import zipfile
    hd = zipfile.ZipFile(hd_zip)
    hd_names = {n.lower(): n for n in hd.namelist()}
    toa = zipfile.ZipFile(toa_zip)
    out = {}
    for town, (key, lots_idx) in CORE_TOWNS.items():
        core = load_vcmi_json(os.path.join(vcmi_dir, "config", "factions", f"{town}.json"))[town]["town"]
        tt = toa_town(toa, town)
        rows = [list(r) for r in (tt or core)["hallSlots"]]
        grail = dict(core["structures"]["grail"])
        grail.pop("campaignBonus", None)
        grail["z"] = grail.get("z", 0) + 1  # above the grail, so a click opens the dwelling

        # requires the castle and every other dwelling (either alternative where Tears of Ashan adds one)
        req = ["allOf", ["castle"]]
        for lvl in range(1, 8):
            if lvl in TOA_ALT_LEVELS[town]:
                req.append(["anyOf", [f"dwellingLvl{lvl}"], [f"dwellingLvl{lvl}B"]])
            else:
                req.append([f"dwellingLvl{lvl}"])

        place, band = HALL_PLACE[town]
        changed = {}
        if place == "horde2":
            for r, row in enumerate(rows):
                for i, slot in enumerate(row):
                    if slot[0] == "horde2":
                        row[i] = ["dwellingLvl8"]
                        changed[r] = row
                    elif slot[0] == "dwellingLvl3":
                        row[i] = slot + ["horde2", "horde2Upgr"]
                        changed[r] = row
        else:
            rows[place - 1].append(["dwellingLvl8"])
            changed[place - 1] = rows[place - 1]

        patch = {
            "creatures": {"append": ["lots8" + key]},
            "hallSlots": {f"modify@{r + 1}": row for r, row in changed.items()},  # VCMI indexes are 1-based
            "structures": {"dwellingLvl8": grail},
            "buildings": {"dwellingLvl8": {
                "name": BUILDING_EN[lots_idx],
                "description": f"Allows you to recruit {creatures['lots8' + key]['name']['plural']}.",
                "cost": DWELLING8_COST,
                "requires": req,
            }},
        }
        if town == "inferno":
            # the user's request: Cages are built in the Kennels slot, after the Cerberi
            patch["buildings"]["horde2"] = {"requires": ["dwellingUpLvl3"]}
        if band and ((tt and tt.get("hallBackground")) or town in HALL_BASE_BG):
            def bg(t):
                path = load_vcmi_text(toa.read(f"config/town-screen/{t}.json").decode("utf-8"))[f"core:{t}"]["town"]["hallBackground"]
                stem = os.path.splitext(path)[0].lower()
                n = next(n for n in toa.namelist() if n.lower().startswith("data/" + stem + "."))
                return Image.open(io.BytesIO(toa.read(n))).convert("RGB")
            img = bg(HALL_BASE_BG.get(town, town))
            src_town, src_row = band
            y0 = HALL_ROW_Y(src_row)
            # without the right margin, where some towns draw the arrow joining an alternative dwelling
            img.paste(bg(src_town).crop((0, y0, 769, y0 + 104)), (0, HALL_ROW_Y(place)))
            dst = os.path.join(sub_content, "data", SPR, "halls", f"{town}HallBg.png")
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            img.save(dst)
            patch["hallBackground"] = f"{SPR}/halls/{town}HallBg.png"
        out[f"core:{town}"] = {"town": patch}
        pl[f"building.{scope}.ashan.{town}.dwellingLvl8.name"] = BUILDING_PL[lots_idx]
        pl[f"building.{scope}.ashan.{town}.dwellingLvl8.description"] = "Pozwala rekrutować: " + NAMES_PL[key][1] + "."

        # hall icon: the grail picture with the creature's portrait, added as frame 150 (dwellingLvl8)
        # to the town's hall icons through an animation JSON (VCMI merges JSONs of all mods)
        name = hd_names.get(f"sprites/{HALL_ICONS[town][0].lower()}/0_26.png")
        icon = Image.open(io.BytesIO(hd.read(name))).convert("RGBA") if name else Image.new("RGBA", (150, 70), (0, 0, 0, 255))
        face = Image.open(os.path.join(spr_root, "creatures", f"{key}-small.png")).convert("RGBA")
        frame = Image.new("RGBA", (36, 36), (200, 170, 60, 255))
        frame.paste(face, (2, 2), face)
        icon.paste(frame, (150 - 38, 2))
        os.makedirs(os.path.join(spr_root, "halls"), exist_ok=True)
        icon.save(os.path.join(spr_root, "halls", f"{town}.png"))
        for anim in HALL_ICONS[town]:
            dst = os.path.join(sub_content, "sprites", anim + ".json")
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            json.dump({"basepath": f"{SPR}/halls/", "images": [{"frame": 150, "file": f"{town}.png"}]},
                      open(dst, "w"), indent="\t")
    return out


# every 8th-level creature: 12000 gold + 4 of one rare resource that the Resource Silo of its town does not give
# (the user's wish); the LotS resource is kept where it differs from the silo's
LEVEL8_GOLD = 12000
LEVEL8_RESOURCE = {
    "lots8Majesty": "crystal", "lots8QueenOfForest": "gems", "lots8EscatonsCrystal": "sulfur",
    "lots8LordOfHell": "sulfur", "lots8DeathLord": "sulfur", "lots8ElderDragon": "mercury",
    "lots8MegaDragon": "mercury", "lots8Crypted": "gems", "lots8Oracle": "crystal", "lots8Judge": "gems",
    "lots8DruidLord": "sulfur", "lots8SwordSaint": "crystal", "lots8MoonSlayer": "mercury",
    "lots8SpectralDragon": "sulfur", "lots8ChaosBlader": "gems", "lots8NagaTank": "mercury", "lots8Sasquatch": "gems",
    "lots8Colossus": "crystal", "lots8Gynosphinx": "sulfur", "lots8EvilSorceress": "mercury", "lots8Thetis": "gems",
    "lots8DarkLord": "crystal", "lots8IceDragon": "crystal", "lots8MasterHunter": "sulfur",
    "lots8InfernalWitch": "sulfur",  # Cetatea silo: gems (LotS: gems)
    "lotsDragonMech": "mercury",
    "tartarus-town:tartarcd": "sulfur",  # Tartarus silo: crystal
    "abyss-town:abKrakken": "mercury",  # Abyss silo: gems
    "new-monsters-pack.axolotl-creatures-pack:centamonthHunter": "crystal",
    "cradle-town:cradle_lvl8": "gems",  # Cradle silo: crystal
    "new-monsters-pack.extra-creature-pack:expTRex": "sulfur",  # Factory silo: crystal
    "new-monsters-pack.flugel:flugel": "crystal",  # Fairy silo: gems
    "farriery-town:falv7up": "sulfur",  # Farriery silo: mercury
    "kremlin-town2:rusVolot": "crystal",  # Kremlin silo: gems
    "new-monsters-pack.axolotl-creatures-pack:shadowLord": "mercury",  # Nevermore silo: crystal
}
RARE = ["mercury", "sulfur", "crystal", "gems"]


def unify_level8_costs(base):
    """Sets the cost of every 8th-level creature written or patched by this mod (see LEVEL8_RESOURCE)."""
    for root, _, files in os.walk(base):
        for name in files:
            path = os.path.join(root, name)
            if not name.endswith(".json") or os.sep + "config" + os.sep not in path:
                continue
            try:
                data = json.load(open(path, encoding="utf-8"))
            except ValueError:
                continue
            changed = False
            for cid, cdef in (data.items() if isinstance(data, dict) else []):
                if not isinstance(cdef, dict) or cdef.get("level") != 8:
                    continue
                res = LEVEL8_RESOURCE[cid]  # a new 8th-level creature must be added to the table
                # all resources listed, so that the patched creature keeps none of its old cost
                cdef["cost"] = {"wood": 0, "ore": 0, **{r: 4 if r == res else 0 for r in RARE}, "gold": LEVEL8_GOLD}
                changed = True
            if changed:
                json.dump(data, open(path, "w", encoding="utf-8"), ensure_ascii=False, indent="\t")


def main():
    pac, snd, traits, cfgdir, root, vcmi_dir, hd_zip, toa_zip = sys.argv[1:9]
    tmp = tempfile.mkdtemp()
    ids = sorted(set(CREATURES) | {e[0] for t in TOWN_LINEUPS.values() for e in t.get("lots", [])}
                 | {lid for t in TOWN_LINEUPS.values() for lid in t.get("regraphics", {}).values()})
    pattern = (r"^(" + "|".join([f"(avw)?cr{i}" for i in ids] + [f"shot{i}" for i in ids]) +
               r")\.def$|^(twcrport|cprsmall|hallruin|hallabys|halltart|halltpfg|hallfair|rui21|cr279|cr540|cr541|avwcr540|avwcr541|" + "|".join(EFFECT_DEFS + sorted(set(ABILITY_ANIMS.values()))) + r")\.def$")
    lod.extract(pac, tmp, pattern)
    files = {f.lower(): os.path.join(tmp, f) for f in os.listdir(tmp)}
    lines = open(traits, "rb").read().decode("latin-1").split("\n")
    sounds = snd_entries(snd)
    SND_PATH[0] = snd

    base = os.path.join(root, "mods", "level8")
    if os.path.isdir(base):
        shutil.rmtree(base)
    spr = os.path.join(base, "content", "sprites", SPR)
    sdir = os.path.join(base, "content", "sounds", SPR)
    os.makedirs(spr)
    twc = Def(files["twcrport.def"])
    cps = Def(files["cprsmall.def"])
    creatures, pl = {}, {}
    scope = "legacy-of-the-silence.level8"

    for lid in sorted(CREATURES):
        key, town, change, engine = CREATURES[lid]
        f = lines[lid + 35].split("\t")
        s_en, p_en = NAMES_EN.get(key, (f[0], f[1]))
        cost = dict(zip(["wood", "mercury", "ore", "sulfur", "crystal", "gems", "gold"], [int(x) for x in f[2:9]]))
        cost = {k: v for k, v in cost.items() if v}
        fv, ai, growth = int(f[9]), int(f[10]), int(f[11])
        hp, spd, att, dfn, dmin, dmax, shots = (int(x) for x in f[13:20])
        amin, amax = int(f[21]), int(f[22])
        hp, spd, att = change.get("hp", hp), change.get("spd", spd), change.get("att", att)
        dmin, dmax = change.get("dmin", dmin), change.get("dmax", dmax)
        cfg = read_cfg(os.path.join(cfgdir, f"{lid}.cfg"))
        flags = int(cfg.get("Flags", "0")) & 0xFFFFFFFF

        ab = {}
        if flags & F_FLY or key in TELEPORTERS:
            ab["fly"] = {"type": "FLYING"}
        if flags & F_SHOOT:
            ab["shooter"] = {"type": "SHOOTER"}
        if flags & F_BREATH:
            ab["breath"] = {"type": "TWO_HEX_ATTACK_BREATH"}
        if flags & F_MIND:
            ab["mind"] = {"type": "MIND_IMMUNITY"}
        if flags & F_NOMELEE:
            ab["noMelee"] = {"type": "NO_MELEE_PENALTY"}
        if flags & F_DOUBLEATK:
            ab["twice"] = {"type": "ADDITIONAL_ATTACK", "val": 1}
        if flags & F_NORET:
            ab["noRetaliation"] = {"type": "BLOCKS_RETALIATION"}
        if flags & F_NOMORALE:
            ab["noMorale"] = {"type": "NO_MORALE"}
        if flags & F_UNDEAD:
            ab["undead"] = {"type": "UNDEAD"}
        elif not flags & F_ALIVE:
            ab["nonLiving"] = {"type": "NON_LIVING"}
        if flags & F_ADJ:
            ab["allAdjacent"] = {"type": "ATTACKS_ALL_ADJACENT"}
        if flags & F_DRAGON:
            ab["dragon"] = {"type": "DRAGON_NATURE"}
        if cfg.get("Retaliations") == "100":
            ab["retaliation"] = {"type": "UNLIMITED_RETALIATIONS"}
        if cfg.get("PreventiveStrike") == "1":
            ab["firstStrike"] = {"type": "FIRST_STRIKE"}
        ab.update(EXTRA_ABIL.get(key, {}))
        ab = {k: v for k, v in ab.items() if v is not None}  # None: an ability taken away
        level = LEVELS.get(lid, 8)
        if key == "QueenOfForest":
            ab.pop("twice", None)

        # graphics
        cdir = os.path.join(spr, "creatures")
        os.makedirs(cdir, exist_ok=True)
        anim_src, map_src = files[f"cr{lid}.def"], files[f"avwcr{lid}.def"]
        big = twc.image(twc.groups[0][lid + 2], transparent=False)
        small = key_cyan(cps.image(cps.groups[0][lid + 2], transparent=False))
        if key == "IceDragon":
            icy_palette_def(anim_src, os.path.join(cdir, f"{key}.def"))
            icy_palette_def(map_src, os.path.join(cdir, f"{key}-map.def"))
            big, small = icy_image(big), icy_image(small)
        else:
            shutil.copyfile(anim_src, os.path.join(cdir, f"{key}.def"))
            shutil.copyfile(map_src, os.path.join(cdir, f"{key}-map.def"))
        big.convert("RGBA").save(os.path.join(cdir, f"{key}-large.png"))
        small.save(os.path.join(cdir, f"{key}-small.png"))
        # own icons over the LotS ones (assets/creatureIcons): Philosopher's Stone on the Courtyard background (the user, 20.12)
        own_icons = os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets", "creatureIcons")
        for kind in ("large", "small"):
            own = os.path.join(own_icons, f"{key}-{kind}.png")
            if os.path.isfile(own):
                shutil.copyfile(own, os.path.join(cdir, f"{key}-{kind}.png"))

        snd_keys = {"attack": "ATTK", "defend": "DFND", "killed": "KILL", "move": "MOVE", "wince": "WNCE", "shoot": "SHOT"}
        sound = {}
        for k, suf in snd_keys.items():
            if k == "shoot" and not shots:
                continue
            if snd_extract(snd, sounds, f"s{lid}{suf}", os.path.join(sdir, f"{key}{suf}.wav")):
                sound[k] = f"{SPR}/{key}{suf}"

        desc_en = f"LotS level {level} ({town})."
        desc_pl = f"{level}. poziom z LotS ({town})."
        if engine:
            desc_en += " Not working yet: " + engine[0]
            desc_pl += " Jeszcze nie działa: " + engine[1]

        c = {
            "name": {"singular": s_en, "plural": p_en},
            # creatures of the core towns that already have their dwelling belong to that town (town background
            # in the recruit window, town creature lists); the others stay neutral until their town gets one
            "faction": next((t for t, (k, _) in CORE_TOWNS.items() if k == key), "neutral"), "level": level, "cost": cost,
            "attack": att, "defense": dfn, "hitPoints": hp, "speed": spd,
            "damage": {"min": dmin, "max": dmax}, "growth": max(1, growth), "fightValue": fv, "aiValue": ai,
            "advMapAmount": {"min": max(1, amin), "max": max(1, amax)},
            "doubleWide": bool(flags & F_DOUBLE),
            "abilities": ab,
            "graphics": {"animation": f"{SPR}/creatures/{key}.def", "map": f"{SPR}/creatures/{key}-map.def",
                         "iconLarge": f"{SPR}/creatures/{key}-large", "iconSmall": f"{SPR}/creatures/{key}-small",
                         # required: without it the walk time is 0 and a flying move never ends (the battle hangs)
                         "timeBetweenFidgets": 1.0, "animationTime": {"walk": 1.0, "attack": 1.0, "idle": 10.0}},
            "sound": sound,
            "description": desc_en,
        }
        if shots:
            c["shots"] = shots
            shot = files.get(f"shot{lid}.def")
            if shot:
                shutil.copyfile(shot, os.path.join(cdir, f"{key}-shot.def"))
                c["graphics"]["missile"] = {
                    "projectile": f"{SPR}/creatures/{key}-shot.def", "attackClimaxFrame": 7,
                    "frameAngles": [90, 72, 45, 27, 0, -27, -45, -72, -90],
                    "offset": {"upperX": 38, "upperY": -65, "middleX": 36, "middleY": -59, "lowerX": 21, "lowerY": -50},
                }
        if cfg.get("DoNotGenerate") == "1":
            c["excludeFromRandomization"] = True  # LotS DoNotGenerate
        cidk = creature_id(lid)
        if lid in UPGRADES:
            c["upgrades"] = [creature_id(UPGRADES[lid])]
        creatures[cidk] = c
        s_pl, p_pl = NAMES_PL[key]
        pl[f"creatures.{scope}.{cidk}.name.singular"] = s_pl
        pl[f"creatures.{scope}.{cidk}.name.plural"] = p_pl
        pl[f"creatures.{scope}.{cidk}.description"] = desc_pl
        for bid, text in BONUS_PL.get(key, {}).items():
            pl[f"creatures.{scope}.{cidk}.bonus.{bid}"] = text
        print(f"{lid} {key}: {hp} hp {att}/{dfn} {dmin}-{dmax} spd {spd}, {len(ab)} abilities, {len(sound)} sounds")

    cfg_out = os.path.join(base, "content", "config", "lots", "level8")
    os.makedirs(cfg_out, exist_ok=True)
    write_spirit_sword(files, lines, sounds, twc, cps, spr, sdir, creatures, pl, scope)
    write_lots_alt_creatures(base, files, lines, sounds, twc, cps)
    write_lineup_creatures(base, files, lines, sounds, twc, cps)
    edir = os.path.join(spr, "effects")
    os.makedirs(edir, exist_ok=True)
    for name in EFFECT_DEFS:
        shutil.copyfile(files[name + ".def"], os.path.join(edir, name + ".def"))
    adir = os.path.join(base, "content", "sprites", "lotsAbilities")
    os.makedirs(adir, exist_ok=True)
    for bonus, name in ABILITY_ANIMS.items():
        shutil.copyfile(files[name + ".def"], os.path.join(adir, bonus + ".def"))
    # own animations over the LotS ones (assets/abilityAnims): the row bombard = the Forge injury burst (the user)
    own_anims = os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets", "abilityAnims")
    if os.path.isdir(own_anims):
        for f in os.listdir(own_anims):
            shutil.copyfile(os.path.join(own_anims, f), os.path.join(adir, f))
    for cid, patch in CORE_PATCH.items():
        creatures.setdefault(cid, {}).update(patch)
    json.dump(creatures, open(os.path.join(cfg_out, "creatures.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    write_spell_icons(hd_zip, base, dict(SPELLS, lotsBeelzebubPull={}))
    json.dump(SPELLS, open(os.path.join(cfg_out, "spells.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    for sid, (name_pl, desc_pl) in SPELLS_PL.items():
        pl[f"spell.{scope}.{sid}.name"] = name_pl
        for lvl in ("none", "basic", "advanced", "expert"):
            pl[f"spell.{scope}.{sid}.description.{lvl}"] = desc_pl
    # the town patches use the alternative dwellings of Tears of Ashan 2, so they live in a sub-mod that
    # depends on it (VCMI lets a mod use another mod's identifiers only through a hard dependency)
    sub = os.path.join(base, "mods", "ashan")
    sub_cfg = os.path.join(sub, "content", "config", "lots", "level8ashan")
    os.makedirs(sub_cfg, exist_ok=True)
    towns = town_patches(vcmi_dir, hd_zip, toa_zip, spr, pl, scope, creatures, os.path.join(sub, "content"))
    json.dump(towns, open(os.path.join(sub_cfg, "towns.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    json.dump({
        "name": "8th-level dwellings (Tears of Ashan 2 towns)",
        "description": "8th-level dwellings for Castle, Rampart, Inferno, Necropolis, Dungeon and Conflux "
                       "as rebuilt by Tears of Ashan 2.",
        "polish": {"name": "Siedliska 8. poziomu (miasta Tears of Ashan 2)",
                   "description": "Siedliska 8. poziomu dla Zamku, Bastionu, Inferna, Nekropolii, Lochu i Wrót "
                                  "Żywiołów w wersji Tears of Ashan 2."},
        "version": VERSION, "author": "Port of Legacy of the Silence (kongsuni)", "modType": "Creatures",
        "depends": ["tears-of-ashan2"],
        "softDepends": ["hota", "hirki-plus-patch"],
        "factions": ["config/lots/level8ashan/towns.json"],
    }, open(os.path.join(sub, "mod.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    json.dump(pl, open(os.path.join(cfg_out, "polish.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    write_generic_towns(base, creatures, scope)
    write_tartarus(base, scope)
    write_alt8_towns(base, scope, spr)
    write_moved_towns(base, scope, spr, toa_zip)
    mod = {
        "name": "8th-level creatures",
        "description": "The 8th-level town creatures of Legacy of the Silence, and 8th-level dwellings for the towns "
                       "that already have them (built in the grail slot of the town screen).",
        "polish": {"name": "Jednostki 8. poziomu",
                   "description": "Jednostki 8. poziomu miast z Legacy of the Silence oraz siedliska 8. poziomu "
                                  "w miastach, które już je mają (w miejscu Grala na ekranie miasta).",
                   "translations": ["config/lots/level8/polish.json"]},
        "version": VERSION, "author": "Port of Legacy of the Silence (kongsuni)", "modType": "Creatures",
        "creatures": ["config/lots/level8/creatures.json"],
        "spells": ["config/lots/level8/spells.json"],
    }
    json.dump(mod, open(os.path.join(base, "mod.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
    unify_level8_costs(base)
    print("written", base)


if __name__ == "__main__":
    main()
