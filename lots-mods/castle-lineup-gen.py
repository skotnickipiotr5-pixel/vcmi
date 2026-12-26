"""Castle line-up (user's plan of 26.12): extra upgrades from Heroes Memorial and new models for some ToA2 units."""
import json, os, shutil, sys
mem = json.load(open('/tmp/memcreatures.json'))
OUT = sys.argv[1]
H4, H5, H6, H7 = 'heroes-memorial.h4:', 'heroes-memorial.h5:', 'heroes-memorial.h6:', 'heroes-memorial.h7:'
T = 'tears-of-ashan2:'
CA = "legacy-of-the-silence.town-tweaks.castle-alternatives:"
def g(cid): return mem[cid]['graphics']
def snd(cid): return mem[cid].get('sound', {})

cr = {}
def stats(cid, level, a, d, dmin, dmax, hp, spd, growth, cost, **kw):
    e = cr.setdefault(cid, {})
    e.update({"level": level, "attack": a, "defense": d, "damage": {"min": dmin, "max": dmax}, "hitPoints": hp,
              "speed": spd, "growth": growth, "cost": cost, "faction": "castle"})
    e.update(kw)
    ab = mem[cid].get('abilities', {})
    if 'h5Growth' in ab:
        e.setdefault('abilities', {})['h5Growth'] = {"type": "H5_GROWTH_H5C", "val": growth, "hidden": True}
    return e

names = {}
def name(cid, en_s, en_p, pl_s, pl_p):
    cr.setdefault(cid, {})["name"] = {"singular": en_s, "plural": en_p}
    names[cid] = (pl_s, pl_p)

# level 2: Bolt Archer
stats(H5+'h5HavenMarksman', 2, 6, 4, 2, 5, 10, 6, 9, {"gold": 150}, shots=24, upgrades=["core:marksman"])
name(H5+'h5HavenMarksman', "Heavy Crossbowman", "Heavy Crossbowmen", "Ciężkozbrojny kusznik", "Ciężkozbrojni kusznicy")
# level 3: two griffins, one extra retaliation instead of unlimited ones
for cid, a, d, dmax, en, pl in ((H5+'h5HavenRenegatesBattleGriffin', 8, 10, 6, ("War Griffin", "War Griffins"), ("Gryf wojenny", "Gryfy wojenne")),
                                (H5+'h5HavenRoyalGriffin', 10, 8, 7, ("Imperial Griffin", "Imperial Griffins"), ("Gryf cesarski", "Gryfy cesarskie"))):
    e = stats(cid, 3, a, d, 3, dmax, 25, 9, 7, {"gold": 240}, upgrades=["core:royalGriffin"])
    e.setdefault('abilities', {}).update({"unlimitedRetaliations": None,
        "lotsExtraRetaliation": {"type": "ADDITIONAL_RETALIATION", "val": 1, "description": "{Extra Retaliation}\nRetaliates once more per round"}})
    name(cid, *en, *pl)
    gr = dict(g(cid)); gr['animation'] = 'lotsCastle/' + ('warGriffin' if 'Battle' in cid else 'imperialGriffin') + '.json'
    e['graphics'] = gr
