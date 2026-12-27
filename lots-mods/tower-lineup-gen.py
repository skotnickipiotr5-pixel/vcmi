"""Tower (the user, 27.12): Heroes V Magnetic Golem, Combat Mage and Djinn Vizier as more upgrades of levels 3, 4 and 5.
Golem as in Heroes V; Combat Mage and Djinn Vizier stats brought to the lines (approved table of 27.12)."""
import json, os, sys
mem = json.load(open('/tmp/memcreatures.json'))
OUT = sys.argv[1]
H5, T = 'heroes-memorial.h5:', 'tears-of-ashan2:'
SCOPE = 'legacy-of-the-silence.town-tweaks.tower-lineup'
RES = ["wood", "mercury", "ore", "sulfur", "crystal", "gems"]
GOL, CMG, VIZ = H5 + 'h5Academy3rdObsidianGolem', H5 + 'h5Academy3rdCombatMage', H5 + 'h5Academy3rdDjinnVizier'
cr, pl = {}, {}

LINES = {
    3: (["core:ironGolem", "core:stoneGolem", T + "magneticGolemAU"], GOL),
    4: (["core:mage", "core:archMage", T + "battleMageAU", T + "masterMage"], CMG),
    5: (["core:genie", "core:masterGenie", T + "genieVizierAU"], VIZ),
}

def new(cid, level, gold, growth, upgrades, stats=None, en=None, pln=None):
    e = {"level": level, "faction": "tower", "growth": growth, "cost": dict({r: None for r in RES}, gold=gold), "upgrades": upgrades}
    if stats:
        a, d, dmin, dmax, hp, spd, shots = stats
        e.update({"attack": a, "defense": d, "damage": {"min": dmin, "max": dmax}, "hitPoints": hp, "speed": spd})
        if shots:
            e["shots"] = shots
    if 'h5Growth' in mem[cid].get('abilities', {}):
        e["abilities"] = {"h5Growth": {"type": "H5_GROWTH_H5C", "val": growth, "hidden": True}}
    if en:
        e["name"] = {"singular": en[0], "plural": en[1]}
        sc, cn = cid.split(':')
        pl[f"creatures.{sc}.{cn}.name.singular"], pl[f"creatures.{sc}.{cn}.name.plural"] = pln
    cr[cid] = e

new(GOL, 3, 200, 6, [], en=("Magnetic Golem", "Magnetic Golems"), pln=("Magnetyczny golem H5", "Magnetyczne golemy H5"))
new(CMG, 4, 500, 4, [], (13, 10, 7, 8, 30, 6, 20), ("Combat Mage", "Combat Magi"), ("Mag bitewny", "Magowie bitewni"))
new(VIZ, 5, 625, 3, [], (13, 12, 13, 17, 45, 10, None), ("Djinn Vizier", "Djinn Viziers"), ("Dżin wezyr", "Dżiny wezyrowie"))

# every upgrade of a line can be exchanged for every other one
for level, (line, added) in LINES.items():
    ups = line[1:] + [added]
    cr.setdefault(line[0], {})["upgrades"] = ups
    for u in ups:
        cr.setdefault(u, {})["upgrades"] = [x for x in ups if x != u]

L_UP = lambda level, k: [30, 37, 44, 51, 58, 65][k] + level - 1  # noqa: E731
BUILD = {3: ("dwellingUp3Lvl3", "Upg. Golem Factory", "Allows you to recruit Magnetic Golems.", "Ul. Fabryka golemów", "Pozwala rekrutować: Magnetyczne golemy H5.",
             {"x": 209, "y": 177, "z": 1, "border": "TOTGOL2A.PCX"}, "town-screen/tower/frames/TPTGolm2"),
         4: ("dwellingUp4Lvl4", "Upg. Mage Tower", "Allows you to recruit Combat Magi.", "Ul. Wieża magów", "Pozwala rekrutować: Magowie bitewni.",
             {"x": 613, "y": 95, "border": "TOTMAG2.PCX"}, "town-screen/tower/frames/TPTMag2"),
         5: ("dwellingUp3Lvl5", "Upg. Altar of Wishes", "Allows you to recruit Djinn Viziers.", "Ul. Ołtarz życzeń", "Pozwala rekrutować: Dżiny wezyrowie.",
             {"x": 511, "y": 75, "z": 1, "border": "TOTGEN2.PCX"}, "town-screen/tower/frames/TPTGen2")}
town = {"core:tower": {"town": {"creatures": {}, "buildings": {}, "structures": {}}}}
t = town["core:tower"]["town"]
images = []
for level, (name, en_n, en_d, pl_n, pl_d, pos, frame) in BUILD.items():
    line, added = LINES[level]
    k = len(line)
    bid = L_UP(level, k)
    t["creatures"][f"modify@{level}"] = line + [added]
    t["buildings"][name] = {"id": bid, "name": en_n, "description": en_d, "mode": "auto", "upgrades": f"dwellingLvl{level}",
                            "requires": ["allOf", [f"dwellingUpLvl{level}"]]}
    t["structures"][name] = dict({"animation": "town-screen/cyan", "area": "town-screen/cyan", "hidden": True,
                                  "builds": f"dwellingUpLvl{level}"}, **pos)
    pl[f"building.{SCOPE}.tower.{name}.name"] = pl_n
    pl[f"building.{SCOPE}.tower.{name}.description"] = pl_d
    images.append({"frame": bid, "file": frame})

cfg = os.path.join(OUT, "content", "config", "lots", "tower")
spr = os.path.join(OUT, "content", "sprites", "town-screen", "tower")
for p in (cfg, spr):
    os.makedirs(p, exist_ok=True)
json.dump({"images": images}, open(os.path.join(spr, "AltHallTowr.json"), "w"), indent="\t")
json.dump(cr, open(os.path.join(cfg, "creatures.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
json.dump(town, open(os.path.join(cfg, "town.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
json.dump(pl, open(os.path.join(cfg, "polish.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
json.dump({"name": "Tower: more Heroes V upgrades",
           "description": "Tower: the Magnetic Golem (Heroes V, as in Heroes Memorial), the Combat Mage and the Djinn Vizier (Heroes V, stats matched to their lines) as more upgrades of the Golem, Mage and Genie.",
           "polish": {"name": "Wieża: kolejne ulepszenia z Heroes V",
                      "description": "Wieża: Magnetyczny golem (Heroes V, jak w Heroes Memorial), Mag bitewny i Dżin wezyr (Heroes V, statystyki dopasowane do linii) jako kolejne ulepszenia Golema, Maga i Dżina.",
                      "translations": ["config/lots/tower/polish.json"]},
           "version": "0.1.0", "author": "Legacy of the Silence port", "modType": "Creatures",
           "depends": ["tears-of-ashan2", "heroes-memorial.h5", "legacy-of-the-silence.town-tweaks.toa2-tower"],
           "creatures": ["config/lots/tower/creatures.json"], "factions": ["config/lots/tower/town.json"]},
          open(os.path.join(OUT, "mod.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
print("ok")
