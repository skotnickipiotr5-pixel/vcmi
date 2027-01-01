"""Heroes IV-VII Memorial: Light and Dark magic merged into the schools and skills of Tears of Ashan (the user, 27.12).

The memorial ships compat-tears-of-ashan submods for this, but they depend on the mod "tears-of-ashan", which is
"tears-of-ashan2" here, so they stay off. This submod repeats their school part with the right scope:
- memorial spells, creatures and artifacts use the Light / Dark schools of Tears of Ashan, the demon marker too;
- the memorial's own Light Magic / Dark Magic skills are no longer offered, its two spellbook bookmarks are hidden;
- the Magic Academies teach by the Light Magic / Dark Magic skills of Tears of Ashan;
- spells that repeat one already in the game (H3, Tears of Ashan, New Old Spells, LotS) are not taught any more,
  and of spells repeated between the memorial generations only the newest stays (the user, 27.12);
- the memorial scripts look for the schools and spells of "tears-of-ashan2".
Gating / Blood Rage parts of the compat submods are left out (not asked).

usage: gen.py <output dir>"""
import copy
import glob
import json
import os
import re
import sys
import zipfile

sys.path.insert(0, '/tmp/nt')
from lj import load, loads  # noqa: E402

U = '/mnt/user-data/uploads/vcmi-lots/Mods/'
MEM = U + 'heroes-memorial/'
OUT = sys.argv[1]
TOA = 'tears-of-ashan2'
GEN = {'h4': 'Content3.zip', 'h5': 'Content14.zip', 'h6': 'Content13.zip', 'h7': 'Content16.zip'}
HERO_SPELLS = {'h4': 'config/h4/spells.json', 'h5': 'config/h5/spells/heroSpells.json',
               'h6': 'config/h6/spells/hero.json', 'h7': 'config/h7/spells.json'}
ORDER = ['h4', 'h5', 'h6', 'h7']


def read_mem(sub, rel):
    """a file of the memorial (sub: '' or 'Mods/h5' ...): unpacked Content folder first (version 2026-12-28), else its zip"""
    base = MEM + (sub + '/' if sub else '')
    path = base + 'Content/' + rel
    if os.path.exists(path):
        return open(path, encoding='utf-8-sig').read()
    zips = glob.glob(base + 'Content*.zip')
    if not zips:
        return None
    z = zipfile.ZipFile(zips[0])
    return z.read(rel).decode('utf-8-sig') if rel in z.namelist() else None


def rescope(text):
    return text.replace('"tears-of-ashan:', f'"{TOA}:')


def norm(name):
    """comparable name: no generation tag, no articles, singular ("Blindness" = "Blind", "Mass Slow" = "Mass Slow")"""
    n = re.sub(r'\s*\(H\d\)\s*$', '', name).lower()
    n = re.sub(r'[^a-z ]', '', n)
    n = re.sub(r'\b(the|of)\b', '', n)
    n = re.sub(r'ness\b|s\b', '', n)
    return n.replace(' ', '')


def existing_names():
    """normalised names of the spells already in the game outside the memorial"""
    names = {}
    for f in glob.glob('/home/claude/vcmi/config/spells/*.json'):
        for k, s in load(f).items():
            if isinstance(s, dict):
                names[norm(re.sub(r'(?<!^)([A-Z])', r' \1', k))] = 'H3: ' + k
    z = zipfile.ZipFile(U + 'tears-of-ashan2/content.zip')
    for n in z.namelist():
        if n.lower().startswith('config/spells/') and n.endswith('.json'):
            for k, s in loads(z.read(n).decode('utf-8-sig')).items():
                if isinstance(s, dict) and s.get('name'):
                    names[norm(s['name'])] = 'Tears of Ashan: ' + s['name']
    for n in ('Confusion', 'Deep Freeze', 'Dragon Strength', 'Fear', 'Levitation', 'Puppet Master', 'Vampirism',
              'Vigour', 'Wasp Swarm'):
        names[norm(n)] = 'New Old Spells: ' + n
    # the user, 1.01: spells of the other mods with hero spells count too
    others = [('New Summon Spells', U + 'new-summon-spells/content.zip', None)] + [
        ('Age of Mythology', U + p, None) for p in (
            'aom-norse/Content/config/spells.json', 'aom-greek/Content/config/spells.json',
            'aom-aztec/Content/config/spells.json', 'aom-egyptian/Content/config/spells.json',
            'aom-shenzhou/Content/config/spells.json', 'aom-takamagahara/Content/config/spells.json',
            'aom-atlantean/Content/config/aom/atlantean/spells.json')] + [
        ('Gród', U + 'grod-town/content/config/grod/spells.json', None)]
    for label, path, _ in others:
        if not os.path.exists(path):
            continue
        if path.endswith('.zip'):
            z = zipfile.ZipFile(path)
            datas = [loads(z.read(n).decode('utf-8-sig')) for n in z.namelist() if n.endswith('.json') and 'spell' in n.lower()]
        else:
            datas = [load(path)]
        for d in datas:
            for k, s in d.items():
                if isinstance(s, dict) and s.get('name') and s.get('level') and s.get('type') in ('combat', 'adventure'):
                    names.setdefault(norm(s['name']), label + ': ' + s['name'])
    for k, s in load('/home/claude/vcmi/lots-mods/spells/content/config/lots/spells/spells.json').items():
        if isinstance(s, dict) and s.get('name'):
            names[norm(s['name'])] = 'LotS: ' + s['name']
    return names


