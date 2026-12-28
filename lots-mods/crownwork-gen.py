"""Crownwork (the user, 28.12): Highlands Modern, the dwarf town of LotS, renamed "Crownwork" and given the Heroes V
dwarves of Heroes Memorial as alternative upgrades and alternative dwellings; stats agreed with the user.

Levels (index in the town line -> building id):
 1  Defender -> Mountain Guard | Stone Defender (44) | Shieldguard (51) | H5 Defender (58)
    alternative dwelling Kobold Burrows: Kobold Scout (65) -> Kobold Pathfinder (1000), chosen on day 1
 2  Javeliner -> Harpooner | H5 Harpooner (45) | Skirmisher (52)
 3  Brute (no double attack) -> Berserker | H5 Berserker (46) | Battlerager (53)
 4  alternative dwelling Bear Den: Bear Rider (47) -> Blackbear Rider (54) | Whitebear Rider (61)
 5  alternative dwelling Hall of Runes: Rune Priest (48) -> Rune Patriarch (55) | Rune Keeper (62)
 6  Thane -> Patriarch | Thunder Thane (63) | Warlord (70)   (Circle of Runes of level8.highlands stays: 49/56)
 7  Fafnir -> Nidhogg | Magma Dragon (64) | Lava Dragon (71)  (Hall of Valhalla of level8.highlands stays: 50/57)
Loads after legacy-of-the-silence.level8.highlands, whose creature lines and hall rows it extends.

usage: crownwork-gen.py [output dir]"""
import copy
import json
import os
import shutil
import sys
import zipfile

sys.path.insert(0, '/tmp/nt')
from lj import load, loads  # noqa: E402

U = '/mnt/user-data/uploads/vcmi-lots/Mods/'
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'crownwork')
SCOPE = 'legacy-of-the-silence.town-tweaks.crownwork'
HL = 'highlands-town.04modern'
FACTION = f'{HL}:highlands'
H5 = 'heroes-memorial.h5'
H7 = 'heroes-memorial.h7'
L8 = 'legacy-of-the-silence.level8.highlands'

hz = zipfile.ZipFile(U + 'highlands-town/Mods/04modern/content.zip')
town = loads(hz.read('config/highlands/town.json').decode('utf-8-sig'))['highlands']['town']
l8 = load(U + 'legacy-of-the-silence/mods/level8/mods/highlands/content/config/lots/level8highlands/towns.json')[FACTION]['town']

# buildings as the game has them after level8.highlands
buildings = copy.deepcopy(town['buildings'])
for k, v in l8['buildings'].items():
    if v is None:
        buildings.pop(k, None)
    else:
        buildings.setdefault(k, {}).update(v)

h = lambda c: f'{HL}:{c}'  # noqa: E731
m5 = lambda c: f'{H5}:{c}'  # noqa: E731
m7 = lambda c: f'{H7}:{c}'  # noqa: E731

lines = {
    1: [h('bdefender'), h('bmountainguard'), m5('h5Dwarf3rdStoneDefender'), m5('h5DwarfStoutDefender'),
        m5('h5DwarfDefender'), m7('h7FortressKoboldScout'), m7('h7FortressKoboldPathfinder')],
    2: [h('bjaveliner'), h('bharpooner'), m5('h5Dwarf3rdHarpooner'), m5('h5DwarfAxeThrower')],
    3: [h('bbrute'), h('bberserker'), m5('h5DwarfBerserker'), m5('h5Dwarf3rdBattleRager')],
    4: [h('bsnowbird'), h('bblizzardbird'), m5('h5DwarfBearRaider'), m5('h5DwarfBlackbearRaider'),
        m5('h5Dwarf3rdWhiteBearRider')],
    5: [h('bgladiator'), h('bflameglad'), m5('h5DwarfRuneMage'), m5('h5DwarfFlameMage'), m5('h5Dwarf3rdFlameKeeper')],
    6: [h('bmammoth'), h('bmammothlord'), f'{L8}:lotsRunePriest', f'{L8}:lotsRunePatriarch',
        m5('h5Dwarf3rdThunderThane'), m5('h5DwarfWarlord')],
    7: [h('bsfafnir'), h('demonicfafnir'), h('amazonHigh'), h('valkyrieHigh'), m5('h5DwarfMagmaDragon'),
        m5('h5Dwarf3rdLavaDragon')],
}


