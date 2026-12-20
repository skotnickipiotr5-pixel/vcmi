"""LotS spells for VCMI: Martyr (level 3) and Awakening (level 5).
Usage: python3 -I build_spells_mod.py <dir with spells.def SpellScr.def SpellInt.def SpellBon.def from Advanced Class Mod.pac> <out dir>
Icons: in Advanced Classes Mod Martyr replaced Misfortune (frame 52) and Awakening the Titan's Lightning Bolt (frame 57)."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from h3def import Def

src, out = sys.argv[1], sys.argv[2]
content = os.path.join(out, "content")
spr = os.path.join(content, "sprites", "lots", "spells")
os.makedirs(spr, exist_ok=True)

# frame of each icon kind; SpellInt is shifted by one
FRAMES = {"lotsMartyr": 52, "lotsAwakening": 57}
KINDS = {"iconBook": ("spells", 0), "iconScroll": ("SpellScr", 0), "iconEffect": ("SpellInt", 1), "iconImmune": ("SpellBon", 0)}
defs = {k: Def(os.path.join(src, f + ".def")) for k, (f, _) in KINDS.items()}
for name, frame in FRAMES.items():
    for kind, (_f, shift) in KINDS.items():
        d = defs[kind]
        d.image(d.groups[0][frame + shift]).save(os.path.join(spr, f"{name}-{kind}.png"))


def gfx(name):
    g = {k: f"lots/spells/{name}-{k}" for k in KINDS}
    g["iconScenarioBonus"] = g["iconImmune"]
    return g


NOT_WAR = {"noneOf": {"bonus.SIEGE_WEAPON": "absolute"}}
spells = {
    "lotsMartyr": {
        "type": "combat", "name": "Martyr", "targetType": "CREATURE", "level": 3, "power": 0,
        "school": {"air": True, "earth": False, "fire": False, "water": False},
        "defaultGainChance": 0, "gainChance": {}, "graphics": gfx("lotsMartyr"),
        "animation": {"affect": ["C01SPA0"]}, "sounds": {"cast": "PROTECTA"},
        "flags": {"positive": True}, "targetCondition": NOT_WAR,
        "levels": {
            "base": {"range": "0", "cost": 14, "power": 5, "targetModifier": {"smart": True},
                     "description": "{Martyr}\n\nThe chosen allied unit takes the damage its allies would take. Every round it heals and revives 5 x the hero's Power.",
                     "battleEffects": {"martyr": {"type": "core:timed", "cumulative": False,
                                                  "bonus": {"martyr": {"type": "LOTS_MARTYR", "val": 5, "duration": "N_TURNS"}}}}},
            "none": {}, "basic": {},
            "advanced": {"cost": 12, "description": "{Martyr}\n\nThe chosen allied unit takes the damage its allies would take. Every round it heals and revives 10 x the hero's Power.",
                         "battleEffects": {"martyr": {"bonus": {"martyr": {"val": 10}}}}},
            "expert": {"cost": 10, "description": "{Martyr}\n\nThe chosen allied unit takes the damage its allies would take. Every round it heals and revives 10 x the hero's Power.",
                       "battleEffects": {"martyr": {"bonus": {"martyr": {"val": 10}}}}},
        },
    },
    "lotsAwakening": {
        "type": "combat", "name": "Awakening", "targetType": "CREATURE", "level": 5, "power": 0,
        "school": {"air": True, "earth": False, "fire": False, "water": False},
        "defaultGainChance": 0, "gainChance": {}, "graphics": gfx("lotsAwakening"),
        "animation": {"affect": ["C15SPA0"]}, "sounds": {"cast": "TAILWIND"},
        "flags": {"positive": True}, "targetCondition": NOT_WAR,
        "levels": {
            "base": {"range": "0", "cost": 30, "power": 1, "targetModifier": {"smart": True},
                     "description": "{Awakening}\n\nAn allied unit that has already acted this round may act once more.",
                     "battleEffects": {"awaken": {"type": "core:timed", "cumulative": False,
                                                  "bonus": {"awaken": {"type": "LOTS_AWAKENED", "val": 1, "duration": "N_TURNS"}}}}},
            "none": {}, "basic": {},
            "advanced": {"cost": 27}, "expert": {"cost": 24},
        },
    },
}
# both appear in the Mage Guilds like other spells of their level
for sp in spells.values():
    sp["defaultGainChance"] = 3
    del sp["gainChance"]

PL = {
    "lotsMartyr": ("Męczennik", "Wybrany sojuszniczy oddział przyjmuje obrażenia, które otrzymałyby inne sojusznicze oddziały. Co rundę leczy się i wskrzesza o {n} x Moc bohatera.", {"none": 5, "basic": 5, "advanced": 10, "expert": 10}),
    "lotsAwakening": ("Przebudzenie", "Sojuszniczy oddział, który wykonał już ruch w tej rundzie, może działać jeszcze raz.", None),
}
pl = {}
for key, (name, desc, n) in PL.items():
    pl[f"spell.legacy-of-the-silence.spells.{key}.name"] = name
    for lvl in ("none", "basic", "advanced", "expert"):
        txt = desc.format(n=n[lvl]) if n else desc
        pl[f"spell.legacy-of-the-silence.spells.{key}.description.{lvl}"] = f"{{{name}}}\n\n{txt}"

cfg = os.path.join(content, "config", "lots", "spells")
os.makedirs(cfg, exist_ok=True)
json.dump(spells, open(os.path.join(cfg, "spells.json"), "w"), indent="\t", ensure_ascii=False)
json.dump(pl, open(os.path.join(cfg, "polish.json"), "w"), indent="\t", ensure_ascii=False)
json.dump({
    "name": "Spells", "description": "Spells from Legacy of the Silence: Martyr (level 3) and Awakening (level 5), Air Magic.",
    "polish": {"name": "Zaklęcia", "description": "Zaklęcia z Legacy of the Silence: Męczennik (3. poziom) i Przebudzenie (5. poziom), Magia Powietrza.",
               "translations": ["config/lots/spells/polish.json"]},
    "version": "1.0.0", "author": "Legacy of the Silence port", "modType": "Mechanics",
    "spells": ["config/lots/spells/spells.json"],
}, open(os.path.join(out, "mod.json"), "w"), indent="\t", ensure_ascii=False)
print("written", out)
