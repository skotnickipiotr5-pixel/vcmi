"""Dai Viet (the user, 1.01): the town's own abilities go, only shooting, flying and the dragon nature stay;
the new abilities come later (LOTS_BACKLOG.md)."""
import json, os
OUT = 'daiviet'
REMOVE = {
    'dv_creature_lvl1_up': ['rangedDamageReduction'],
    'dv_creature_lvl2': ['defenceReduction'],
    'dv_creature_lvl2_up': ['defenceReduction'],
    'dv_creature_lvl3': ['resistAura', 'reduceDamage'],
    'dv_creature_lvl3_up': ['resistAura', 'reduceDamage', 'additionalDefence'],
    'dv_creature_lvl4': ['rangedDamageReduction', 'joustingDamage'],
    'dv_creature_lvl4_up': ['rangedDamageReduction', 'joustingDamage'],
    'dv_creature_lvl5': ['blinds', 'magicResistance', 'hpRegen'],
    'dv_creature_lvl5_up': ['blinds', 'magicResistance', 'hpRegen'],
    'dv_creature_lvl6': ['oppositeMountain', 'casts', 'iceboltPower', 'castsMagicArrow', 'immunityWater', 'moreEarth',
                         'learnWaterWalk'],
    'dv_creature_lvl6b': ['oppositeWater', 'casts', 'implosionPower', 'castsMagicArrow', 'immunityEarth', 'moreWater',
                          'learnTownPortal'],
    'dv_creature_lvl7': ['KING_1', 'spellImmunity', 'lifeLeech'],
    'dv_creature_lvl7_up': ['KING_1', 'spellImmunity', 'lifeLeech'],
}
creatures = {f'dai-viet:{cid}': {'abilities': {k: None for k in keys}} for cid, keys in REMOVE.items()}

import sys
sys.path.insert(0, '/tmp/nt')
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'newtowns8'))
from lj import load  # noqa: E402
import stats  # noqa: E402
U = '/mnt/user-data/uploads/vcmi-lots/Mods/'
SCOPE = 'legacy-of-the-silence.town-tweaks.daiviet'
DV = load(U + 'dai-viet/content/config/daiviet/town/buildings.json')['daiviet']['town']['buildings']
DS = load(U + 'dai-viet/content/config/daiviet/town/structures.json')['daiviet']['town']['structures']
CHI = load(U + 'aom-shenzhou/Content/config/creatures.json')
pl, spells = {}, {}

# ---- level 6 (the user, 1.01): the Sage (unused AoM model) with the Water and the Mountain Spirit as alternative upgrades
sage = CHI['aomChiCommander']
creatures['lotsDvSage'] = {
    'level': 6, 'faction': 'daiviet', 'attack': 14, 'defense': 14, 'damage': {'min': 14, 'max': 19}, 'hitPoints': 95,
    'speed': 7, 'shots': 12, 'growth': 2, 'aiValue': 1400, 'fightValue': 1100, 'cost': {'gold': 1000},
    'upgrades': ['dai-viet:dv_creature_lvl6', 'dai-viet:dv_creature_lvl6b'],
    'name': {'singular': 'Sage', 'plural': 'Sages'},
    'graphics': sage['graphics'], 'sound': sage['sound'],
    'abilities': {
        'shooter': {'type': 'SHOOTER'},
        'magicResistance': {'type': 'MAGIC_RESISTANCE', 'val': 20},
        'shield': {'type': 'SPELLCASTER', 'subtype': 'spell.shield', 'val': 2},
        'casts': {'type': 'CASTS', 'val': 3},
    },
}
pl['creatures.' + SCOPE + '.lotsDvSage.name.singular'] = 'Mędrzec'
pl['creatures.' + SCOPE + '.lotsDvSage.name.plural'] = 'Mędrcy'


def line_spell(name, effect_key, obstacle, desc):
    side = {'shape': [[''], ['R'], ['L']], 'range': [['']]}
    side.update(obstacle.pop('look'))
    return {'type': 'ability', 'name': name, 'targetType': 'LOCATION', 'level': 0, 'power': 0,
            'school': {'air': False, 'earth': False, 'fire': False, 'water': False},
            'defaultGainChance': 0, 'gainChance': {}, 'animation': {}, 'sounds': {'cast': obstacle.pop('sound')},
            'graphics': {}, 'flags': {'indifferent': True}, 'targetCondition': {},
            'levels': {'base': {'range': 'X', 'power': 0, 'cost': 0, 'description': desc,
                                'battleEffects': {effect_key: dict(type='core:obstacle', attacker=side, defender=side, **obstacle)}},
                       'none': {}, 'basic': {}, 'advanced': {}, 'expert': {}}}