def dwelling_id(level, index):
    return 1000 + level - 1 if index == 6 else 30 + 7 * index + level - 1


def with_alternative(expr, original, alternative):
    """requirement expression where `original` is replaced by "original or alternative\""""
    if isinstance(expr, list):
        if len(expr) == 1 and expr[0] == original:
            return ['anyOf', [original], [alternative]]
        return [with_alternative(e, original, alternative) for e in expr]
    return expr


pl = {f'faction.{HL}.highlands.name': 'Crownwork'}
new_buildings = {}
structures = {}
CYAN = 'town-screen/cyan'


def struct_of(b):
    return copy.deepcopy(town['structures'][b])


# upgrades available in the upgraded dwelling: invisible buildings built together with it
def auto_upgrades(level, indexes, up_building, names):
    for index in indexes:
        bid = f'lotsDwellingUp{index}Lvl{level}'
        new_buildings[bid] = {'id': dwelling_id(level, index), 'name': names[0], 'description': names[1],
                              'mode': 'auto', 'requires': ['allOf', [up_building]]}
        s = struct_of(up_building)
        structures[bid] = {'animation': CYAN, 'area': CYAN, 'border': s['border'], 'x': s['x'], 'y': s['y']}
        pl[f'building.{SCOPE}.highlands.{bid}.name'] = names[2]
        pl[f'building.{SCOPE}.highlands.{bid}.description'] = names[3]


auto_upgrades(1, [2, 3, 4], 'dwellingUpLvl1',
              ('Upg. Dwarven Mines', 'Allows you to recruit Stone Defenders, Shieldguards and Defender Veterans.',
               'Ul. Krasnoludzkie kopalnie', 'Pozwala rekrutować: Kamienni Strażnicy, Tarczownicy, Weterani Obrońców.'))
auto_upgrades(2, [2, 3], 'dwellingUpLvl2',
              ('Upg. Hunter Camp', 'Allows you to recruit Dwarven Harpooners and Skirmishers.',
               'Ul. Obóz myśliwski', 'Pozwala rekrutować: Krasnoludzcy Harpunnicy, Harcownicy.'))
auto_upgrades(3, [2, 3], 'dwellingUpLvl3',
              ('Berserker Lodge', 'Allows you to recruit Dwarven Berserkers and Battleragers.',
               'Siedziba berserkerów', 'Pozwala rekrutować: Krasnoludzcy Berserkerzy, Bitewni Szaleńcy.'))
auto_upgrades(6, [4, 5], 'dwellingUpLvl6',
              ('Upg. Hall of Clan', 'Allows you to recruit Thunder Thanes and Warlords.',
               'Ul. Hala klanu', 'Pozwala rekrutować: Burzowi Thanowie, Panowie Wojny.'))
auto_upgrades(7, [4, 5], 'dwellingUpLvl7',
              ('Seething Crater', 'Allows you to recruit Magma Dragons and Lava Dragons.',
               'Kipiący krater', 'Pozwala rekrutować: Smoki Magmowe, Smoki Lawowe.'))


# the user, 28.12: alternative dwellings cost a bit differently, also in rare resources
ALT_COST = {
    'lotsDwellingLvl1B': {'gold': 400, 'wood': 10}, 'lotsDwellingUpLvl1B': {'gold': 800, 'wood': 5},
    'lotsDwellingLvl4B': {'gold': 2200, 'wood': 15, 'gems': 5}, 'lotsDwellingUpLvl4B': {'gold': 2200, 'wood': 5, 'gems': 5},
    'lotsDwellingLvl5B': {'gold': 3200, 'ore': 10, 'crystal': 5},
    'lotsDwellingUpLvl5B': {'gold': 3000, 'ore': 5, 'mercury': 5},
}


