"""8th level for the new towns (the user, 27.12): stat proposals. Shared by the table printer and the mod generator."""
import json, sys
sys.path.insert(0, '/tmp/nt')
ALLC = json.load(open('/tmp/nt/allc.json'))
EXTRA = json.load(open('/tmp/nt/extra.json'))
MEM = json.load(open('/tmp/memcreatures.json'))

# town (mod) -> lines to promote: slot level -> [base, upg1, upg2]; 8: the line whose first upgrade stays alone
AOM = {
    'aom-norse': {7: 'aomNorFafnir aomNorFafnirVenom aomNorFafnirFlame', 8: 'aomNorTitan aomNorTitanYmir aomNorTitanGap'},
    'aom-aztec': {6: 'aomAztButterfly aomAztButterflyBlade aomAztButterflyStar', 7: 'aomAztSoulGuide aomAztSoulFire aomAztSoulChain',
                  8: 'aomAztTitan aomAztTitanEarth aomAztTitanSun'},
    'aom-egyptian': {6: 'aomEgyScarab aomEgyScarabGold aomEgyScarabCrusher', 7: 'aomEgyAvenger aomEgyAvengerBlade aomEgyAvengerFalcon',
                     8: 'aomEgyRaHorus aomEgyRaHorusNoon aomEgyRaHorusDusk'},
    'aom-greek': {6: 'aomGreSiren aomGreSirenSong aomGreSirenFang', 7: 'aomGreScylla aomGreScyllaSix aomGreScyllaReef',
                  8: 'aomGreCerberus aomGreCerberusFire aomGreCerberusGate'},
    'aom-shenzhou': {6: 'aomChiQilin aomChiQilinAuspice aomChiQilinFlame', 7: 'aomChiYazi aomChiYaziGlare aomChiYaziBlade',
                     8: 'aomChiYinglong aomChiYinglongThunder aomChiYinglongRain'},
    'aom-takamagahara': {6: 'aomJapShinigami aomJapShinigamiRevenant aomJapShinigamiVengeful', 7: 'aomJapAsura aomJapAsuraThree aomJapAsuraBlaze',
                         8: 'aomJapOrochi aomJapOrochiKoshi aomJapOrochiMurakumo'},
}
TARGET = {6: {'base': (17, 15, 22, 120, 1300), 'upg': (18.5, 16.5, 25, 150, 1550), 'growth': 2},
          7: {'base': (24, 22, 44, 230, 3300), 'upg': (28, 27, 51, 305, 5000), 'growth': 1}}
L8 = {'att': 31, 'def': 30, 'dmg': 60, 'hp': 650, 'spd': 10}


def mid(c):
    return (c['damage']['min'] + c['damage']['max']) / 2


def promote(units, level):
    """units: [base, upg1, upg2] creature dicts -> new stats per unit, the line moved to the target of the level"""
    t = TARGET[level]
    up = units[1:]
    avg = lambda f: sum(f(u) for u in up) / len(up)  # noqa: E731
    da, dd = t['upg'][0] - avg(lambda u: u['attack']), t['upg'][1] - avg(lambda u: u['defense'])
    fd, fh = t['upg'][2] / avg(mid), t['upg'][3] / avg(lambda u: u['hitPoints'])
    out = []
    for i, u in enumerate(units):
        out.append({'level': level, 'attack': round(u['attack'] + da), 'defense': round(u['defense'] + dd),
                    'damage': {'min': max(1, round(u['damage']['min'] * fd)), 'max': max(1, round(u['damage']['max'] * fd))},
                    'hitPoints': round(u['hitPoints'] * fh / 5) * 5, 'growth': t['growth'],
                    'cost': {'gold': t['base' if i == 0 else 'upg'][4]}})
    return out


def eighth(u, speed=None):
    """a creature dict -> 8th-level stats keeping its profile (attack/defense difference, damage spread)"""
    diff = (u['attack'] - u['defense']) / 2
    f = L8['dmg'] / mid(u)
    return {'level': 8, 'attack': round(L8['att'] + diff), 'defense': round(L8['def'] - diff),
            'damage': {'min': round(u['damage']['min'] * f), 'max': round(u['damage']['max'] * f)},
            'hitPoints': L8['hp'], 'speed': speed or max(u['speed'], L8['spd']), 'growth': 1,
            'cost': {'gold': 12000}}


def proposals():
    rows = []  # (town, id, old, new)
    for mod, lines in AOM.items():
        c = ALLC[mod]
        for level, ids in lines.items():
            ids = ids.split()
            if level < 8:
                for i, n in zip(ids, promote([c[x] for x in ids], level)):
                    rows.append((mod, i, c[i], n))
            else:
                rows.append((mod, ids[1], c[ids[1]], eighth(c[ids[1]])))
    for town, (cid, src) in {'Atlantyda': ('aom-greek:aomGreColossus', EXTRA['aomGreColossus']),
                             'Szczyt': ('aom-shenzhou:aomChiXingtian', EXTRA['aomChiXingtian']),
                             'Xel': ('h75-xel:h75XelColossus', EXTRA['h75XelColossus']),
                             'Sanctuary': ('heroes-memorial.h7:h7NeutralKraken', MEM['heroes-memorial.h7:h7NeutralKraken']),
                             'Gród': ('heroes-memorial.h7:h7DungeonDarkHydra', MEM['heroes-memorial.h7:h7DungeonDarkHydra'])}.items():
        rows.append((town, cid, src, eighth(src)))
    return rows


if __name__ == '__main__':
    def f(c):
        return f"{c['attack']}/{c['defense']} {c['damage']['min']}-{c['damage']['max']} {c['hitPoints']}hp sp{c.get('speed','')} lvl{c.get('level')} {c.get('cost',{}).get('gold')}g"
    for town, cid, old, new in proposals():
        print(f"{town:18} {cid:40} {f(old):40} -> {f(new)}")