spells['lotsDvFlood'] = line_spell('Flood', 'flood', {
    'hidden': False, 'passable': True, 'trap': True, 'turnsRemaining': 2, 'sound': 'QUIKSAND',
    'look': {'animation': 'C17SPE1', 'appearAnimation': 'C17SPE0'}},
    'Floods 3 hexes in a row for 2 rounds: a unit entering them must stop.')
spells['lotsDvMountains'] = line_spell('Raise Mountains', 'rocks', {
    'hidden': False, 'passable': False, 'trap': False, 'turnsRemaining': 3, 'sound': 'QUIKSAND',
    'look': {'animation': 'C15SPE1', 'appearAnimation': 'C15SPE0', 'removalAnimation': 'C15SPE2'}},
    'Raises rocks on 3 hexes in a row for 3 rounds: nobody can walk through them.')
spells['lotsDvCurrent'] = {
    'type': 'ability', 'name': 'Rushing Current', 'targetType': 'CREATURE', 'level': 0, 'power': 0,
    'school': {'air': False, 'earth': False, 'fire': False, 'water': False},
    'defaultGainChance': 0, 'gainChance': {}, 'animation': {'affect': ['C09SPW0']}, 'sounds': {'cast': 'SLOW'},
    'graphics': {}, 'flags': {'negative': True}, 'targetCondition': {},
    'levels': {'base': {'range': '0', 'power': 0, 'cost': 0, 'description': '-2 Speed until its next turn.',
                        'battleEffects': {'slow': {'type': 'core:timed', 'bonus': {
                            'slow': {'type': 'STACKS_SPEED', 'val': -2, 'duration': 'N_TURNS', 'turns': 1}}}}},
               'none': {}, 'basic': {}, 'advanced': {}, 'expert': {}}}
pl[f'spell.{SCOPE}.lotsDvFlood.name'] = 'Przypływ'
pl[f'spell.{SCOPE}.lotsDvMountains.name'] = 'Wznoszenie gór'
pl[f'spell.{SCOPE}.lotsDvCurrent.name'] = 'Rwący nurt'
for lv in ('none', 'basic', 'advanced', 'expert'):
    pl[f'spell.{SCOPE}.lotsDvFlood.description.{lv}'] = '{Przypływ}\n\nZalewa 3 pola w linii na 2 rundy: jednostka, która na nie wejdzie, musi się zatrzymać.'
    pl[f'spell.{SCOPE}.lotsDvMountains.description.{lv}'] = '{Wznoszenie gór}\n\nWznosi skały na 3 polach w linii na 3 rundy: nie można przez nie przejść.'
    pl[f'spell.{SCOPE}.lotsDvCurrent.description.{lv}'] = '{Rwący nurt}\n\n-2 do szybkości do końca następnej tury celu.'

water = creatures['dai-viet:dv_creature_lvl6']
water.update({'hitPoints': 115, 'cost': {'gold': 1300}, 'growth': 2})
water['abilities'].update({
    'lotsCurrent': {'type': 'SPELL_AFTER_ATTACK', 'subtype': f'spell.lotsDvCurrent', 'val': 100, 'addInfo': [0, 0],
                    'description': '{Rwący nurt}\nZaatakowany wróg ma -2 do szybkości do końca swojej następnej tury'},
    'lotsFlood': {'type': 'SPELLCASTER', 'subtype': 'spell.lotsDvFlood', 'val': 3},
    'lotsFloodOnce': {'type': 'LOTS_SPELL_CASTS_LIMIT', 'subtype': 'spell.lotsDvFlood', 'val': 1},
    'lotsIceBolt': {'type': 'SPELLCASTER', 'subtype': 'spell.iceBolt', 'val': 2},
    'lotsIceBoltPower': {'type': 'SPECIFIC_SPELL_POWER', 'subtype': 'spell.iceBolt', 'val': 15},
    'lotsCasts': {'type': 'CASTS', 'val': 3},
    'lotsWaterImmunity': {'type': 'SPELL_SCHOOL_IMMUNITY', 'subtype': 'spellSchool.water'},
})
mountain = creatures['dai-viet:dv_creature_lvl6b']
mountain.update({'hitPoints': 115, 'cost': {'gold': 1300}, 'growth': 2})
mountain['abilities'].update({
    'lotsMountains': {'type': 'SPELLCASTER', 'subtype': 'spell.lotsDvMountains', 'val': 3},
    'lotsMountainsOnce': {'type': 'LOTS_SPELL_CASTS_LIMIT', 'subtype': 'spell.lotsDvMountains', 'val': 1},
    # the user: a weak Implosion - 15 damage per Spirit
    'lotsImplosion': {'type': 'SPELLCASTER', 'subtype': 'spell.implosion', 'val': 2},
    'lotsImplosionPower': {'type': 'SPECIFIC_SPELL_POWER', 'subtype': 'spell.implosion', 'val': 15},
    'lotsCasts': {'type': 'CASTS', 'val': 3},
    'lotsRoot': {'type': 'BATTLE_EVENT_TRIGGER', 'subtype': 'heroes-memorial.h5:h5PreparedPosition', 'val': 4,
                 'description': '{Korzeń ziemi}\n+4 do obrony, dopóki stoi na polu, na którym zaczął bitwę'},
    'lotsEarthImmunity': {'type': 'SPELL_SCHOOL_IMMUNITY', 'subtype': 'spellSchool.earth'},
})

