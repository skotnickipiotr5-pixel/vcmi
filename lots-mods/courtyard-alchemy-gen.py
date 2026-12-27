import json, os, shutil
O='/mnt/user-data/outputs/b46/courtyard-alchemy'; shutil.rmtree(O, ignore_errors=True)
C=O+'/content'; os.makedirs(C+'/config/lots', exist_ok=True)
SC='legacy-of-the-silence.town-tweaks.courtyard-alchemy'
LV=['none','basic','advanced','expert']
def w(p, d):
    os.makedirs(os.path.dirname(C+'/'+p), exist_ok=True); json.dump(d, open(C+'/'+p,'w'), ensure_ascii=False, indent='\t')
MARK={"type":"SPECIFIC_SPELL_DAMAGE","subtype":"courtyard:potionSupply","val":0,"duration":"N_TURNS"}
LIVING={"noneOf":{"bonus.NON_LIVING":"normal","bonus.GARGOYLE":"normal","bonus.SIEGE_WEAPON":"absolute","bonus.UNDEAD":"normal"}}

# --- new potions: id -> (English name, Polish name, source graphics, animation def, level data)
# level data: per mastery (none, basic, advanced, expert) -> (effects, English text, Polish text)
P = {}
def pot(i, en, pl, art, anim, positive, cond, levels, lvl):
    P[i]=dict(en=en, pl=pl, art=art, anim=anim, positive=positive, cond=cond, levels=levels, lvl=lvl)

pot('furyPotion','Elixir of Fury','Eliksir Furii','fury','courtyard/spells/Potions/Dragon/dragonPotion.def',True,LIVING,
    [({"speed":{"type":"STACKS_SPEED","val":v,"duration":"N_TURNS"},"retal":{"type":"UNLIMITED_RETALIATIONS","duration":"N_TURNS"}},
      f"+{v} speed and unlimited retaliations.", f"+{v} szybkości i nieograniczone kontrataki.") for v in (2,2,3,4)], 2)
pot('vampirePotion','Blood Elixir','Krwawy Eliksir','vampire','courtyard/spells/Potions/Regeneration/regenPotion.def',True,LIVING,
    [({"drain":{"type":"LIFE_DRAIN","val":v,"duration":"N_TURNS"}},
      f"Life drain: {v}% of the damage dealt to living units heals the unit and raises its fallen.",
      f"Wysysanie życia: {v}% obrażeń zadanych żywym jednostkom leczy oddział i wskrzesza poległych.") for v in (15,20,25,30)], 2)
pot('stoneskinPotion','Stoneskin Draught','Mikstura Kamiennej Skóry','stoneskin','courtyard/spells/Potions/Toughness/toughnessPotion.def',True,LIVING,
    [({"immune":{"type":"LEVEL_SPELL_IMMUNITY","val":lv,"duration":"N_TURNS"},
       "defence":{"type":"PRIMARY_SKILL","subtype":"primarySkill.defence","val":d,"duration":"N_TURNS"}},
      f"Immunity to hostile spells of level 1-{lv} and +{d} defense.",
      f"Odporność na wrogie zaklęcia poziomu 1-{lv} i +{d} obrony.") for lv,d in ((3,3),(3,4),(3,5),(4,6))], 3)
pot('precisionPotion','Elixir of Precision','Eliksir Celności','precision','courtyard/spells/Potions/Dragon/dragonPotion.def',True,
    {"allOf":{"bonus.SHOOTER":"normal"},**LIVING},
    [({"dist":{"type":"NO_DISTANCE_PENALTY","duration":"N_TURNS"},"wall":{"type":"NO_WALL_PENALTY","duration":"N_TURNS"},
       "dmg":{"type":"PERCENTAGE_DAMAGE_BOOST","subtype":"damageTypeRanged","val":v,"duration":"N_TURNS"}},
      f"Shooters only: no range and wall penalty, +{v}% ranged damage.",
      f"Tylko strzelcy: brak kary za odległość i mury, +{v}% obrażeń dystansowych.") for v in (10,10,15,20)], 3)