# alternative dwellings excluding the original one
def alternative(level, base_index, up_indexes, texts, start_choice=False):
    original, original_up = f'dwellingLvl{level}', f'dwellingUpLvl{level}'
    alt, alt_up = f'lotsDwellingLvl{level}B', f'lotsDwellingUpLvl{level}B'
    orig = buildings[original]
    req = orig.get('requires', [])
    req = ['allOf', req] if req and req[0] not in ('allOf', 'anyOf', 'noneOf') else req
    base_req = req if req else ['allOf']
    new_buildings[original] = {'requires': base_req + [['noneOf', [alt]]] if base_req[0] == 'allOf'
                               else ['allOf', base_req, ['noneOf', [alt]]]}
    new_buildings[alt] = {'id': dwelling_id(level, base_index), 'name': texts[0], 'description': texts[1],
                          'cost': ALT_COST.get(alt, orig['cost']), 'requires': base_req + [['noneOf', [original]]] if base_req[0] == 'allOf'
                          else ['allOf', base_req, ['noneOf', [original]]]}
    if start_choice:
        new_buildings[alt]['lotsStartAlternativeTo'] = original
    up = buildings[original_up]
    new_buildings[alt_up] = {'id': dwelling_id(level, up_indexes[0]), 'name': texts[2], 'description': texts[3],
                             'cost': ALT_COST.get(alt_up, up['cost']), 'upgrades': alt}
    if up.get('requires'):
        new_buildings[alt_up]['requires'] = up['requires']
    structures[alt] = struct_of(original)
    structures[alt_up] = struct_of(original_up)
    pl[f'building.{SCOPE}.highlands.{alt}.name'] = texts[4]
    pl[f'building.{SCOPE}.highlands.{alt}.description'] = texts[5]
    pl[f'building.{SCOPE}.highlands.{alt_up}.name'] = texts[6]
    pl[f'building.{SCOPE}.highlands.{alt_up}.description'] = texts[7]
    for index in up_indexes[1:]:
        bid = f'lotsDwellingUp{index}Lvl{level}B'
        new_buildings[bid] = {'id': dwelling_id(level, index), 'name': texts[2], 'description': texts[3],
                              'mode': 'auto', 'requires': ['allOf', [alt_up]]}
        s = struct_of(original_up)
        structures[bid] = {'animation': CYAN, 'area': CYAN, 'border': s['border'], 'x': s['x'], 'y': s['y']}
        pl[f'building.{SCOPE}.highlands.{bid}.name'] = texts[6]
        pl[f'building.{SCOPE}.highlands.{bid}.description'] = texts[7]
    # everything that needs the original dwelling takes the alternative too
    for b, v in buildings.items():
        current = new_buildings.get(b, {}).get('requires', v.get('requires'))
        if b in (original, original_up, 'dwellingLvl8') or not current:
            continue
        r = with_alternative(current, original, alt)
        if r != current:
            new_buildings.setdefault(b, {})['requires'] = r


alternative(1, 5, [6], ('Kobold Burrows', 'Allows you to recruit Kobold Scouts. Cannot be built in a town with the Dwarven Mines.',
                        'Upg. Kobold Burrows', 'Allows you to recruit Kobold Pathfinders.',
                        'Nory koboldów', 'Pozwala rekrutować: Koboldy Zwiadowcy. Nie można ich zbudować w mieście z Krasnoludzkimi kopalniami.',
                        'Ul. Nory koboldów', 'Pozwala rekrutować: Koboldy Tropiciele.'), start_choice=True)
alternative(4, 2, [3, 4], ('Bear Den', 'Allows you to recruit Bear Riders. Cannot be built in a town with the Iceberg Nest.',
                           'Upg. Bear Den', 'Allows you to recruit Blackbear Riders and Whitebear Riders.',
                           'Niedźwiedzie leże', 'Pozwala rekrutować: Jeźdźcy Niedźwiedzi. Nie można go zbudować w mieście z Górskim gniazdem.',
                           'Ul. Niedźwiedzie leże', 'Pozwala rekrutować: Jeźdźcy Czarnych Niedźwiedzi, Jeźdźcy Białych Niedźwiedzi.'))
alternative(5, 2, [3, 4], ('Hall of Runes', 'Allows you to recruit Rune Priests. Cannot be built in a town with the Battle Fortress.',
                           'Upg. Hall of Runes', 'Allows you to recruit Rune Patriarchs and Rune Keepers.',
                           'Sala Run', 'Pozwala rekrutować: Runiczni Kapłani. Nie można jej zbudować w mieście z Twierdzą bitewną.',
                           'Ul. Sala Run', 'Pozwala rekrutować: Runiczni Patriarchowie, Strażnicy Run.'))