# ---- level 8: the Black Tortoise (Kim Quy) of AoM Shenzhou
xuanwu = CHI['aomChiXuanwu']
e = stats.eighth(xuanwu)
e.update({'cost': {'gold': 12000, 'crystal': 4}, 'upgrades': [], 'faction': 'daiviet', 'special': False,
          'abilities': {'bT_titanize': None}})
creatures['aom-shenzhou:aomChiXuanwu'] = e
pl['creatures.aom-shenzhou.aomChiXuanwu.name.singular'] = 'Kim Quy'
pl['creatures.aom-shenzhou.aomChiXuanwu.name.plural'] = 'Kim Quy'

# ---- the town: level 6 line in the Water Temple (Sage) and the Mountain Temple (upgrade), the dragons on level 7
# in the Heavenly Palace, the 8th level without its own building picture
buildings = {
    'dwellingLvl6': {'name': 'Temple of Spirits', 'description': 'Allows you to recruit Sages.'},
    'dwellingUpLvl6': {'name': 'Mountain Temple', 'description': 'Allows you to upgrade Sages to Water or Mountain Spirits.',
                       'cost': DV['dwellingLvl7']['cost'], 'upgrades': 'dwellingLvl6'},
    'dwellingUp2Lvl6': {'name': 'Mountain Temple', 'description': 'Allows you to recruit Mountain Spirits.',
                        'mode': 'auto', 'requires': ['allOf', ['dwellingUpLvl6']]},
    'dwellingLvl7': dict(DV['dwellingLvl8'], requires=['allOf', ['dwellingLvl6']]),
    'dwellingUpLvl7': dict(DV['dwellingUpLvl8'], upgrades='dwellingLvl7'),
    'dwellingLvl8': {'name': 'Kim Quy Shrine', 'description': 'Allows you to recruit Kim Quy.',
                     'cost': {'gold': 30000, 'wood': 40, 'ore': 40, 'mercury': 25, 'sulfur': 25, 'crystal': 25, 'gems': 25},
                     'requires': None, 'lotsRequiresAllDwellings': True},
    'dwellingUpLvl8': None,
}
structures = {'dwellingUpLvl6': DS['dwellingLvl7'], 'dwellingLvl7': DS['dwellingLvl8'], 'dwellingUpLvl7': DS['dwellingUpLvl8'],
              'dwellingLvl8': None, 'dwellingUpLvl8': None}
hall = load(U + 'dai-viet/content/config/daiviet/town/faction.json')['daiviet']['town']['hallSlots']
hall[-1] = [['dwellingLvl5', 'dwellingUpLvl5'], ['dwellingLvl6', 'dwellingUpLvl6'], ['dwellingLvl7', 'dwellingUpLvl7'],
            ['dwellingLvl8']]
towns = {'dai-viet:daiviet': {'town': {
    'creatures': {'modify@6': [f'{SCOPE}:lotsDvSage', 'dai-viet:dv_creature_lvl6', 'dai-viet:dv_creature_lvl6b'],
                  'modify@7': ['dai-viet:dv_creature_lvl7', 'dai-viet:dv_creature_lvl7_up'],
                  'modify@8': ['aom-shenzhou:aomChiXuanwu']},
    'buildings': buildings, 'structures': structures, 'hallSlots': hall}}}