CM_SPELLS=["blind","berserk","hypnotize","forgetfulness","paralyze","stoneGaze"]
def cm(m):
    b={f"imm_{s}":{"type":"SPELL_IMMUNITY","subtype":f"spell.{s}","duration":"N_TURNS"} for s in CM_SPELLS}
    if m: b["morale"]={"type":"MORALE","val":m,"duration":"N_TURNS"}
    b["marker"]=MARK
    return b
pot('clearMindPotion','Tincture of Clear Mind','Tynktura Jasnego Umysłu','clearMind','courtyard/spells/Potions/Etheral/etheralPotion.def',True,{},
    [(cm(m), "Removes all negative spells; immunity to blindness, berserk, hypnotize, forgetfulness, paralysis and petrifying gaze"+(f", +{m} morale." if m else "."),
      "Zdejmuje wszystkie negatywne zaklęcia; odporność na oślepienie, berserk, hipnozę, zapomnienie, paraliż i kamienne spojrzenie"+(f", +{m} morale." if m else "."))
     for m in (0,0,1,2)], 4)
pot('transmutationPotion','Draught of Transmutation','Wywar Przemiany','transmutation','courtyard/spells/Potions/Poison/poisonPotion.def',False,{},
    [({"att":{"type":"PRIMARY_SKILL","subtype":"primarySkill.attack","val":-v,"valueType":"PERCENT_TO_BASE","duration":"N_TURNS"},
       "def":{"type":"PRIMARY_SKILL","subtype":"primarySkill.defence","val":-v,"valueType":"PERCENT_TO_BASE","duration":"N_TURNS"}},
      f"Thrown at an enemy: -{v}% attack and defense.", f"Rzucany na wroga: -{v}% ataku i obrony.") for v in (10,15,20,25)], 1)

spells={}; pl={}; en={}
pre={0:'',1:'Concentrated ',2:'Distilled ',3:'Supreme '}
prepl={0:'',1:' - poziom podstawowy',2:' - poziom zaawansowany',3:' - poziom mistrzowski'}
for i,d in P.items():
    a=d['art']; g=f"lots/potions/{a}/{a}P_"
    levels={"base":{"cost":0,"range":"0","power":1,"targetModifier":{"smart":True}}}
    for n,(eff,te,tp) in enumerate(d['levels']):
        e=dict(eff)
        if d['positive'] and i!='clearMindPotion': e["marker"]=MARK
        lv={"description":"{"+pre[n]+d['en']+"}\n\n"+te}
        if i=='clearMindPotion':
            lv["battleEffects"]={"dispel":{"type":"core:dispel","dispelNegative":True,"optional":True},
                                 "timed":{"type":"core:timed","bonus":e}}
            # the bonuses above are N_TURNS by spell power
        else:
            lv["effects"]=e
        levels[LV[n]]=lv
        pl[f"spell.{SC}.{i}.description.{LV[n]}"]="{"+d['pl']+prepl[n]+"}\n\n"+tp
    pl[f"spell.{SC}.{i}.name"]=d['pl']
    spells[i]={"type":"combat","targetType":"CREATURE","name":d['en'],
        "school":{"air":False,"earth":False,"fire":False,"water":False},"level":d['lvl'],"power":1,
        "defaultGainChance":0,"gainChance":{},"animation":{"affect":[d['anim']]},
        "flags":{("positive" if d['positive'] else "negative"):True,"special":True},
        "targetCondition":d['cond'],
        "graphics":{"iconBook":g+"Book1","iconEffect":g+"effect1","iconScroll":g+"scroll1","iconScenarioBonus":g+"bonus1"},
        "sounds":{"cast":"courtyard/spells/REGENPOT.wav"},"levels":levels}
# timed bonuses for clear mind need no "duration" key inside core:timed (map of bonuses keeps it), fine