# level 4: Defender of Faith (H5 Vindicator), Squire
stats(H5+'h5HavenRenegatesVindicator', 4, 12, 10, 7, 10, 38, 6, 4, {"gold": 400}, upgrades=["core:crusader"])
name(H5+'h5HavenRenegatesVindicator', "Defender of Faith", "Defenders of Faith", "Obrońca wiary", "Obrońcy wiary")
stats(H5+'h5HavenSwordsman', 4, 9, 13, 6, 9, 42, 5, 4, {"gold": 400}, upgrades=["core:crusader"])
name(H5+'h5HavenSwordsman', "Squire", "Squires", "Giermek", "Giermkowie")
# level 5: Fervent Zealot (H5 Zealot), Inquisitor without Bless
stats(H5+'h5HavenRenegatesZealot', 5, 14, 11, 10, 13, 38, 7, 3, {"gold": 550}, upgrades=["core:zealot"])
name(H5+'h5HavenRenegatesZealot', "Fervent Zealot", "Fervent Zealots", "Gorliwy zelota", "Gorliwi zeloci")
e = stats(H5+'h5HavenCleric', 5, 12, 13, 10, 12, 40, 6, 3, {"gold": 550}, upgrades=["core:zealot"])
e.setdefault('abilities', {}).update({"cast_h5AbBless": None, "casts": {"type": "CASTS", "val": 2}})
name(H5+'h5HavenCleric', "Inquisitor", "Inquisitors", "Inkwizytor", "Inkwizytorzy")
# level 6: Cuirassier (+3 luck), Tourney Champion (H4)
e = stats(H7+'h7HavenCuirassier', 6, 16, 17, 18, 25, 100, 8, 2, {"gold": 1200}, upgrades=["core:champion"])
e.setdefault('abilities', {})["charge"] = {"type": "JOUSTING", "val": 5, "description": "{Jousting}\n+5% damage per hex charged", "stacking": "h7HavenCuirassierExpJousting"}
e["abilities"]["lotsLuck"] = {"type": "LUCK", "val": 3, "description": "{Luck +3}\nLucky strikes come more often"}
name(H7+'h7HavenCuirassier', "Cuirassier", "Cuirassiers", "Kirasjer", "Kirasjerzy")
stats(H4+'h4Champion', 6, 16, 15, 20, 28, 100, 9, 2, {"gold": 1200, "wood": None, "ore": None}, upgrades=["core:champion"])
name(H4+'h4Champion', "Tourney Champion", "Tourney Champions", "Czempion turniejowy", "Czempioni turniejowi")
# level 7: Fire Cherub (H5 Seraph) with the Cherub model, red armour
stats(H5+'h5HavenRenegatesSeraph', 7, 28, 24, 40, 60, 230, 16, 1, {"gold": 5000, "gems": 3, "crystal": None}, upgrades=["core:archangel"],
      doubleWide=True,
      graphics={"animation": "lotsCastle/lotsCherubRed.def", "map": "lotsCastle/lotsCherubRedMap.def", "mapMask": ["VVV", "VAV"],
                "iconSmall": "iconssmall/cherubavatarsmall.png", "iconLarge": "iconsbig/cherubavatarbig.bmp",
                "timeBetweenFidgets": 1, "animationTime": {"walk": 1.3, "attack": 1, "idle": 10},
                "mapAttackFromLeft": None, "mapAttackFromRight": None, "missile": None},
      sound={"attack": "battle1/AAGLATTK1.wav", "defend": "battle1/AAGLDFND1.wav", "killed": "battle1/AAGLKILL1.wav",
             "move": "battle1/AAGLMOVE1.wav", "wince": "battle1/AAGLWNCE1.wav", "startMoving": "battle1/AAGLSTARTMOVE1.wav",
             "endMoving": "battle1/AAGLENDMOVE1.wav"})
name(H5+'h5HavenRenegatesSeraph', "Cherub of Vengeance", "Cherubim of Vengeance", "Cherubin zemsty", "Cherubini zemsty")

# upgrade lists of the town units (ToA2 lists + the new ones)
cr["core:archer"] = {"upgrades": ["core:marksman", T+"crossbowmanAU", T+"bowman", H5+"h5HavenMarksman"]}
cr["core:marksman"] = {"upgrades": [T+"crossbowmanAU", T+"bowman", H5+"h5HavenMarksman"]}
cr["core:griffin"] = {"upgrades": ["core:royalGriffin", T+"battleGriffinAU", T+"assaultGriffin", H5+"h5HavenRenegatesBattleGriffin", H5+"h5HavenRoyalGriffin"]}
cr["core:royalGriffin"] = {"upgrades": [T+"battleGriffinAU", T+"assaultGriffin", H5+"h5HavenRenegatesBattleGriffin", H5+"h5HavenRoyalGriffin"]}
cr["core:swordsman"] = {"upgrades": ["core:crusader", T+"guardsmanAU", T+"vindicator", CA+"lotsDragonslayer", H5+"h5HavenRenegatesVindicator", H5+"h5HavenSwordsman"]}
cr["core:crusader"] = {"upgrades": [T+"guardsmanAU", T+"vindicator", CA+"lotsDragonslayer", H5+"h5HavenRenegatesVindicator", H5+"h5HavenSwordsman"]}
cr["core:monk"] = {"upgrades": ["core:zealot", T+"priestAU", T+"warpriest", H5+"h5HavenRenegatesZealot", H5+"h5HavenCleric"]}
cr["core:cavalier"] = {"upgrades": ["core:champion", T+"justiciarAU", CA+"lotsHolyChampion", H7+"h7HavenCuirassier", H4+"h4Champion"]}
cr["core:champion"] = {"upgrades": [T+"justiciarAU", CA+"lotsHolyChampion", H7+"h7HavenCuirassier", H4+"h4Champion"]}
cr["core:angel"] = {"upgrades": ["core:archangel", T+"seraphAU", H5+"h5HavenRenegatesSeraph"]}

