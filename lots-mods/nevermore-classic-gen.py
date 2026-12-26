#!/usr/bin/env python3
"""LotS: Rift (nevermore-town 1.2.0) with the units of version 1.1.1 (commit ecfcfbc), as the user wants (26.12):
- every unit as in 1.1.1 (stats, abilities, looks); only the 6th level (Empath / Psion) keeps the new look;
- level 2: Screamers / Howlers again, the new Redcaps / Bloody Caps become an alternative level-2 dwelling;
- level 3: the Predatory / Devil's Hands again (with their old dwelling);
- the creature spells of 1.1.1, the old dwelling names and the old Polish translation.
Usage: nevermore-classic-gen.py <clone of vcmi-mods/nevermore-town> <output sub-mod folder>"""
import hashlib, json, os, re, shutil, subprocess, sys

REPO, OUT = sys.argv[1], sys.argv[2]
OLD, NEW = "ecfcfbc", "HEAD"
SCOPE = "nevermore-town"
KEEP_NEW_LOOK = {"n_6lvl_empat", "n_6lvl_empat_up"}
KEEP_NEW_ABILITIES = {"n_5lvl_horror", "n_5lvl_horror_up"}  # Horrors / Terrors keep the abilities of 1.2.0 (user, 26.12)
# Phantasms: Inner Ember instead of the fire shield (user, 26.12)
HOWL = {"type": "SPELLCASTER", "subtype": "spell.lotsHowl", "val": 0, "icon": "nevermore/icons/bonuses/lvl3Bonus",
        "description": "{Howling}\nCan scatter nearby enemy creatures."}
EXTRA_ABILITIES = {
  # Screamers / Howlers: the Howling of 1.2.0 instead of the Scream after attack (user, 26.12)
  "n_2lvl_screamer": {"lotsHowl": HOWL, "lotsHowlCasts": {"type": "CASTS", "val": 1}},
  "n_2lvl_screamer_up": {"scream": None, "lotsHowl": HOWL, "lotsHowlCasts": {"type": "CASTS", "val": 99}},
  # Psycho-empaths: the Paradoxical Shot of 1.2.0 (user, 26.12); it needs no distance penalty
  "n_6lvl_empat_up": {
    "paradoxicalShots": {"type": "PARADOXICAL_SHOTS", "icon": "nevermore/icons/bonuses/lvl6Bonus",
                         "description": "{Paradoxical Shot}\nDeals +10% damage for every square beyond the first 4 squares to the target when shooting (up to +50%)."},
    "noDistancePenalty": {"type": "NO_DISTANCE_PENALTY"}},
  "n_4lvl_fantazm_up": {"fireShield": None, "lotsInnerEmber": {
    "type": "LOTS_INNER_EMBER", "val": 10,
    "description": "{Inner Ember}\nEvery enemy unit that ends its turn next to the stack takes 10 damage for every Phantasm."}}}
ASSET_DIR = "lotsNevermoreClassic"  # old files that 1.2.0 removed or changed go here, under new names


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


def git(*args):
    return subprocess.check_output(["git", "-C", REPO, *args], stderr=subprocess.DEVNULL)


def git_json(rev, path):
    try:
        return load_vcmi_text(git("show", f"{rev}:{path}").decode("utf-8-sig"))
    except subprocess.CalledProcessError:
        return None


def files(rev, key):
    return ["content/" + (f if f.endswith(".json") else f + ".json") for f in git_json(rev, "mod.json").get(key, [])]


def merged(rev, key):
    out = {}
    for f in files(rev, key):
        out.update(git_json(rev, f) or {})
    return out


def tree(rev):
    out = {}
    for line in git("ls-tree", "-r", rev).decode().splitlines():
        meta, path = line.split("\t", 1)
        out[path] = meta.split()[2]
    return out


old_cre, new_cre = merged(OLD, "creatures"), merged(NEW, "creatures")
old_sp, new_sp = merged(OLD, "spells"), merged(NEW, "spells")
own_creatures = set(old_cre) | set(new_cre)
own_spells = set(old_sp) | set(new_sp)
old_tree, new_tree = tree(OLD), tree(NEW)
new_blobs = {}
for p, h in new_tree.items():
    new_blobs.setdefault(h, p)


def asset_key(p):
    """VFS name of a content file: no 'content/<root>/' and no extension, lower case"""
    p = p[len("content/"):] if p.startswith("content/") else p
    p = p.split("/", 1)[1] if "/" in p else p
    return os.path.splitext(p)[0].lower()


