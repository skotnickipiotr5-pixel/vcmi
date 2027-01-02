/*
 * BonusEnum.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

class JsonNode;

#define BONUS_LIST										\
	BONUS_NAME(NONE) 									\
	BONUS_NAME(ARTIFACT_GROWING) \
	BONUS_NAME(ARTIFACT_CHARGE) \
	BONUS_NAME(MOVEMENT) /*Subtype is 1 - land, 0 - sea*/ \
	BONUS_NAME(MORALE) \
	BONUS_NAME(LUCK) \
	BONUS_NAME(PRIMARY_SKILL) /*uses subtype to pick skill; additional info if set: 1 - only melee, 2 - only distance*/  \
	BONUS_NAME(SIGHT_RADIUS) \
	BONUS_NAME(MANA_REGENERATION) /*points per turn*/  \
	BONUS_NAME(MANA_PERCENTAGE_REGENERATION) /*all mana points are replenished every day*/  \
	BONUS_NAME(NONEVIL_ALIGNMENT_MIX) /*DEPRECATED, use ALIGNMENT_MIX with good and neutral subtypes instead*/  \
	BONUS_NAME(SURRENDER_DISCOUNT) /*%*/  \
	BONUS_NAME(STACKS_SPEED)  /*additional info - percent of speed bonus applied after direct bonuses; >0 - added, <0 - subtracted to this part*/ \
	BONUS_NAME(FLYING_MOVEMENT) /*value - penalty percentage*/ \
	BONUS_NAME(SPELL_DURATION) \
	BONUS_NAME(WATER_WALKING) /*value - penalty percentage*/ \
	BONUS_NAME(NEGATE_ALL_NATURAL_IMMUNITIES) \
	BONUS_NAME(STACK_HEALTH) \
	BONUS_NAME(GENERATE_RESOURCE) /*daily value, uses subtype (resource type)*/  \
	BONUS_NAME(CREATURE_GROWTH) /*for legion artifacts: value - week growth bonus, subtype - monster level if applicable*/  \
	BONUS_NAME(WHIRLPOOL_PROTECTION) /*hero won't lose army when teleporting through whirlpool*/  \
	BONUS_NAME(SPELL) /*hero knows spell, val - skill level (0 - 3), subtype - spell id*/  \
	BONUS_NAME(SPELLS_OF_LEVEL) /*hero knows all spells of given level, val - skill level; subtype - level*/  \
	BONUS_NAME(SPELLS_OF_SCHOOL) /*hero knows all spells of given school, subtype - spell school; 0 - air, 1 - fire, 2 - water, 3 - earth*/  \
	BONUS_NAME(BATTLE_CAN_FLEE) /*val - permission to retreat, sum of all modifiers below zero blocks retreating, e.g. -100 for shackles of war*/ \
	BONUS_NAME(MAGIC_SCHOOL_SKILL) /* //eg. for magic plains terrain, subtype: school of magic (0 - all, 1 - fire, 2 - air, 4 - water, 8 - earth), value - level*/ \
	BONUS_NAME(FREE_SHOOTING) /*stacks can shoot even if otherwise blocked (sharpshooter's bow effect)*/ \
	BONUS_NAME(OPENING_BATTLE_SPELL) /*casts a spell at expert level at beginning of battle, val - spell power, subtype - spell id*/ \
	BONUS_NAME(IMPROVED_NECROMANCY) /* raise more powerful creatures: subtype - creature type raised, addInfo - [required necromancy level, required stack level], val - necromancy level for this purpose */ \
	BONUS_NAME(CREATURE_GROWTH_PERCENT) /*increases growth of all units in all towns, val - percentage*/ \
	BONUS_NAME(FREE_SHIP_BOARDING) /*movement points preserved with ship boarding and landing*/  \
	BONUS_NAME(FLYING)									\
	BONUS_NAME(SHOOTER)									\
	BONUS_NAME(CHARGE_IMMUNITY)							\
	BONUS_NAME(ADDITIONAL_ATTACK) /*val: number of additional attacks to perform*/ \
	BONUS_NAME(UNLIMITED_RETALIATIONS)					\
	BONUS_NAME(NO_MELEE_PENALTY)						\
	BONUS_NAME(JOUSTING) /*for champions*/				\
	BONUS_NAME(HATE) /*eg. angels hate devils, subtype - ID of hated creature, val - damage bonus percent */ \
	BONUS_NAME(KING) /* val - required slayer bonus val to affect */\
	BONUS_NAME(MAGIC_RESISTANCE) /*in % (value)*/		\
	BONUS_NAME(CHANGES_SPELL_COST_FOR_ALLY) /*in mana points (value) , eg. mage*/ \
	BONUS_NAME(CHANGES_SPELL_COST_FOR_ENEMY) /*in mana points (value) , eg. pegasus */ \
	BONUS_NAME(SPELL_AFTER_ATTACK) /* subtype - spell id, value - chance %, addInfo[0] - level, addInfo[1] -> [0 - all attacks, 1 - shot only, 2 - melee only], addInfo[2] -> spell layer for multiple SPELL_AFTER_ATTACK bonuses (default none [-1]) */ \
	BONUS_NAME(SPELL_BEFORE_ATTACK) /* subtype - spell id, value - chance %, addInfo[0] - level, addInfo[1] -> [0 - all attacks, 1 - shot only, 2 - melee only], addInfo[2] -> spell layer for multiple SPELL_BEFORE_ATTACK bonuses (default none [-1]) */ \
	BONUS_NAME(SPELL_RESISTANCE_AURA) /*eg. unicorns, value - resistance bonus in % for adjacent creatures*/ \
	BONUS_NAME(LEVEL_SPELL_IMMUNITY) /*creature is immune to all spell with level below or equal to value of this bonus */ \
	BONUS_NAME(BLOCK_MAGIC_ABOVE) /*blocks casting spells of the level > value */ \
	BONUS_NAME(BLOCK_ALL_MAGIC) /*blocks casting spells*/ \
	BONUS_NAME(TWO_HEX_ATTACK_BREATH) /*eg. dragons*/	\
	BONUS_NAME(SPELL_DAMAGE_REDUCTION) /*eg. golems; value - reduction in %, subtype - spell school; -1 - all, 0 - air, 1 - fire, 2 - water, 3 - earth*/ \
	BONUS_NAME(NO_WALL_PENALTY)							\
	BONUS_NAME(NON_LIVING) /*eg. golems, cannot be rised or healed, only neutral morale */				\
	BONUS_NAME(RANDOM_SPELLCASTER) /*eg. master genie, val - level*/ \
	BONUS_NAME(BLOCKS_RETALIATION) /*eg. naga*/			\
	BONUS_NAME(SPELL_IMMUNITY) /*subid - spell id*/		\
	BONUS_NAME(MANA_CHANNELING) /*value in %, eg. familiar*/ \
	BONUS_NAME(SPELL_LIKE_ATTACK) /*subtype - spell, value - spell level; range is taken from spell, but damage from creature; eg. magog*/ \
	BONUS_NAME(THREE_HEADED_ATTACK) /*eg. cerberus*/	\
	BONUS_NAME(GENERAL_DAMAGE_PREMY)						\
	BONUS_NAME(MIND_IMMUNITY)							\
	BONUS_NAME(UNUSED_FIRE_SHIELD) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(UNDEAD)									\
	BONUS_NAME(HP_REGENERATION) /*creature regenerates val HP every new round*/					\
	BONUS_NAME(MANA_DRAIN) /*value - spell points per turn*/ \
	BONUS_NAME(UNUSED_LIFE_DRAIN) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(DOUBLE_DAMAGE_CHANCE) /*value in %, eg. dread knight*/ \
	BONUS_NAME(RETURN_AFTER_STRIKE)						\
	BONUS_NAME(SPELLCASTER) /*subtype - spell id, value - level of school, additional info - weighted chance. use SPECIFIC_SPELL_POWER, CREATURE_SPELL_POWER or CREATURE_ENCHANT_POWER for calculating the power*/ \
	BONUS_NAME(CATAPULT)								\
	BONUS_NAME(ENEMY_DEFENCE_REDUCTION) /*in % (value) eg. behemots*/ \
	BONUS_NAME(GENERAL_DAMAGE_REDUCTION) /* shield / air shield effect, also armorer skill/petrify effect for subtype -1*/ \
	BONUS_NAME(GENERAL_ATTACK_REDUCTION) /*eg. while stoned or blinded - in %,// subtype not used, use ONLY_MELEE_FIGHT / DISTANCE_FIGHT*/ \
	BONUS_NAME(DEFENSIVE_STANCE) /* val - bonus to defense while defending */ \
	BONUS_NAME(ATTACKS_ALL_ADJACENT) /*eg. hydra*/		\
	BONUS_NAME(MORE_DAMAGE_FROM_SPELL) /*value - damage increase in %, subtype - spell id*/ \
	BONUS_NAME(FEARFUL)									\
	BONUS_NAME(LIVING)									\
	BONUS_NAME(NO_DISTANCE_PENALTY)						\
	BONUS_NAME(ENCHANTER)/* for Enchanter spells, val - skill level, subtype - spell id, additionalInfo - cooldown */ \
	BONUS_NAME(HEALER)									\
	BONUS_NAME(SIEGE_WEAPON)							\
	BONUS_NAME(HYPNOTIZED)								\
	BONUS_NAME(NO_RETALIATION) /*temporary bonus for basilisk, unicorn and scorpicore paralyze*/\
	BONUS_NAME(ADDITIONAL_RETALIATION) /*value - number of additional retaliations*/ \
	BONUS_NAME(MAGIC_MIRROR) /* value - chance of redirecting in %*/ \
	BONUS_NAME(ALWAYS_MINIMUM_DAMAGE) /*unit does its minimum damage from range; subtype: -1 - any attack, 0 - melee, 1 - ranged, value: additional damage penalty (it'll subtracted from dmg), additional info - multiplicative anti-bonus for dmg in % [eg 20 means that creature will inflict 80% of normal minimal dmg]*/ \
	BONUS_NAME(ALWAYS_MAXIMUM_DAMAGE) /*eg. bless effect, subtype: -1 - any attack, 0 - melee, 1 - ranged, value: additional damage, additional info - multiplicative bonus for dmg in %*/ \
	BONUS_NAME(ATTACKS_NEAREST_CREATURE) /*while in berserk*/ \
	BONUS_NAME(IN_FRENZY) /*value - level*/				\
	BONUS_NAME(SLAYER) /*value - level*/				\
	BONUS_NAME(FORGETFULL) /*forgetfulness spell effect, value - shooting damage reduction percentage (100 disables shooting)*/ \
	BONUS_NAME(NOT_ACTIVE) /* subtype - spell ID (paralyze, blind, stone gaze) for graphical effect*/ 								\
	BONUS_NAME(NO_LUCK) /*eg. when fighting on cursed ground*/	\
	BONUS_NAME(NO_MORALE) /*eg. when fighting on cursed ground*/ \
	BONUS_NAME(DARKNESS) /*val = radius */ \
	BONUS_NAME(SPECIAL_SPELL_LEV) /*subtype = id, val = value per level in percent*/\
	BONUS_NAME(SPELL_DAMAGE) /*val = value, now works for sorcery, subtype - spell school; -1 - all, 0 - air, 1 - fire, 2 - water, 3 - earth*/\
	BONUS_NAME(SPECIFIC_SPELL_DAMAGE) /*subtype = id of spell, val = value*/\
	BONUS_NAME(SPECIAL_PECULIAR_ENCHANT) /*blesses and curses with id = val dependent on unit's level, subtype = 0 or 1 for Coronius*/\
	BONUS_NAME(SPECIAL_UPGRADE) /*subtype = base, additionalInfo = target */\
	BONUS_NAME(DRAGON_NATURE) \
	BONUS_NAME(CREATURE_DAMAGE)/*subtype 0 = both, 1 = min, 2 = max*/\
	BONUS_NAME(SHOTS)\
	BONUS_NAME(UNUSED_DEATH_STARE) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(POISON) /*val - max health penalty from poison possible*/\
	BONUS_NAME(BIND_EFFECT) /*doesn't do anything particular, works as a marker)*/\
	BONUS_NAME(UNUSED_ACID_BREATH) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(RECEPTIVE) /*accepts friendly spells even with immunity*/\
	BONUS_NAME(CASTS) /*how many times creature can cast activated spell*/ \
	BONUS_NAME(SPECIFIC_SPELL_POWER) /* value used for Thunderbolt and Resurrection cast by units, subtype - spell id */\
	BONUS_NAME(CREATURE_SPELL_POWER) /* value per unit, divided by 100 (so faerie Dragons have 800)*/ \
	BONUS_NAME(CREATURE_ENCHANT_POWER) /* total duration of spells cast by creature */ \
	BONUS_NAME(UNUSED_ENCHANTED) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(UNUSED_REBIRTH) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(DISGUISED) /* subtype - spell level */\
	BONUS_NAME(VISIONS) /* subtype - spell level */\
	BONUS_NAME(NO_TERRAIN_PENALTY) /* subtype - terrain type */\
	BONUS_NAME(UNUSED_SOUL_STEAL) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(UNUSED_TRANSMUTATION) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(UNUSED_SUMMON_GUARDIANS) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(CATAPULT_EXTRA_SHOTS) /*val - power of catapult effect, requires CATAPULT bonus to work*/\
	BONUS_NAME(RANGED_RETALIATION) /*allows shooters to perform ranged retaliation*/\
	BONUS_NAME(BLOCKS_RANGED_RETALIATION) /*disallows ranged retaliation for shooter unit, BLOCKS_RETALIATION bonus is for melee retaliation only*/\
	BONUS_NAME(MANUAL_CONTROL) /* manually control warmachine with id = subtype, chance = val */  \
	BONUS_NAME(WIDE_BREATH) /* initial desigh: dragon breath affecting multiple nearby hexes */\
	BONUS_NAME(FIRST_STRIKE) /* first counterattack, then attack if possible */\
	BONUS_NAME(VULNERABLE_FROM_BACK) /*bonus damage for attacks from behind*/\
	BONUS_NAME(SHOOTS_ALL_ADJACENT) /* H4 Cyclops-like shoot (attacks all hexes neighbouring with target) without spell-like mechanics */\
	BONUS_NAME(BLOCK_MAGIC_BELOW) /*blocks casting spells of the level < value */ \
	BONUS_NAME(UNUSED_DESTRUCTION) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(SPECIAL_CRYSTAL_GENERATION) /*crystal dragon crystal generation*/ \
	BONUS_NAME(NO_SPELLCAST_BY_DEFAULT) /*spellcast will not be default attack option for this creature*/ \
	BONUS_NAME(SKELETON_TRANSFORMER_TARGET) /* for skeleton transformer */ \
	BONUS_NAME(SPECIAL_ADD_VALUE_ENCHANT) /*specialty spell like Aenin has, increased effect of spell, additionalInfo = value to add*/\
	BONUS_NAME(SPECIAL_FIXED_VALUE_ENCHANT) /*specialty spell like Melody has, constant spell effect (i.e. 3 luck), additionalInfo = value to fix.*/\
	BONUS_NAME(THIEVES_GUILD_ACCESS) \
	BONUS_NAME(LIMITED_SHOOTING_RANGE) /*limits range of shooting creatures, doesn't adjust any other mechanics (half vs full damage etc). val - range in hexes, additional info - optional new range for broken arrow mechanic */\
	BONUS_NAME(LEARN_BATTLE_SPELL_CHANCE) /*skill-agnostic eagle eye chance. subtype = 0 - from enemy, 1 - TODO: from entire battlefield*/\
	BONUS_NAME(LEARN_BATTLE_SPELL_LEVEL_LIMIT) /*skill-agnostic eagle eye limit, subtype - school (-1 for all), others TODO*/\
	BONUS_NAME(PERCENTAGE_DAMAGE_BOOST) /*skill-agnostic archery and offence, subtype is 0 for offence and 1 for archery*/\
	BONUS_NAME(LEARN_MEETING_SPELL_LIMIT) /*skill-agnostic scholar, subtype is -1 for all, TODO for others (> 0)*/\
	BONUS_NAME(ROUGH_TERRAIN_DISCOUNT) /*skill-agnostic pathfinding*/\
	BONUS_NAME(WANDERING_CREATURES_JOIN_BONUS) /*skill-agnostic diplomacy*/\
	BONUS_NAME(BEFORE_BATTLE_REPOSITION) /*skill-agnostic tactics, bonus for allowing tactics*/\
	BONUS_NAME(BEFORE_BATTLE_REPOSITION_BLOCK) /*skill-agnostic tactics, bonus for blocking opposite tactics. For now donble side tactics is TODO.*/\
	BONUS_NAME(HERO_EXPERIENCE_GAIN_PERCENT) /*skill-agnostic learning, and we can use it as a global effect also*/\
	BONUS_NAME(UNDEAD_RAISE_PERCENTAGE) /*Percentage of killed enemy creatures to be raised after battle as undead*/\
	BONUS_NAME(MANA_PER_KNOWLEDGE_PERCENTAGE) /*Percentage rate of translating hero knowledge to 10 mana, used to intelligence and global bonus*/\
	BONUS_NAME(UNUSED_HERO_GRANTS_ATTACKS) /*DEPRECATED, kept so that old configs and saves still convert*/\
	BONUS_NAME(BONUS_DAMAGE_PERCENTAGE) /*If hero can grant conditional damage to creature, value is percentage, subtype is creatureID*/\
	BONUS_NAME(BONUS_DAMAGE_CHANCE) /*If hero can grant additional damage to creature, value is chance, subtype is creatureID*/\
	BONUS_NAME(MAX_LEARNABLE_SPELL_LEVEL) /*This can work as wisdom before. val = max learnable spell level*/\
	BONUS_NAME(SPELL_SCHOOL_IMMUNITY) /*This bonus will work as spell school immunity for all spells, subtype - spell school: 0 - air, 1 - fire, 2 - water, 3 - earth. Any is not handled for reducing overlap from LEVEL_SPELL_IMMUNITY*/\
	BONUS_NAME(NEGATIVE_EFFECTS_IMMUNITY) /*This bonus will work as spell school immunity for negative effects from spells of school, subtype - spell school: -1 - any, 0 - air, 1 - fire, 2 - water, 3 - earth*/\
	BONUS_NAME(TERRAIN_NATIVE) \
	BONUS_NAME(UNLIMITED_MOVEMENT) /*cheat bonus*/ \
	BONUS_NAME(MAX_MORALE) /*cheat bonus*/ \
	BONUS_NAME(MAX_LUCK) /*cheat bonus*/ \
	BONUS_NAME(FEROCITY) /*extra attacks, only if at least some creatures killed while attacking target unit, val = amount of additional attacks, additional info = amount of creatures killed to trigger (default 1)*/ \
	BONUS_NAME(ENEMY_ATTACK_REDUCTION) /*in % (value) eg. Nix (HotA)*/ \
	BONUS_NAME(REVENGE) /*additional damage based on how many units in stack died - formula: sqrt((number of creatures at battle start + 1) * creature health) / (total health now + 1 creature health) - 1) * 100% */ \
	BONUS_NAME(RESOURCES_CONSTANT_BOOST) /*Bonus that does not account for propagation and gives extra resources per day. val - resource amount, subtype - resource type*/ \
	BONUS_NAME(RESOURCES_TOWN_MULTIPLYING_BOOST) /*Bonus that does not account for propagation and gives extra resources per day with amount multiplied by number of owned towns. val - base resource amount to be multiplied times number of owned towns, subtype - resource type*/ \
	BONUS_NAME(DISINTEGRATE) /* after death no corpse remains */ \
	BONUS_NAME(INVINCIBLE) /* cannot be target of attacks or spells */ \
	BONUS_NAME(MECHANICAL) /*eg. factory creatures, cannot be rised or healed, only neutral morale, repairable by engineer */ \
	BONUS_NAME(PRISM_HEX_ATTACK_BREATH) /*eg. dragons*/	\
	BONUS_NAME(BASE_TILE_MOVEMENT_COST) /*minimal cost for moving offroad*/	\
	BONUS_NAME(HERO_SPELL_CASTS_PER_COMBAT_TURN) /**/	\
	BONUS_NAME(MULTIHEX_UNIT_ATTACK) /*eg. dragons*/	\
	BONUS_NAME(MULTIHEX_ENEMY_ATTACK) /*eg. dragons*/	\
	BONUS_NAME(MULTIHEX_ANIMATION) /*eg. dragons*/	\
	BONUS_NAME(STACK_EXPERIENCE_GAIN_PERCENT) /*modifies all stack experience gains*/\
	BONUS_NAME(FULL_MAP_SCOUTING) /*Skyship*/\
	BONUS_NAME(FULL_MAP_DARKNESS) /*opposite to Skyship*/\
	BONUS_NAME(TRANSMUTATION_IMMUNITY) /*blocks TRANSMUTATION bonus*/\
	BONUS_NAME(COMBAT_MANA_BONUS) /* Additional mana per combat */ \
	BONUS_NAME(SPECIFIC_SPELL_RANGE) /* value used for allowed spell range, subtype - spell id */\
	BONUS_NAME(HATES_TRAIT) /* affected unit deals additional damage to units with specific bonus. subtype - bonus, val - damage bonus percent */ \
	BONUS_NAME(DAMAGE_RECEIVED_CAP) /* limits the damage dealt to affected unit */ \
	BONUS_NAME(FORCE_NEUTRAL_ENCOUNTER_STACK_COUNT) /* Forces the number of neutral stacks in hero–neutral encounters.*/\
	BONUS_NAME(ADJACENT_SPELLCASTER) /*Allows spellcasting units from adjacent tile, val - spell school level, subtype - spell id */\
	BONUS_NAME(UNIT_DEFENDING) /* tag applied to units which are currently waiting in battle */\
	BONUS_NAME(MARKETPLACE_ACCESS) \
	BONUS_NAME(CPU_CONTROLLED) /* Makes unit CPU controller by default, like ballista. Currently, target picking uses custom server logic rather than using battle AI */ \
	BONUS_NAME(DEITYOFFIRE) /* Controls special week */ \
	BONUS_NAME(ON_COMBAT_EVENT) /* Allows triggering various effects on combat events */ \
	BONUS_NAME(LONG_WEAPON) /* melee attack from one hex away (attacker-empty-victim), without retaliation */ \
	BONUS_NAME(SPELL_CAST_COUNTER)  /*used to keep count how many times a particular spells has been cast*/ \
	BONUS_NAME(LEARN_BATTLE_SPELL_CHANCE_PRE_BATTLE) /*skill-agnostic eagle eye chance to learn enemy hero spells at battle start*/\
	BONUS_NAME(LEARN_BATTLE_SPELL_LEVEL_LIMIT_PRE_BATTLE) /*skill-agnostic eagle eye spell level limit to learn enemy hero spells at battle start*/\
	BONUS_NAME(SURRENDER_MARKETPLACE_ACCESS) /*Allows hero to open marketplace when unable to pay surrender cost*/ \
	BONUS_NAME(SPECIAL_SPELL_SCALING) /*like SPECIAL_SPELL_LEV but with H3-correct per-target-level rounding; subtype = spell, val = percent per step*/\
	BONUS_NAME(DIPLOMACY_ARMY_STRENGTH_MULTIPLIER) /*Scales army strength as seen by neutral creatures deciding to join or flee, and by Thieves Guild; val - multiplier in percent*/\
	BONUS_NAME(BATTLE_CAN_SURRENDER) /*val - permission to surrender, sum of all modifiers below zero blocks surrendering, e.g. -100 for shackles of war*/\
	BONUS_NAME(BATTLE_EVENT_TRIGGER) /* Runs a battle event script on every battle event that happens to bearer */ \
	BONUS_NAME(ALIGNMENT_MIX) /*creatures of alignment in subtype can be mixed with other mixable alignments without morale penalty*/\
	BONUS_NAME(BLOCK_CREATURE_MAGIC) /*blocks casting of magical spells and abilities by creatures, eg. Cursed Ground*/ \
	BONUS_NAME(BLOCK_NATIVE_TERRAIN_BONUS) /*blocks bonuses of native terrain for creatures, eg. Cursed Ground*/ \
	BONUS_NAME(GRANTS_SPELLBOOK) /*equipped artifact grants a Spell Book if hero does not already have one*/\
	BONUS_NAME(LOTS_HIT_SHIELD) /* LotS: the unit takes no damage from its first val hits (attacks) in a battle */ \
	BONUS_NAME(LOTS_HIT_SHIELD_DEFEND) /* LotS: defending gives back val charges of LOTS_HIT_SHIELD */ \
	BONUS_NAME(LOTS_HIT_SHIELD_USED) /* LotS, internal: used charges of LOTS_HIT_SHIELD (negative values give charges back) */ \
	BONUS_NAME(LOTS_HIT_CLONE) /* LotS: once per turn, when attacked and still alive, the unit leaves a clone and moves to a random place */ \
	BONUS_NAME(LOTS_HIT_CLONE_USED) /* LotS, internal: LOTS_HIT_CLONE already worked this turn */ \
	BONUS_NAME(LOTS_SPELL_EMPOWER) /* LotS: whenever a hero casts a spell in battle, the unit regenerates and its next attack deals val% more damage */ \
	BONUS_NAME(LOTS_EXECUTE) /* LotS: an attacked stack left with val% or less of its starting count dies at once; then the unit acts again */ \
	BONUS_NAME(LOTS_EXTRA_TURN) /* LotS, internal: the unit acts again after its current action */ \
	BONUS_NAME(LOTS_ALLIED_VOLLEY) /* LotS: when the unit attacks, all allied shooters shoot its target */ \
	BONUS_NAME(LOTS_RAISE_KILLED) /* LotS: an enemy stack annihilated by the unit's attack rises as an allied stack */ \
	BONUS_NAME(LOTS_RANDOM_EXTRA_TARGETS) /* LotS: the unit also attacks val random other enemy stacks */ \
	BONUS_NAME(LOTS_NO_RETALIATION_AFTER_HIT) /* LotS: the attacked target cannot retaliate for one turn */ \
	BONUS_NAME(LOTS_IGNORES_RETALIATION_BLOCK) /* LotS: retaliates also against attackers that block retaliation */ \
	BONUS_NAME(LOTS_SUMMONS_JOIN_ATTACK) /* LotS: when the unit attacks, all allied stacks of creature subtype strike its target too */ \
	BONUS_NAME(LOTS_RANDOM_SPELL_AFTER_SHOT) /* LotS: after a shot, one of these spells (subtype spell, val spell level) is cast at random */ \
	BONUS_NAME(LOTS_BERSERK_DAMAGE) /* LotS: while berserk, the unit deals val% more damage */ \
	BONUS_NAME(LOTS_CHARM) /* LotS: an attacked enemy stack whose total health is at most (own total health * val/100 + addInfo) is hypnotized for 2 turns */ \
	BONUS_NAME(LOTS_SPELL_CASTS_LIMIT) /* LotS: the unit can cast the spell of the subtype at most val times per battle */ \
	BONUS_NAME(LOTS_SPELL_CASTS_USED) /* LotS, internal: casts of the spell of the subtype already used in this battle */ \
	BONUS_NAME(LOTS_SHIELD_FROM_DAMAGE) /* LotS: the unit gains a shield of val% of the damage its attacks deal */ \
	BONUS_NAME(LOTS_SHIELD) /* LotS: shield points that absorb damage of attacks */ \
	BONUS_NAME(LOTS_STAR_ABSORB) /* LotS: every spell of the enemy hero gives the unit back one spell cast and +val% damage for the battle */ \
	BONUS_NAME(LOTS_TRAMPLE) /* LotS: enemy stacks next to the path of the unit's charge take val% of its damage */ \
	BONUS_NAME(LOTS_RUNE) /* LotS: active rune of the unit (val 1 Frost, 2 Fire, 3 Stone), set by the effect core:lotsRuneCycle */ \
	BONUS_NAME(LOTS_SWALLOW) /* LotS: an attacked stack with less total health than one creature of this unit is swallowed whole; the unit heals */ \
	BONUS_NAME(LOTS_TAIL_SWIPE) /* LotS: a melee attack also hits enemies right behind the unit for val% of its damage */ \
	BONUS_NAME(LOTS_HUNGER) /* LotS: every hit taken gives +val% damage to its next attack, up to addInfo% */ \
	BONUS_NAME(LOTS_BURROW_EMERGE) /* LotS: after moving, enemies next to the unit take val% of its damage, addInfo% chance each to lose retaliation for a turn (subtype: spell shown as the animation) */ \
	BONUS_NAME(LOTS_ACID_BLOOD) /* LotS: a melee attacker takes val% of the damage it dealt and loses addInfo Defense for the battle */ \
	BONUS_NAME(LOTS_SPAWN_ON_DEATH) /* LotS: for every creature of the stack killed by an attack, val/100 creatures of the subtype are summoned */ \
	BONUS_NAME(LOTS_PRECISION_KILL) /* LotS: every shot also kills val% of the shooters' count in target creatures (remainder by chance) */ \
	BONUS_NAME(LOTS_MARKED_HEX) /* LotS, internal: hex chosen by the unit (val = hex + 1), set by core:lotsMarkHex */ \
	BONUS_NAME(LOTS_STORM_ON_ACTION) /* LotS: after each of its actions the unit casts the spell of the subtype (level val) at its marked hex */ \
	BONUS_NAME(LOTS_JOINS_ALLY_ATTACKS) /* LotS: whenever an allied stack attacks, the unit shoots the same target */ \
	BONUS_NAME(LOTS_EVADE) /* LotS: val% chance that an attack on the unit deals no damage */ \
	BONUS_NAME(LOTS_BLEEDING) /* LotS: the unit bleeds; val = accumulated bleeding damage, dealt when the unit acts */ \
	BONUS_NAME(LOTS_BLOODLESS) /* LotS: the unit cannot bleed */ \
	BONUS_NAME(LOTS_FLESH_MARK) /* LotS: the unit can bleed although it is not living */ \
	BONUS_NAME(LOTS_INFLICT_BLEED) /* LotS: the unit's attacks make living targets bleed for val% of the damage dealt */ \
	BONUS_NAME(LOTS_DOUBLE_ATTACK_BLEEDING) /* LotS: attacks twice when attacking a bleeding enemy */ \
	BONUS_NAME(LOTS_STRIKE_ALL_BLEEDING) /* LotS: when attacking, all other bleeding enemies take val% of its damage */ \
	BONUS_NAME(LOTS_CHAIN_ATTACK) /* LotS: the attack jumps to val more enemy stacks, each jump halving the damage */ \
	BONUS_NAME(LOTS_BLEED_FIRE) /* LotS: bleeding targets of its attack take extra fire damage equal to their bleeding */ \
	BONUS_NAME(LOTS_STORE_DAMAGE) /* LotS: val% of the damage the unit takes is added to its next melee attack */ \
	BONUS_NAME(LOTS_STORED_DAMAGE) /* LotS: damage stored by LOTS_STORE_DAMAGE (val) */ \
	BONUS_NAME(LOTS_DISPEL_ON_SHOT) /* LotS: its shots remove the effects of spell (subtype) from the target */ \
	BONUS_NAME(LOTS_CHASTEN) /* LotS: enemies marked by its spell (subtype) also take damage whenever it attacks in melee */ \
	BONUS_NAME(LOTS_CHASTENED) /* LotS: the unit was marked by LOTS_CHASTEN */ \
	BONUS_NAME(LOTS_POINT_BLANK) /* LotS: +val% damage to targets within 4 hexes when shooting */ \
	BONUS_NAME(LOTS_STONE_SKIN) /* LotS: physical damage taken is stored and taken when the unit acts; val% of it when it defends */ \
	BONUS_NAME(LOTS_STONE_STORED) /* LotS: damage stored by LOTS_STONE_SKIN (val) */ \
	BONUS_NAME(LOTS_GROUNDS_TARGET) /* LotS: its melee attacks take the flying ability from the target for the battle */ \
	BONUS_NAME(LOTS_GROUNDED) /* LotS: the unit cannot fly */ \
	BONUS_NAME(LOTS_SWAMP_ON_HIT) /* LotS: after its melee attack, casts spell (subtype) on val random free hexes next to the target */ \
	BONUS_NAME(LOTS_ABSORB_ADJACENT) /* LotS: physical damage dealt to adjacent allies is taken by this unit instead */ \
	BONUS_NAME(LOTS_ACT_TWICE) /* LotS: the unit acts twice per round (after a move, attack, shot or creature spell) */ \
	BONUS_NAME(LOTS_ACTED_TWICE) /* LotS, internal: the second action of LOTS_ACT_TWICE was used this round */ \
	BONUS_NAME(LOTS_JOIN_ADJACENT_SHOT) /* LotS: when an adjacent allied unit shoots, this unit shoots the same target */ \
	BONUS_NAME(LOTS_SHOOT_ON_MOVE) /* LotS: after a move without attack, shoots the designated (spell subtype) or a random enemy */ \
	BONUS_NAME(LOTS_DESIGNATED) /* LotS: the unit is the designated target of LOTS_SHOOT_ON_MOVE */ \
	BONUS_NAME(LOTS_SWAMP_AROUND_START) /* LotS: at the start of the battle, casts spell (subtype) on the free hexes around itself */ \
	BONUS_NAME(LOTS_SWAMP_AROUND_MOVE) /* LotS: after a move or attack, casts spell (subtype) on the free hexes around itself */ \
	BONUS_NAME(LOTS_MIN_LUCK) /* LotS: luck is never lower than val (also on cursed ground) */ \
	BONUS_NAME(LOTS_RUNE_OF_FLAME) /* LotS: its attacks mark the target with the Rune of Flame for 2 rounds (val damage per creature); hitting the marked unit damages the units around it */ \
	BONUS_NAME(LOTS_RUNE_OF_LIGHTNING) /* LotS: its attacks mark the target with the Rune of Lightning for 2 rounds (val damage per creature); hitting the marked unit deals that damage again */ \
	BONUS_NAME(LOTS_FLAME_RUNE_MARK) /* LotS, internal: Rune of Flame on the unit (val damage) */ \
	BONUS_NAME(LOTS_LIGHTNING_RUNE_MARK) /* LotS, internal: Rune of Lightning on the unit (val damage) */ \
	BONUS_NAME(LOTS_ANUBIS_MARK) /* LotS: its attacks mark the target; a marked stack that is annihilated rises as the creature (subtype) on the marker's side */ \
	BONUS_NAME(LOTS_ANUBIS_MARKED) /* LotS, internal: Anubis mark (subtype: the creature it rises as) */ \
	BONUS_NAME(LOTS_ALLY_SPELL_ON_SHOT) /* LotS: after a shot, val% chance to cast the spell (subtype) on every allied unit */ \
	BONUS_NAME(LOTS_BLOCK_ROW_SHOOTING) /* LotS: enemies standing within val rows of the unit (0: the same row) cannot shoot */ \
	BONUS_NAME(LOTS_GUARD_STANCE) /* LotS: +val defense from the start of combat until the unit attacks */ \
	BONUS_NAME(LOTS_DEFEND_BLOCK) /* LotS: after defending, the next attack on the unit deals no damage */ \
	BONUS_NAME(LOTS_BLOCK_NEXT_ATTACK) /* LotS, internal: the next attack on the unit deals no damage */ \
	BONUS_NAME(LOTS_SPELL_WHEN_HIT) /* LotS: when hit, the unit casts the spell (subtype) on itself */ \
	BONUS_NAME(LOTS_TELEPORT_TO_SHOOTER) /* LotS: when shot, the unit moves next to the shooter */ \
	BONUS_NAME(LOTS_ACT_AGAIN_WHEN_WHIPPED) /* LotS: when an ally casts the spell (subtype) on the unit, the unit acts at once */ \
	BONUS_NAME(LOTS_HARDEN) /* LotS: every hit taken reduces the damage of further hits this round by val% more (up to 100%) */ \
	BONUS_NAME(LOTS_HARDENED) /* LotS, internal: current damage reduction of LOTS_HARDEN this round (val %) */ \
	BONUS_NAME(LOTS_LONG_SHOT) /* LotS: its shots deal +val% damage per hex of distance to the target */ \
	BONUS_NAME(LOTS_MOVE_CLONE) /* LotS: when the unit moves, it leaves a clone on its starting hex; at most val times per battle (0: no limit) */ \
	BONUS_NAME(LOTS_MOVE_CLONE_USED) /* LotS, internal: clones left by LOTS_MOVE_CLONE in this battle */ \
	BONUS_NAME(LOTS_REVENGE) /* LotS: +val% damage against the enemy unit that hit it most recently */ \
	BONUS_NAME(LOTS_REVENGE_TARGET) /* LotS, internal: the enemy unit of LOTS_REVENGE (val = unit id + 1) */ \
	BONUS_NAME(LOTS_RESISTANCE_DRAIN) /* LotS: adjacent enemy units have val points less magic resistance */ \
	BONUS_NAME(LOTS_ECHO_HERO_SPELL) /* LotS: whenever its hero casts a spell, the unit casts it too (expert, power from CREATURE_SPELL_POWER) */ \
	BONUS_NAME(LOTS_DEATH_MARK) /* LotS: its shots put a Death Mark on the target for val rounds (allied melee attackers drain life from it) */ \
	BONUS_NAME(LOTS_DEATH_MARKED) /* LotS, internal: Death Mark - melee attackers of the other side heal val% of the damage they deal */ \
	BONUS_NAME(LOTS_CORPSE_EXPLOSION) /* LotS: an enemy stack annihilated by its attack explodes: enemies next to it take val% of its health */ \
	BONUS_NAME(LOTS_SUMMON_WHEN_HIT) /* LotS: when hit, summons val/100 creatures (subtype) per own creature next to itself; one random bonus of this type */ \
	BONUS_NAME(LOTS_DESTROY_CORPSES) /* LotS: enemy stacks annihilated by its attacks cannot be resurrected */ \
	BONUS_NAME(LOTS_CORPSE_DESTROYED) /* LotS, internal: the corpse of the unit was destroyed - no resurrection */ \
	BONUS_NAME(LOTS_ARROW_SHIELD_AURA) /* LotS: the unit and adjacent allies take val% less damage from shots (strongest aura counts) */ \
	BONUS_NAME(LOTS_BOMBARD) /* LotS: its shots also deal val damage per creature to enemies within 2 hexes of the target */ \
	BONUS_NAME(LOTS_ROW_BOMBARD) /* LotS: its melee attacks also deal val damage per creature to enemies in the target's row (addInfo: rows above and below) */ \
	BONUS_NAME(LOTS_ANIMATION) /* LotS, internal: BattleTriggerEffect playing the animation of a LotS ability (val: its bonus type, additionalInfo: hex + 1) */ \
	BONUS_NAME(LOTS_DOUBLE_RETALIATION) /* LotS: its retaliation strikes the attacker twice */ \
	BONUS_NAME(LOTS_SUNDER) /* LotS: every attack lowers the target's Defense by val for the rest of the battle (cumulative) */ \
	BONUS_NAME(LOTS_ROUND_SPELL_ALLIES) /* LotS: at the start of every round casts spell (subtype) on the adjacent allies; val: spell level */ \
	BONUS_NAME(LOTS_ATTACK_SPELL_ENEMIES) /* LotS: after attacking casts spell (subtype) on the enemies adjacent to itself; val: spell level */ \
	BONUS_NAME(LOTS_WHIP_STRIKE) /* LotS: casting the spell (subtype), the unit walks up to the allied target and strikes it without damage (Whipper) */ \
	BONUS_NAME(LOTS_SPELL_MIN_COUNT) /* LotS: the unit can cast the spell (subtype) only when its stack has at least val creatures */ \
	BONUS_NAME(LOTS_SPELL_SCHOOL_HEAL) /* LotS: damage spells of the school (subtype) heal and resurrect the unit by the damage instead (Shiny Salamander) */ \
	BONUS_NAME(LOTS_ATTACK_ANIMATION) /* LotS, internal: value of a LOTS_ANIMATION trigger, the unit plays its melee attack at the unit additionalInfo-1 */ \
	BONUS_NAME(LOTS_BACKSTAB) /* LotS: melee attacks in the target's back (the side it does not face) deal val% more damage */ \
	BONUS_NAME(LOTS_GIANT_SLAYER) /* LotS: melee and ranged attacks on 2-hex units deal val% more damage */ \
	BONUS_NAME(LOTS_HUNT_MOVED) /* LotS: attacks on units that moved to another hex this round deal val% more damage */ \
	BONUS_NAME(LOTS_MOVED_THIS_ROUND) /* LotS: internal: the unit moved to another hex this round */ \
	BONUS_NAME(LOTS_HORNED_IMPETUS) /* LotS: after moving at least 3 hexes before a melee attack: val% more damage and ignores val% of the target's Defense */ \
	BONUS_NAME(LOTS_LONE_PREDATOR) /* LotS: +val Attack while no allied unit stands next to it */ \
	BONUS_NAME(LOTS_AVENGER) /* LotS: val% more damage to units that attacked one of its allies in this battle */ \
	BONUS_NAME(LOTS_ATTACKED_SIDE) /* LotS: internal: the unit attacked a unit of side val in this battle */ \
	BONUS_NAME(LOTS_SPEED_WHEN_SHOT) /* LotS: after taking damage from a shooter: +val Speed for the next round */ \
	BONUS_NAME(LOTS_RAGE_WHEN_ATTACKED) /* LotS: the first time it is attacked in a battle: +val Speed until the battle ends */ \
	BONUS_NAME(LOTS_RAGE_USED) /* LotS: internal: LOTS_RAGE_WHEN_ATTACKED was used */ \
	BONUS_NAME(LOTS_RANDOM_MODULE) /* LotS: each round a random module: +3*val Attack, +3*val Defense or +2*val Speed */ \
	BONUS_NAME(LOTS_KNOCKBACK) /* LotS: val% chance that its shot pushes the target 1 hex back (if the hex is free) */ \
	BONUS_NAME(LOTS_STEAL_SPEED) /* LotS: its melee attack takes val Speed from the target (until the end of the battle) and gives it to itself */ \
	BONUS_NAME(LOTS_PLANT) /* LotS: plant unit, only a marker with its description; the +50% fire / -50% water spell damage are separate hidden SPELL_DAMAGE_REDUCTION bonuses */ \
	BONUS_NAME(LOTS_DEFEND_GROWTH) /* LotS: every Defend action gives +val Defense until the battle ends */ \
	BONUS_NAME(LOTS_GUARDIAN_STRIKE) /* LotS: strikes an enemy that attacked in melee an ally adjacent to both of them */ \
	BONUS_NAME(LOTS_SHARE_DAMAGE) /* LotS: takes val% of the damage dealt to adjacent allies (attacks and spells) */ \
	BONUS_NAME(LOTS_HATE_EVIL) /* LotS: +val% damage against creatures of evil towns */ \
	BONUS_NAME(LOTS_PLUNDER) /* LotS: after a won battle every unit of the stack in the winner's army brings val gold */ \
	BONUS_NAME(LOTS_WEAKNESS_AURA) /* LotS: enemies next to the unit have -val Attack and -val Defense */ \
	BONUS_NAME(LOTS_SHIELD_WALL) /* LotS: allies next to the unit have +val Defense; the unit itself +val Defense per adjacent ally */ \
	BONUS_NAME(LOTS_EMPATHY) /* LotS: +val% damage against living units that are not immune to mind spells */ \
	BONUS_NAME(LOTS_SHELL_HARDEN) /* LotS: every attack on the unit gives it +val Defense until its next turn */ \
	BONUS_NAME(LOTS_DANCE) /* LotS: after moving: until its next turn val% less melee damage and 2*val% less ranged damage per hex moved */ \
	BONUS_NAME(LOTS_DANCE_HEXES) /* LotS: internal: hexes moved this turn by a LOTS_DANCE unit */ \
	BONUS_NAME(LOTS_PINCERS) /* LotS: its melee attack locks it and the target in place until one of them dies */ \
	BONUS_NAME(LOTS_REGEN_RESURRECT) /* LotS: its regeneration beyond the health of the first unit resurrects units of the stack */ \
	BONUS_NAME(LOTS_CURE_RESURRECT) /* LotS: the Cure spell also resurrects units of this stack */ \
	BONUS_NAME(LOTS_ROUND_SUMMON) /* LotS: every addInfo rounds (default 2) summons creatures (subtype) next to itself, val% of its count (at least 1) */ \
	BONUS_NAME(LOTS_STEAL_BUFFS) /* LotS: its attacks take the positive spell effects from the target and give them to itself */ \
	BONUS_NAME(LOTS_RETALIATE_SHOOTERS) /* LotS: when shot by an enemy within its movement range, it strikes back (uses its retaliation) */ \
	BONUS_NAME(LOTS_SUMMONED_TODAY) /* LotS, internal (player): the town with id val already summoned a hero today */ \
	BONUS_NAME(LOTS_DEVOUR_STRIKES) /* LotS: the next own attack has val extra strikes (corpse devoured) */ \
	BONUS_NAME(LOTS_ART_SPELL) /* LotS artifact, hero: casts subtype spell at mastery val; addInfo [when 0 battle start / 1 every round, side 0 own / 1 enemy, targets 0 all / N random / -1 first-acting enemy / -2 middle hex / -3 no target, rounds (0 = hero power)] */ \
	BONUS_NAME(LOTS_ART_SUMMON) /* LotS artifact, hero: at battle start summons subtype creature: val + addInfo[1] x (addInfo[0]: 0 nothing, 1 hero power, 2 hero level) / addInfo[2] */ \
	BONUS_NAME(LOTS_ART_SHIELD) /* LotS artifact, hero: at battle start every own unit gets a shield worth val% of its total health */ \
	BONUS_NAME(LOTS_NO_HERO_SPELLS) /* LotS artifact, hero: cannot cast spells in combat */ \
	BONUS_NAME(LOTS_SPELL_COST) /* LotS artifact, hero: combat spells cost val% less mana (100 = free) */ \
	BONUS_NAME(LOTS_POWER_FROM_KNOWLEDGE) /* LotS artifact, hero: +val% of Knowledge to Spell Power */ \
	BONUS_NAME(LOTS_ADJACENT_SMALL) /* LotS artifact: 1-hex units attack all adjacent enemies */ \
	BONUS_NAME(LOTS_UNDEAD_SLAYER) /* LotS artifact: +val% damage against undead */ \
	BONUS_NAME(LOTS_RETALIATION_DAMAGE) /* LotS artifact: +val% damage of retaliations */ \
	BONUS_NAME(LOTS_BALLISTA_FOLLOWUP) /* LotS artifact, hero: own Ballista shoots the target of every melee attack of an own unit */ \
	BONUS_NAME(LOTS_CRITICAL_STRIKE) /* LotS class Critical Strike: val% chance per attack (also retaliation and shot) to deal +20% damage */ \
	BONUS_NAME(LOTS_EXTRA_CAST_PER_BATTLE) /* LotS class Extra Cast: val extra hero casts per battle (any spell, beyond the per-round limit) */ \
	BONUS_NAME(LOTS_MOVEMENT_PLUNDER) /* LotS class Plunder, hero: movement spent on the step to an artifact, resource, treasure chest or campfire is given back (half when 150 or more); val 2+: also mines, creature banks and monsters; val 3: +100 more on pickups */ \
	BONUS_NAME(LOTS_TOWN_PLUNDER) /* LotS class Lord, hero: capturing a town gives 5000/10000/15000 gold (val 1/2/3) and adds creatures to its built dwellings (15/10/7/4/3/2/1, x2, x4) */ \
	BONUS_NAME(LOTS_WEEKLY_ARMY_GROWTH) /* LotS class Strength in Numbers, hero: on the first day of every week each stack of the army grows by val% (rounded down) */ \
	BONUS_NAME(LOTS_WARPATH) /* LotS class Warpath, hero: after every won battle +movement, 400 for the first battle of the day, 80 less for each next one, at least 150 */ \
	BONUS_NAME(LOTS_WARPATH_USED) /* LotS: hero, one day - battles already rewarded by Warpath today */ \
	BONUS_NAME(LOTS_MAGIC_BLOCK) /* LotS class Magic Block / Oppression, hero: the enemy hero cannot cast spells in the first round */ \
	BONUS_NAME(LOTS_ENEMY_MANA_HALVED) /* LotS class Oppression, hero: at the start of a battle the enemy hero loses half of its mana */ \
	BONUS_NAME(LOTS_FLAT_DAMAGE_REDUCTION) /* LotS class Natural Protection / Guardian, hero: every attack on its units deals val x hero level less damage */ \
	BONUS_NAME(LOTS_HERO_BOUNTY) /* LotS class Field Marshal, hero: after a won battle against a hero, val x that hero's level in gold */ \
	BONUS_NAME(LOTS_WALL_BREAKER) /* LotS Expert Ballistics, hero: every hit of its catapult destroys the wall part it hits */ \
	BONUS_NAME(LOTS_OPENING_SPELL_POOL) /* LotS class Divine Intervention / Death Call, hero: a spell (subtype) that may be cast at the start of the battle; val - duration, parameters [level, group] */ \
	BONUS_NAME(LOTS_OPENING_SPELL_PICK) /* LotS, hero: at the start of the battle val random spells of the pool group (parameters) are cast */ \
	BONUS_NAME(LOTS_ARCANE_PROPHET) /* LotS class Arcane Prophet, hero: val% chance at the start of a battle that one random damage spell deals 200-350% damage in it */ \
	BONUS_NAME(LOTS_RANDOM_TIER_SUMMON) /* LotS artifact, hero: at the start of a battle summons a random creature of level 5-7, 2 x hero level of them (/2 for level 5, /3 for 6-7) */ \
	BONUS_NAME(LOTS_FORCED_MARCH) /* LotS class Forced March, hero: val% chance after a won battle that a random primary skill grows by 1 */ \
	BONUS_NAME(LOTS_NATURAL_HEALER) /* LotS class Natural Healer, hero: after a won battle restores (1..25 + 3 x level) x val HP of units into one damaged stack */ \
	BONUS_NAME(LOTS_CONCENTRATION) /* LotS class Concentration, hero: up to val buffs on own troops at the end of a battle are cast again at the start of the next one (1 round) */ \
	BONUS_NAME(LOTS_CONCENTRATION_STORED) /* LotS: hero, one battle - subtype spell kept by Concentration, val = level */ \
	BONUS_NAME(LOTS_COMMUNION) /* LotS class Communion, hero: val stacks of random creatures native to the battlefield terrain are summoned at the start of a battle */ \
	BONUS_NAME(LOTS_RAID) /* LotS class Raid, hero: breath attacks of own units do not hurt allied units */ \
	BONUS_NAME(LOTS_BATTLE_FORTUNE) /* LotS class Battle Fortune, hero: val% chance of a random reward after a battle won as the attacker */ \
	BONUS_NAME(LOTS_DEVASTATION) /* LotS class Devastation (Legend Mage), hero: after each spell of the hero a free random damage spell at expert level hits a random enemy */ \
	BONUS_NAME(LOTS_PERFECT_BLITZ) /* LotS class Avenger, hero: in the first round the enemy units cannot act and own units get +val speed and fly */ \
	BONUS_NAME(LOTS_ALERT) /* LotS class Avenger, hero: own units cannot act in round val (exhaustion) */ \
	BONUS_NAME(LOTS_IMMORTAL) /* LotS class Guardian, hero: every round own damaged stacks are healed and resurrected by an expert Resurrection, without mana */ \
	BONUS_NAME(LOTS_LIFE_BLESS) /* LotS class Guardian, hero: own units lose val Attack and Defense every round (not below 0) */ \
	BONUS_NAME(LOTS_DEATH_CALL_RECAST) /* LotS class Death Call, hero: own unit attacking an enemy under a negative spell gives val% chance of one more hero cast in this battle */ \
	BONUS_NAME(LOTS_INSTRUCTOR) /* LotS class Instructor, hero: unupgraded units of the army can be upgraded anywhere, for val% of the usual cost */ \
	BONUS_NAME(LOTS_ILLUSION_ARMY) /* LotS secret class Mystic, hero: every melee attack of own units is joined by an illusion of the unit (one more attack) */ \
	BONUS_NAME(LOTS_MYSTIC_PROTECTION) /* LotS secret class Mystic, hero: own units withstand the first attack; Defend renews it; breaking or renewing deals val x hero Power damage */ \
	BONUS_NAME(LOTS_MYSTIC_PIECE) /* LotS: a piece of the Mystic set (val 1 each); three pieces make the hero a Mystic */ \
	BONUS_NAME(LOTS_DARK_RITUAL) /* LotS secret class Slayer, hero: the Pact of Balance bonuses get +val% per skill; the strongest enemy stack is marked and takes the damage dealt to other enemies */ \
	BONUS_NAME(LOTS_RITUAL_MARK) /* LotS, internal: unit marked by Dark Ritual */ \
	BONUS_NAME(LOTS_FREE_STEP) /* LotS artifact Mark of the Creator of Space: once a round the unit can move to any hex without using its turn (right click) */ \
	BONUS_NAME(LOTS_FREE_STEP_USED) /* LotS, internal: the unit made its free step this round */ \
	BONUS_NAME(LOTS_REAVER_SPELL) /* LotS class Reaver (Blood Pact), hero: val% chance that a physical hit of own units is followed by a free expert spell on the target */ \
	BONUS_NAME(LOTS_REAVER_SPELL_UPGRADE) /* LotS artifact Shield of the Reaver: the spells of LOTS_REAVER_SPELL are stronger ones */ \
	BONUS_NAME(LOTS_LOSS_EXPERIENCE) /* LotS class Reaver (Blood Pact), hero: after a battle won as the attacker val experience per health point of own fallen units */ \
	BONUS_NAME(LOTS_INNER_EMBER) /* LotS (Rift Phantasm): an enemy unit that ends its turn next to this unit takes val damage per unit of its stack */ \
	BONUS_NAME(LOTS_EXTRA_CAST_USED) /* LotS: hero, one battle - extra casts of LOTS_EXTRA_CAST_PER_BATTLE already used */ \
	BONUS_NAME(LOTS_EXTRA_OFFENSIVE_CAST) /* LotS artifact, hero: val extra spell casts per combat turn, offensive (damage) spells only */ \
	BONUS_NAME(LOTS_IGNORE_RESISTANCE) /* LotS artifact, hero: subtype spell ignores magic resistance (and immunities when val 1) of enemy units */ \
	BONUS_NAME(LOTS_IGNORE_MAGIC_BLOCK) /* LotS artifact, hero: enemy Orb of Inhibition / Recanter's Cloak do not affect the hero */ \
	BONUS_NAME(LOTS_SPELL_EXTRA_TARGETS) /* LotS artifact, hero: subtype spell is also cast on val more targets (0 = all), addInfo uses per battle (0 unlimited) */ \
	BONUS_NAME(LOTS_ICE_SLOW) /* LotS artifact, hero: Ice Bolt / Frost Ring also lower the target's speed by val */ \
	BONUS_NAME(LOTS_RANDOM_POSITIONS) /* LotS artifact, hero: at battle start all units of both sides get random positions */ \
	BONUS_NAME(LOTS_SPELL_ANY_TARGET) /* LotS artifact, hero: subtype spell can also target enemy units (smart targeting off) */ \
	BONUS_NAME(LOTS_CLONE_EXTRA) /* LotS artifact, hero: Clone makes val more copies */ \
	BONUS_NAME(LOTS_SUMMON_EXTRA) /* LotS artifact, hero: summoning spells summon val more creatures */ \
	BONUS_NAME(LOTS_ROUND_GROWTH) /* LotS artifact, hero: at the start of every round own units get +val Attack and Defense until the battle ends */ \
	BONUS_NAME(LOTS_RESURRECT_AFTER_BATTLE) /* LotS artifact, hero: after a won battle all fallen units of the army come back */ \
	BONUS_NAME(LOTS_SWAP_HEROES) /* LotS artifact, hero: val% chance at battle start that the primary skills affecting the troops and the mana of the two heroes are swapped */ \
	BONUS_NAME(LOTS_DAILY_UPGRADE) /* LotS artifact, hero: every day turns subtype creatures in the army into the addInfo creature */ \
	BONUS_NAME(LOTS_WEEKLY_CREATURE) /* LotS artifact, hero: on the first day of every week val creatures of one subtype join, the subtype drawn among all such bonuses of the hero */ \
	BONUS_NAME(LOTS_FIRST_ROUND_HASTE) /* LotS artifact, hero: in the first round own units get +val speed and act before the enemies */ \
	BONUS_NAME(LOTS_FIRST_ROUND_MARK) /* LotS: unit marker of LOTS_FIRST_ROUND_HASTE for the first round turn order */ \
	BONUS_NAME(LOTS_SPELL_DURATION_PERCENT) /* LotS artifact, hero: hero-cast spells of the subtype last val% longer */ \
	BONUS_NAME(LOTS_EXTRA_ADVENTURE_CAST) /* LotS artifact, hero: val more casts per day of the subtype adventure spell (when it has a daily limit) */ \
	BONUS_NAME(LOTS_BATTLE_MOVEMENT) /* LotS artifact, hero: every won battle adds val land movement for good */ \
	BONUS_NAME(LOTS_MARTYR) /* LotS spell Martyr, unit: takes the damage of all allies; heals and revives val x hero Power every round */ \
	BONUS_NAME(LOTS_AWAKENED) /* LotS spell Awakening, unit: if it has acted this round, it may act once more */ \
	BONUS_NAME(LOTS_WAR_BANNER) /* LotS War Banner (stack artifact): val 0 = no bonuses chosen yet, 100 + 10a + b = options a and b */ \
	BONUS_NAME(LOTS_WAR_BANNER_OPTION) /* LotS War Banner: a hidden artifact standing for option val in the choice dialog */ \
	BONUS_NAME(LOTS_PARTIAL_BLOCK) /* LotS: val% chance to block half of the damage of an attack */ \
	BONUS_NAME(LOTS_DAILY_CREATURES) /* LotS artifact, hero: every day val x hero level subtype creatures join the army */ \
	BONUS_NAME(LOTS_ADVENTURE_EXPERT) /* LotS artifact, hero: adventure spells are cast at expert level */ \
	BONUS_NAME(LOTS_ACTS_FIRST) /* LotS artifact: the unit in the first army slot acts first in every round */ \
	BONUS_NAME(LOTS_CONSUME_ON_EQUIP) /* LotS artifact: used up when equipped; val 1 = mana up to twice the maximum, 2 = reveals all Dragon Utopias, 3 = all stacks of the player reach the top experience rank, 4 = hero loses 5 levels (keeps skills) */ \
	BONUS_NAME(LOTS_TROGLODYTE_RISE) /* LotS artifact: after a won battle every destroyed stack (both sides) rises as Troglodytes of equal total health */ \
	BONUS_NAME(LOTS_FOREIGN_UPGRADE) /* LotS artifact: creatures of other towns can be upgraded into the matching creature of the hero's town */ \
	BONUS_NAME(LOTS_EXP_REGRESSION) /* LotS artifact: experience the hero gets is taken away instead */ \
	BONUS_NAME(LOTS_DIG_HAMMER) /* LotS artifact: digging needs half of the movement and finds resources */ \
	BONUS_NAME(LOTS_EXTRA_POTION) /* LotS, hero: val extra spell casts per combat turn, potions only (Alchemy) */ \
	BONUS_NAME(LOTS_ADAPTATION) /* LotS: every attack of a given unit on it gives val% resistance to that unit's next attacks, up to addInfo% (Cyber Dead / Zombie) */ \
	BONUS_NAME(LOTS_ADAPTED) /* LotS, internal: one marker per attack taken, val = attacker id + 1 */ \
	BONUS_NAME(LOTS_PURGE) /* LotS: its attacks remove the target's positive spells (val 0: one random, 1: all) and deal +addInfo% to undead, non-living and plants (Incinerator / Purifier) */ \
	BONUS_NAME(LOTS_BARRAGE) /* LotS: once per round a free shot at an enemy that ends its move next to an ally within 2 hexes of the unit (Farriery soldiers) */ \
	BONUS_NAME(LOTS_BARRAGE_USED) /* LotS, internal: the barrage was fired this round */ \
	BONUS_NAME(LOTS_HEAT_UP) /* LotS: +val% damage for every turn in a row with an attack, up to addInfo% (Pyros) */ \
	BONUS_NAME(LOTS_HEAT) /* LotS: the heat gathered so far (+val% damage) */ \
	BONUS_NAME(LOTS_ILL_OMEN) /* LotS: its attacks mark the target for val turns: no good morale or luck (Ancient Harbinger) */ \
	BONUS_NAME(LOTS_OMENED) /* LotS: marked by an Ill Omen - morale and luck cannot be positive */ \
	BONUS_NAME(LOTS_LAMENT) /* LotS: a whole unit dying within 3 hexes gives +val% damage for the battle (up to addInfo%), enemies next to it -1 morale for a turn (Dark Mourner) */ \
	BONUS_NAME(LOTS_LAMENTED) /* LotS, internal: the dead unit was already mourned */ \
	BONUS_NAME(LOTS_LAMENT_STACKS) /* LotS, internal: the Lament damage gathered so far (%) */ \
	BONUS_NAME(LOTS_MOON_PHASES) /* LotS: the phase of the moon changes every round: new, crescent, full, waning (Moon Reaper) */ \
	BONUS_NAME(LOTS_MOON_NEW) /* LotS: new moon this round - ignores 30% of the target's Defense */ \
	BONUS_NAME(LOTS_MOON_CRESCENT) /* LotS: crescent this round - drains 20% of the damage dealt as health */ \
	BONUS_NAME(LOTS_MOON_FULL) /* LotS: full moon this round - +30% damage */ \
	BONUS_NAME(LOTS_MOON_WANING) /* LotS: waning moon this round - adjacent enemies deal 20% less damage */ \
	BONUS_NAME(LOTS_SILENCE_ZONE) /* LotS: enemies within val hexes lose their active abilities and cannot cast spells (Lord of the Stars) */ \
	BONUS_NAME(LOTS_CAST_ADJACENT) /* LotS: the spell (subtype) can be cast only at a hex next to the unit (Ice Demons strike the walls in melee) */ \
	BONUS_NAME(LOTS_STEAL_FLIGHT) /* LotS: its melee attack takes the flying ability from the target for the battle, and the attacker gains it */ \
	BONUS_NAME(LOTS_PIERCING_SHOT) /* LotS: a shot also hits the unit right behind the target (any side), like a breath at range */ \
	BONUS_NAME(LOTS_DEVOUR_ON_ATTACK) /* LotS: a melee attack from a hex with a corpse eats it first: +val strikes in that attack (Olgoi-Khorkhoi) */ \
	BONUS_NAME(LOTS_FLEE_WHEN_SHOT) /* LotS: after a ranged attack on it the unit moves away from the shooter as far as it can (Pacifism) */ \
	BONUS_NAME(LOTS_SHIP_SPEED) /* LotS: +val% speed in a battle on a ship (Seaman, Swashbuckler) */ \
	BONUS_NAME(LOTS_CAST_USES_SHOT) /* LotS: casting the spell (subtype) needs and uses one shot, like a shot (Scattered Shot) */ \
	BONUS_NAME(LOTS_APPROACH_CAST) /* LotS: casting the spell (subtype), the unit first walks up to the target (Holy Champion) */ \
	BONUS_NAME(LOTS_CHAMPION_CHARGE) /* LotS: breath attack; units behind (and a 2-hex target hit again) take val% damage */ \
	BONUS_NAME(LOTS_EXECUTIONER) /* LotS: +val% damage against units with fewer than half of their starting count */ \
	BONUS_NAME(LOTS_FIRST_HIT_GUARD) /* LotS: the first attack against the unit each round deals val% less damage */ \
	BONUS_NAME(LOTS_FIRST_HIT_TAKEN) /* LotS, internal: the unit was already attacked this round */ \
	BONUS_NAME(LOTS_DRAGON_MORALE) /* LotS: +val morale when the enemy army has a dragon */ \
	BONUS_NAME(LOTS_FATE_ARROW) /* LotS: every second shot ignores val% of the target's Defense */ \
	BONUS_NAME(LOTS_FATE_ARROW_READY) /* LotS, internal: the next shot is the Arrow of Fate */ \
	BONUS_NAME(LOTS_MOAT_WALKER) /* LotS: entering the castle moat does not end its movement */ \
	BONUS_NAME(LOTS_MOMENTUM) /* LotS: a melee attack after moving at least 3 hexes deals val% more damage */ \
	BONUS_NAME(LOTS_UNSTOPPABLE) /* LotS: cannot be pushed back and loses no Speed to the attacks of other units; slow, bind and paralysis immunities are separate SPELL_IMMUNITY bonuses */ \
	BONUS_NAME(LOTS_STEADFAST) /* LotS: attacks on the unit get no extra damage from luck, death blow, critical strikes and the damage abilities of the attacker */ \
	BONUS_NAME(LOTS_DEVASTATION_UPGRADE) /* LotS artifact Legend Mage's Robe: the spells of LOTS_DEVASTATION are only Meteor Shower, Chain Lightning, Implosion and Frost Ring (for Blizzard) */ \
	BONUS_NAME(LOTS_COMMUNION_UPGRADE) /* LotS artifact Boots of the Beast Lord: LOTS_COMMUNION summons creatures of level 7 native to the terrain */ \
	BONUS_NAME(LOTS_WARPATH_BOOST) /* LotS artifact Evangelist: a hero with Warpath from its class gets val% more movement from it */ \
	BONUS_NAME(LOTS_ATTACK_SPELL_RANDOM_ENEMY) /* LotS: after attacking casts the spell (subtype) on a random enemy unit; val: spell level */ \
	BONUS_NAME(LOTS_FIELD_AROUND_ROUND_END) /* LotS: at the end of every round casts the spell (subtype) on the free hexes around itself; val: spell level */ \
	BONUS_NAME(LOTS_FIELD_TRAIL) /* LotS: after moving casts the spell (subtype) on the free hexes it walked through; val: spell level */ \
	BONUS_NAME(LOTS_MAGMA_BLOOD) /* LotS: whenever an attack wounds the unit, enemies within 2 hexes take val damage per creature of it */ \
	BONUS_NAME(LOTS_ENEMY_RAGE) /* LotS: the unit is out of control: attacks a random enemy it can reach this turn, else walks toward the nearest enemy */ \
	BONUS_NAME(LOTS_ENEMY_SPELL_REGEN) /* LotS: whenever an enemy hero casts a spell in battle, the unit heals val HP per creature, raising its fallen */ \
	BONUS_NAME(LOTS_WHIRLPOOL_DRAIN) /* LotS: at the end of every round each obstacle of the spell (subtype) cast by its side deals its effect power as damage to every enemy stack next to it, also after the unit dies; val: damage per creature, shown */ \
	BONUS_NAME(LOTS_SUMMON_PACK) /* LotS: at the start of every round summons val/100 creatures (subtype) per own creature; they join the summoned stack of that creature already on its side */ \
	BONUS_NAME(LOTS_HEAL_BLOCK_ON_HIT) /* LotS: an enemy it hits cannot be healed or resurrected for val rounds */ \
	BONUS_NAME(LOTS_HEAL_BLOCKED) /* LotS, internal: the unit cannot be healed or resurrected */ \
	BONUS_NAME(LOTS_WOUNDED_PREY) /* LotS: deals val% more damage to enemy stacks that are not at full health */ \
	BONUS_NAME(LOTS_SOUL_HARVEST) /* LotS: every destroyed enemy stack gives +val Attack and Defense until the battle ends (no limit, or up to addInfo) */ \
	BONUS_NAME(LOTS_SOUL_HARVEST_STACKS) /* LotS, internal: Attack and Defense gained from LOTS_SOUL_HARVEST */ \
	BONUS_NAME(LOTS_DREAD_AURA) /* LotS: enemies within 2 hexes have -val morale and -addInfo luck (at least 1) */ \
	BONUS_NAME(LOTS_DREADED) /* LotS, internal: in a Dread Aura this turn */ \
	BONUS_NAME(LOTS_TIDAL_WAVE) /* LotS: its first melee attack in a battle rolls on through 3 more hexes in the line: enemies there take val damage per creature; every enemy hit is pushed one hex back */ \
	BONUS_NAME(LOTS_TIDAL_WAVE_USED) /* LotS, internal: LOTS_TIDAL_WAVE was used */ \
	BONUS_NAME(LOTS_REGROW) /* LotS: at the start of its turn it regains val% of the health it lost since its previous turn */ \
	BONUS_NAME(LOTS_REGROW_MARK) /* LotS, internal: total health of the unit at the end of its previous turn */ \
	BONUS_NAME(LOTS_DRAGON_RAIN) /* LotS: while the unit has it, enemy shots deal val% less damage and at every round start own units heal addInfo% of their full health */ \
	BONUS_NAME(LOTS_HIT_GROWTH) /* LotS: every blow it takes gives +val Attack until the battle ends (up to addInfo) */ \
	BONUS_NAME(LOTS_HIT_GROWTH_STACKS) /* LotS, internal: Attack gained from LOTS_HIT_GROWTH */ \
	BONUS_NAME(LOTS_SPELL_RESONANCE) /* LotS: every spell cast in the battle, by either side, gives +val Attack, Defense and Speed until the battle ends (up to addInfo) */ \
	BONUS_NAME(LOTS_SPELL_RESONANCE_STACKS) /* LotS, internal: Attack and Defense gained from LOTS_SPELL_RESONANCE */ \
	BONUS_NAME(LOTS_DREAD_HEALTH) /* LotS: enemies within 2 hexes have val% less maximum health */ \
	BONUS_NAME(LOTS_DEFIANCE) /* LotS: +1% damage per 1% of the health its stack is missing, up to val% */ \
	BONUS_NAME(LOTS_DEATH_COUNTED) /* LotS, internal: the death of the unit was counted for LOTS_SOUL_HARVEST */ \
	BONUS_NAME(LOTS_SPELL_ABSORB) /* LotS: val% of the spell damage it takes is stored and dealt as extra damage by its next melee attack */ \
	BONUS_NAME(LOTS_SPELL_ABSORB_STORED) /* LotS, internal: spell damage stored by LOTS_SPELL_ABSORB */ \
	BONUS_NAME(LOTS_SEA_CURRENT) /* LotS: leaves a sea current on its path for 2 rounds: allies pay half a movement point per hex there; val 2: enemies pay 2 */ \
	BONUS_NAME(LOTS_METAL_MEMORY) /* LotS: every further hit from the same enemy unit deals val% less, up to 3*val% */ \
	BONUS_NAME(LOTS_METAL_MEMORY_HIT) /* LotS, internal: one hit taken from the unit val-1 (LOTS_METAL_MEMORY) */ \
	BONUS_NAME(LOTS_PROPHECY_MARK) /* LotS: doom prophecy; val: health when marked - losing 20% of it this round costs 10% more */ \
	BONUS_NAME(LOTS_FATE_MARK) /* LotS: fate change - enemy attacks roll the damage twice and the lower roll counts */ \
	BONUS_NAME(LOTS_DEEP_PRESSURE) /* LotS: enemies within 2 hexes lose val% of their maximum health each round, up to 3*val%, back when out of reach */ \
	BONUS_NAME(LOTS_SPEAR_WALL) /* LotS: an enemy that moved at least 3 hexes before attacking it in melee first takes val% of its normal damage */ \
	BONUS_NAME(LOTS_HARPOON_PULL) /* LotS: a hit enemy is pulled up to val hexes towards the unit (free hexes only) */ \
	BONUS_NAME(LOTS_TETHER) /* LotS: a hit enemy takes val damage per creature of the unit for every hex it moves away from the unit in its next move */ \
	BONUS_NAME(LOTS_TETHER_MARK) /* LotS, internal: tethered by the unit with id val-1 (LOTS_TETHER) */ \
	BONUS_NAME(LOTS_KILL_EXTRA_TURN) /* LotS: after annihilating an enemy stack with an attack the unit acts again */ \
	BONUS_NAME(LOTS_LINE_BREAK) /* LotS: after its melee attack the target is pushed one hex back and the unit takes its place; an enemy stack behind the target: both take val% of the attack's damage instead */ \
	BONUS_NAME(LOTS_PREY_TRACKING) /* LotS: the enemy it attacked becomes its prey; every hex the prey moves gives +val% damage against it on the next attack, up to addInfo% */ \
	BONUS_NAME(LOTS_PREY_MARK) /* LotS, internal: prey of the unit with id val-1 (LOTS_PREY_TRACKING) */ \
	BONUS_NAME(LOTS_PREY_STACKS) /* LotS, internal: damage % gained by LOTS_PREY_TRACKING */ \
	BONUS_NAME(LOTS_DEFERRED_SUFFERING) /* LotS: val% of the damage taken by adjacent allies is dealt to them over the next 3 rounds instead */ \
	BONUS_NAME(LOTS_DEFERRED_DAMAGE) /* LotS, internal: damage dealt at the start of each of the next rounds (LOTS_DEFERRED_SUFFERING) */ \
	BONUS_NAME(LOTS_ANCHOR) /* LotS: while it has not moved this round, adjacent allies cannot be moved by force */ \
	BONUS_NAME(LOTS_ANCHOR_MOVED) /* LotS, internal: the unit with LOTS_ANCHOR moved this round */ \
	BONUS_NAME(LOTS_MIGHTY_BLOW) /* LotS: its melee attack also hits enemies next to the target for val% of its damage and enemies 2 hexes from it for val/2% */ \

	/* end of list */