# every upgraded version of a line can be turned into any other one of the same line in the town
lines = {
    "core:pikeman": ["core:halberdier", T+"glaivierAU", T+"veteranPikeman"],
    "core:archer": ["core:marksman", T+"crossbowmanAU", T+"bowman", H5+"h5HavenMarksman"],
    "core:griffin": ["core:royalGriffin", T+"battleGriffinAU", T+"assaultGriffin", H5+"h5HavenRenegatesBattleGriffin", H5+"h5HavenRoyalGriffin"],
    "core:swordsman": ["core:crusader", T+"guardsmanAU", T+"vindicator", CA+"lotsDragonslayer", H5+"h5HavenRenegatesVindicator", H5+"h5HavenSwordsman"],
    "core:monk": ["core:zealot", T+"priestAU", T+"warpriest", H5+"h5HavenRenegatesZealot", H5+"h5HavenCleric"],
    "core:cavalier": ["core:champion", T+"justiciarAU", CA+"lotsHolyChampion", H7+"h7HavenCuirassier", H4+"h4Champion"],
    "core:angel": ["core:archangel", T+"seraphAU", H5+"h5HavenRenegatesSeraph"],
    T+"landsknechtAU": [T+"swordMasterAU", T+"doppelsoldnerAU"],
}
for base, ups in lines.items():
    cr.setdefault(base, {})["upgrades"] = list(ups)
    for u in ups:
        cr.setdefault(u, {})["upgrades"] = [x for x in ups if x != u]

# every upgraded version of a line costs the same
line_cost = {"core:pikeman": {"gold": 75}, "core:archer": {"gold": 150}, "core:griffin": {"gold": 240}, "core:swordsman": {"gold": 400},
             "core:monk": {"gold": 550}, "core:cavalier": {"gold": 1200}, "core:angel": {"gold": 5000, "gems": 3},
             T+"landsknechtAU": {"gold": 4000, "gems": 2}}
RES = ["wood", "mercury", "ore", "sulfur", "crystal", "gems"]
for base, ups in lines.items():
    for u in ups:
        c = {r: None for r in RES}
        c.update(line_cost[base])
        cr[u]["cost"] = c

# new models of ToA2 units
def model(cid, src, **kw):
    e = cr.setdefault(cid, {})
    gr = dict(g(src)); gr.update(kw.pop('graphics', {}))
    for k in ("missile", "mapAttackFromLeft", "mapAttackFromRight"):
        gr.setdefault(k, None)
    e["graphics"] = gr
    e["sound"] = snd(src)
    e.update(kw)
model(T+"assaultGriffin", H6+"h6HavenImperialGriffin", doubleWide=True)
model(T+"battleGriffinAU", H6+"h6HavenGriffin", doubleWide=True)
model(T+"priestAU", H5+"h5HavenPriest", doubleWide=False)
name(T+"priestAU", "Chaplain", "Chaplains", "Kapelan", "Kapelani")
model(T+"seraphAU", H5+"h5HavenRenegatesSeraph", doubleWide=True, graphics={"animation": "lotsCastle/seraph.json"})
model(T+"justiciarAU", H5+"h5HavenRenegatesChampion", doubleWide=True)
model(CA+"lotsHolyChampion", H5+"h5HavenPaladin", doubleWide=True)
cr[CA+"lotsHolyChampion"].setdefault("abilities", {})["lotsImmuneBerserk"] = {"type": "SPELL_IMMUNITY", "subtype": "spell.berserk"}
model(T+"swordMasterAU", H7+"h7HavenSwordmaster", doubleWide=True)
# the upgraded Monk keeps only Holy Word (Hirki's Priests sub-mod gave it Cure and Bless)
cr["core:zealot"] = {"abilities": {k: None for k in ["zealotBaseCast", "zealotExtraCast", "zealotThirdCast", "zealotCure", "zealotBless",
    "zealotBlessDurationBase", "zealotBlessDuration8", "zealotBlessDuration16", "zealotBlessDuration24", "zealotBlessDuration36",
    "zealotBlessDuration48", "curePower"]}}

# town: creature lists and auto buildings for the new indices
lists = {2: ["archer", "marksman", T+"crossbowmanAU", T+"bowman", H5+"h5HavenMarksman"],
         3: ["griffin", "royalGriffin", T+"battleGriffinAU", T+"assaultGriffin", H5+"h5HavenRenegatesBattleGriffin", H5+"h5HavenRoyalGriffin"],
         4: ["swordsman", "crusader", T+"guardsmanAU", T+"vindicator", CA+"lotsDragonslayer", H5+"h5HavenRenegatesVindicator", H5+"h5HavenSwordsman"],
         5: ["monk", "zealot", T+"priestAU", T+"warpriest", H5+"h5HavenRenegatesZealot", H5+"h5HavenCleric"],
         6: ["cavalier", "champion", T+"justiciarAU", CA+"lotsHolyChampion", H7+"h7HavenCuirassier", H4+"h4Champion"],
         7: ["angel", "archangel", T+"seraphAU", T+"landsknechtAU", T+"swordMasterAU", T+"doppelsoldnerAU", H5+"h5HavenRenegatesSeraph"]}
