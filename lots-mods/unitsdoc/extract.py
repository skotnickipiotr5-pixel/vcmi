import json,glob,re,os
E='/tmp/ext/extracted'
def load(f):
    t=open(f,encoding='utf-8').read(); t=re.sub(r'^\s*//.*$','',t,flags=re.M); return json.loads(t)
T=json.load(open('/tmp/alltexts.json'))
bt=open('/home/claude/vcmi/config/bonuses.json').read(); bt=re.sub(r'//[^\n]*','',bt); bt=re.sub(r',(\s*[}\]])',r'\1',bt); BT=json.loads(bt)
HIDDEN={k for k,v in BT.items() if v.get('hidden')}
# creatures
CR={}
for f in glob.glob(E+'/configuration/creatures/*.json'):
    b=os.path.basename(f)[:-5]; scope,rest=b.split('_creatures.',1)
    CR[(scope,rest)]=load(f)
byid={}
for (s,i) in CR: byid.setdefault(i,[]).append(s)
SPELL={}; CRN={}
for k,v in T.items():
    m=re.match(r'^spell\.(.+)\.([^.]+)\.name$',k)
    if m: SPELL.setdefault(m.group(2),v)
def crname(scope,i,plural=False):
    return T.get(f'creatures.{scope}.{i}.name.{"plural" if plural else "singular"}') or (CR.get((scope,i),{}).get('name',{}) or {}).get('plural' if plural else 'singular') or i
def resolve(ref, scope):
    if ':' in ref:
        s,i=ref.split(':',1)
        if (s,i) in CR: return (s,i)
        c=[x for x in byid.get(i,[]) if x.startswith(s)]
        if c: return (c[0],i)
    if (scope,ref) in CR: return (scope,ref)
    c=byid.get(ref,[])
    if c:
        c2=[x for x in c if x.startswith(scope)]; return ((c2 or c)[0],ref)
    return None
def subname(sub, kind, scope='core'):
    if not isinstance(sub,str): return ''
    base=sub.split('.',1)[1] if sub.startswith(('spell.','creature.')) else sub
    if kind=='spell':
        return SPELL.get(base.split(':')[-1], base.split(':')[-1])
    r=resolve(base, scope)
    return crname(*r,plural=True) if r else base
EN_PL={
 "{Acid Breath}\nUnit has 50% change to deal 20% more acid damage":"{Kwasowy oddech}\n50% szans, że atak zada 20% więcej obrażeń kwasem.",
}
PAIR_PL={
 ("Acid Breath","Unit has 50% change to deal 20% more acid damage"):("Kwasowy oddech","50% szans, że atak zada 20% więcej obrażeń kwasem."),
 ("Burrowing","This unit can burrow while moving and will ignore battlefield obstacles"):("Ryje pod ziemią","Porusza się pod ziemią, więc ignoruje przeszkody na polu bitwy."),
 ("Cast After Attack","Has a 50% chance of shooting poisoned arrows."):("Zatrute strzały","50% szans, że strzał zatruje cel."),
 ("Enchanter","Can cast Dispel Helpful Spells every 3 turns."):("Zaklinacz","Co 3 rundy może rzucić Rozproszenie pozytywnych zaklęć."),
 ("Enchanter","Can cast Dispel Helpful Spells every 5 turns."):("Zaklinacz","Co 5 rund może rzucić Rozproszenie pozytywnych zaklęć."),
 ("Generates Gold","Seamen produce 5 Gold per unit per day while in a hero's army."):("Przynosi złoto","Każdy żeglarz w armii bohatera daje 5 złota dziennie."),
 ("Lycanthropy","10% chance to turn the attacked enemy into Werewolves. Works only on living units of levels 1-5."):("Likantropia","10% szans, że zaatakowany wróg zmieni się w Wilkołaki. Działa tylko na żywe istoty poziomów 1-5."),
 ("Lycanthropy","20% chance to turn the attacked enemy into Werewolves. Works only on living units of levels 1-5."):("Likantropia","20% szans, że zaatakowany wróg zmieni się w Wilkołaki. Działa tylko na żywe istoty poziomów 1-5."),
 ("Positive Luck","Halfling's luck cannot be decreased below +1."):("Dodatnie szczęście","Szczęście Niziołka nie spada poniżej +1."),
 ("Positive Morale","Minotaur King's morale cannot be decreased below +1."):("Dodatnie morale","Morale Króla Minotaurów nie spada poniżej +1."),
 ("Positive Morale","Minotaur's morale cannot be decreased below +1."):("Dodatnie morale","Morale Minotaura nie spada poniżej +1."),
 ("Raven Vendetta","When attacked, Rooks and Ravens get +2 damage for 2 rounds (up to +6) and +1 Attack until their next melee attack."):("Krucza wendeta","Gdy zostaną zaatakowane, Gawrony i Kruki dostają +2 do obrażeń na 2 rundy (do +6) i +1 do ataku do swojego następnego ataku wręcz."),
 ("Spellcaster","Can cast Advanced Fortune without skipping a turn."):("Używa magii","Może rzucić zaawansowane Szczęście bez utraty tury."),
 ("Spellcaster","Can cast Expert Puppet Master for 1 turn (needs 10 in the stack)."):("Używa magii","Może rzucić eksperckiego Władcę Marionetek na 1 rundę (potrzeba 10 istot w oddziale)."),
}
PLACE={'PLACEHOLDER','MIEJSCE ZASTĘPCZE',''}
def clean(t): return re.sub(r'\{[^|}]*\|','{',t) if t else t
def abilities(scope,cid,c):
    ab=c.get('abilities') or {}
    out=[]; seen=set()
    items=ab.items() if isinstance(ab,dict) else enumerate(ab)
    tot={}
    for k,a in items:
        if a: tot[(a.get('type'),json.dumps(a.get('subtype')))]=tot.get((a.get('type'),json.dumps(a.get('subtype'))),0)+(a.get('val') or 0 if isinstance(a.get('val'),(int,float)) else 0)
    items=ab.items() if isinstance(ab,dict) else enumerate(ab)
    for k,a in items:
        if not a or not isinstance(a,dict) or a.get('hidden'): continue
        t=a.get('type')
        if not t or t in HIDDEN: continue
        if a.get('propagator') and not a.get('description'): pass
        txt=T.get(f'creatures.{scope}.{cid}.bonus.{k}')
        if txt in PLACE or txt is None:
            d=a.get('description')
            txt=d if isinstance(d,str) and d not in PLACE and not d.startswith('core.') else None
        if txt is None:
            sub=a.get('subtype'); key=f'core.bonus.{t}.description'
            if isinstance(sub,str) and T.get(key+'.'+sub.split('.')[-1]): key=key+'.'+sub.split('.')[-1]
            txt=T.get(key)
            if not txt: continue
            val=tot.get((t,json.dumps(sub)),a.get('val') or 0)
            txt=txt.replace('${val}',str(int(val) if isinstance(val,(int,float)) else val))
            txt=txt.replace('${subtype.spell}',subname(sub,'spell')).replace('${subtype.creature}',subname(sub,'creature',scope))
            txt=txt.replace('odtrzymuje','otrzymuje')
        if txt.startswith('@'): txt=T.get(txt[1:].strip(), '')
        if not txt or txt in PLACE: continue
        txt=EN_PL.get(txt.strip(), txt)
        txt=clean(txt).replace('\r','')
        m=re.match(r'^\s*\{([^}]*)\}\s*\n?(.*)$',txt,re.S)
        name,body=(m.group(1).strip(),m.group(2).strip()) if m else ('',txt.strip())
        name,body=PAIR_PL.get((name,body),(name,body))
        sig=(name,body)
        if sig in seen: continue
        seen.add(sig); out.append([name,body])
    return out