#define BONUS_SOURCE_LIST \
	BONUS_SOURCE(ARTIFACT)\
	BONUS_SOURCE(ARTIFACT_INSTANCE)\
	BONUS_SOURCE(OBJECT_TYPE)\
	BONUS_SOURCE(OBJECT_INSTANCE)\
	BONUS_SOURCE(CREATURE_ABILITY)\
	BONUS_SOURCE(TERRAIN_NATIVE)\
	BONUS_SOURCE(TERRAIN_OVERLAY)\
	BONUS_SOURCE(SPELL_EFFECT)\
	BONUS_SOURCE(TOWN_STRUCTURE)\
	BONUS_SOURCE(HERO_BASE_SKILL)\
	BONUS_SOURCE(SECONDARY_SKILL)\
	BONUS_SOURCE(HERO_SPECIAL)\
	BONUS_SOURCE(ARMY)\
	BONUS_SOURCE(CAMPAIGN_BONUS)\
	BONUS_SOURCE(STACK_EXPERIENCE)\
	BONUS_SOURCE(COMMANDER) /*TODO: consider using simply STACK_INSTANCE */\
	BONUS_SOURCE(GLOBAL) /*used for base bonuses which all heroes or all stacks should have*/\
	BONUS_SOURCE(OTHER) /*used for defensive stance and default value of spell level limit*/

