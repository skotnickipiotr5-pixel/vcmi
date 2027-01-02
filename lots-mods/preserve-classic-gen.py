"""Preserve (the user, 2.01): the units of the old LotS Preserve (the Classic Woodlands generation of preserve-town,
Forgotten Fields) as alternative dwellings of levels 2-7 of the Forest Reborn town. Classic stats and graphics
(copied under lots/preserveClassic so they do not clash with the modern files of the same names).
Usage: python3 preserve-classic-gen.py OUTDIR"""
import copy, json, os, re, sys, zipfile
sys.path.insert(0, '/tmp/nt')
from lj import loads  # noqa: E402

U = '/mnt/user-data/uploads/vcmi-lots/Mods/preserve-town/'
OUT = sys.argv[1] if len(sys.argv) > 1 else 'preserve-classic'
SCOPE = 'legacy-of-the-silence.town-tweaks.preserve-classic'
MOD = 'preserve-town.modern'
PREFIX = 'lots/preserveClassic/'

zc = zipfile.ZipFile(U + 'Mods/classic/content.zip')
zm = zipfile.ZipFile(U + 'Mods/modern/content.zip')
CL = {n.lower(): n for n in zc.namelist()}
ML = {n.lower() for n in zm.namelist()}

LINES = {2: ('treelurker', 'caveleaper'), 3: ('magiceye', 'misfortuneeye'), 4: ('foxdruid', 'highdruid'),
         5: ('hippogryph', 'grimhippo'), 6: ('fairybear', 'mysticalbear'), 7: ('treant', 'ancienttreant')}
NEW = {old: 'lotsPc' + old[0].upper() + old[1:] for line in LINES.values() for old in line}


def dwelling_id(level, index):
    return 1000 + level - 1 if index == 6 else 30 + 7 * index + level - 1


assets = {}  # path in our content -> bytes


def relocate(path, kind):
    """a classic asset: copied under PREFIX; a file only in the base mod keeps its path"""
    key = (kind + '/' + path).lower()
    hit = [n for n in CL if n == key or n.endswith('/' + key) or n == key.replace('.def', '.json')]
    if not hit:
        return path
    src = CL[hit[0]]
    new = PREFIX + path
    assets[kind + '/' + new] = zc.read(src)
    if src.lower().endswith('.json'):  # a json sprite set: its frames too
        d = json.loads(zc.read(src).decode('utf-8-sig'))
        base = d.get('basepath', '')
        for seq in d.get('sequences', []):
            for f in seq.get('frames', []):
                fsrc = CL.get((kind + '/' + base + f).lower())
                if fsrc:
                    assets[kind + '/' + PREFIX + base + f] = zc.read(fsrc)
        if base:
            d['basepath'] = PREFIX + base
            assets[kind + '/' + new] = json.dumps(d).encode()
    return new


creatures, pl, spells = {}, {}, {}
plsrc = loads(zc.read('translation/preserve/polish.json').decode('utf-8-sig'))
for level, line in LINES.items():
    for old in line:
        c = loads(zc.read(CL[f'config/preserve/creatures/{old}.json']).decode('utf-8-sig'))[old]
        c = copy.deepcopy(c)
        c['faction'] = f'{MOD}:preserve'
        c['upgrades'] = [NEW[u] for u in c.get('upgrades') or []]
        g = c['graphics']
        for k in ('animation', 'map', 'iconSmall', 'iconLarge', 'mapAttackFromLeft', 'mapAttackFromRight'):
            if g.get(k):
                g[k] = relocate(g[k], 'sprites')
        if isinstance(g.get('missile'), dict) and g['missile'].get('projectile'):
            g['missile']['projectile'] = relocate(g['missile']['projectile'], 'sprites')
        for k, v in (c.get('sound') or {}).items():
            c['sound'][k] = relocate(v, 'sounds')
        for v in (c.get('abilities') or {}).values():
            if not isinstance(v, dict):
                continue
            sub = v.get('subtype')
            if sub in ('spell.symbiosis', 'spell.wolverineHeart'):
                v['subtype'] = 'spell.lotsPc' + sub.split('.')[1][0].upper() + sub.split('.')[1][1:]
            elif sub in ('spell.summonRaven', 'spell.scout'):
                v['subtype'] = f'{MOD}:{sub}'
        creatures[NEW[old]] = c
        for key in ('name.singular', 'name.plural', 'description'):
            t = plsrc.get(f'creatures.preserve-town.classic.{old}.{key}')
            if t:
                pl[f'creatures.{SCOPE}.{NEW[old]}.{key}'] = t
        for k in (c.get('abilities') or {}):
            t = plsrc.get(f'creatures.preserve-town.classic.{old}.bonus.{k}')
            if t:
                pl[f'creatures.{SCOPE}.{NEW[old]}.bonus.{k}'] = t