l8rows = l8['hallSlots']
hall = {
    'modify@4': [['dwellingLvl1', 'dwellingUpLvl1', 'lotsDwellingLvl1B', 'lotsDwellingUpLvl1B'],
                 ['dwellingLvl2', 'dwellingUpLvl2'], ['dwellingLvl3', 'dwellingUpLvl3'],
                 ['dwellingLvl4', 'dwellingUpLvl4', 'lotsDwellingLvl4B', 'lotsDwellingUpLvl4B']],
    'modify@5': [['dwellingLvl5', 'dwellingUpLvl5', 'lotsDwellingLvl5B', 'lotsDwellingUpLvl5B']] + l8rows['modify@5'][1:],
}

towns = {FACTION: {'name': 'Crownwork', 'town': {
    'creatures': {f'modify@{lv}': line for lv, line in lines.items()},
    'buildings': new_buildings, 'structures': structures, 'hallSlots': hall,
    'lotsHallAlternatives': ['lotsDwellingLvl1B', 'lotsDwellingLvl4B', 'lotsDwellingLvl5B'],
}}}

# ---- creatures (stats agreed with the user) ----
cr = {}


def stats(cid, level, a, d, dmg, hp, sp, cost, growth, shots=None, extra=None):
    e = {'level': level, 'attack': a, 'defense': d, 'damage': {'min': dmg[0], 'max': dmg[1]}, 'hitPoints': hp,
         'speed': sp, 'cost': cost, 'growth': growth}
    if shots:
        e['shots'] = shots
    if extra:
        e.update(extra)
    cr[cid] = e


DR = {'type': 'SPELL_IMMUNITY', 'subtype': 'disruptingRay'}
DR5 = [{'type': 'SPELL_IMMUNITY', 'subtype': f'{H5}:h5DisruptingRay', 'hidden': True},
       {'type': 'SPELL_IMMUNITY', 'subtype': f'{H5}:h5AbDisruptingRay', 'hidden': True}]

# level 1
cr[h('bdefender')] = {'upgrades': lines[1][1:5]}
cr[h('bmountainguard')] = {'abilities': {
    'lotsChargeImmunity': {'type': 'CHARGE_IMMUNITY', 'description': '{Niewzruszony}\nOdporny na premię szarży'},
    'lotsImmuneDisruptingRay': DR, 'lotsImmuneH5Ray': DR5[0], 'lotsImmuneH5AbRay': DR5[1],
    'lotsLargeShield': {'type': 'GENERAL_DAMAGE_REDUCTION', 'subtype': 'damageTypeRanged', 'val': 50,
                        'description': '{Duża tarcza}\n-50% obrażeń od strzałów'},
    # the user, 28.12: no Shield Wall and no guard stance; the first hit in a battle does nothing, -15% melee damage
    'guardStance': None, 'defenseStance': None, 'damageReduction': None,
    'lotsFirstHitShield': {'type': 'LOTS_HIT_SHIELD', 'val': 1,
                           'description': '{Pierwszy cios}\nPierwsze trafienie w bitwie nie zadaje mu obrażeń'},
    'lotsMeleeShield': {'type': 'GENERAL_DAMAGE_REDUCTION', 'subtype': 'damageTypeMelee', 'val': 15,
                        'description': '{Twarda garda}\n-15% obrażeń w walce wręcz'},
}}
stats(m5('h5Dwarf3rdStoneDefender'), 1, 4, 7, (2, 3), 12, 4, {'gold': 70}, 12, extra={'upgrades': [], 'abilities': {
    # the user, 28.12: +3 Defense when defending
    'lotsDefensiveStance': {'type': 'DEFENSIVE_STANCE', 'val': 3}}})
stats(m5('h5DwarfStoutDefender'), 1, 4, 7, (2, 3), 12, 4, {'gold': 70}, 12, extra={'upgrades': []})
stats(m5('h5DwarfDefender'), 1, 4, 6, (2, 3), 13, 4, {'gold': 70}, 12, extra={'upgrades': [], 'abilities': {
    'h5Enraged': None, 'h5Armored': None, 'immune_acidBreath': None,
    'lotsChargeImmunity': {'type': 'CHARGE_IMMUNITY', 'description': '{Niewzruszony}\nOdporny na premię szarży'},
    'lotsMeleeShield': {'type': 'GENERAL_DAMAGE_REDUCTION', 'subtype': 'damageTypeMelee', 'val': 25,
                        'description': '{Twarda garda}\n-25% obrażeń w walce wręcz'},
    # the user, 28.12: -25% damage from spells
    'lotsSpellShield': {'type': 'SPELL_DAMAGE_REDUCTION', 'subtype': 'any', 'val': 25},
}})
# level 2
cr[h('bjaveliner')] = {'upgrades': lines[2][1:4]}
# the user, 28.12: instead of armour piercing (no melee penalty it has already)
cr[h('bharpooner')] = {'abilities': {
    'lotsImmuneDisruptingRay': DR, 'lotsImmuneH5Ray': DR5[0], 'lotsImmuneH5AbRay': DR5[1],
    'lotsSlayer': {'type': 'SLAYER', 'val': 8, 'addInfo': 0,
                   'description': '{Pogromca}\nStała podstawowa Zguba Królów\n(+8 ataku przeciw jednostkom 7. i 8. poziomu)'}}}
