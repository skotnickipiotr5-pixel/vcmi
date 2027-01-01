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
cfg = os.path.join(OUT, 'content', 'config', 'lots', 'daiviet')
os.makedirs(cfg, exist_ok=True)
json.dump(creatures, open(os.path.join(cfg, 'creatures.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
json.dump({
    'name': 'Dai Viet: LotS abilities',
    'description': 'Dai Viet creatures without their own abilities (shooting, flying and the dragon nature stay); '
                   'the LotS abilities of the town. Needs the LotS fork of VCMI.',
    'polish': {'name': 'Dai Viet: zdolności LotS',
               'description': 'Jednostki Dai Viet bez własnych zdolności (zostają strzelanie, latanie i natura smoka); '
                              'zdolności LotS miasta. Wymaga wersji VCMI z LotS.'},
    'version': '0.1.0', 'author': 'Legacy of the Silence port', 'modType': 'Town',
    'depends': ['dai-viet'],
    'creatures': ['config/lots/daiviet/creatures.json'],
}, open(os.path.join(OUT, 'mod.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
print(len(creatures))