# the user, 2.01: the abilities of the LotS Preserve units (LotS creature windows; level 3 has no LotS counterpart -
# the LotS Bees / Hornets are other creatures - and keeps its classic abilities)
LOTS_ABILITIES = {
    'treelurker': {},
    'caveleaper': {'retaliateTwice': {'type': 'ADDITIONAL_RETALIATION', 'val': 1}},
    'foxdruid': {'shooter': {'type': 'SHOOTER'}},
    'highdruid': {'shooter': {'type': 'SHOOTER'}},
    'hippogryph': {'flying': {'type': 'FLYING'}},
    'grimhippo': {'flying': {'type': 'FLYING'}, 'killExtraTurn': {'type': 'LOTS_KILL_EXTRA_TURN'}},
    # the user, 2.01: level 7 keeps the classic abilities
}
# level 3 upgraded (the user, 2.01): its classic abilities and a 15% chance of Paralysis, as the LotS Hornets
creatures[NEW['misfortuneeye']]['abilities']['lotsParalyze'] = {
    'type': 'SPELL_AFTER_ATTACK', 'subtype': 'spell.paralyze', 'val': 15, 'addInfo': [1, 0]}
# level 6 (the user, 2.01): the Furbolg and the Mystical Furbolg keep their classic abilities, without ignoring the
# target's Defense, and ignore 15% / 30% of the enemy's Attack instead; a second upgrade (Ancient Furbolg) has the
# LotS abilities (+10 Defense per Defend, unlimited retaliation), also ignoring 30% of the enemy's Attack
bear, mystic = creatures[NEW['fairybear']], creatures[NEW['mysticalbear']]
ancient = copy.deepcopy(mystic)
for c, val in ((bear, 15), (mystic, 30)):
    c['abilities'].pop('reduceDefence', None)
    c['abilities']['lotsIgnoreAttack'] = {'type': 'ENEMY_ATTACK_REDUCTION', 'val': val}
ancient['abilities'] = {'defendGrowth': {'type': 'LOTS_DEFEND_GROWTH', 'val': 10},
                        'unlimitedRetaliation': {'type': 'UNLIMITED_RETALIATIONS'},
                        'lotsIgnoreAttack': {'type': 'ENEMY_ATTACK_REDUCTION', 'val': 30}}
ancient['name'] = {'singular': 'Ancient Furbolg', 'plural': 'Ancient Furbolgs'}
ancient.pop('description', None)
creatures['lotsPcAncientbear'] = ancient
NEW['ancientbear'] = 'lotsPcAncientbear'
bear['upgrades'] = [NEW['mysticalbear'], 'lotsPcAncientbear']
pl[f'creatures.{SCOPE}.lotsPcAncientbear.name.singular'] = 'Pradawny Furbolg'
pl[f'creatures.{SCOPE}.lotsPcAncientbear.name.plural'] = 'Pradawne Furbolgi'
for k in [k for k in pl if k.startswith(f'creatures.{SCOPE}.{NEW["fairybear"]}.bonus.reduceDefence')
          or k.startswith(f'creatures.{SCOPE}.{NEW["mysticalbear"]}.bonus.reduceDefence')]:
    del pl[k]
for old, abilities in LOTS_ABILITIES.items():
    c = creatures[NEW[old]]
    c['abilities'] = abilities
    for k in [k for k in pl if k.startswith(f'creatures.{SCOPE}.{NEW[old]}.bonus.') or k == f'creatures.{SCOPE}.{NEW[old]}.description']:
        del pl[k]

# the two classic spells that name their casters
for f, key in (('symbiosis', 'symbiosis'), ('wolverineHeart', 'wolverineHeart')):
    s = loads(zc.read(CL[f'config/preserve/newoldspells/{f}.json'.lower()]).decode('utf-8-sig'))[key]
    txt = json.dumps(s)
    for old, new in NEW.items():
        txt = txt.replace(f'preserve-town.classic:creature.{old}"', f'{SCOPE}:creature.{new}"')
    s = json.loads(txt)
    for part in ('animation',):
        for v in s.get(part, {}).get('affect', []):
            if isinstance(v, dict) and v.get('defName'):
                v['defName'] = relocate(v['defName'], 'sprites')
            elif isinstance(v, str):
                pass
    spells['lotsPc' + key[0].upper() + key[1:]] = s

