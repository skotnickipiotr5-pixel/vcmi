"""Rampart level 5 (the user, 27.12): two Heroes V treants as more Dendroid upgrades, and an exclusive Druid Circle
(Heroes V druids) instead of the Dendroid Arches. Stats brought to level 5 (approved table of 27.12)."""
import json, os, sys
sys.path.insert(0, '/home/claude/lots-port/tools')
from h3def import Def
mem = json.load(open('/tmp/memcreatures.json'))
OUT = sys.argv[1]
H5 = 'heroes-memorial.h5:'
T = 'tears-of-ashan2:'
SCOPE = 'legacy-of-the-silence.town-tweaks.rampart-lineup'
RES = ["wood", "mercury", "ore", "sulfur", "crystal", "gems"]
ANC, SAV = H5 + 'h5PreserveTreantGuardian', H5 + 'h5Preserve3rdAngerTreant'
DRU, ELD, GRE = H5 + 'h5PreserveDruid', H5 + 'h5PreserveDruidElder', H5 + 'h5Preserve3rdHighDruid'
cr, pl = {}, {}

def stats(cid, a, d, dmin, dmax, hp, spd, gold, upgrades, shots=None, en=None, pln=None):
    e = {"level": 5, "faction": "rampart", "attack": a, "defense": d, "damage": {"min": dmin, "max": dmax},
         "hitPoints": hp, "speed": spd, "growth": 3, "cost": dict({r: None for r in RES}, gold=gold), "upgrades": upgrades}
    if shots: e["shots"] = shots
    if 'h5Growth' in mem[cid].get('abilities', {}):
        e["abilities"] = {"h5Growth": {"type": "H5_GROWTH_H5C", "val": 3, "hidden": True}}
    if en:
        e["name"] = {"singular": en[0], "plural": en[1]}
        sc, cn = cid.split(':')
        pl[f"creatures.{sc}.{cn}.name.singular"], pl[f"creatures.{sc}.{cn}.name.plural"] = pln
    cr[cid] = e

DEN = ["core:dendroidSoldier", T + "dendroidShamanAU", ANC, SAV]
stats(ANC, 11, 15, 10, 15, 80, 4, 550, [x for x in DEN if x != ANC], en=("Ancient Treant", "Ancient Treants"), pln=("Pradawny ent", "Pradawne enty"))
stats(SAV, 13, 12, 11, 16, 70, 5, 550, [x for x in DEN if x != SAV], en=("Savage Treant", "Savage Treants"), pln=("Dziki ent", "Dzikie enty"))
cr["core:dendroidGuard"] = {"upgrades": DEN}
cr["core:dendroidSoldier"] = {"upgrades": [x for x in DEN if x != "core:dendroidSoldier"]}
cr[T + "dendroidShamanAU"] = {"upgrades": [x for x in DEN if x != T + "dendroidShamanAU"]}
stats(DRU, 12, 10, 10, 13, 36, 5, 400, [ELD, GRE], shots=12, en=("Forest Druid", "Forest Druids"), pln=("Druid leśny", "Druidzi leśni"))
stats(ELD, 14, 12, 11, 15, 40, 6, 600, [GRE], shots=16, en=("Elder Druid", "Elder Druids"), pln=("Starszy druid", "Starsi druidzi"))
stats(GRE, 15, 11, 12, 15, 40, 6, 600, [ELD], shots=16, en=("Greater Druid", "Greater Druids"), pln=("Wielki druid", "Wielcy druidzi"))