def memorial_spells():
    """id -> (generation, key, name, school, level) of the memorial's Light and Dark hero spells"""
    out = {}
    for g in ORDER:
        d = loads(read_mem(f'Mods/{g}', HERO_SPELLS[g]))
        for k, s in d.items():
            if not isinstance(s, dict):
                continue
            # creature abilities and triggers (level 0) are not taught, a repeat of them is harmless
            if s.get('type') == 'ability' or not s.get('level'):
                continue
            sch = json.dumps(s.get('school', {}))
            # the user, 1.01: spells of every school, not only Light and Dark, are checked for repeats
            school = 'light' if 'lightSchool' in sch else 'dark' if 'darkSchool' in sch else \
                '/'.join(x for x in ('air', 'earth', 'fire', 'water') if s.get('school', {}).get(x)) or None
            if school:
                out[f'heroes-memorial.{g}:{k}'] = (g, k, s.get('name', k), school, s.get('level'), s)
    return out


def removed_spells(spells, names):
    """spells not taught any more -> reason"""
    removed = {}
    groups = {}
    for sid, (g, k, name, school, level, s) in spells.items():
        n = norm(name)
        if n in names:
            removed[sid] = 'powtarza: ' + names[n]
        else:
            groups.setdefault(n, []).append(sid)
    for n, ids in groups.items():
        if len(ids) > 1:
            ids.sort(key=lambda i: ORDER.index(spells[i][0]))
            for sid in ids[:-1]:
                removed[sid] = 'starsza wersja: ' + spells[ids[-1]][2]
    return removed


SKILL = {'memorialLightMagic': f'{TOA}:lightMagic', 'memorialDarkMagic': f'{TOA}:darkMagic',
         'heroes-memorial:memorialLightMagic': f'{TOA}:lightMagic',
         'heroes-memorial:memorialDarkMagic': f'{TOA}:darkMagic'}


def fix_limiter(lim):
    if isinstance(lim, dict):
        out = {}
        for k, v in lim.items():
            if k == 'secondary' and isinstance(v, dict):
                out[k] = {SKILL.get(s, s): lv for s, lv in v.items()}
            else:
                out[k] = fix_limiter(v)
        return out
    if isinstance(lim, list):
        return [fix_limiter(x) for x in lim]
    return lim


def academies(spells, removed, names_of):
    """full reward lists of the Magic Academies: Tears of Ashan skills, removed spells left out"""
    patches = {}
    dropped = 0
    for g in ORDER:
        d = loads(read_mem(f'Mods/{g}', f'config/{g}memorial/magic.json'))
        for obj, o in d.items():
            for tname, t in o['types'].items():
                rewards = []
                for r in t['rewards']:
                    r = copy.deepcopy(r)
                    r['limiter'] = fix_limiter(r.get('limiter', {}))
                    bonuses = r.get('bonuses', [])
                    keep = [b for b in bonuses if not (b.get('type') == 'SPELL' and b.get('subtype') in removed)]
                    if len(keep) != len(bonuses):
                        dropped += len(bonuses) - len(keep)
                        if not keep:
                            continue
                        r['bonuses'] = keep
                        if isinstance(r.get('message'), str) and ':\n' in r['message']:
                            head = r['message'].rsplit(':\n', 1)[0]
                            r['message'] = head + ':\n' + ', '.join(names_of(b['subtype']) for b in keep)
                    rewards.append(r)
                patches[f'heroes-memorial.{g}:{obj}'] = {'types': {tname: {'rewards': rewards}}}
    return patches, dropped


