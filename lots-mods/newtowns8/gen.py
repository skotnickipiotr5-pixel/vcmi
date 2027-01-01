"""8th level for the new towns (the user, 27.12; stats approved, prices of levels 6-7 differentiated).

AoM towns: the levels 6-7 lines move up to their slot levels, the last line keeps its first upgrade alone as the
8th level with the abilities of the second upgrade too. Atlantis, Summit, Xel, Sanctuary, Grod get an 8th level,
Citadel the T-Rex of the Factory; the Factory gets the Devourer of the Lost Factory as its 8th level, the
Dreadnoughts and Juggernauts back on level 7 and the Technomages as an alternative level-6 dwelling."""
import copy, json, os, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, '/tmp/nt')
from lj import load, loads  # noqa: E402
import stats  # noqa: E402

U = '/mnt/user-data/uploads/vcmi-lots/Mods/'
OUT = sys.argv[1]
LOST_DIR = os.environ.get('LOST_DIR', '/mnt/user-data/uploads/vcmi-lots/Mods/vcmi-lost-factory')
SUB = 'newtowns-level8'
SCOPE = 'legacy-of-the-silence.town-tweaks.' + SUB
# the user, 1.01: levels 5 and 6 of the AoM towns with H3 health and prices (the shield bearers a bit more health)
T56 = {}
for _line in """aom-norse:aomNorValkyrie 45 500|aom-norse:aomNorValkyrieShield 55 650|aom-norse:aomNorValkyrieChooser 55 650
aom-norse:aomNorKraken 95 1000|aom-norse:aomNorKrakenAbyss 130 1300|aom-norse:aomNorKrakenStorm 100 1300
aom-aztec:aomAztAhuizotl 45 500|aom-aztec:aomAztAhuizDeep 60 650|aom-aztec:aomAztAhuizThorn 50 650
aom-aztec:aomAztButterfly 95 1000|aom-aztec:aomAztButterflyBlade 120 1300|aom-aztec:aomAztButterflyStar 110 1300
aom-egyptian:aomEgyRoc 45 500|aom-egyptian:aomEgyRocStorm 50 650|aom-egyptian:aomEgyRocOracle 60 650
aom-egyptian:aomEgyScarab 95 1000|aom-egyptian:aomEgyScarabGold 125 1300|aom-egyptian:aomEgyScarabCrusher 105 1300
aom-greek:aomGreLion 45 500|aom-greek:aomGreLionGold 60 650|aom-greek:aomGreLionRoar 50 650
aom-greek:aomGreSiren 95 1000|aom-greek:aomGreSirenSong 125 1300|aom-greek:aomGreSirenFang 105 1300
aom-shenzhou:aomChiChiwen 55 500|aom-shenzhou:aomChiChiwenRidge 65 650|aom-shenzhou:aomChiChiwenFire 65 650
aom-shenzhou:aomChiQilin 95 1000|aom-shenzhou:aomChiQilinAuspice 130 1300|aom-shenzhou:aomChiQilinFlame 100 1300
aom-takamagahara:aomJapUmibozu 55 500|aom-takamagahara:aomJapUmiNyudo 60 650|aom-takamagahara:aomJapKuroBozu 70 650
aom-takamagahara:aomJapShinigami 95 1000|aom-takamagahara:aomJapShinigamiRevenant 120 1300|aom-takamagahara:aomJapShinigamiVengeful 110 1300""".replace("\n", "|").split("|"):
    _cid, _hp, _gold = _line.split()
    T56[_cid] = (int(_hp), int(_gold))
RARE = ["mercury", "sulfur", "crystal", "gems"]
DWELLING8_COST = {"gold": 30000, "wood": 40, "ore": 40, "mercury": 25, "sulfur": 25, "crystal": 25, "gems": 25}

FACTION_FILE = {'aom-norse': 'Content/config/faction.json', 'aom-aztec': 'Content/config/faction.json',
                'aom-egyptian': 'Content/config/faction.json', 'aom-greek': 'Content/config/faction.json',
                'aom-shenzhou': 'Content/config/faction.json', 'aom-takamagahara': 'Content/config/faction.json'}
TOWN_KEY = {'aom-norse': 'aomNorse', 'aom-aztec': 'aomAztec', 'aom-egyptian': 'aomEgyptian', 'aom-greek': 'aomGreek',
            'aom-shenzhou': 'aomChinese', 'aom-takamagahara': 'aomJapanese'}
# rare resource of the 8th-level creature: one the town's Resource Silo does not give
RES8 = {'aom-norse': 'gems', 'aom-aztec': 'sulfur', 'aom-egyptian': 'sulfur', 'aom-greek': 'mercury',
        'aom-shenzhou': 'crystal', 'aom-takamagahara': 'mercury'}

# towns without an 8th level: town, creature, source stats, rare resource, (dwelling EN, PL), creature names PL
APPEND = {
    'aom-atlantean:aomAtlantean': ('aom-greek:aomGreColossus', 'aomGreColossus', 'mercury',
                                   ('Bronze Foundry', 'Odlewnia z Brązu'), None),
    'summit-town:summit': ('aom-shenzhou:aomChiXingtian', 'aomChiXingtian', 'gems',
                           ('Headless Shrine', 'Chram Bezgłowego'), None),
    'h75-xel:h75Xel': ('h75-xel:h75XelColossus', 'h75XelColossus', 'sulfur',
                       ('Colossus Assembly', 'Montownia Kolosa'), None),
    # the user, 1.01: Bushi Jinja goes back to level 7 (Sanctuary rework); the H7 Kraken is the 8th level
    'toa-sanctuary-town:sanctuary': ('heroes-memorial.h7:h7NeutralKraken', 'h7NeutralKraken', 'gems',
                                     ('Kraken Grotto', 'Grota Krakena'), ('Kraken', 'Krakeny')),
    # the user, 1.01: no Kraken; the Rat King (new neutral of grod-town 0.44) takes the 8th level for now
    'grod-town:grod': ('grod-town:ratKing', 'ratKing', 'gems',
                       ("Popiel's Tower", 'Wieża Popiela'), None),
}
EXTRA_MEM = {'h7NeutralBushi': 'heroes-memorial.h7:h7NeutralBushi', 'h7NeutralKraken': 'heroes-memorial.h7:h7NeutralKraken'}


def src_stats(key):
    if key == 'ratKing':
        return load(U + 'grod-town/content/config/grod/creatures.json')['ratKing']
    if key in EXTRA_MEM:
        return stats.MEM[EXTRA_MEM[key]]
    return stats.EXTRA[key]


def power(c):
    return c['hitPoints'] * stats.mid(c) * (1 + 0.04 * (c['attack'] - 20)) * (1 + 0.04 * (c['defense'] - 20))