ID_D, ID_DU, ID_DU2 = 69, 1004, 1014  # DWELL_LVL_5_UP5, _UP6, _UP7 = creature 5, 6, 7 of level 5
ARCH_REQ = ["anyOf", ["dwellingLvl4", "dwellingUpLvl4", "dwellingUp4Lvl4"], ["dwellingLvl4B", "dwellingUpLvl4B"]]
town = {"core:rampart": {"town": {
    "creatures": {"modify@5": ["dendroidGuard", "dendroidSoldier", T + "dendroidShamanAU", ANC, SAV, DRU, ELD, GRE]},
    "buildings": {
        "dwellingLvl5": {"requires": ["allOf", ARCH_REQ, ["noneOf", ["lotsDwellingLvl5D", "lotsDwellingUpLvl5D"]]]},
        # the 8th-level dwelling (level8.ashan) needs either level-5 dwelling
        "dwellingLvl8": {"requires": ["allOf", ["castle"], ["dwellingLvl1"], ["dwellingLvl2"], ["dwellingLvl3"],
                                      ["anyOf", ["dwellingLvl4"], ["dwellingLvl4B"]], ["anyOf", ["dwellingLvl5"], ["lotsDwellingLvl5D"]],
                                      ["dwellingLvl6"], ["dwellingLvl7"]]},
        "dwellingUp3Lvl5": {"id": 55, "name": "Upg. Dendroid Arches", "description": "Allows you to recruit Ancient Treants.", "mode": "auto",
                            "upgrades": "dwellingLvl5", "requires": ["allOf", ["dwellingUpLvl5"]]},
        "dwellingUp4Lvl5": {"id": 62, "name": "Upg. Dendroid Arches", "description": "Allows you to recruit Savage Treants.", "mode": "auto",
                            "upgrades": "dwellingLvl5", "requires": ["allOf", ["dwellingUpLvl5"]]},
        "lotsDwellingLvl5D": {"id": ID_D, "name": "Druid Circle", "description": "Allows you to recruit Forest Druids.",
                              "cost": {"gold": 3100, "wood": 5},
                              "requires": ["allOf", ARCH_REQ, ["noneOf", ["dwellingLvl5", "dwellingUpLvl5"]]]},
        "lotsDwellingUpLvl5D": {"id": ID_DU, "name": "Upg. Druid Circle", "description": "Allows you to recruit Elder Druids.",
                                "cost": {"gold": 1900, "wood": 3}, "upgrades": "lotsDwellingLvl5D", "requires": ["allOf", ["lotsDwellingLvl5D"]]},
        "lotsDwellingUp2Lvl5D": {"id": ID_DU2, "name": "Upg. Druid Circle", "description": "Allows you to recruit Greater Druids.",
                                 "mode": "auto", "upgrades": "lotsDwellingLvl5D", "requires": ["allOf", ["lotsDwellingUpLvl5D"]]},
    },
    "structures": {
        "dwellingUp3Lvl5": {"animation": "town-screen/cyan", "x": 63, "y": 146, "z": -1, "border": "TORTRE2.PCX",
                            "area": "town-screen/cyan", "hidden": True, "builds": "dwellingUpLvl5"},
        "dwellingUp4Lvl5": {"animation": "town-screen/cyan", "x": 63, "y": 146, "z": -1, "border": "TORTRE2.PCX",
                            "area": "town-screen/cyan", "hidden": True, "builds": "dwellingUpLvl5"},
        "lotsDwellingLvl5D": {"animation": "TBRMDW_4.def", "x": 68, "y": 146, "z": -1, "border": "TORTRE1.bmp", "area": "TZRTRE1.bmp"},
        "lotsDwellingUpLvl5D": {"animation": "TBRMUP_4.def", "x": 63, "y": 146, "z": -1, "border": "TORTRE2.bmp", "area": "TZRTRE2.bmp"},
        "lotsDwellingUp2Lvl5D": {"animation": "town-screen/cyan", "x": 63, "y": 146, "z": -1, "border": "TORTRE2.PCX",
                                 "area": "town-screen/cyan", "hidden": True, "builds": "lotsDwellingUpLvl5D"},
    },
    # the Druid Circle in the hall: a fourth slot of the second row, drawn with the frames of the first row
    "hallSlots": {"modify@2": [["marketplace", "resourceSilo"], ["mageGuild1", "mageGuild2", "mageGuild3", "mageGuild4", "mageGuild5"],
                               ["special1", "special2"], ["lotsDwellingLvl5D", "lotsDwellingUpLvl5D"]]},
    "lotsHallRowFrames": {"1": 0},
}}}
bpl = {"dwellingUp3Lvl5": ("Ul. Łuk Drzewców", "Pozwala rekrutować: Pradawne enty."),
       "dwellingUp4Lvl5": ("Ul. Łuk Drzewców", "Pozwala rekrutować: Dzikie enty."),
       "lotsDwellingLvl5D": ("Krąg Druidów", "Pozwala rekrutować: Druidzi leśni."),
       "lotsDwellingUpLvl5D": ("Ul. Krąg Druidów", "Pozwala rekrutować: Starsi druidzi."),
       "lotsDwellingUp2Lvl5D": ("Ul. Krąg Druidów", "Pozwala rekrutować: Wielcy druidzi.")}