RES_PL={'gold':'złoto','wood':'drewno','ore':'ruda','mercury':'rtęć','sulfur':'siarka','crystal':'kryształ','gems':'klejnoty','mithril':'mithril'}
def info(scope,cid):
    c=CR[(scope,cid)]
    dmg=c.get('damage') or {}
    cost=', '.join(f'{v} {RES_PL.get(k,k)}' for k,v in (c.get('cost') or {}).items() if v)
    return {'name':crname(scope,cid),'plural':crname(scope,cid,True),'level':c.get('level'),'attack':c.get('attack'),'defense':c.get('defense'),
            'damage':f"{dmg.get('min','?')}-{dmg.get('max','?')}",'hp':c.get('hitPoints'),'speed':c.get('speed'),'shots':c.get('shots') or 0,
            'cost':cost,'growth':c.get('growth'),'wide':bool(c.get('doubleWide')),'abilities':abilities(scope,cid,c),'id':f'{scope}:{cid}',
            'upgrades':[crname(*r) for r in [resolve(u,scope) for u in (c.get('upgrades') or [])] if r]}
used=set(); sections=[]
for f in sorted(glob.glob(E+'/configuration/factions/*.json')):
    b=os.path.basename(f)[:-5]; scope,fid=b.split('_factions.',1)
    fa=load(f); town=fa.get('town') or {}
    levels=town.get('creatures') or []
    if not levels: continue
    fname=T.get(f'faction.{scope}.{fid}.name') or (fa.get('name') if isinstance(fa.get('name'),str) else fid)
    lv=[]
    for n,lst in enumerate(levels):
        units=[]
        for ref in lst:
            r=resolve(ref,scope)
            if not r or r in used: continue
            used.add(r); units.append(info(*r))
        if units: lv.append({'tier':n+1,'units':units})
    sections.append({'faction':fname,'levels':lv,'scope':scope})
import collections
cnt=collections.Counter(x['faction'] for x in sections)
MODN={'hota.cove':'HotA','hota.bulwark':'HotA','haven-town':'Haven','highlands-town':'Highlands','kremlin-town2':'Kremlin'}
for x in sections:
    if cnt[x['faction']]>1: x['faction']+=f" ({MODN.get(x['scope'],x['scope'])})"
sections.sort(key=lambda s:s['faction'].lower())
neutral=[]
for (s,i),c in sorted(CR.items(), key=lambda x:(x[1].get('level') or 0, crname(*x[0]))):
    if (s,i) in used or c.get('special') or (c.get('level') or 0)<1: continue
    neutral.append(info(s,i))
json.dump({'sections':sections,'neutral':neutral},open('/tmp/udoc/units.json','w'),ensure_ascii=False)
print(len(sections), sum(len(u['units']) for s in sections for u in s['levels']), len(neutral))