# --- existing potions: stronger (approved 20.12)
POISON=(20,30,40,50); TOUGH=((25,15),(30,20),(40,25),(50,30)); ETH=(20,25,30,35)
spells["courtyard:weaponPoisonPotion"]={"levels":{LV[n]:{"effects":{"poison":{"val":v}},
    "description":"{"+pre[n]+"Vial of Poison}\n\nGrants unit a chance to poison the attacked enemy ("+str(v)+"%)."} for n,v in enumerate(POISON)}}
spells["courtyard:toughnessPotion"]={"levels":{LV[n]:{"effects":{"increaseHealth":{"val":h},"increaseDamage":{"val":dm}},
    "description":"{"+pre[n]+"Tonic of Toughness}\n\nIncreases unit's hit points by "+str(h)+"% and damage dealt by "+str(dm)+"%."} for n,(h,dm) in enumerate(TOUGH)}}
spells["courtyard:etheralPotion"]={"levels":{"base":{"description":None},**{LV[n]:{"effects":{"damageReduction":{"val":v},"magicDamageReduction":{"val":v}},
    "description":"{"+pre[n]+"Etheral Extract}\n\nGrants unit ability to fly and "+str(v)+"% damage reduction from spells and attacks."} for n,v in enumerate(ETH)}}}
spells["courtyard:dragonPotion"]={"levels":{LV[n]:{"effects":{"lotsDragonDamage":{"type":"CREATURE_DAMAGE","subtype":"creatureDamageBoth","val":10,"valueType":"PERCENT_TO_BASE","duration":"N_TURNS"}}} for n in (2,3)}}
for n,v in enumerate(POISON): pl[f"spell.courtyard.weaponPoisonPotion.description.{LV[n]}"]="{Zatruty Eliksir"+prepl[n]+"}\n\nDaje jednostce szansę na zatrucie zaatakowanego wroga ("+str(v)+"%)."
for n,(h,dm) in enumerate(TOUGH): pl[f"spell.courtyard.toughnessPotion.description.{LV[n]}"]="{Eliksir Wytrzymałości"+prepl[n]+"}\n\nZwiększa punkty życia jednostki o "+str(h)+"% i zadawane przez nią obrażenia o "+str(dm)+"%."
for n,v in enumerate(ETH): pl[f"spell.courtyard.etheralPotion.description.{LV[n]}"]="{Eteryczny Eliksir"+prepl[n]+"}\n\nZapewnia jednostce zdolność latania i zmniejsza obrażenia od zaklęć i ataków o "+str(v)+"%."
for n in range(4): pl[f"spell.courtyard.dragonPotion.description.{LV[n]}"]="{Smoczy Eliksir"+prepl[n]+"}\n\nNadaje jednostce smoczą naturę i atak Smoczego Oddechu, który ma szansę podpalić wrogą jednostkę"+(" (+10% obrażeń)." if n>=2 else ".")

# --- what the Potion Cart gives: Alchemy level = mastery of every available potion
GROUPS=[[('regenerationPotion','courtyard'),('weaponPoisonPotion','courtyard'),('transmutationPotion',None)],
        [('dragonPotion','courtyard'),('furyPotion',None),('vampirePotion',None)],
        [('toughnessPotion','courtyard'),('stoneskinPotion',None),('precisionPotion',None)],
        [('etheralPotion','courtyard'),('clearMindPotion',None)]]
KEYS={'regenerationPotion':'addRegenerationPotion','weaponPoisonPotion':'addWeaponPoisonPotion','dragonPotion':'addDragonPotion',
      'toughnessPotion':'addToughnessPotion','etheralPotion':'addEtheralPotion'}
sup={"levels":{"base":{"effects":None}}}
for n in range(4):
    eff={}
    for g in GROUPS[:n+1]:
        for sid,scope in g:
            eff[KEYS.get(sid,'add_'+sid)]={"propagator":"HERO","sourceType":"CREATURE_ABILITY","type":"SPELL",
                "subtype":(f"courtyard:{sid}" if scope else sid),"val":n}
    sup["levels"][LV[n]]={"effects":eff}