stats(m5('h5Dwarf3rdHarpooner'), 2, 8, 6, (2, 5), 14, 5, {'gold': 150}, 9, shots=10)
stats(m5('h5DwarfAxeThrower'), 2, 8, 6, (3, 4), 15, 5, {'gold': 150}, 9, shots=10)
# level 3: the Brute keeps the berserk damage of LotS, the double attack stays with the Berserker
cr[h('bbrute')] = {'upgrades': lines[3][1:4], 'abilities': {'twice': None}}
# the user, 28.12: the Berserker attacks twice only in berserk, without the +100% damage
cr[h('bberserker')] = {'abilities': {
    'twice': None, 'berserkFury': None, 'extraAttack': None, 'barbarity': None, 'castsCount': None,
    'selfBerserk': {'type': 'SPELLCASTER', 'subtype': 'legacy-of-the-silence.level8:spell.lotsSelfBerserk', 'val': 0},
    'selfBerserkCasts': {'type': 'CASTS', 'val': 99},
    'lotsTwiceInBerserk': {'type': 'ADDITIONAL_ATTACK', 'val': 1,
                           'limiters': [{'type': 'HAS_ANOTHER_BONUS_LIMITER', 'parameters': ['ATTACKS_NEAREST_CREATURE']}],
                           'description': '{Szał}\nW szale atakuje dwa razy'}}}
stats(m5('h5DwarfBerserker'), 3, 8, 4, (2, 5), 25, 6, {'gold': 250}, 8)
# the user, 28.12: the Dwarven Berserker is the defender of the line: +1 retaliation, retaliations +50%; once per battle
# (without losing the turn) it falls into Defender's Rage for 2 turns - out of control, attacks a random enemy in reach
# (never an ally), else runs to the nearest one; during the rage it strikes back first
cr[m5('h5DwarfBerserker')]['abilities'] = {
    'cast_h5AbBerserkerRage': None,
    'lotsExtraRetaliation': {'type': 'ADDITIONAL_RETALIATION', 'val': 1,
                             'description': '{Topornik obrońca}\nKontratakuje 2 razy na rundę'},
    'lotsDefenderRage': {'type': 'SPELLCASTER', 'subtype': 'spell.lotsDefenderRage', 'val': 0},
    'casts': {'type': 'CASTS', 'val': 1}}
stats(m5('h5Dwarf3rdBattleRager'), 3, 8, 4, (2, 5), 27, 6, {'gold': 250}, 8)
# level 4
stats(m5('h5DwarfBearRaider'), 4, 9, 12, (6, 9), 35, 7, {'gold': 360}, 4)
stats(m5('h5DwarfBlackbearRaider'), 4, 10, 15, (7, 10), 45, 8, {'gold': 475}, 4)
stats(m5('h5Dwarf3rdWhiteBearRider'), 4, 12, 12, (8, 10), 42, 8, {'gold': 475}, 4)
# level 5
stats(m5('h5DwarfRuneMage'), 5, 10, 9, (11, 14), 50, 4, {'gold': 525}, 3, shots=12)
stats(m5('h5DwarfFlameMage'), 5, 11, 11, (12, 15), 55, 5, {'gold': 600}, 3, shots=14)
stats(m5('h5Dwarf3rdFlameKeeper'), 5, 11, 11, (13, 16), 55, 5, {'gold': 600}, 3, shots=14)
# the user, 28.12: gladiator speed 5, upgrade 7
cr.setdefault(h('bgladiator'), {})['speed'] = 5
cr.setdefault(h('bflameglad'), {})['speed'] = 7
# level 6
cr[h('bmammoth')] = {'upgrades': [lines[6][1], lines[6][4], lines[6][5]]}
# the user, 28.12: base Thane uses the Heroes V Thane model
cr[h('bmammoth')]['graphics'] = {
    'animation': 'h5/Dwarf_Thane/battle.json', 'map': 'h5/Dwarf_Thane/map.json', 'mapMask': ['VV', 'VA'],
    'mapAttackFromLeft': 'h5/Dwarf_Thane/map/atkL.png', 'mapAttackFromRight': 'h5/Dwarf_Thane/map/atkR.png',
    'iconLarge': 'h5/Dwarf_Thane/iconLarge.png', 'iconSmall': 'h5/Dwarf_Thane/iconSmall.png', 'missile': None}