def bid(level, idx):
    return 30 + (level - 1) + 7 * idx if idx <= 5 else (1000 if idx == 6 else 1010) + (level - 1)
first_new = {2: 4, 3: 4, 4: 5, 5: 4, 6: 4, 7: 6}
buildings, structures = {}, {}
for lvl, cl in lists.items():
    for idx in range(first_new[lvl], len(cl)):
        k = f"lotsDwellingUp{idx}Lvl{lvl}"
        buildings[k] = {"id": bid(lvl, idx), "name": "Upg. dwelling", "description": "More upgrades of the dwelling.", "mode": "auto",
                        "requires": ["allOf", [f"dwellingUpLvl{lvl}"]]}
        structures[k] = {"animation": "town-screen/cyan", "x": 0, "y": 0, "border": "town-screen/cyan", "area": "town-screen/cyan", "hidden": True}
town = {"core:castle": {"town": {"creatures": {f"modify@{l}": cl for l, cl in lists.items()}, "buildings": buildings, "structures": structures}}}

cfg = os.path.join(OUT, "content", "config", "lots", "castle")
os.makedirs(cfg, exist_ok=True)
json.dump(cr, open(os.path.join(cfg, "creatures.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
json.dump(town, open(os.path.join(cfg, "town.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
pl = {}
for cid, (s, p) in names.items():
    scope, key = cid.split(':')
    pl[f"creatures.{scope}.{key}.name.singular"] = s
    pl[f"creatures.{scope}.{key}.name.plural"] = p
json.dump(pl, open(os.path.join(cfg, "polish.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
spr = os.path.join(OUT, "content", "sprites", "lotsCastle")
os.makedirs(spr, exist_ok=True)
for f in ["/tmp/cher/out/lotsCherubRed.def", "/tmp/cher/out/lotsCherubRedMap.def"]:
    shutil.copy(f, spr)
json.dump({"name": "Castle: new upgrades and models",
           "description": "Castle gets alternative upgrades from Heroes Memorial (Heavy Crossbowman, War and Imperial Griffins, Defender of Faith, Squire, Fervent Zealot, Inquisitor, Cuirassier, Tourney Champion, Cherub of Vengeance) with stats matched to their level, and new models for the Assault and Battle Griffins, the Chaplain (ToA2 Priest), the Seraph, the Justiciar, the Holy Champion and the Sword Master. The Zealot keeps only Holy Word.",
           "polish": {"name": "Zamek: nowe ulepszenia i modele",
                      "description": "Zamek dostaje alternatywne ulepszenia z Heroes Memorial (Ciężkozbrojny kusznik, Gryf wojenny i cesarski, Obrońca wiary, Giermek, Gorliwy zelota, Inkwizytor, Kirasjer, Czempion turniejowy, Cherubin zemsty) ze statystykami dopasowanymi do poziomu oraz nowe modele Gryfa szturmowego i bojowego, Kapelana (Kapłana z ToA2), Serafina, Justycjariusza, Świętego Czempiona i Mistrza Miecza. Zelota ma tylko Święte słowo.",
                      "translations": ["config/lots/castle/polish.json"]},
           "version": "0.1.0", "author": "Legacy of the Silence port", "modType": "Creatures",
           "depends": ["tears-of-ashan2", "heroes-memorial.h4", "heroes-memorial.h5", "heroes-memorial.h6", "heroes-memorial.h7",
                       "new-monsters-pack.kurek-creatures.new-content-for-castle.cherub", "legacy-of-the-silence.town-tweaks.castle-alternatives"],
           "softDepends": ["hota", "hirki-plus-patch", "ultimate-balance", "creatures-hidden-potential", "an-expansion", "andruids-expansion", "the-great-expansion", "legacy-of-the-silence.level8.ashan", "legacy-of-the-silence.town-tweaks.castle-peasants",
                           "legacy-of-the-silence.mod-fixes", "heroes-memorial.h4.compat-tears-of-ashan", "heroes-memorial.h5.compat-tears-of-ashan",
                           "heroes-memorial.h6.compat-tears-of-ashan", "heroes-memorial.h7.compat-tears-of-ashan"],
           "factions": ["config/lots/castle/town.json"], "creatures": ["config/lots/castle/creatures.json"]},
          open(os.path.join(OUT, "mod.json"), "w", encoding="utf-8"), indent="\t", ensure_ascii=False)
print("ok", len(cr), "creatures,", len(buildings), "buildings")