spells["courtyard:potionSupply"]=sup
# mana costs (the user, 20.12): stronger potions cost more, the basic ones very little
COST={'regenerationPotion':2,'weaponPoisonPotion':2,'transmutationPotion':3,'dragonPotion':5,'furyPotion':5,'vampirePotion':6,
      'toughnessPotion':8,'stoneskinPotion':9,'precisionPotion':8,'etheralPotion':12,'clearMindPotion':12}
for sid,c in COST.items():
    key=sid if sid in spells else 'courtyard:'+sid
    spells.setdefault(key,{}).setdefault('levels',{}).setdefault('base',{})['cost']=c
# the user, 27.12: potions get a spell school of their own, Alchemy, with a spellbook bookmark
for k, v in spells.items():
    v['school'] = {'alchemySchool': True} if not k.startswith('courtyard:') else {f'{SC}:alchemySchool': True}
w('config/lots/potions.json', spells)
ALL=[s for g in GROUPS for s,_ in g]

# --- the Alchemy skill
def img(n): return {"small":f"lots/alchemy/small{n}","medium":f"lots/alchemy/medium{n}","large":f"lots/alchemy/large{n}"}
cartLim=[{"type":"CREATURE_TYPE_LIMITER","creature":"courtyard:potionCartCreature","includeUpgrades":False}]
skill={"alchemy":{"name":"Alchemy","special":True,"gainChance":{"might":0,"magic":0},
  "base":{"effects":{"supply":{"type":"ENCHANTED","subtype":"courtyard:potionSupply","val":0,"limiters":cartLim}}},
  "basic":{"images":img("Basic"),"description":"{Basic Alchemy}\n\nThe Potion Cart brews basic-level potions and gives Dragon Draught, Elixir of Fury and Blood Elixir.",
           "effects":{"supply":{"val":1}}},
  "advanced":{"images":img("Advanced"),"description":"{Advanced Alchemy}\n\nThe Potion Cart brews advanced-level potions and also gives Tonic of Toughness, Stoneskin Draught and Elixir of Precision. Potions last 1 round longer, the Potion Cart has +50% health.",
           "effects":{"supply":{"val":2},"cartHealth":{"type":"STACK_HEALTH","val":50,"valueType":"PERCENT_TO_BASE","limiters":cartLim},
                      **{f"dur_{s}":{"type":"SPELL_DURATION","subtype":(f"courtyard:spell.{s}" if s in KEYS else f"spell.{s}"),"val":1} for s in ALL}}},
  "expert":{"images":img("Expert"),"description":"{Expert Alchemy}\n\nThe Potion Cart brews expert-level potions and also gives Etheral Extract and Tincture of Clear Mind. Potions last 1 round longer, the Potion Cart has +50% health, the hero can use one extra potion per combat round.",
           "effects":{"supply":{"val":3},"cartHealth":{"type":"STACK_HEALTH","val":50,"valueType":"PERCENT_TO_BASE","limiters":cartLim},
                      **{f"dur_{s}":{"type":"SPELL_DURATION","subtype":(f"courtyard:spell.{s}" if s in KEYS else f"spell.{s}"),"val":1} for s in ALL},
                      "extraPotion":{"type":"LOTS_EXTRA_POTION","val":1}}}}}
# First Aid no longer improves potions (the Courtyard mod tied them to it)
fa={"core:firstAid":{L:{"effects":{"potionsExtra":None}} for L in ("base","basic","advanced","expert")}}
w('config/lots/skills.json', {**skill, **fa})
plSk={"skill."+SC+".alchemy.name":"Alchemia",
 f"skill.{SC}.alchemy.description.basic":"{Alchemia - poziom podstawowy}\n\nWóz z eliksirami warzy mikstury na poziomie podstawowym i daje też Smoczy Eliksir, Eliksir Furii i Krwawy Eliksir.",
 f"skill.{SC}.alchemy.description.advanced":"{Alchemia - poziom zaawansowany}\n\nWóz z eliksirami warzy mikstury na poziomie zaawansowanym i daje też Eliksir Wytrzymałości, Miksturę Kamiennej Skóry i Eliksir Celności. Mikstury działają 1 turę dłużej, Wóz ma +50% punktów życia.",
 f"skill.{SC}.alchemy.description.expert":"{Alchemia - poziom mistrzowski}\n\nWóz z eliksirami warzy mikstury na poziomie mistrzowskim i daje też Eteryczny Eliksir i Tynkturę Jasnego Umysłu. Mikstury działają 1 turę dłużej, Wóz ma +50% punktów życia, a bohater może użyć dodatkowej mikstury w każdej turze walki."}