old_assets = {asset_key(p): p for p in old_tree if p.startswith("content/") and not p.startswith("content/config")}
copied = {}  # old path -> path in our mod (VFS name)


def asset(ref):
    """reference to an old file, as a path that exists with the 1.1.1 content"""
    key = os.path.splitext(ref)[0].lower()
    src = old_assets.get(key)
    if not src:
        return ref  # not a file of the town (core sound etc.)
    blob = old_tree[src]
    same = new_blobs.get(blob)
    if same and asset_key(same) == key:
        return ref  # unchanged in 1.2.0
    if src not in copied:
        root, rest = src.split("/", 2)[1:]  # sprites / data / sounds ..., path inside it
        dst = f"content/{root}/{ASSET_DIR}/{rest}"
        os.makedirs(os.path.join(OUT, os.path.dirname(dst)), exist_ok=True)
        open(os.path.join(OUT, dst), "wb").write(git("cat-file", "blob", blob))
        copied[src] = os.path.splitext(f"{ASSET_DIR}/{rest}")[0]
    return copied[src] + os.path.splitext(ref)[1]


def fix(v, assets=True):
    if isinstance(v, dict):
        return {k: fix(x, assets) for k, x in v.items()}
    if isinstance(v, list):
        return [fix(x, assets) for x in v]
    if isinstance(v, str):
        m = re.fullmatch(r"(spell|creature)\.([A-Za-z0-9_]+)", v)
        if m and ((m[1] == "spell" and m[2] in own_spells) or (m[1] == "creature" and m[2] in own_creatures)):
            return f"{SCOPE}:{v}"
        if v in own_creatures:
            return f"{SCOPE}:{v}"
        if assets and ("/" in v or re.search(r"\.(def|bmp|png|wav|json|pcx)$", v, re.I)):
            return asset(v)
    return v


def replace(old, new, assets=True):
    """patch that turns `new` into `old` (VCMI merges objects, so keys only in `new` get null)"""
    if isinstance(old, dict) and isinstance(new, dict):
        out = {k: replace(v, new.get(k), assets) for k, v in old.items()}
        for k in new:
            if k not in old:
                out[k] = None
        return out
    return fix(old, assets)


# --- creatures
cre_patch = {}
for cid, old in old_cre.items():
    new = new_cre.get(cid, {})
    if cid in KEEP_NEW_LOOK:
        old = {k: v for k, v in old.items() if k not in ("graphics", "sound")}
        new = {k: v for k, v in new.items() if k not in ("graphics", "sound")}
    if cid in KEEP_NEW_ABILITIES:
        old = {k: v for k, v in old.items() if k != "abilities"}
        new = {k: v for k, v in new.items() if k != "abilities"}
    patch = replace(old, new)
    if cid in EXTRA_ABILITIES:
        patch.setdefault("abilities", {}).update(EXTRA_ABILITIES[cid])
    cre_patch[f"{SCOPE}:{cid}"] = patch

# Redcaps / Bloody Caps: the 1.2.0 level-2 units, now our own creatures (alternative level-2 dwelling)
REDCAPS = {"n_2lvl_screamer": "lotsRedcap", "n_2lvl_screamer_up": "lotsRedcapUp"}


def redcap(v):
    if isinstance(v, dict):
        return {k: redcap(x) for k, x in v.items()}
    if isinstance(v, list):
        return [redcap(x) for x in v]
    if isinstance(v, str):
        for old_id, new_id in REDCAPS.items():
            if v in (old_id, f"creature.{old_id}"):
                return v.replace(old_id, new_id)
        return fix(v, assets=False)
    return v


new_units = {}
for old_id, new_id in REDCAPS.items():
    d = redcap(json.loads(json.dumps(new_cre[old_id])))
    d["faction"] = f"{SCOPE}:nevermore"
    new_units[new_id] = d

# --- creature spells of 1.1.1
sp_patch = {}
for sid, old in old_sp.items():
    new = new_sp.get(sid)
    if new is not None and json.dumps(new, sort_keys=True) != json.dumps(old, sort_keys=True):
        sp_patch[f"{SCOPE}:{sid}"] = replace(old, new)

# Howling: the Scream of 1.2.0 with our script (the one of the town works only for its level-3 units)
sp_patch.pop(f"{SCOPE}:n_Scream", None)
howl = json.loads(json.dumps(new_sp["n_Scream"]))
for lvl in howl.get("levels", {}).values():
    for eff in lvl.get("battleEffects", {}).values():
        if eff.get("type") == "howl":
            eff["type"] = "lotsHowl"