# ---- the town: levels 2-7 get the classic line as the alternative dwelling (upgrade numbers 2 and 3)
t = loads(zm.read('config/preserve/town.json').decode('utf-8-sig'))['preserve']['town']
b, st = t['buildings'], t['structures']
ALT = {lv: (f'lotsDwellingLvl{lv}B', f'lotsDwellingUpLvl{lv}B') for lv in LINES}
NAMES = {2: ('Lurker Thicket', 'Gąszcz Tropicieli'), 3: ('Wasp Nest', 'Gniazdo Os'), 4: ('Fox Grove', 'Lisi Gaj'),
         5: ('Hippogryph Cliff', 'Urwisko Hipogryfów'), 6: ('Furbolg Cave', 'Jaskinia Furbolgów'),
         7: ('Treant Glade', 'Polana Driantów')}
# the alternative costs a bit differently, also in rare resources (the user)
RARE = {2: 'mercury', 3: 'sulfur', 4: 'gems', 5: 'crystal', 6: 'mercury', 7: 'crystal'}


def either(req):
    if isinstance(req, list) and len(req) == 1 and isinstance(req[0], str):
        m = re.fullmatch(r'dwellingLvl([2-7])', req[0])
        if m:
            return ['anyOf', [req[0]], [ALT[int(m.group(1))][0]]]
        m = re.fullmatch(r'dwellingUpLvl([2-7])', req[0])
        if m:
            return ['anyOf', [req[0]], [ALT[int(m.group(1))][1]]]
        return req
    if isinstance(req, list) and req and req[0] in ('allOf', 'anyOf', 'noneOf'):
        return [req[0]] + [either(x) for x in req[1:]]
    if isinstance(req, list) and len(req) == 1 and isinstance(req[0], str):
        return req
    return req


def alt_cost(cost, level):
    c = dict(cost)
    rare = RARE[level]
    moved = 0
    for r in ('mercury', 'sulfur', 'crystal', 'gems'):
        if r in c and r != rare:
            moved += c.pop(r)
    c[rare] = c.get(rare, 0) + max(moved, 3 if level >= 4 else 2)
    c['gold'] = c.get('gold', 0) + (100 * level)
    return c


def norm_req(req):
    if isinstance(req, list) and req and isinstance(req[0], str) and req[0] not in ('allOf', 'anyOf', 'noneOf'):
        return ['allOf', req] if len(req) == 1 else ['allOf'] + [[x] for x in req]
    return req


buildings, structures = {}, {}
for lv, (base, up) in ALT.items():
    d, du = b[f'dwellingLvl{lv}'], b[f'dwellingUpLvl{lv}']
    rb = either(norm_req(d.get('requires', [])))
    c0, c1 = creatures[NEW[LINES[lv][0]]], creatures[NEW[LINES[lv][1]]]
    buildings[f'dwellingLvl{lv}'] = {'requires': ['allOf', rb, ['noneOf', [base]]] if d.get('requires') else ['noneOf', [base]]}
    buildings[base] = {'id': dwelling_id(lv, 2), 'name': NAMES[lv][0],
                       'description': f"Allows you to recruit {c0['name']['plural']}.",
                       'cost': alt_cost(d['cost'], lv),
                       'requires': ['allOf', rb, ['noneOf', [f'dwellingLvl{lv}']]] if d.get('requires') else ['noneOf', [f'dwellingLvl{lv}']]}
    bu = {'id': dwelling_id(lv, 3), 'name': 'Upg. ' + NAMES[lv][0],
          'description': f"Allows you to recruit {c1['name']['plural']}.",
          'cost': alt_cost(du['cost'], lv), 'upgrades': base}
    if du.get('requires'):
        bu['requires'] = either(norm_req(du['requires']))
    buildings[up] = bu
    if du.get('requires') and either(norm_req(du['requires'])) != norm_req(du['requires']):
        buildings[f'dwellingUpLvl{lv}'] = {'requires': either(norm_req(du['requires']))}
    structures[base] = st[f'dwellingLvl{lv}']
    structures[up] = st[f'dwellingUpLvl{lv}']
    for sc in (SCOPE, MOD):
        pl[f'building.{sc}.preserve.{base}.name'] = NAMES[lv][1]
        pl[f'building.{sc}.preserve.{up}.name'] = 'Ulepszony ' + NAMES[lv][1] if lv in (4,) else 'Ulepszone ' + NAMES[lv][1] if lv in (2, 3, 5) else 'Ulepszona ' + NAMES[lv][1]
        pl[f'building.{sc}.preserve.{base}.description'] = 'Pozwala rekrutować: ' + pl[f'creatures.{SCOPE}.{NEW[LINES[lv][0]]}.name.plural'] + '.'
        pl[f'building.{sc}.preserve.{up}.description'] = 'Pozwala rekrutować: ' + pl[f'creatures.{SCOPE}.{NEW[LINES[lv][1]]}.name.plural'] + '.'