for b, (n, d) in bpl.items():
    pl[f"building.{SCOPE}.rampart.{b}.name"] = n
    pl[f"building.{SCOPE}.rampart.{b}.description"] = d

# hall icons: Tears of Ashan 2 frames plus the Druid Circle (the Dendroid Arches pictures)
cfg = os.path.join(OUT, "content", "config", "lots", "rampart")
spr = os.path.join(OUT, "content", "sprites", "town-screen", "rampart")
fdir = os.path.join(OUT, "content", "sprites", "lotsRampart", "hall")
for p in (cfg, spr, fdir):
    os.makedirs(p, exist_ok=True)
hall = Def('/tmp/rh/sprites/town-screen/rampart/ALTHALLRMT.def')
for src, dst in ((34, "druidCircle.png"), (41, "druidCircleUp.png")):
    hall.image(hall.groups[0][src]).convert("RGBA").save(os.path.join(fdir, dst))
# (VCMI applies the sprite jsons of every mod, so only the new frames here)
images = [{"frame": ID_D, "file": "lotsRampart/hall/druidCircle.png"}, {"frame": ID_DU, "file": "lotsRampart/hall/druidCircleUp.png"},
           {"frame": ID_DU2, "file": "lotsRampart/hall/druidCircleUp.png"}]
json.dump({"images": images}, open(os.path.join(spr, "ALTHALLRMT.json"), "w"), indent="\t")

json.dump(cr, open(os.path.join(cfg, "creatures.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
json.dump(town, open(os.path.join(cfg, "town.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
json.dump(pl, open(os.path.join(cfg, "polish.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
json.dump({"name": "Rampart: level 5 treants and druids",
           "description": "Rampart level 5: the Ancient and Savage Treants (Heroes V, Heroes Memorial) as more Dendroid upgrades, and the Druid Circle (Forest, Elder and Greater Druids from Heroes V) as an alternative to the Dendroid Arches - only one of the two can be built. Stats matched to level 5.",
           "polish": {"name": "Bastion: enty i druidzi na 5. poziomie",
                      "description": "Bastion, 5. poziom: Pradawny i Dziki ent (Heroes V, Heroes Memorial) jako kolejne ulepszenia Drzewców oraz Krąg Druidów (Druid leśny, Starszy i Wielki druid z Heroes V) jako alternatywa dla Łuku Drzewców - można zbudować tylko jedno z nich. Statystyki dopasowane do 5. poziomu.",
                      "translations": ["config/lots/rampart/polish.json"]},
           "version": "0.1.0", "author": "Legacy of the Silence port", "modType": "Creatures",
           "depends": ["tears-of-ashan2", "heroes-memorial.h5", "legacy-of-the-silence.level8.ashan"],
           "creatures": ["config/lots/rampart/creatures.json"], "factions": ["config/lots/rampart/town.json"]},
          open(os.path.join(OUT, "mod.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
print("ok")