cr[h('bmammoth')]['sound'] = {
    'attack': 'h5/h5_t6_dwarfthane_attack00.ogg', 'wince': 'h5/h5_t6_dwarfthane_hit.ogg',
    'defend': 'h5/h5_t6_dwarfthane_hit.ogg', 'killed': 'h5/h5_t6_dwarfthane_death.ogg',
    'startMoving': 'h5/h5_t6_dwarfthane_movestart.ogg', 'endMoving': 'h5/h5_t6_dwarfthane_moveend.ogg',
    'shoot': None, 'move': None}
stats(m5('h5Dwarf3rdThunderThane'), 6, 14, 14, (14, 18), 95, 10, {'gold': 1200}, 2)
stats(m5('h5DwarfWarlord'), 6, 15, 15, (18, 22), 100, 10, {'gold': 1200}, 2)
# level 7
cr[h('bsfafnir')] = {'upgrades': [lines[7][1], lines[7][4], lines[7][5]]}
stats(m5('h5DwarfMagmaDragon'), 7, 18, 24, (30, 40), 260, 7, {'gold': 3500, 'ore': 2, 'crystal': None}, 1)
stats(m5('h5Dwarf3rdLavaDragon'), 7, 20, 20, (32, 44), 250, 7, {'gold': 3500, 'ore': 2, 'crystal': None}, 1)

# the user, 28.12: every dragon of level 7 gets its own role, all of them keep a breath attack
BREATH = {'type': 'MULTIHEX_UNIT_ATTACK', 'icon': 'h5/abilities/h5FireBreath', 'addInfo': ['FF'],
          'description': '{Ogniste zionięcie}\nTrafia też oddział za celem'}
# Nidhogg - burning: breath, Liquid Flame after attacks, disintegration; the fire shield goes to the Magma Dragon
cr.setdefault(h('demonicfafnir'), {})['abilities'] = {'fireShield': None}
# Magma Dragon - defence: breath, 40% magma shield, one more retaliation, -25% ranged damage
cr[m5('h5DwarfMagmaDragon')].setdefault('abilities', {}).update({
    'lotsExtraRetaliation': {'type': 'ADDITIONAL_RETALIATION', 'val': 1},
    'lotsRangedShield': {'type': 'GENERAL_DAMAGE_REDUCTION', 'subtype': 'damageTypeRanged', 'val': 25,
                         'description': '{Magmowy pancerz}\nObrażenia od strzałów mniejsze o 25%'}})
# Lava Dragon - area: breath, hits all around, a burning trail behind it and Magma Blood;
# the lava burns only enemies, LAVA_DAMAGE per dragon
LAVA_DAMAGE = 20
cr[m5('h5Dwarf3rdLavaDragon')].setdefault('abilities', {}).update({
    'h5LiquidFlame': None,
    'lotsBreath': BREATH,
    'lotsAllAround': {'type': 'ATTACKS_ALL_ADJACENT'},
    # the user, 28.12: no ring around it, the lava only where it walks; Magma Blood instead
    'lotsMagmaBlood': {'type': 'LOTS_MAGMA_BLOOD', 'val': 10},
    'lotsLavaTrail': {'type': 'LOTS_FIELD_TRAIL', 'subtype': 'spell.lotsLavaField', 'val': 3},
    'lotsLavaPower': {'type': 'CREATURE_SPELL_POWER', 'val': LAVA_DAMAGE * 100, 'hidden': True}})