#define BONUS_VALUE_LIST \
	BONUS_VALUE(ADDITIVE_VALUE)\
	BONUS_VALUE(BASE_NUMBER)\
	BONUS_VALUE(PERCENT_TO_ALL)\
	BONUS_VALUE(PERCENT_TO_BASE)\
	BONUS_VALUE(PERCENT_TO_SOURCE) /*Adds value only to bonuses with same source*/\
	BONUS_VALUE(PERCENT_TO_TARGET_TYPE) /*Adds value only to bonuses with SourceType target*/\
	BONUS_VALUE(INDEPENDENT_MAX) /*used for SPELL bonus */\
	BONUS_VALUE(INDEPENDENT_MIN) //used for SECONDARY_SKILL_PREMY bonus


enum class BonusType : uint16_t
{
#define BONUS_NAME(x) x,
    BONUS_LIST
#undef BONUS_NAME
    BUILTIN_BONUSES_COUNT
};

static_assert(static_cast<int>(BonusType::SPELL_DAMAGE_REDUCTION) == 50 && static_cast<int>(BonusType::SPECIAL_UPGRADE) == 100 && static_cast<int>(BonusType::BONUS_DAMAGE_PERCENTAGE) == 150, "DO NOT ADD OR REMOVE BONUSES FROM THE MIDDLE OF THE LIST. THIS WILL BREAK SAVES");