def differentiate_prices(new):
    """level 6-7 prices around the approved ones, by the strength the line had before the move (the user, 27.12);
    base and upgrades of a line get the same factor, so the base stays the cheaper one"""
    for level in (6, 7):
        lines = [(mod, ids.split()) for mod, ls in stats.AOM.items() for lv, ids in ls.items() if lv == level]
        pw = {mod: sum(power(stats.ALLC[mod][i]) for i in ids[1:]) / 2 for mod, ids in lines}
        avg = sum(pw.values()) / len(pw)
        for mod, ids in lines:
            factor = (pw[mod] / avg) ** 0.7
            for n, i in enumerate(ids):
                price = stats.TARGET[level]['base' if n == 0 else 'upg'][4]
                new[i]['cost'] = {'gold': int(round(price * factor / 50) * 50)}


CAP = {6: 1500, 7: 5000}


def cap_prices(new):
    """(the user, 27.12) no level-6 creature above 1500 gold, no level-7 one above 5000: a dearer line gets the cap and
    loses strength in the measure of its price (power ~ price^(1/0.7)), its damage and health by the same factor"""
    for level in (6, 7):
        for mod, ls in stats.AOM.items():
            ids = ls.get(level, '').split()
            if not ids:
                continue
            up = max(new[i]['cost']['gold'] for i in ids[1:])
            if up <= CAP[level] and new[ids[0]]['cost']['gold'] <= CAP[level]:
                continue
            r = CAP[level] / up
            s = (r ** (1 / 0.7)) ** 0.5
            for k, i in enumerate(ids):
                n = new[i]
                n['damage'] = {'min': max(1, round(n['damage']['min'] * s)), 'max': 0}
                n['damage']['max'] = max(n['damage']['min'], round(new_max(i, new) * s))
                n['hitPoints'] = round(n['hitPoints'] * s / 5) * 5
                if k:
                    n['cost'] = {'gold': CAP[level]}
                else:
                    base = round(stats.TARGET[level]['base'][4] * CAP[level] / stats.TARGET[level]['upg'][4] / 50) * 50
                    n['cost'] = {'gold': int(min(base, round(n['cost']['gold'] * r / 50) * 50))}


_MAX = {}


def new_max(i, new):
    return _MAX.setdefault(i, new[i]['damage']['max'])


def level8_cost(res):
    return {"wood": 0, "ore": 0, **{r: 4 if r == res else 0 for r in RARE}, "gold": 12000}


def either_7(req, alt):
    """a requirement on the level-7 or the (former) 8th-slot dwelling accepts either level-7 dwelling"""
    if req in (['dwellingLvl7'], ['dwellingLvl8']):
        return ['anyOf', ['dwellingLvl7'], [alt]]
    if isinstance(req, list) and req and req[0] in ('allOf', 'anyOf', 'noneOf'):
        return [req[0]] + [either_7(x, alt) for x in req[1:]]
    return req


def dwelling_id(level, index):
    return 1000 + level - 1 if index == 6 else 30 + 7 * index + level - 1


# the 8th levels of the AoM towns (the user, 1.01): (creature, key, (building en, building pl, plural pl[, names pl]))
AOM8 = {
    'aom-norse': ('aom-norse:aomNorNidhogg', 'aomNorNidhogg', ('Root of Yggdrasil', 'Korzeń Yggdrasila', 'Nidhoggi')),
    'aom-aztec': ('aom-aztec:aomAztMictlan', 'aomAztMictlan', ('Gate of Mictlan', 'Brama Mictlanu', 'Mictlantecuhtli')),
    'aom-egyptian': ('aom-egyptian:aomEgyLeviathan', 'aomEgyLeviathan', ('Leviathan Pool', 'Sadzawka Lewiatana', 'Lewiatany')),
    'aom-greek': ('aom-greek:aomGreHydra', 'aomGreHydra', ('Lernaean Marsh', 'Bagna Lerny', 'Hydry')),
    'aom-shenzhou': ('aom-shenzhou:aomChiQiongqi', 'aomChiQiongqi', ('Qiongqi Den', 'Legowisko Qiongqi', 'Qiongqi')),
    'aom-takamagahara': ('aom-shenzhou:aomChiQinglong', 'aomChiQinglong',
                         ('Seiryu Shrine', 'Chram Seiryū', 'Seiryū', ('Seiryū', 'Seiryū'))),
}


def merged_abilities(first, second):
    abil = {}
    have = [(b.get('type'), b.get('subtype')) for b in first.get('abilities', {}).values() if isinstance(b, dict)]
    for k, v in second.get('abilities', {}).items():
        # the same bonus once only (Frost Breath of both titans, the myth markers)
        if isinstance(v, dict) and (v.get('type'), v.get('subtype')) in have and v.get('type') != 'BATTLE_EVENT_TRIGGER':
            continue
        if k in first.get('abilities', {}):
            if first['abilities'][k] == v:
                continue
            k = k + '_2'
        abil[k] = copy.deepcopy(v)
    return abil