for b, (n, d) in {'dwellingLvl6': ('Świątynia Duchów', 'Pozwala rekrutować: Mędrcy.'),
                  'dwellingUpLvl6': ('Świątynia Góry', 'Pozwala ulepszać Mędrców w Duchy Wody lub Duchy Góry.'),
                  'dwellingUp2Lvl6': ('Świątynia Góry', 'Pozwala rekrutować: Duchy Góry.'),
                  'dwellingLvl8': ('Świątynia Kim Quy', 'Pozwala rekrutować: Kim Quy.')}.items():
    pl[f'building.dai-viet.daiviet.{b}.name'] = n
    pl[f'building.dai-viet.daiviet.{b}.description'] = d

cfg = os.path.join(OUT, 'content', 'config', 'lots', 'daiviet')
os.makedirs(cfg, exist_ok=True)
# fixes of the Dai Viet files (the user, 1.01): broken JSON of the level-2 sounds, of Son Tinh's army and of the General's
# battle animation; the upgraded Stone Slingers on the arrow towers need a missile
creatures['dai-viet:dv_creature_lvl2'].update({'sound': {
    'attack': 'AGRMATTK.wav', 'defend': 'AGRMDFND.wav', 'killed': 'AGRMKILL.wav', 'move': 'AGRMMOVE.wav', 'wince': 'AGRMWNCE.wav'}})
creatures['dai-viet:dv_creature_lvl2_up']['graphics'] = {'missile': {
    'projectile': 'PHALF.DEF', 'frameAngles': [90, 60, 45, 20, 0, -20, -45, -60, -90]}}
# the new abilities (the user, 1.01; LOTS_BACKLOG.md), first batch 2.01
new_abilities = {
    # tier 2 upgraded: Prey Tracking - +3% per hex the prey moves, up to +45%, spent on the next attack at it
    'dv_creature_lvl2_up': {'lotsPrey': {'type': 'LOTS_PREY_TRACKING', 'val': 3, 'addInfo': 45}},
    # tier 3 upgraded (turtles): Weight of Eternity (no forced movement of adjacent allies while the turtles stand),
    # Deferred Suffering (40% of the damage of adjacent allies comes over the next 3 rounds)
    'dv_creature_lvl3_up': {'lotsAnchor': {'type': 'LOTS_ANCHOR'},
                            'lotsDeferred': {'type': 'LOTS_DEFERRED_SUFFERING', 'val': 40}},
    # tier 4 (elephants): Breaking the Line - push back and take the place; an enemy behind: both take 30% again
    'dv_creature_lvl4': {'lotsLineBreak': {'type': 'LOTS_LINE_BREAK', 'val': 30}},
    'dv_creature_lvl4_up': {'lotsLineBreak': {'type': 'LOTS_LINE_BREAK', 'val': 30}},
}
# tier 1 upgraded (Bamboo Villagers): once per battle, at least 30 in the stack, a wooden barricade (the user's model,
# 2.01) on a chosen hex: 1 HP per villager, it never acts, enemies destroy it by attacking
creatures['lotsDvBarricade'] = {
    'name': {'singular': 'Barricade', 'plural': 'Barricades'}, 'faction': 'daiviet', 'level': 1, 'special': True,
    'hitPoints': 1, 'speed': 0, 'attack': 0, 'defense': 0, 'damage': {'min': 0, 'max': 0},
    'cost': {'gold': 0}, 'growth': 0, 'fightValue': 1, 'aiValue': 1, 'advMapAmount': {'min': 1, 'max': 1},
    'abilities': {'inactive': {'type': 'NOT_ACTIVE'}, 'noRetaliation': {'type': 'NO_RETALIATION'},
                  'nonLiving': {'type': 'NON_LIVING'}, 'mind': {'type': 'MIND_IMMUNITY'},
                  'noMorale': {'type': 'NO_MORALE'}, 'noLuck': {'type': 'NO_LUCK'}},
    'graphics': {'animation': 'lots/daiviet/barricade/battle.json', 'map': 'lots/daiviet/barricade/map.json',
                 'iconLarge': 'lots/daiviet/barricade/icons/barricade_large.png',
                 'iconSmall': 'lots/daiviet/barricade/icons/barricade_small.png'},
    'sound': {'killed': 'DRAWBRG.wav', 'wince': 'BLOCK.wav'},
}
pl[f'creatures.{SCOPE}.lotsDvBarricade.name.singular'] = 'Barykada'
pl[f'creatures.{SCOPE}.lotsDvBarricade.name.plural'] = 'Barykady'
spells['lotsDvBarricade'] = {
    'type': 'ability', 'name': 'Barricade', 'targetType': 'LOCATION', 'level': 0, 'power': 0,
    'school': {'air': False, 'earth': False, 'fire': False, 'water': False},
    'defaultGainChance': 0, 'gainChance': {}, 'animation': {}, 'sounds': {'cast': 'BUILDTWN'},
    'flags': {'positive': True, 'special': True}, 'targetCondition': {},
    'levels': {'base': {'range': '0', 'power': 0, 'cost': 0,
                        'description': 'Once per battle (at least 30 villagers): builds a wooden barricade on a free hex next to the villagers, '
                                       '1 HP per villager. It never acts; enemies destroy it by attacking.',
                        'targetModifier': {'clearAffected': True},
                        'battleEffects': {'summon': {'type': 'core:summon', 'id': 'lotsDvBarricade',
                                                     'permanent': False, 'exclusive': False, 'summonSameUnit': False,
                                                     # the user, 2.01: only on a free hex next to the villagers
                                                     'lotsAdjacentHex': True}}},
               'none': {}, 'basic': {}, 'advanced': {}, 'expert': {}},
}
pl[f'spell.{SCOPE}.lotsDvBarricade.name'] = 'Barykada'
for lv in ('none', 'basic', 'advanced', 'expert'):
    pl[f'spell.{SCOPE}.lotsDvBarricade.description.{lv}'] = (
        'Raz na bitwę (co najmniej 30 wieśniaków): stawia drewnianą barykadę na wolnym polu obok wieśniaków, 1 punkt życia na każdego '
        'wieśniaka. Barykada nie działa; wrogowie niszczą ją atakami.')