for bid, v in b.items():
    if bid.startswith('dwelling') or not isinstance(v, dict) or not v.get('requires'):
        continue
    r = either(norm_req(v['requires']))
    if r != norm_req(v['requires']):
        buildings[bid] = {'requires': r}

hall = []
for row in t['hallSlots']:
    boxes = []
    for box in row:
        m = re.fullmatch(r'dwellingLvl([2-7])', box[0]) if box else None
        boxes.append(box + list(ALT[int(m.group(1))]) if m else box)
    hall.append(boxes)
town_creatures = {f'modify@{lv}': [f'{MOD}:{line_old}' for line_old in t['creatures'][lv - 1]] +
                  [f'{SCOPE}:{NEW[o]}' for o in LINES[lv]] for lv in LINES}
town_creatures['modify@6'].append(f'{SCOPE}:lotsPcAncientbear')
buildings['lotsDwellingUp2Lvl6B'] = {'id': dwelling_id(6, 4), 'name': 'Upg. Furbolg Cave',
                                    'description': 'Allows you to recruit Ancient Furbolgs.', 'mode': 'auto',
                                    'upgrades': 'lotsDwellingLvl6B', 'requires': ['allOf', ['lotsDwellingUpLvl6B']]}
structures['lotsDwellingUp2Lvl6B'] = dict(st['dwellingUpLvl6'], hidden=True, builds='lotsDwellingUpLvl6B')
for sc in (SCOPE, MOD):
    pl[f'building.{sc}.preserve.lotsDwellingUp2Lvl6B.name'] = 'Ulepszona Jaskinia Furbolgów'
    pl[f'building.{sc}.preserve.lotsDwellingUp2Lvl6B.description'] = 'Pozwala rekrutować: Pradawne Furbolgi.'
towns = {f'{MOD}:preserve': {'town': {'creatures': town_creatures, 'buildings': buildings, 'structures': structures,
                                       'hallSlots': hall, 'lotsHallAlternatives': [v[0] for v in ALT.values()]}}}

cfg = os.path.join(OUT, 'content', 'config', 'lots', 'preserve-classic')
os.makedirs(cfg, exist_ok=True)
for fn, data in (('creatures.json', creatures), ('towns.json', towns), ('spells.json', spells), ('polish.json', pl)):
    json.dump(data, open(os.path.join(cfg, fn), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
with zipfile.ZipFile(os.path.join(OUT, 'Content.zip'), 'w', zipfile.ZIP_DEFLATED) as z:
    for p, data in sorted(assets.items()):
        z.writestr(p, data)
json.dump({
    'name': 'Preserve: the LotS units',
    'description': 'The units of the old LotS Preserve (Classic Woodlands) as alternative dwellings of levels 2-7 '
                   'of the Forest Reborn Preserve. Needs the LotS fork of VCMI.',
    'polish': {'name': 'Rezerwat: jednostki LotS',
               'description': 'Jednostki starego Rezerwatu z LotS (Classic Woodlands) jako alternatywne siedliska '
                              'poziomów 2-7 Rezerwatu Forest Reborn. Wymaga wersji VCMI z LotS.',
               'translations': ['config/lots/preserve-classic/polish.json']},
    'version': '0.1.0', 'author': 'Legacy of the Silence port', 'modType': 'Town',
    'depends': ['preserve-town', MOD],
    'softDepends': ['legacy-of-the-silence.level8', 'legacy-of-the-silence.town-tweaks.preserve-wolves'],
    'creatures': ['config/lots/preserve-classic/creatures.json'],
    'factions': ['config/lots/preserve-classic/towns.json'],
    'spells': ['config/lots/preserve-classic/spells.json'],
}, open(os.path.join(OUT, 'mod.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
print(len(creatures), 'creatures,', len(assets), 'assets')