def main():
    creatures, towns, pl, en = {}, {}, {}, {}
    spells = {}
    new = {}
    for mod, lines in stats.AOM.items():
        c = stats.ALLC[mod]
        for level, ids in lines.items():
            ids = ids.split()
            if level < 8:
                for i, n in zip(ids, stats.promote([c[x] for x in ids], level)):
                    new[i] = n
    differentiate_prices(new)
    for i in new:
        new_max(i, new)
    cap_prices(new)
    # the user, 1.01: the native level-7 line (8th slot) is a level-7 alternative to the 7th slot (one hall box,
    # building one blocks the other); the 8th level is a neutral of the pantheon. Levels 5 and 6: H3 health and prices.
    for mod, lines in stats.AOM.items():
        c = stats.ALLC[mod]
        for level, ids in lines.items():
            ids = ids.split()
            if level < 8:
                for i in ids:
                    creatures[f'{mod}:{i}'] = new[i]
        f = load(U + mod + '/' + FACTION_FILE[mod])[TOWN_KEY[mod]]['town']
        b, st = f['buildings'], f['structures']
        r7 = b['dwellingLvl7']['requires']
        alt, alt_up, alt_up2 = 'lotsDwellingLvl7B', 'lotsDwellingUpLvl7B', 'lotsDwellingUp2Lvl7B'
        # the native level-7 line (8th slot) goes to the 7th slot as an alternative dwelling (upgrade numbers 3-5)
        buildings = {
            'dwellingLvl7': {'requires': ['allOf', r7, ['noneOf', [alt]]]},
            alt: dict(b['dwellingLvl8'], id=dwelling_id(7, 3), requires=['allOf', r7, ['noneOf', ['dwellingLvl7']]]),
            alt_up: dict(b['dwellingUpLvl8'], id=dwelling_id(7, 4), upgrades=alt),
            alt_up2: dict(b['dwellingUp2Lvl8'], id=dwelling_id(7, 5), upgrades=alt_up),
        }
        for bid in (alt_up, alt_up2):
            buildings[bid].pop('requires', None)
        for bid, v in b.items():
            if bid.startswith('dwelling') or not v.get('requires'):
                continue
            r = either_7(v['requires'], alt)
            if r != v['requires']:
                buildings[bid] = {'requires': r}
        # the 8th level: the neutral of the town's pantheon (the user, 1.01), the dwelling without a picture of its own
        cid8, key8, names8 = AOM8[mod]
        src = load(U + cid8.split(':')[0] + '/' + 'Content/config/creatures.json')[key8]
        e = stats.eighth(src)
        e.update({'cost': level8_cost(RES8[mod]), 'upgrades': [], 'faction': TOWN_KEY[mod], 'special': False})
        if 'bT_titanize' in src.get('abilities', {}):
            e['abilities'] = {'bT_titanize': None}
        creatures[cid8] = e
        buildings['dwellingLvl8'] = {'name': names8[0], 'description': f"Allows you to recruit {src['name']['plural']}.",
                                     'cost': DWELLING8_COST, 'requires': None, 'lotsRequiresAllDwellings': True}
        buildings['dwellingUpLvl8'] = None
        buildings['dwellingUp2Lvl8'] = None
        structures = {alt: st['dwellingLvl8'], alt_up: st['dwellingUpLvl8'], alt_up2: st.get('dwellingUp2Lvl8'),
                      'dwellingLvl8': None, 'dwellingUpLvl8': None, 'dwellingUp2Lvl8': None}
        pl[f"building.{SCOPE}.{TOWN_KEY[mod]}.dwellingLvl8.name"] = names8[1]
        pl[f"building.{mod}.{TOWN_KEY[mod]}.dwellingLvl8.name"] = names8[1]
        pl[f"building.{mod}.{TOWN_KEY[mod]}.dwellingLvl8.description"] = f"Pozwala rekrutować: {names8[2]}."
        if len(names8) > 3:
            sc, cn = cid8.split(':')
            pl[f"creatures.{sc}.{cn}.name.singular"], pl[f"creatures.{sc}.{cn}.name.plural"] = names8[3]
        hall = []
        for row in f['hallSlots']:
            boxes = []
            for box in row:
                if box and box[0] == 'dwellingLvl8':
                    box = ['dwellingLvl8']
                elif box and box[0] == 'dwellingLvl7':
                    box = box + [alt, alt_up, alt_up2]
                boxes.append(box)
            hall.append(boxes)
        line7, line8 = lines[7].split(), lines[8].split()
        towns[f'{mod}:{TOWN_KEY[mod]}'] = {'town': {
            'creatures': {'modify@7': [f'{mod}:{x}' for x in line7 + line8], 'modify@8': [cid8]},
            'buildings': buildings, 'structures': structures, 'hallSlots': hall, 'lotsHallAlternatives': [alt]}}

    for cid, (hp, gold) in T56.items():
        creatures.setdefault(cid, {}).update({'hitPoints': hp, 'cost': {'gold': gold}})

    for town, (cid, key, res, (bn_en, bn_pl), names_pl) in APPEND.items():
        src = src_stats(key)
        e = stats.eighth(src)
        e.update({'cost': level8_cost(res), 'upgrades': [], 'faction': town.split(':')[1]})
        if key == 'aomChiXingtian':
            e['advMapAmount'] = {'min': 1, 'max': 2}
        if key == 'aomGreColossus':
            # the user, 27.12: Momentum, Unstoppable, Steadfast, Mighty Blow
            e['abilities'] = {
                'lotsMomentum': {'type': 'LOTS_MOMENTUM', 'val': 100},
                'lotsUnstoppable': {'type': 'LOTS_UNSTOPPABLE'},
                'lotsUnstoppableSlow': {'type': 'SPELL_IMMUNITY', 'subtype': 'spell.slow', 'hidden': True},
                'lotsUnstoppableBind': {'type': 'SPELL_IMMUNITY', 'subtype': 'spell.bind', 'hidden': True},
                'lotsUnstoppableParalyze': {'type': 'SPELL_IMMUNITY', 'subtype': 'spell.paralyze', 'hidden': True},
                'lotsSteadfast': {'type': 'LOTS_STEADFAST'},
                'lotsMightyBlow': {'type': 'LOTS_MIGHTY_BLOW', 'val': 50},
            }
        creatures[cid] = e
        faction = town.split(':')[1]
        name_en = src['name']['plural'] if isinstance(src.get('name'), dict) else key
        towns[town] = {'town': {
            'creatures': {'append': [cid]},
            'buildings': {'dwellingLvl8': {'name': bn_en, 'description': f"Allows you to recruit {name_en}.",
                                           'cost': DWELLING8_COST, 'lotsRequiresAllDwellings': True}}}}
        pl[f"building.{SCOPE}.{faction}.dwellingLvl8.name"] = bn_pl
        if names_pl:
            sc, cn = cid.split(':')
            pl[f"creatures.{sc}.{cn}.name.singular"], pl[f"creatures.{sc}.{cn}.name.plural"] = names_pl
            pl[f"building.{SCOPE}.{faction}.dwellingLvl8.description"] = f"Pozwala rekrutować: {names_pl[1]}."

    # the user, 1.01: Gród is called Bagno
    towns['grod-town:grod']['name'] = 'Bagno'
    pl['faction.grod-town.grod.name'] = 'Bagno'

    # Citadel: the T-Rex of the Factory (8th-level stats of the level8 mod, Factory silo crystal: sulfur)
    trex = 'new-monsters-pack.extra-creature-pack:expTRex'
    creatures[trex] = {'faction': 'h75Citadel'}
    towns['h75-citadel:h75Citadel'] = {'town': {
        'creatures': {'append': [trex]},
        'buildings': {'dwellingLvl8': {'name': 'Tyrant Lair', 'description': 'Allows you to recruit T-Rexes.',
                                       'cost': DWELLING8_COST, 'lotsRequiresAllDwellings': True}}}}
    pl[f"building.{SCOPE}.h75Citadel.dwellingLvl8.name"] = 'Legowisko Tyrana'
    pl[f"building.{SCOPE}.h75Citadel.dwellingLvl8.description"] = 'Pozwala rekrutować: T-Reksy.'

    new_towns_sea_wasp(creatures, towns, pl, spells)
    strengthen_eighth(creatures, pl, spells)

    write_factory(creatures, towns, pl)

    cfg = os.path.join(OUT, 'content', 'config', 'lots', SUB)
    os.makedirs(cfg, exist_ok=True)
    json.dump(creatures, open(os.path.join(cfg, 'creatures.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
    json.dump(towns, open(os.path.join(cfg, 'towns.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
    json.dump(pl, open(os.path.join(cfg, 'polish.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
    json.dump(spells, open(os.path.join(cfg, 'spells.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
    whirlpool_sprites(os.path.join(OUT, 'content', 'sprites', 'lots', 'whirlpool'))
    json.dump({
        'name': 'New towns: 8th level',
        'description': 'Age of Mythology towns: the levels 6-7 lines moved up to their levels, the 8th level is the first upgrade of the last line alone, with the abilities of the second upgrade too. 8th levels for Atlantis (Bronze Colossus), Summit (Xingtian), Xel (Xel Colossus), Sanctuary (Kraken), Grod (Rat King), Citadel (T-Rex from the Factory), Atlantis (Sea Monster) and Hive Armada (Wasp Queen). Factory: the Devourer of the Lost Factory as the 8th level, Dreadnoughts and Juggernauts back on level 7, Technomages as an alternative level-6 dwelling to the Watchtower.',
        'polish': {'name': 'Nowe miasta: 8. poziom',
                   'description': 'Miasta Age of Mythology: linie 6.-7. poziomu przeniesione na swoje poziomy, 8. poziom to samo pierwsze ulepszenie ostatniej linii ze zdolnościami także drugiego. 8. poziomy dla Atlantydy (Kolos z Brązu), Szczytu (Xingtian), Xel (Kolos Xel), Sanctuary (Kraken), Bagna (Król Szczurów), Cytadeli (T-Reks z Fabryki), Atlantydy (Potwór Morski) i Armady Roju (Królowa Os). Fabryka: Pożeracz z Lost Factory jako 8. poziom, Pancerniki i Juggernauty z powrotem na 7. poziomie, Technomagowie jako alternatywne siedlisko 6. poziomu obok Wieży Strażniczej.',
                   'translations': [f'config/lots/{SUB}/polish.json']},
        'version': '0.1.0', 'author': 'Legacy of the Silence port', 'modType': 'Creatures',
        'depends': ['aom-norse', 'aom-aztec', 'aom-egyptian', 'aom-greek', 'aom-shenzhou', 'aom-takamagahara', 'aom-atlantean',
                    'summit-town', 'h75-xel', 'h75-citadel', 'toa-sanctuary-town', 'grod-town', 'heroes-memorial.h7',
                    'hota.factory', 'vcmi-lost-factory', 'new-monsters-pack.extra-creature-pack', 'legacy-of-the-silence.level8',
                    'legacy-of-the-silence.town-tweaks.factory-black-hunter', 'atlantis-town-new', 'hive-armada-town',
                    'heroes-memorial.h4', WASPS],
        'softDepends': [RATS],
        'creatures': [f'config/lots/{SUB}/creatures.json'], 'factions': [f'config/lots/{SUB}/towns.json'],
        'spells': [f'config/lots/{SUB}/spells.json'],
        'scripts': [f'config/lots/{SUB}/scripts.json'],
    }, open(os.path.join(OUT, 'mod.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
    print(len(creatures), 'creatures,', len(towns), 'towns')


WASPS = 'new-monsters-pack.kurek-creatures.new-content-for-neutral.wasps'
VORTEX = U + 'aom-atlantean/Content/sprites/aom/atlantean/fx/spVortex/'
SEVEN = [[""], ["TL"], ["TR"], ["L"], ["R"], ["BL"], ["BR"]]


def whirlpool_sprites(out):
    """the AoM vortex as a battlefield obstacle: a spell obstacle is drawn with the bottom-left corner of its picture
    at the bottom-left of its hex, so the whirlpool is anchored at the lower-left hex of the fireball-sized area
    (range BL) and each frame is moved so the swirl sits over the middle hex"""
    from PIL import Image
    os.makedirs(out, exist_ok=True)
    # swirl centre of the AoM frame (95, 180) -> 58 right, 68 up of the anchor (the centre hex is 44 right: closer would cut it); stretched upright to cover the three
    # rows, the light column cut at 190 pixels above the centre
    sx, sy, cx, cy = 0.65, 1.6, 58, 68
    w, h = 124, 200 + cy
    frames = []
    for i in range(15):
        im = Image.open(f'{VORTEX}{i:02d}.png').convert('RGBA')
        im = im.resize((round(im.width * sx), round(im.height * sy)), Image.LANCZOS)
        canvas = Image.new('RGBA', (w, h), (0, 0, 0, 0))
        canvas.paste(im, (cx - round(95 * sx), h - cy - round(180 * sy)), im)
        canvas.save(os.path.join(out, f'{i:02d}.png'))
        frames.append(f'{i:02d}.png')
    # the swirl loops (the first and last frames are its build-up and fade)
    loop = frames[3:13]
    # spell icons: the swirl of a middle frame on dark water
    swirl = Image.open(f'{VORTEX}07.png').convert('RGBA').crop((8, 140, 184, 214))
    for name, size in (('Book', (78, 65)), ('Scroll', (83, 61)), ('Effect', (48, 36)), ('Immune', (58, 64))):
        icon = Image.new('RGBA', size, (12, 30, 58, 255))
        sw = swirl.resize((size[0], max(1, round(swirl.height * size[0] / swirl.width))), Image.LANCZOS)
        icon.alpha_composite(sw, (0, (size[1] - sw.height) // 2))
        icon.save(os.path.join(out, '..', f'whirlpool-icon{name}.png'))
    json.dump({'basepath': 'lots/whirlpool/', 'sequences': [{'group': 0, 'frames': loop}]},
              open(os.path.join(out, '..', 'whirlpool.json'), 'w'), indent='\t')
    json.dump({'basepath': 'lots/whirlpool/', 'sequences': [{'group': 0, 'frames': frames[:4]}]},
              open(os.path.join(out, '..', 'whirlpoolAppear.json'), 'w'), indent='\t')
    json.dump({'basepath': 'lots/whirlpool/', 'sequences': [{'group': 0, 'frames': frames[12:]}]},
              open(os.path.join(out, '..', 'whirlpoolRemove.json'), 'w'), indent='\t')


def whirlpool_spell():
    side = {'range': [["BL"]],
            # the area seen from its lower-left hex: itself, the centre (TR) and the centre's other neighbours
            'shape': [[""], ["R"], ["TR"], ["TL"], ["TR", "TL"], ["TR", "TR"], ["TR", "R"]],
            'animation': 'lots/whirlpool', 'appearAnimation': 'lots/whirlpoolAppear',
            'removalAnimation': 'lots/whirlpoolRemove'}
    # the user, 1.01: the whirlpool did not open when a unit stood in the area - it now covers only the free hexes
    obstacle = {'type': 'obstacle', 'hidden': False, 'passable': False, 'trap': False, 'turnsRemaining': -1,
                'lotsPartial': True, 'attacker': side, 'defender': side}
    desc = ("{Whirlpool}\n\nOnce per battle the Sea Monster opens a whirlpool the size of a Fireball: "
            "nobody can enter it until the end of the battle. Hexes with units or obstacles are left out. At the end of every round it drains 50 HP per Sea Monster (counted when it opens) from every enemy stack next to it, also after the Sea Monsters die. No spell removes it.")
    return {'lotsWhirlpool': {
        'name': 'Whirlpool', 'type': 'combat', 'targetType': 'LOCATION', 'level': 3,
        'school': {'air': False, 'earth': False, 'fire': False, 'water': True},
        'defaultGainChance': 0, 'gainChance': {},
        'flags': {'indifferent': True, 'special': True},
        'sounds': {'cast': 'FORCEFLD'},
        'graphics': {f'icon{n}': f'lots/whirlpool-icon{n}' for n in ('Book', 'Scroll', 'Effect', 'Immune')}
        | {'iconScenarioBonus': 'lots/whirlpool-iconImmune'},
        'power': 0,
        'levels': {lv: {'range': '0', 'cost': 0, 'power': 0, 'description': desc,
                        'targetModifier': {'clearAffected': True}, 'battleEffects': {'obstacle': obstacle}}
                   for lv in ('none', 'basic', 'advanced', 'expert')},
    }}


def new_towns_sea_wasp(creatures, towns, pl, spells):
    """the user, 27.12: Atlantis gets the Sea Monster (no swallow - the Factory Devourer swallows already; blinds,
    hits all around, water immunity, half fire damage, a once-per-battle whirlpool), Hive Armada the Wasp Queen
    (flying, venom, stings, mind and poison immunity, a basic Wasp Swarm on a random enemy after every attack).
    Neither town has a picture for the dwelling: the engine draws it in place of the grail."""
    spells.update(whirlpool_spell())
    pl[f"spell.{SCOPE}.lotsWhirlpool.name"] = 'Wir'
    for lv in ('none', 'basic', 'advanced', 'expert'):
        pl[f"spell.{SCOPE}.lotsWhirlpool.description.{lv}"] = (
            "{Wir}\n\nRaz na bitwę Potwór Morski otwiera wir wielkości Kuli Ognia: "
            "nikt nie może na niego wejść do końca bitwy. Pola zajęte przez jednostki lub przeszkody zostają wolne. Na koniec każdej rundy wysysa 50 PŻ za każdego Potwora Morskiego (liczonego przy otwarciu) z każdego wrogiego oddziału, który do niego przylega, także po śmierci Potworów. Żaden czar go nie usuwa.")

    sea = 'heroes-memorial.h4:h4SeaMonster'
    src = stats.MEM[sea]
    e = stats.eighth(src)
    e.update({'cost': level8_cost('mercury'), 'upgrades': [], 'faction': 'atlantis'})
    e['abilities'] = {
        'swallow': None,
        'lotsBlind': {'type': 'SPELL_AFTER_ATTACK', 'subtype': 'spell.blind', 'val': 25, 'addInfo': [3, 0]},
        'lotsAllAround': {'type': 'ATTACKS_ALL_ADJACENT'},
        'lotsWaterImmunity': {'type': 'SPELL_SCHOOL_IMMUNITY', 'subtype': 'water'},
        'lotsFireResist': {'type': 'SPELL_DAMAGE_REDUCTION', 'subtype': 'fire', 'val': 50},
        'lotsWhirlpool': {'type': 'SPELLCASTER', 'subtype': 'spell.lotsWhirlpool', 'val': 3},
        'lotsWhirlpoolCasts': {'type': 'CASTS', 'val': 1},
        # the user, 1.01: at the end of every round the whirlpool drains 50 HP per Sea Monster from every enemy
        # stack in or next to it
        'lotsWhirlpoolDrain': {'type': 'LOTS_WHIRLPOOL_DRAIN', 'subtype': 'spell.lotsWhirlpool', 'val': 50},
        # the drain is fixed when the whirlpool opens: its effect power, 50 per Sea Monster (the user, 1.01: the
        # whirlpool stays and drains after the Sea Monsters die; no spell removes it)
        'lotsWhirlpoolPower': {'type': 'CREATURE_SPELL_POWER', 'val': 5000, 'hidden': True},
    }
    e['description'] = ("Beware these legendary beasts of the deep: their blows blind and strike everything around "
                        "them, and once per battle they open a whirlpool nobody can cross, which drains every enemy next to it at the end of each round.")
    creatures[sea] = e
    pl["creatures.heroes-memorial.h4.h4SeaMonster.name.singular"] = 'Potwór Morski'
    pl["creatures.heroes-memorial.h4.h4SeaMonster.name.plural"] = 'Potwory Morskie'
    pl["creatures.heroes-memorial.h4.h4SeaMonster.description"] = (
        "Strzeż się tych legendarnych bestii głębin: ich ciosy oślepiają i trafiają wszystko wokół, "
        "a raz na bitwę otwierają wir, przez który nikt nie przejdzie i który na koniec każdej rundy wysysa wrogów obok niego.")
    towns['atlantis-town-new:atlantis'] = {'town': {
        'creatures': {'append': [sea]},
        'buildings': {'dwellingLvl8': {'name': 'Abyssal Grotto', 'description': 'Allows you to recruit Sea Monsters.',
                                       'cost': DWELLING8_COST, 'lotsRequiresAllDwellings': True}}}}
    pl[f"building.{SCOPE}.atlantis.dwellingLvl8.name"] = 'Grota Otchłani'
    pl[f"building.{SCOPE}.atlantis.dwellingLvl8.description"] = 'Pozwala rekrutować: Potwory Morskie.'

    # the Wasp Queen of the Wasps mod stays its boss: the town gets a copy
    wz = zipfile.ZipFile(U + 'new-monsters-pack/Mods/kurek-creatures/mods/New-content-for-Neutral/mods/Wasps/content.zip')
    q = loads(wz.read('config/wasps/waspqueen.json').decode('utf-8-sig'))['waspqueen']
    e = stats.eighth(q)
    keep = {k: q['abilities'][k] for k in ('venom', 'mindimmunity', 'flying', 'stings', 'poisonImmunity')}
    keep['lotsSwarmCall'] = {'type': 'LOTS_ATTACK_SPELL_RANDOM_ENEMY', 'subtype': f'{WASPS}:spell.waspswarmability', 'val': 1}
    # the user, 27.12: the swarm deals 50 damage per queen (SPECIFIC_SPELL_POWER: count x val replaces the formula)
    keep['lotsSwarmPower'] = {'type': 'SPECIFIC_SPELL_POWER', 'subtype': f'{WASPS}:spell.waspswarmability', 'val': 50,
                              'hidden': True}
    e.update({'name': {'singular': 'Wasp Queen', 'plural': 'Wasp Queens'}, 'faction': 'hive-armada',
              'cost': level8_cost('sulfur'), 'upgrades': [], 'doubleWide': q['doubleWide'],
              'graphics': q['graphics'], 'sound': q['sound'], 'abilities': keep,
              'advMapAmount': {'min': 1, 'max': 2}, 'aiValue': 3900, 'fightValue': 3000, 'stackExperience': q.get('stackExperience', []),
              'description': ("{green|Wasp Queen}\n\nThe heart and mind of the colony. After every attack she sends a "
                              "wasp swarm at a random enemy; her sting poisons and pierces armour.")})
    e['graphics'] = {k: v for k, v in q['graphics'].items()}
    creatures['lotsWaspQueen'] = e
    pl[f"creatures.{SCOPE}.lotsWaspQueen.name.singular"] = 'Królowa Os'
    pl[f"creatures.{SCOPE}.lotsWaspQueen.name.plural"] = 'Królowe Os'
    pl[f"creatures.{SCOPE}.lotsWaspQueen.description"] = (
        "{green|Królowa Os}\n\nSerce i umysł roju. Po każdym ataku posyła rój os na losowego wroga; "
        "jej żądło zatruwa i przebija pancerz.")
    towns['hive-armada-town:hive-armada'] = {'town': {
        'creatures': {'append': [f'{SCOPE}:lotsWaspQueen']},
        'buildings': {'dwellingLvl8': {'name': 'Royal Nest', 'description': 'Allows you to recruit Wasp Queens.',
                                       'cost': DWELLING8_COST, 'lotsRequiresAllDwellings': True}}}}
    pl[f"building.{SCOPE}.hive-armada.dwellingLvl8.name"] = 'Królewskie Gniazdo'
    pl[f"building.{SCOPE}.hive-armada.dwellingLvl8.description"] = 'Pozwala rekrutować: Królowe Os.'


def first_name(c, cid, polish=False):
    n = c[cid].get('name', {})
    return n.get('plural', cid) if isinstance(n, dict) else cid


def write_factory(creatures, towns, pl):
    hz = zipfile.ZipFile(U + 'hota/mods/factory/content.zip')
    hota = json.load(open('/tmp/nt/hotafactory.json'))
    lost = json.load(open(U + 'vcmi-lost-factory/Content/config/devourer/creatures.json'))
    town = loads(hz.read('config/hota/factory/town/town.json').decode())['factory']['town']
    # Dreadnoughts and Juggernauts as in HotA again (the Lost Factory turned them into Devourers and Copperjaws)
    for key in ('hotaDreadnought', 'hotaJuggernaut'):
        orig, patch = hota[key], lost['hota.factory:' + key]
        back = {k: copy.deepcopy(orig[k]) for k in ('name', 'attack', 'defense', 'hitPoints', 'damage', 'speed', 'cost',
                                                   'growth', 'aiValue', 'fightValue', 'graphics', 'sound') if k in orig}
        back['abilities'] = {k: None for k in patch.get('abilities', {}) if k not in orig.get('abilities', {})}
        back['abilities'].update(copy.deepcopy(orig.get('abilities', {})))
        for k in patch.get('graphics', {}):
            back['graphics'].setdefault(k, None)
        for k in patch.get('sound', {}):
            back['sound'].setdefault(k, None)
        creatures['hota.factory:' + key] = back
    # the Devourer as a creature of its own, on the 8th level
    dev = copy.deepcopy(lost['hota.factory:hotaDreadnought'])
    dev['abilities'] = {k: v for k, v in dev['abilities'].items() if v is not None}
    dev['abilities']['devouring']['val'] = 30
    dev['abilities']['devouring']['description'] = ('{Pożarcie} (30%)\nPożeracz połyka dowolny\njednopolowy oddział wroga\n'
                                                  'i wypluwa go po dwóch turach.')
    dev.update(stats.eighth(dev))
    dev.update({'faction': 'factory', 'cost': level8_cost('mercury'), 'upgrades': [], 'doubleWide': True,
                'advMapAmount': {'min': 1, 'max': 2}})
    dev['name'] = {'singular': 'Devourer', 'plural': 'Devourers'}
    dev['graphics']['mapMask'] = ['VVV', 'VAV']
    creatures['lotsDevourer'] = dev
    # the Lost Factory devour script knows only the Dreadnought and the Juggernaut by name: our Devourer is added
    # (override of scripts/devourer/strike.lua, loaded after vcmi-lost-factory)
    src = os.path.join(LOST_DIR, 'Content', 'scripts', 'devourer', 'strike.lua')
    lua = open(src, encoding='utf-8').read()
    old_check = "if key ~= 'hota.factory:hotaDreadnought' and key ~= 'hota.factory:hotaJuggernaut' then return false end"
    assert old_check in lua
    lua = lua.replace(old_check, "if key ~= 'hota.factory:hotaDreadnought' and key ~= 'hota.factory:hotaJuggernaut'\n"
                      f"        and key ~= '{SCOPE}:lotsDevourer' then return false end -- LotS: the level 8 Devourer")
    # script patch layers are read from the patching mod itself, so our copy is registered as the melee action patch
    # (it replaces the Lost Factory one and handles the Dreadnought and the Juggernaut too)
    sdir = os.path.join(OUT, 'content', 'scripts', 'lotsDevourer')
    os.makedirs(sdir, exist_ok=True)
    open(os.path.join(sdir, 'strike.lua'), 'w', encoding='utf-8').write(lua)
    cfg = os.path.join(OUT, 'content', 'config', 'lots', SUB)
    os.makedirs(cfg, exist_ok=True)
    json.dump({'core:meleeAttackAction': {'patches': ['lotsDevourer/strike']}},
              open(os.path.join(cfg, 'scripts.json'), 'w', encoding='utf-8'), indent='\t')
    pl[f"creatures.{SCOPE}.lotsDevourer.name.singular"] = 'Pożeracz'
    pl[f"creatures.{SCOPE}.lotsDevourer.name.plural"] = 'Pożeracze'
    # level 6: the Watchtower again, the Induction Works (Technomages) as its exclusive alternative
    b6, bu6 = town['buildings']['dwellingLvl6'], town['buildings']['dwellingUpLvl6']
    s6, su6 = town['structures']['dwellingLvl6'], town['structures']['dwellingUpLvl6']
    T, F = 'vcmi-lost-factory:technomage', 'vcmi-lost-factory:ferrokinetic'
    # the Black Hunter (town-tweaks.factory-black-hunter) stays the 2nd upgrade of the Gunslinger (dwellingUp2Lvl6)
    BH = 'legacy-of-the-silence.town-tweaks.factory-black-hunter:lotsBlackHunter'
    # level 4 (the user, 27.12): the Manufactory (Automatons) again, the Glider Hangar of the Lost Factory as its exclusive
    # alternative; the Gliders cost as much as the Automatons
    b4, bu4 = town['buildings']['dwellingLvl4'], town['buildings']['dwellingUpLvl4']
    s4, su4 = town['structures']['dwellingLvl4'], town['structures']['dwellingUpLvl4']
    G, S = 'vcmi-lost-factory:glider', 'vcmi-lost-factory:sapperGlider'
    creatures[G] = {'cost': {'gold': 350}}
    creatures[S] = {'cost': {'gold': 450}}
    pl['creatures.vcmi-lost-factory.glider.name.singular'] = 'Szybowiec'
    pl['creatures.vcmi-lost-factory.glider.name.plural'] = 'Szybowce'
    pl['creatures.vcmi-lost-factory.sapperGlider.name.singular'] = 'Szybowiec saperski'
    pl['creatures.vcmi-lost-factory.sapperGlider.name.plural'] = 'Szybowce saperskie'
    towns['hota.factory:factory'] = {'town': {
        'creatures': {'modify@4': ['hota.factory:automaton', 'hota.factory:sentinelAutomaton', G, S],
                      'modify@6': ['hota.factory:gunslinger', 'hota.factory:bountyHunter', BH, T, F], 'modify@8': [SCOPE + ':lotsDevourer']},
        'buildings': {
            'dwellingLvl4': dict(b4, requires=['allOf', b4['requires'], ['noneOf', ['lotsDwellingLvl4G', 'lotsDwellingUpLvl4G']]]),
            'dwellingUpLvl4': dict(bu4),
            'lotsDwellingLvl4G': {'id': 47, 'name': 'Glider Hangar', 'description': 'The Glider Hangar allows you to recruit Gliders.',
                                  'cost': b4['cost'], 'requires': ['allOf', b4['requires'], ['noneOf', ['dwellingLvl4', 'dwellingUpLvl4']]]},
            'lotsDwellingUpLvl4G': {'id': 54, 'name': 'Upg. Glider Hangar', 'description': 'The Upg. Glider Hangar allows you to recruit Sapper Gliders.',
                                    'cost': bu4['cost'], 'upgrades': 'lotsDwellingLvl4G', 'requires': ['lotsDwellingLvl4G']},
            'dwellingLvl6': dict(b6, requires=['allOf', b6['requires'], ['noneOf', ['lotsDwellingLvl6T', 'lotsDwellingUpLvl6T']]]),
            'dwellingUpLvl6': dict(bu6),
            # creature 2 and 3 of level 6
            'lotsDwellingLvl6T': {'id': 56, 'name': 'Induction Works', 'description': 'The Induction Works allows you to recruit Technomages.',
                                  'cost': {'gold': 3500, 'wood': 5, 'ore': 5, 'mercury': 5, 'sulfur': 5},
                                  'requires': ['allOf', ['dwellingLvl4'], ['mageGuild1'], ['noneOf', ['dwellingLvl6', 'dwellingUpLvl6', 'dwellingUp2Lvl6']]]},
            'lotsDwellingUpLvl6T': {'id': 63, 'name': 'Upg. Induction Works', 'description': 'The Upg. Induction Works allows you to recruit Ferrokinetics.',
                                    'cost': {'gold': 2500, 'ore': 10, 'mercury': 10}, 'upgrades': 'lotsDwellingLvl6T',
                                    'requires': ['allOf', ['lotsDwellingLvl6T'], ['mageGuild2']]},
            'dwellingLvl8': {'name': 'Devourer Works', 'description': 'Allows you to recruit Devourers.'},
        },
        'structures': {
            'dwellingLvl4': s4, 'dwellingUpLvl4': su4,
            'lotsDwellingLvl4G': dict(s4), 'lotsDwellingUpLvl4G': dict(su4),
            'dwellingLvl6': s6, 'dwellingUpLvl6': su6,
            'lotsDwellingLvl6T': {'animation': 'technomage/works/Coilworks', 'area': 'technomage/works/Coilworks-area',
                                  'border': 'technomage/works/Coilworks-edge', 'x': s6['x'], 'y': s6['y']},
            'lotsDwellingUpLvl6T': {'animation': 'technomage/works/Coilworks-Up', 'area': 'technomage/works/Coilworks-Up-area',
                                    'border': 'technomage/works/Coilworks-Up-edge', 'x': su6['x'], 'y': su6['y']},
        },
    }}
    for b, (n, d) in {'lotsDwellingLvl4G': ('Hangar Szybowców', 'Pozwala rekrutować: Szybowce.'),
                      'lotsDwellingUpLvl4G': ('Ul. Hangar Szybowców', 'Pozwala rekrutować: Szybowce saperskie.'),
                      'lotsDwellingLvl6T': ('Huta Indukcyjna', 'Pozwala rekrutować: Technomagowie.'),
                      'lotsDwellingUpLvl6T': ('Ul. Huta Indukcyjna', 'Pozwala rekrutować: Ferrokinetycy.')}.items():
        pl[f"building.{SCOPE}.factory.{b}.name"] = n
        pl[f"building.{SCOPE}.factory.{b}.description"] = d
    pl["building.hota.factory.factory.dwellingLvl8.name"] = 'Wytwórnia Pożeraczy'
    pl["building.hota.factory.factory.dwellingLvl8.description"] = 'Pozwala rekrutować: Pożeracze.'



RATS = 'neutral rats demo'


def strengthen_eighth(creatures, pl, spells):
    """the user, 2.01: stronger abilities of the 8th levels (approved table); unchanged: Wasp Queen, Bronze Colossus,
    Qiongqi, T-Rex, Devourer"""
    add = {
        # Nidhogg: Root Gnawing (dispels the good spells of the target, no healing for 2 rounds), Scent of Blood
        'aom-norse:aomNorNidhogg': {
            'lotsRootGnaw': {'type': 'SPELL_AFTER_ATTACK', 'subtype': 'spell.dispelHelpful', 'val': 100, 'addInfo': [0, 0],
                             'description': '{Gryzienie korzeni}\nPo ataku zdejmuje z celu dobre czary'},
            'lotsNoHeal': {'type': 'LOTS_HEAL_BLOCK_ON_HIT', 'val': 2},
            'lotsWoundedPrey': {'type': 'LOTS_WOUNDED_PREY', 'val': 50}},
        # Mictlantecuhtli: Shadow of Mictlan (-2 morale, -1 luck within 2 hexes), Harvest of Souls (+2/+2, no limit)
        'aom-aztec:aomAztMictlan': {
            'lotsDread': {'type': 'LOTS_DREAD_AURA', 'val': 2, 'addInfo': 1},
            'lotsHarvest': {'type': 'LOTS_SOUL_HARVEST', 'val': 2},
            # the user, 2.01: enemies within 2 hexes also -20% maximum health
            'lotsDreadHealth': {'type': 'LOTS_DREAD_HEALTH', 'val': 20}},
        # Leviathan: scales (-30% from shots, water immunity), Wave of the Nile (40 per Leviathan, pushes back)
        'aom-egyptian:aomEgyLeviathan': {
            'lotsScales': {'type': 'GENERAL_DAMAGE_REDUCTION', 'subtype': 'damageTypeRanged', 'val': 30,
                           'description': '{Łuska Lewiatana}\nStrzały zadają mu 30% mniej obrażeń'},
            'lotsWaterImmunity': {'type': 'SPELL_SCHOOL_IMMUNITY', 'subtype': 'spellSchool.water'},
            'lotsWave': {'type': 'LOTS_TIDAL_WAVE', 'val': 40}},
        # Hydra: Regrowing Heads (25% of the health lost since its last turn), Venom of Lerna (no healing for 2 rounds)
        'aom-greek:aomGreHydra': {
            'lotsRegrow': {'type': 'LOTS_REGROW', 'val': 25},
            'lotsVenom': {'type': 'LOTS_HEAL_BLOCK_ON_HIT', 'val': 2}},
        # Seiryu: Dragon Rain once per battle
        'aom-shenzhou:aomChiQinglong': {
            'lotsRain': {'type': 'SPELLCASTER', 'subtype': 'spell.lotsDragonRain', 'val': 3},
            'lotsRainOnce': {'type': 'LOTS_SPELL_CASTS_LIMIT', 'subtype': 'spell.lotsDragonRain', 'val': 1},
            'lotsRainCasts': {'type': 'CASTS', 'val': 1}},
        # Xingtian: Dance of Shield and Axe (+2 Attack per blow, up to +10), headless (mind and blind immunity)
        'aom-shenzhou:aomChiXingtian': {
            'lotsDance': {'type': 'LOTS_HIT_GROWTH', 'val': 2, 'addInfo': 10},
            # the user, 2.01: Eternal Defiance, +1% damage per 1% of missing health, up to +50%
            'lotsDefiance': {'type': 'LOTS_DEFIANCE', 'val': 50},
            'lotsHeadless': {'type': 'MIND_IMMUNITY', 'description': '{Bez głowy}\nOdporny na zaklęcia umysłu'},
            'lotsHeadlessBlind': {'type': 'SPELL_IMMUNITY', 'subtype': 'spell.blind', 'hidden': True}},
        # Xel Colossus: Void Resonance (+2 Attack, Defense and Speed per spell, up to +10); keeps its shot and shield
        'h75-xel:h75XelColossus': {
            'lotsResonance': {'type': 'LOTS_SPELL_RESONANCE', 'val': 2, 'addInfo': 10}},
        # Rat King: Plague of Rats, 3 Swamp Rats per Rat King every round
        'grod-town:ratKing': {
            'lotsRats': {'type': 'LOTS_SUMMON_PACK', 'subtype': f'creature.{SCOPE}:lotsSwampRat', 'val': 300}},
    }
    for cid, abil in add.items():
        creatures.setdefault(cid, {}).setdefault('abilities', {}).update(abil)

    # the Swamp Rats of the Rat King (the Battle Rat model of Neutral Rats), summoned only
    rat = load(U + 'Neutral Rats Demo/content/neutralRats/lv1-NeutralBattleRat.json')['neutralBatRat']
    creatures['lotsSwampRat'] = {
        'name': {'singular': 'Swamp Rat', 'plural': 'Swamp Rats'}, 'faction': 'neutral', 'level': 1, 'special': True,
        'cost': {'gold': 30}, 'growth': 10, 'advMapAmount': {'min': 20, 'max': 40}, 'aiValue': 60, 'fightValue': 50,
        'hitPoints': 10, 'attack': 5, 'defense': 3, 'speed': 7, 'damage': {'min': 1, 'max': 3},
        'graphics': rat['graphics'], 'sound': rat['sound'],
        'abilities': {'lotsDisease': {'type': 'SPELL_AFTER_ATTACK', 'subtype': 'spell.disease', 'val': 20}},
    }
    pl[f'creatures.{SCOPE}.lotsSwampRat.name.singular'] = 'Szczur z Bagien'
    pl[f'creatures.{SCOPE}.lotsSwampRat.name.plural'] = 'Szczury z Bagien'

    # Dragon Rain: 2 rounds, enemy shots -50%, own units heal 10% of full health every round
    desc = ('{Dragon Rain}\n\nFor 2 rounds enemy shots deal 50% less damage and at the start of every round the '
            'units of Seiryu\'s side heal 10% of their full health (raising the fallen).')
    spells['lotsDragonRain'] = {
        'type': 'ability', 'name': 'Dragon Rain', 'targetType': 'NO_TARGET', 'level': 0, 'power': 0,
        'school': {'air': False, 'earth': False, 'fire': False, 'water': False},
        'defaultGainChance': 0, 'gainChance': {}, 'animation': {'affect': ['C09SPW0']}, 'sounds': {'cast': 'PROTECTW'},
        'graphics': {}, 'flags': {'positive': True}, 'targetCondition': {},
        'levels': {'base': {'range': '0', 'power': 0, 'cost': 0, 'description': desc,
                            'battleEffects': {'rain': {'type': 'core:timed', 'self': True, 'bonus': {'rain': {
                                'type': 'LOTS_DRAGON_RAIN', 'val': 50, 'addInfo': 10, 'duration': 'N_TURNS', 'turns': 2}}}}},
                   'none': {}, 'basic': {}, 'advanced': {}, 'expert': {}}}
    pl[f'spell.{SCOPE}.lotsDragonRain.name'] = 'Deszcz Smoka'
    for lv in ('none', 'basic', 'advanced', 'expert'):
        pl[f'spell.{SCOPE}.lotsDragonRain.description.{lv}'] = (
            '{Deszcz Smoka}\n\nPrzez 2 rundy strzały wrogów zadają 50% mniej obrażeń, a na początku każdej rundy '
            'jednostki strony Seiryū leczą się o 10% pełnego zdrowia (wskrzeszając poległych).')


main()