namespace BonusDuration  //when bonus is automatically removed
{
	// We use uint16_t directly because std::bitset<11> eats whole 8 byte word.
	using Type = uint16_t;
	constexpr size_t Size = 13;

	enum BonusDuration : Type {
		PERMANENT = 1 << 0,
		ONE_BATTLE = 1 << 1, //at the end of battle
		ONE_DAY = 1 << 2,   //at the end of day
		ONE_WEEK = 1 << 3, //at the end of week (bonus lasts till the end of week, thats NOT 7 days
		N_TURNS = 1 << 4, //used during battles, after battle bonus is always removed
		N_DAYS = 1 << 5,
		UNTIL_BEING_ATTACKED = 1 << 6, /*removed each time a creature is damaged*/
		UNTIL_ATTACK = 1 << 7, /*removed after each attack or counterattack in a seuqence is performed */
		STACK_GETS_TURN = 1 << 8, /*removed when stack gets its turn - used for defensive stance*/
		COMMANDER_KILLED = 1 << 9,
		UNTIL_OWN_ATTACK = 1 << 10 /*removed after attack is performed (not counterattack)*/,
		UNTIL_TAKING_INDIRECT_DAMAGE = 1 << 11 /*removed after unit takes indirect damage (any damage except melee or range creature attacks, tower or ballista damage)*/,
		UNTIL_AFTER_ATTACK_SEQUENCE = 1 << 12 /*removed on both the attacker and defendant after a full attacks and counterattack sequence is performed
							(including creature attacks, towers and war machines)*/
	};