LEVELS = ('none', 'basic', 'advanced', 'expert')
side = {'shape': [['']], 'range': [['']], 'animation': 'C07SPF61', 'appearAnimation': 'C07SPF60',
        'removalAnimation': 'C07SPF62'}
spells = {
    'lotsLavaField': {
        'name': 'Lava', 'type': 'combat', 'targetType': 'LOCATION', 'level': 3,
        'school': {'air': False, 'earth': False, 'fire': True, 'water': False},
        'defaultGainChance': 0, 'gainChance': {}, 'flags': {'indifferent': True, 'special': True},
        'sounds': {'cast': ''}, 'power': 0,
        'levels': {lv: {'range': '0', 'cost': 0, 'power': 0, 'description': '', 'targetModifier': {'clearAffected': True},
                        'battleEffects': {'obstacle': {'type': 'obstacle', 'hidden': False, 'passable': True, 'trap': False,
                                                       'triggerAbility': 'lotsLavaFieldTrigger', 'turnsRemaining': 1,
                                                       'attacker': side, 'defender': side}}}
                   for lv in LEVELS}},
    'lotsLavaFieldTrigger': {
        'name': 'Lava', 'type': 'combat', 'targetType': 'CREATURE', 'level': 3,
        'school': {'air': False, 'earth': False, 'fire': True, 'water': False},
        'defaultGainChance': 0, 'gainChance': {}, 'flags': {'damage': True, 'negative': True, 'special': True},
        'power': 1,
        'levels': {lv: {'range': '0', 'cost': 0, 'power': 0, 'description': '', 'targetModifier': {'smart': True},
                        'battleEffects': {'directDamage': {'type': 'damage'}}} for lv in LEVELS}},
}
for sid in spells:
    pl[f'spell.{SCOPE}.{sid}.name'] = 'Lawa'
RAGE_DESC = ('{Defender\'s Rage}\n\nFor 2 turns the unit is out of control: it attacks a random enemy it can reach '
             '(never an ally), else runs to the nearest one; it strikes back first and its retaliations deal 50% more '
             'damage. Does not cost the turn.')
spells['lotsDefenderRage'] = {
    'type': 'ability', 'name': "Defender's Rage", 'targetType': 'NO_TARGET', 'level': 0, 'power': 1,
    'school': {'air': False, 'earth': False, 'fire': False, 'water': False},
    'defaultGainChance': 0, 'gainChance': {}, 'animation': {'affect': ['C01SPF']}, 'sounds': {'cast': 'BERSERK'},
    'graphics': {}, 'flags': {'positive': True}, 'targetCondition': {}, 'canCastWithoutSkip': True,
    'levels': {'base': {'range': '0', 'power': 0, 'cost': 0, 'description': RAGE_DESC,
                        'battleEffects': {'rage': {'type': 'core:timed', 'self': True, 'bonus': {
                            'rage': {'type': 'LOTS_ENEMY_RAGE', 'duration': 'N_TURNS', 'turns': 2},
                            'firstStrike': {'type': 'FIRST_STRIKE', 'duration': 'N_TURNS', 'turns': 2},
                            'retaliation': {'type': 'LOTS_RETALIATION_DAMAGE', 'val': 50, 'duration': 'N_TURNS',
                                            'turns': 2}}}}},
               'none': {}, 'basic': {}, 'advanced': {}, 'expert': {}}}
pl[f'spell.{SCOPE}.lotsDefenderRage.name'] = 'Szał obrońcy'
for lv in ('none', 'basic', 'advanced', 'expert'):
    pl[f'spell.{SCOPE}.lotsDefenderRage.description.{lv}'] = (
        '{Szał obrońcy}\n\nPrzez 2 tury jednostka jest poza kontrolą: atakuje losowego wroga w zasięgu (nigdy sojusznika), '
        'a gdy żadnego nie ma, biegnie do najbliższego; kontratakuje, zanim zostanie trafiona, a jej kontrataki '
        'zadają 50% więcej obrażeń. Nie zabiera tury.')