def compat_files():
    """school parts of the memorial's own compat submods, rescoped"""
    parts = {'creatures': [], 'spells': [], 'artifacts': [], 'objects': [], 'skills': []}
    srcs = [('', 'Mods/compat-tears-of-ashan')] + [(g, f'Mods/{g}/Mods/compat-tears-of-ashan') for g in ORDER] + \
           [('dynasty', 'Mods/dynasty-weapons/Mods/compat-tears-of-ashan')]
    wanted = {'config/toa/creatures.json': 'creatures', 'config/toa/spells.json': 'spells',
              'config/toa/artifacts.json': 'artifacts', 'config/toa/objects.json': 'objects',
              'config/toa/skills.json': 'skills'}
    for g, sub in srcs:
        for n, kind in wanted.items():
            text = read_mem(sub, n)
            if text is None:
                continue
            data = loads(rescope(text))
            if kind == 'skills' and g:  # the h5 one is Blood Rage, not schools
                continue
            if kind == 'objects':  # the academies are written whole below
                data = {k: v for k, v in data.items() if 'MemorialMagic' not in k}
                if not data:
                    continue
            parts[kind].append((f'{g or "memorial"}', data))
    return parts


def scripts(out):
    """memorial scripts that name tears-of-ashan, with the scope of this game"""
    files = [('', 'scripts/lib/memorialSchools.lua'), ('Mods/h7', 'scripts/combat/h7ImmuneLib.lua')]
    for sub, n in files:
        text = read_mem(sub, n)
        text = text.replace('"tears-of-ashan:', f'"{TOA}:').replace("'tears-of-ashan:", f"'{TOA}:")
        p = os.path.join(out, 'content', n)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, 'w', encoding='utf-8', newline='\n').write(text)


def main():
    spells = memorial_spells()
    names = existing_names()
    removed = removed_spells(spells, names)

    def name_of(sid):
        return spells[sid][2] if sid in spells else sid.split(':')[-1]

    cfg = os.path.join(OUT, 'content', 'config', 'lots', 'memorial-toa')
    os.makedirs(cfg, exist_ok=True)
    mod = {
        'name': 'Memorial: Light and Dark magic of Tears of Ashan',
        'description': ('Heroes IV-VII Memorial uses the Light and Dark schools and skills of Tears of Ashan: its spells, '
                        'creatures and artifacts are moved to them, its own two skills and spellbook bookmarks are hidden, '
                        'the Magic Academies teach by the Tears of Ashan skills. Spells repeating one already in the game '
                        'are not taught; of spells repeated between the memorial generations the newest stays.'),
        'polish': {'name': 'Memorial: magia Światła i Ciemności z Tears of Ashan',
                   'description': ('Heroes IV-VII Memorial korzysta ze szkół i umiejętności Światła i Ciemności z Tears of Ashan: '
                                   'jego czary, jednostki i artefakty przechodzą do nich, własne dwie umiejętności i zakładki '
                                   'księgi są ukryte, Akademie Magii uczą według umiejętności z Tears of Ashan. Czary powtarzające '
                                   'te, które już są w grze, nie są nauczane; z powtórzeń między generacjami zostaje najnowsza.')},
        'version': '0.1.0', 'author': 'Legacy of the Silence port', 'modType': 'Compatibility',
        'depends': ['heroes-memorial', 'heroes-memorial.h4', 'heroes-memorial.h5', 'heroes-memorial.h6',
                    'heroes-memorial.h7', 'heroes-memorial.dynasty-weapons', TOA],
        'spellSchools': {'heroes-memorial:lightSchool': {'schoolBookmark': ''},
                         'heroes-memorial:darkSchool': {'schoolBookmark': ''}},
    }
    for kind, items in compat_files().items():
        for src, data in items:
            fn = f'{kind}-{src}.json'
            json.dump(data, open(os.path.join(cfg, fn), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
            mod.setdefault(kind, []).append(f'config/lots/memorial-toa/{fn}')
    acad, dropped = academies(spells, removed, name_of)
    json.dump(acad, open(os.path.join(cfg, 'academies.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)
    mod.setdefault('objects', []).append('config/lots/memorial-toa/academies.json')
    scripts(OUT)
    json.dump(mod, open(os.path.join(OUT, 'mod.json'), 'w', encoding='utf-8'), indent='\t', ensure_ascii=False)

    # list for the document
    rows = []
    for sid, (g, k, name, school, level, s) in spells.items():
        rows.append({'id': sid, 'gen': g.upper(), 'name': name, 'school': school, 'level': level,
                     'removed': removed.get(sid), 'desc': desc_of(s)})
    json.dump(rows, open(os.path.join(OUT, '..', 'memorial-toa-spells.json'), 'w', encoding='utf-8'), ensure_ascii=False, indent=1)
    print(len(spells), 'spells,', len(removed), 'removed,', dropped, 'academy bonuses dropped,', len(acad), 'academies')


def desc_of(s):
    lv = s.get('levels', {})
    for key in ('expert', 'advanced', 'basic', 'none', 'base'):
        d = lv.get(key, {}).get('description')
        if d:
            return d
    return ''


main()