new_abilities['dv_creature_lvl1_up'] = {
    'lotsBarricade': {'type': 'SPELLCASTER', 'subtype': 'spell.lotsDvBarricade', 'val': 0},
    'lotsBarricadeCasts': {'type': 'CASTS', 'val': 1},
    'lotsBarricadeOnce': {'type': 'LOTS_SPELL_CASTS_LIMIT', 'subtype': 'spell.lotsDvBarricade', 'val': 1},
    'lotsBarricadeMin': {'type': 'LOTS_SPELL_MIN_COUNT', 'subtype': 'spell.lotsDvBarricade', 'val': 30},
    'lotsBarricadePower': {'type': 'CREATURE_SPELL_POWER', 'val': 100, 'hidden': True},
    'noDefaultCast': {'type': 'NO_SPELLCAST_BY_DEFAULT'},
}
for cid, abilities in new_abilities.items():
    creatures.setdefault(f'dai-viet:{cid}', {}).setdefault('abilities', {}).update(abilities)
heroes = {'dai-viet:sontinh': {'army': [
    {'creature': 'dv_creature_lvl1', 'max': 25, 'min': 15},
    {'creature': 'dv_creature_lvl3', 'max': 6, 'min': 4},
    {'creature': 'dv_creature_lvl3', 'max': 6, 'min': 4}]}}
classes = {'dai-viet:dv_might': {'animation': {'battle': {
    'female': 'daiviet/classes/might/battle_female/female.json',
    'male': 'daiviet/classes/might/battle_male/male.json'}}}}
for fn, data in (('creatures.json', creatures), ('towns.json', towns), ('spells.json', spells), ('polish.json', pl),
                 ('heroes.json', heroes), ('heroClasses.json', classes)):
    json.dump(data, open(os.path.join(cfg, fn), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
json.dump({
    'name': 'Dai Viet: LotS abilities',
    'description': 'Dai Viet creatures without their own abilities (shooting, flying and the dragon nature stay); '
                   'the LotS abilities of the town. Needs the LotS fork of VCMI.',
    'polish': {'name': 'Dai Viet: zdolności LotS',
               'description': 'Jednostki Dai Viet bez własnych zdolności (zostają strzelanie, latanie i natura smoka); '
                              'zdolności LotS miasta. Wymaga wersji VCMI z LotS.',
               'translations': ['config/lots/daiviet/polish.json']},
    'version': '0.1.0', 'author': 'Legacy of the Silence port', 'modType': 'Town',
    'depends': ['dai-viet', 'aom-shenzhou', 'heroes-memorial.h5', 'legacy-of-the-silence.level8'],
    'creatures': ['config/lots/daiviet/creatures.json'],
    'factions': ['config/lots/daiviet/towns.json'],
    'spells': ['config/lots/daiviet/spells.json'],
    'heroes': ['config/lots/daiviet/heroes.json'],
    'heroClasses': ['config/lots/daiviet/heroClasses.json'],
}, open(os.path.join(OUT, 'mod.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
print(len(creatures))