own_spells_new = {"lotsHowl": howl}
os.makedirs(os.path.join(OUT, "content", "scripts", "combat"), exist_ok=True)
shutil.copy(os.path.join(os.path.dirname(os.path.abspath(__file__)), "nevermore-classic-extra", "lotsHowl.lua"),
            os.path.join(OUT, "content", "scripts", "combat", "lotsHowl.lua"))
scripts = {"lotsHowl": {"implements": "spellEffect", "script": "combat/lotsHowl.lua", "patches": [],
                        "schema": {"properties": {"type": {}}, "additionalProperties": False}}}

# --- the town
old_b = git_json(OLD, "content/config/nevermore/town/buildings.json")["nevermore"]["town"]["buildings"]
new_b = git_json(NEW, "content/config/nevermore/town/buildings.json")["nevermore"]["town"]["buildings"]
new_s = git_json(NEW, "content/config/nevermore/town/structures.json")["nevermore"]["town"]["structures"]
old_s = git_json(OLD, "content/config/nevermore/town/structures.json")["nevermore"]["town"]["structures"]
new_f = git_json(NEW, "content/config/nevermore/town/faction.json")["nevermore"]["town"]

buildings = {}
for k in ("dwellingLvl2", "dwellingUpLvl2", "dwellingLvl3", "dwellingUpLvl3", "dwellingLvl5B", "dwellingUpLvl5B"):
    buildings[k] = replace(old_b[k], new_b[k], assets=False)
buildings["dwellingLvl2"]["requires"] = ["allOf", ["dwellingLvl1"], ["noneOf", ["dwellingLvl2B"]]]
nb2, nbu2 = new_b["dwellingLvl2"], new_b["dwellingUpLvl2"]
buildings["dwellingLvl2B"] = {"id": 45, "name": nb2["name"], "description": nb2["description"], "cost": nb2["cost"],
                              "requires": ["allOf", ["dwellingLvl1"], ["noneOf", ["dwellingLvl2"]]]}
buildings["dwellingUpLvl2B"] = {"id": 52, "name": nbu2["name"], "description": nbu2["description"], "cost": nbu2["cost"],
                                "upgrades": "dwellingLvl2B", "requires": ["allOf", ["dwellingLvl2B"], ["blacksmith"]]}

HANDS_POS = (195, 245)  # a free place of the 1.2.0 town screen
structures = {
    # Screamers: their 1.1.1 building is the 1.2.0 level-3 one
    "dwellingLvl2": dict(new_s["dwellingLvl3"]), "dwellingUpLvl2": dict(new_s["dwellingUpLvl3"]),
    # Redcaps keep their 1.2.0 building
    "dwellingLvl2B": dict(new_s["dwellingLvl2"]), "dwellingUpLvl2B": dict(new_s["dwellingUpLvl2"]),
}
for k, up in (("dwellingLvl3", False), ("dwellingUpLvl3", True)):
    o = old_s[k]
    structures[k] = {"animation": asset(o["animation"]), "area": asset(o["area"]), "border": asset(o["border"]),
                     "x": HANDS_POS[0], "y": HANDS_POS[1], "z": 1}

creatures = [list(x) for x in new_f["creatures"]]
level2 = [f"{SCOPE}:n_2lvl_screamer", f"{SCOPE}:n_2lvl_screamer_up", "lotsRedcap", "lotsRedcapUp"]
hall = [[list(box) for box in row] for row in new_f["hallSlots"]]
hall[2].append(["dwellingLvl2B", "dwellingUpLvl2B"])  # the row of the special buildings (3 of them)
town = {f"{SCOPE}:nevermore": {"town": {
    "hallBackground": f"{ASSET_DIR}/hall",  # the hall of 1.2.0 with four boxes in every row (rows 2 and 3 have four now)
    "creatures": {"modify@2": level2},
    "buildings": buildings,
    "structures": structures,
    "hallSlots": {f"modify@{r + 1}": row for r, row in enumerate(hall) if any(b[0] == "dwellingLvl2B" for b in row)},
}}}

# --- texts: the 1.1.1 Polish translation (1.2.0 has none) + the Redcaps
pl = {}
try:
    for k, v in load_vcmi_text(git("show", f"{OLD}:content/translation/nevermore/polish.json").decode("utf-8-sig")).items():
        if k.startswith(("creatures.", "building.", "spell.", "faction.", "hero.", "skill.", "artifact.")):
            pl[k] = v
