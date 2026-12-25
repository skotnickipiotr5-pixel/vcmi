import json, os, shutil, glob
from PIL import Image
pool={}
for f in open('/tmp/ipool/pool51.txt').read().split('\n'):
    b=os.path.splitext(os.path.basename(f))[0]
    pool.setdefault(b,f if f.startswith('/') else '/tmp/ipool/'+f)
M=dict(HIT_SHIELD='TltCastSpellAirShield',HIT_SHIELD_DEFEND='TltMagicChannel0',HIT_CLONE='clone2',SPELL_EMPOWER='sp_boost',
EXECUTE='TltDeathBlow',ALLIED_VOLLEY='TltShooterBowDouble',RAISE_KILLED='TltSpellResurrect',RANDOM_EXTRA_TARGETS='RandomBoost',
NO_RETALIATION_AFTER_HIT='TltStun',IGNORES_RETALIATION_BLOCK='TltRetaliationUnlimited',SUMMONS_JOIN_ATTACK='TltDoubleAttackWolfRider',
RANDOM_SPELL_AFTER_SHOT='TltCastRandomBeneficSpell',BERSERK_DAMAGE='TltSpellBerserk',CHARM='TltImmunityMind',SPELL_CASTS_LIMIT='limited',
SHIELD_FROM_DAMAGE='FireShield',SHIELD='TltCastSpellProtectionEarth',STAR_ABSORB='TltMagicChannel',TRAMPLE='bonuscrushingblow1',RUNE='TltRune',
SWALLOW='hydra',TAIL_SWIPE='TltBreathOnslaught',HUNGER='TltFerocityAyssid',BURROW_EMERGE='earthquake3',ACID_BLOOD='TltAcid',
SPAWN_ON_DEATH='turnintobonedragon',PRECISION_KILL='TltSharpshooter',STORM_ON_ACTION='chainlightningattack',JOINS_ALLY_ATTACKS='TltShooterBowRetaliation',
EVADE='ephemeral',BLEEDING='TltDrainBlood',BLOODLESS='NonLivingelemental',FLESH_MARK='TltDisease1',INFLICT_BLEED='TltDisease',
DOUBLE_ATTACK_BLEEDING='TltDoubleAttack',STRIKE_ALL_BLEEDING='TltAttackAllAroundMagic',CHAIN_ATTACK='TltAttackAllAroundPsychic',BLEED_FIRE='bonusfieryeye',
STORE_DAMAGE='avenger01',STORED_DAMAGE='avenger02',DISPEL_ON_SHOT='dispelattack',CHASTEN='TltCastSpellSlayer',CHASTENED='forbearance',
RUNE_OF_FLAME='firewall_attack',RUNE_OF_LIGHTNING='TltSpellLightningBolt',FLAME_RUNE_MARK='vulnerabilityfire',LIGHTNING_RUNE_MARK='vulnerablelightningbolt',
ANUBIS_MARK='accursed01',ANUBIS_MARKED='accursed02',ALLY_SPELL_ON_SHOT='TltCastSpellBless',BLOCK_ROW_SHOOTING='TltImmunityEyes',GUARD_STANCE='e_defbon',
DEFEND_BLOCK='TltMagicDamper',BLOCK_NEXT_ATTACK='TltMagicDamper0',SPELL_WHEN_HIT='TltSpellMagicMirror',TELEPORT_TO_SHOOTER='e_teleport',
ACT_AGAIN_WHEN_WHIPPED='TltCastSpellBloodlust',HARDEN='e_golem',LONG_SHOT='TltShooterBowNoDistancePenalty',MOVE_CLONE='TltSpellTeleportation',
REVENGE='avenger03',RESISTANCE_DRAIN='vulnerabilitymagic',ECHO_HERO_SPELL='Tltmeditation2',DEATH_MARK='markedForDeath',DEATH_MARKED='TltDrainLife',
CORPSE_EXPLOSION='TltDeathCloud',SUMMON_WHEN_HIT='TltDragonBoneLich',DESTROY_CORPSES='hellSpikes01',ARROW_SHIELD_AURA='protair2',BOMBARD='TltBallista',
ROW_BOMBARD='TltBallista1',DOUBLE_RETALIATION='TltRetaliation2x',SUNDER='bonuscrushingblow2',ROUND_SPELL_ALLIES='TltSpellPrayer',
ATTACK_SPELL_ENEMIES='TltCastRandomNegativeSpell',WHIP_STRIKE='TltBind',SPELL_MIN_COUNT='limited1',SPELL_SCHOOL_HEAL='TltImmunitySpellFire',
PLANT='TLTwestelandwalker',GIANT_SLAYER='TltDragonslayer',HUNT_MOVED='TltShooterBowFirststrike',HORNED_IMPETUS='TltJoustingCavalier',
LONE_PREDATOR='TltFerocityAyssid0',AVENGER='avenger04',SPEED_WHEN_SHOT='e_whirl',RAGE_WHEN_ATTACKED='forbearanceHate',RANDOM_MODULE='e_unic',
KNOCKBACK='TltStun2',STEAL_SPEED='TLTSpellSlow',BACKSTAB='longweapon',MOAT_WALKER='e_obst',ADAPTATION='TltMagicResistanceDwarf',
PURGE='TltAutodispelYeti',BARRAGE='TltShooterCrossbowDouble',HEAT_UP='e_spdfire',HEAT='TltFireShield',ILL_OMEN='misfortune2',OMENED='bonusnegativemorale',
LAMENT='sorrowattack',LAMENT_STACKS='TltSpellSorrow',MOON_PHASES='TltImmunityCouatl',MOON_NEW='bonusmisfortunecyc',MOON_CRESCENT='TltDrainLifeVampire',
MOON_FULL='fortune2',MOON_WANING='weaknessattack',SILENCE_ZONE='TltAutodispelYetiRunemaster',STEAL_FLIGHT='e_fly4',PIERCING_SHOT='TltShooterBowSiege',
DEVOUR_ON_ATTACK='bonusDemonic',FLEE_WHEN_SHOT='e_fly7',SHIP_SPEED='TltShooterPirate',CHAMPION_CHARGE='TltJoustingChampion',EXECUTIONER='TltDeathStare',
FIRST_HIT_GUARD='TltDefensiveStance',DRAGON_MORALE='TltDragonslayer1',FATE_ARROW='TltSpellPrecision',DEVOUR_STRIKES='TltDoubleAttackCrusader',
ROUND_SUMMON='TltDragonGhost',STEAL_BUFFS='TltDrainMana',RETALIATE_SHOOTERS='TltShooterLilimRetaliation',CURE_RESURRECT='TltCastSpellCure',
REGEN_RESURRECT='TltRegeneration',PINCERS='TltBind2',WEAKNESS_AURA='TltSpellWeakness',SHIELD_WALL='e_dwarf',EMPATHY='e_mind',HATE_EVIL='hatearchdevils',
PLUNDER='gold',DEFEND_GROWTH='TltStoneBasilisk',GUARDIAN_STRIKE='e_retail2',SHARE_DAMAGE='auraOfPurity',MIN_LUCK='bonusluckscarab',
POINT_BLANK='TltShooterBowNoMeleePenalty',STONE_SKIN='TltStoneBasilisk1',STONE_STORED='immturntostone',GROUNDS_TARGET='e_fly2b',GROUNDED='e_fly2',
SWAMP_ON_HIT='sticky',ABSORB_ADJACENT='protearth2',ACT_TWICE='e_double',ACTED_TWICE='e_melee',JOIN_ADJACENT_SHOT='TltShooterCrossbow',
SHOOT_ON_MOVE='TltShooterStormElemental',DESIGNATED='TltShooterPirateAccurateShot',SWAMP_AROUND_START='terrainbonusswamp0',SWAMP_AROUND_MOVE='TltTerrainSwampwalker',
EXTRA_POTION=None)
O='/mnt/user-data/outputs/b49/ability-icons'; shutil.rmtree(O,ignore_errors=True); os.makedirs(O+'/content/config/lots',exist_ok=True); os.makedirs(O+'/content/sprites/lots/abilities',exist_ok=True)
cfg={}; missing=[]
for k,ic in M.items():
    if not ic: continue
    if ic not in pool: missing.append((k,ic)); continue
    im=Image.open(pool[ic]).convert('RGBA'); im.save(f'{O}/content/sprites/lots/abilities/{k}.png')
    cfg['core:LOTS_'+k]={"graphics":{"icon":f"lots/abilities/{k}"}}
json.dump(cfg,open(O+'/content/config/lots/abilityIcons.json','w'),indent='\t')
json.dump({"name":"Ability icons","description":"Icons for the Legacy of the Silence abilities in the creature window (taken from The Lost Tales, Tears of Ashan 2, Courtyard, Tartarus and VCMI extras icons). Needs the LotS build of VCMI.",
  "polish":{"name":"Ikony zdolności","description":"Ikony zdolności Legacy of the Silence w oknie jednostki."},
  "version":"0.1.0","author":"Legacy of the Silence port","modType":"Graphical","bonuses":["config/lots/abilityIcons.json"]},open(O+'/mod.json','w'),indent='\t',ensure_ascii=False)
print(len(cfg),'missing',missing)
# review sheet
ks=list(cfg); cols=16
sheet=Image.new('RGBA',(cols*53,((len(ks)+cols-1)//cols)*53),(30,30,30,255))
for i,k in enumerate(ks):
    sheet.paste(Image.open(f'{O}/content/sprites/lots/abilities/{k[10:]}.png'),((i%cols)*53,(i//cols)*53))
sheet.save('/tmp/abic/sheet.png'); open('/tmp/abic/order.txt','w').write('\n'.join(k[10:] for k in ks))