pl.update(plSk)

# --- Courtyard heroes: classes learn Alchemy, Audred and Caballe start with it instead of First Aid
w('config/lots/classes.json', {"courtyard:philosopher":{"secondarySkills":{"alchemy":10}},"courtyard:aristocrat":{"secondarySkills":{"alchemy":10}}})
w('config/lots/heroes.json', {"courtyard:08audred":{"skills":[{"level":"basic","skill":"alchemy"},{"level":"basic","skill":"learning"}]},
                              "courtyard:01caballe":{"skills":[{"level":"basic","skill":"alchemy"},{"level":"basic","skill":"tactics"}]}})
w('config/lots/polish.json', pl)
mod={"name":"Courtyard: Alchemy and new potions",
 "description":"New secondary skill Alchemy for the Courtyard heroes (replaces First Aid for potions), 6 new potions, stronger potions. Needs the LotS build of VCMI.",
 "polish":{"name":"Dwór: Alchemia i nowe mikstury","description":"Nowa umiejętność drugorzędna Alchemia dla bohaterów Dworu (zamiast Pierwszej pomocy dla mikstur), 6 nowych mikstur, silniejsze mikstury.","translations":["config/lots/polish.json"]},
 "version":"0.1.0","author":"Legacy of the Silence port","modType":"Mechanics","depends":["courtyard"],
 "spellSchools":{"alchemySchool":{"name":"Alchemy","schoolBookmark":"lots/alchemySchool/bookmark.json",
   "schoolBorders":"lots/alchemySchool/frames.json","schoolHeader":"lots/alchemySchool/header.png"}},
 "spells":["config/lots/potions.json"],"skills":["config/lots/skills.json"],"heroClasses":["config/lots/classes.json"],"heroes":["config/lots/heroes.json"]}
json.dump(mod, open(O+'/mod.json','w'), ensure_ascii=False, indent='\t')

# graphics
for a in os.listdir('/tmp/newpot/out'):
    shutil.copytree('/tmp/newpot/out/'+a, f'{C}/sprites/lots/potions/{a}')
# Alchemy school graphics (flask on the bookmark and header of the memorial Light school, see /tmp/alch)
os.makedirs(f'{C}/sprites/lots/alchemySchool', exist_ok=True)
for i in (0, 1):
    shutil.copy(f'/tmp/alch/alchemyBookmark{i}.png', f'{C}/sprites/lots/alchemySchool/bookmark{i}.png')
for i in range(4):
    shutil.copy(f'/tmp/alch/lightFrame{i}.png', f'{C}/sprites/lots/alchemySchool/frame{i}.png')
shutil.copy('/tmp/alch/alchemyHeader.png', f'{C}/sprites/lots/alchemySchool/header.png')
json.dump({'images': [{'frame': i, 'file': f'lots/alchemySchool/bookmark{i}.png'} for i in (0, 1)]},
          open(f'{C}/sprites/lots/alchemySchool/bookmark.json', 'w'), indent='\t')
json.dump({'images': [{'frame': i, 'file': f'lots/alchemySchool/frame{i}.png'} for i in range(4)]},
          open(f'{C}/sprites/lots/alchemySchool/frames.json', 'w'), indent='\t')
pl2 = json.load(open(C + '/config/lots/polish.json'))
pl2[f'spellSchool.{SC}.alchemySchool.name'] = 'Alchemia'
w('config/lots/polish.json', pl2)
print(len(spells), 'ok')