names = {
    m5('h5Dwarf3rdStoneDefender'): ('Kamienny Strażnik', 'Kamienni Strażnicy'),
    m5('h5DwarfStoutDefender'): ('Tarczownik', 'Tarczownicy'),
    m5('h5DwarfDefender'): ('Weteran Obrońców', 'Weterani Obrońców'),
    m7('h7FortressKoboldScout'): ('Kobold Zwiadowca', 'Koboldy Zwiadowcy'),
    m7('h7FortressKoboldPathfinder'): ('Kobold Tropiciel', 'Koboldy Tropiciele'),
    m5('h5Dwarf3rdHarpooner'): ('Krasnoludzki Harpunnik', 'Krasnoludzcy Harpunnicy'),
    m5('h5DwarfAxeThrower'): ('Harcownik', 'Harcownicy'),
    m5('h5DwarfBerserker'): ('Krasnoludzki Berserker', 'Krasnoludzcy Berserkerzy'),
    m5('h5Dwarf3rdBattleRager'): ('Bitewny Szaleniec', 'Bitewni Szaleńcy'),
    m5('h5DwarfBearRaider'): ('Jeździec Niedźwiedzi', 'Jeźdźcy Niedźwiedzi'),
    m5('h5DwarfBlackbearRaider'): ('Jeździec Czarnego Niedźwiedzia', 'Jeźdźcy Czarnych Niedźwiedzi'),
    m5('h5Dwarf3rdWhiteBearRider'): ('Jeździec Białego Niedźwiedzia', 'Jeźdźcy Białych Niedźwiedzi'),
    m5('h5DwarfRuneMage'): ('Runiczny Kapłan', 'Runiczni Kapłani'),
    m5('h5DwarfFlameMage'): ('Runiczny Patriarcha', 'Runiczni Patriarchowie'),
    m5('h5Dwarf3rdFlameKeeper'): ('Strażnik Run', 'Strażnicy Run'),
    m5('h5Dwarf3rdThunderThane'): ('Burzowy Than', 'Burzowi Thanowie'),
    m5('h5DwarfWarlord'): ('Pan Wojny', 'Panowie Wojny'),
    m5('h5DwarfMagmaDragon'): ('Smok Magmowy', 'Smoki Magmowe'),
    m5('h5Dwarf3rdLavaDragon'): ('Smok Lawowy', 'Smoki Lawowe'),
}
for cid, (s, p) in names.items():
    scope, name = cid.split(':')
    pl[f'creatures.{scope}.{name}.name.singular'] = s
    pl[f'creatures.{scope}.{name}.name.plural'] = p

if os.path.isdir(OUT):
    shutil.rmtree(OUT)
cfg = os.path.join(OUT, 'content', 'config', 'lots', 'crownwork')
os.makedirs(cfg)
for fn, data in (('towns.json', towns), ('creatures.json', cr), ('spells.json', spells), ('polish.json', pl)):
    json.dump(data, open(os.path.join(cfg, fn), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
mod = {
    'name': 'Crownwork: dwarves of Heroes V',
    'description': ('Highlands Modern is renamed Crownwork and gets the Heroes V dwarves of Heroes Memorial: alternative '
                    'upgrades on levels 1-3, 6 and 7 and alternative dwellings on levels 1 (Kobold Burrows, chosen on the '
                    'first day), 4 (Bear Den) and 5 (Hall of Runes). The Brute loses its double attack, the Mountain Guard '
                    'and the Harpooner get new abilities. Needs the LotS fork of VCMI.'),
    'polish': {'name': 'Crownwork: krasnoludy z Heroes V',
               'description': ('Highlands Modern zmienia nazwę na Crownwork i dostaje krasnoludy z Heroes V z Heroes Memorial: '
                               'alternatywne ulepszenia na poziomach 1-3, 6 i 7 oraz alternatywne siedliska na poziomach 1 '
                               '(Nory koboldów, wybór pierwszego dnia), 4 (Niedźwiedzie leże) i 5 (Sala Run). Silnoręki traci '
                               'podwójny atak, Strażnik Gór i Harpunnik dostają nowe zdolności. Wymaga wersji VCMI z LotS.'),
               'translations': ['config/lots/crownwork/polish.json']},
    'version': '0.1.0', 'author': 'Legacy of the Silence port', 'modType': 'Town',
    'depends': ['highlands-town', HL, 'heroes-memorial.h5', 'heroes-memorial.h7', 'tears-of-ashan2', L8],
    'factions': ['config/lots/crownwork/towns.json'],
    'creatures': ['config/lots/crownwork/creatures.json'],
    'spells': ['config/lots/crownwork/spells.json'],
}
json.dump(mod, open(os.path.join(OUT, 'mod.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
print('buildings:', sorted(new_buildings))