except subprocess.CalledProcessError:
    pass
pl.update({
    "creatures.nevermore-town.n_6lvl_empat_up.bonus.paradoxicalShots": "{Paradoksalny strzał}\nZadaje +10% obrażeń za każde pole ponad pierwsze 4 pola do celu przy strzale (do +50%).",
    "creatures.nevermore-town.n_4lvl_fantazm_up.bonus.lotsInnerEmber": "{Wewnętrzny żar}\nKażda wroga jednostka, która zakończy turę obok oddziału, otrzymuje 10 obrażeń za każdego Fantazmata.",
    "creatures.legacy-of-the-silence.town-tweaks.nevermore-classic.lotsRedcap.name.singular": "Czerwony Kaptur",
    "creatures.legacy-of-the-silence.town-tweaks.nevermore-classic.lotsRedcap.name.plural": "Czerwone Kaptury",
    "creatures.legacy-of-the-silence.town-tweaks.nevermore-classic.lotsRedcapUp.name.singular": "Krwawy Kaptur",
    "creatures.legacy-of-the-silence.town-tweaks.nevermore-classic.lotsRedcapUp.name.plural": "Krwawe Kaptury",
    "building.legacy-of-the-silence.town-tweaks.nevermore-classic.nevermore.dwellingLvl2B.name": "Przeklęte Bagno",
    "building.legacy-of-the-silence.town-tweaks.nevermore-classic.nevermore.dwellingLvl2B.description": "Przeklęte Bagno służy do rekrutacji Czerwonych Kapturów.",
    "building.legacy-of-the-silence.town-tweaks.nevermore-classic.nevermore.dwellingUpLvl2B.name": "Ulepsz. Przeklęte Bagno",
    "building.legacy-of-the-silence.town-tweaks.nevermore-classic.nevermore.dwellingUpLvl2B.description": "Ulepszone Przeklęte Bagno służy do rekrutacji Krwawych Kapturów.",
})

cfg = os.path.join(OUT, "content", "config", "lots", "nevermoreClassic")
os.makedirs(cfg, exist_ok=True)
pl.update({
    "spell.legacy-of-the-silence.town-tweaks.nevermore-classic.lotsHowl.name": "Wycie",
    "creatures.nevermore-town.n_2lvl_screamer.bonus.lotsHowl": "{Wycie}\nMoże rozrzucić pobliskie wrogie istoty.",
    "creatures.nevermore-town.n_2lvl_screamer_up.bonus.lotsHowl": "{Wycie}\nMoże rozrzucić pobliskie wrogie istoty.",
})
for name, data in (("creatures", cre_patch), ("newCreatures", new_units), ("spells", sp_patch), ("newSpells", own_spells_new),
                   ("scripts", scripts), ("town", town), ("polish", pl)):
    json.dump(data, open(os.path.join(cfg, name + ".json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
json.dump({
    "name": "Rift: classic units",
    "description": "The Rift (Nevermore) units as in version 1.1.1; the Redcaps become an alternative level-2 dwelling.",
    "polish": {"name": "Rift: dawne jednostki",
               "description": "Jednostki miasta Rift (Nevermore) jak w wersji 1.1.1: Krzykacze na 2. poziomie, Dłonie na 3.; Czerwone Kaptury jako alternatywne siedlisko 2. poziomu. Wygląd 6. poziomu z nowej wersji.",
               "translations": ["config/lots/nevermoreClassic/polish.json"]},
    "version": "0.1.0", "author": "Legacy of the Silence port", "modType": "Creatures",
    "depends": [SCOPE],
    "softDepends": ["hota", "hirki-plus-patch", "ultimate-balance", "creatures-hidden-potential",
                    "legacy-of-the-silence.mod-fixes", "tears-of-ashan2"],
    "creatures": ["config/lots/nevermoreClassic/newCreatures.json", "config/lots/nevermoreClassic/creatures.json"],
    "spells": ["config/lots/nevermoreClassic/newSpells.json", "config/lots/nevermoreClassic/spells.json"],
    "scripts": ["config/lots/nevermoreClassic/scripts.json"],
    "factions": ["config/lots/nevermoreClassic/town.json"],
}, open(os.path.join(OUT, "mod.json"), "w", encoding="utf-8"), ensure_ascii=False, indent="\t")
print(len(cre_patch), "creatures,", len(new_units), "new,", len(sp_patch), "spells,", len(copied), "old files,", len(pl), "texts")