	extern JsonNode toJson(const Type & duration);
};
enum class BonusSource : uint8_t
{
#define BONUS_SOURCE(x) x,
    BONUS_SOURCE_LIST
#undef BONUS_SOURCE
    NUM_BONUS_SOURCE /*This is a dummy value, which will be always last*/
};

enum class BonusLimitEffect : uint8_t
{
    NO_LIMIT = 0,
    ONLY_DISTANCE_FIGHT=1, ONLY_MELEE_FIGHT, //used to mark bonuses for attack/defense primary skills from spells like Precision (distance only)
};

enum class BonusValueType : uint8_t
{
#define BONUS_VALUE(x) x,
    BONUS_VALUE_LIST
#undef BONUS_VALUE
};

enum class BonusNodeType
{
	NONE = -1,
	UNKNOWN,
	STACK_INSTANCE,
	STACK_BATTLE,
	ARMY,
	ARTIFACT,
	CREATURE,
	ARTIFACT_INSTANCE,
	HERO,
	PLAYER,
	TEAM,
	TOWN_AND_VISITOR,
	BATTLE_WIDE,
	COMMANDER,
	GLOBAL_EFFECTS,
	BOAT,
	TOWN
};



extern DLL_LINKAGE const std::map<std::string, BonusValueType> bonusValueMap;
extern DLL_LINKAGE const std::map<std::string, BonusSource> bonusSourceMap;
extern DLL_LINKAGE const std::map<std::string, BonusDuration::Type> bonusDurationMap;
extern DLL_LINKAGE const std::map<std::string, BonusLimitEffect> bonusLimitEffect;
