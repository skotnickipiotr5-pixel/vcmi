/*
 * BattleActionProcessor.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once
#include "battle/IBattleInfoCallback.h"
#include "bonuses/Bonus.h"
#include "battleScripts/BattleEventPayload.h"
#include "battle/BattleHexArray.h"
#include "battle/Destination.h"
#include "battle/BattleAction.h"
#include "bonuses/BonusSelector.h"
#include "constants/EntityIdentifiers.h"

struct BattleLogMessage;
struct BattleAttack;
struct BattleStackAttacked;
struct BattleUnitsChanged;
class BattleAction;
class CBattleInfoCallback;
class BattleHex;
class CStack;
class CSpell;
class CGHeroInstance;
class PlayerColor;
enum class BonusType : uint16_t;

namespace battle
{
class Unit;
class CUnitState;
}

class CGameHandler;
class BattleProcessor;
class IBattleEventScript;

namespace spells
{
class Spell;
class Problem;
}

/// Processes incoming battle action requests and applies requested action(s)
class BattleActionProcessor : boost::noncopyable
{
	/// IBattleActionEnvironment for actions applied to one battle
	class ActionEnvironment;

	struct MovementResult
	{
		/// Number of traversed hexes; undefined for flying units
		int16_t distance;
		/// Movement stopped at an obstacle
		bool obstacleHit;
		/// The destination or request was invalid
		bool invalidRequest;
	};

	BattleProcessor * owner;
	CGameHandler * gameHandler;

	/// ACTION_FINISHED recipients in first-event order. Resolution populates the list because death
	/// can stop an attack and FEROCITY can extend it.
	std::vector<uint32_t> actionParticipants;
	bool actionInProgress = false;

	/// Sentinel shared with BattleStackAttacked::attackerID
	static constexpr uint32_t noUnit = -1;

	/// Collected battle event handler with stable unit IDs and dispatch priority
	struct PendingTrigger
	{
		BattleEventType event;
		uint32_t self;
		uint32_t other; ///< `noUnit` when the event has no unit on the other side
		/// Explicit handler order, independent of ability identifiers and event side
		int priority = 0;
		std::shared_ptr<const Bonus> bonus;
		const IBattleEventScript * script = nullptr; ///< null for a predefined ON_COMBAT_EVENT reaction
	};

	/// Pending UNIT_DEATH event. `battle` disambiguates unit IDs. Triggers are captured before lethal
	/// damage removes spell-effect bonuses.
	struct PendingDeath
	{
		BattleID battle;
		uint32_t unit;
		uint32_t killer;
		uint32_t killed; ///< creatures killed by the lethal hit
		int64_t damage;
		std::vector<PendingTrigger> triggers;
	};

	/// Queued UNIT_DEATH events, dispatched after the current action to prevent nested handlers
	std::vector<PendingDeath> pendingDeaths;

	/// Unit added mid-battle that has yet to receive BATTLE_SETUP. `battle` disambiguates unit IDs
	struct PendingSpawn
	{
		BattleID battle;
		uint32_t unit;
	};

	/// Queued BATTLE_SETUP events of spawned units, dispatched together with queued deaths
	std::vector<PendingSpawn> pendingSpawns;

	/// Collects handlers before dispatch so priority ordering applies across units
	void collectEventTriggers(const CBattleInfoCallback & battle, std::vector<PendingTrigger> & pending, BattleEventType event, const battle::Unit * self, const battle::Unit * other);

	/// Dispatches ACTION_FINISHED to all action participants
	void processActionFinishedTriggers(const CBattleInfoCallback & battle, const battle::Unit * actor);

	void runEventTriggers(const CBattleInfoCallback & battle, std::vector<PendingTrigger> & pending, const BattleEventPayload & payload);
	/// Predefined reaction of the ON_COMBAT_EVENT bonus - grant a bonus, or cast a spell
	void runPredefinedReaction(const CBattleInfoCallback & battle, const Bonus & bonus, const battle::Unit * self, const battle::Unit * other);

	/// Dispatches one attack stage to the attacker and targets in priority order
	void processAttackTriggers(const CBattleInfoCallback & battle, BattleEventType attackerEvent, BattleEventType targetEvent, const CStack * attacker, const CStack * defender, const BattleEventPayload & payload);

	/// Properties shared by every stage of one attack
	struct AttackDescriptor
	{
		BattleHex targetHex;
		/// Distance used for charge damage
		int distance = 0;
		/// Zero-based index among attacks by the same side in this action
		int attackIndex = 0;
		/// First attack eligible for legacy spell-casting abilities
		bool first = false;
		bool ranged = false;
		bool counter = false;
	};

	MovementResult moveStack(const CBattleInfoCallback & battle, int stack, BattleHex dest);
	/// Shots of a ranged attack at the hex, with first strike, ranged retaliation and extra shots
	void makeRangedAttack(const CBattleInfoCallback & battle, const CStack * stack, const BattleHex & destination);
	void makeAttack(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, const AttackDescriptor & attack);

	/// Runs one melee attack to completion: first strike, every attacker hit, the retaliation,
	/// and expiry of bonuses that last for the sequence.
	void performAttackSequence(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, const BattleHex & targetHex, int distance, bool retaliation);

	/// Rolls luck, Death Blow and Ballista double damage
	void rollAttackFlags(const CBattleInfoCallback & battle, const CStack * attacker, BattleAttack & bat) const;
	/// Adds target identity and pre-attack health before damage is rolled
	void describeUpcomingAttack(BattleEventPayload & payload, const CStack * defender, const battle::Units & secondaryTargets) const;
	/// Collects extra-hex and spell-like targets and sets the corresponding attack flags
	battle::Units collectSecondaryTargets(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, const AttackDescriptor & attack, BattleAttack & bat) const;
	/// Associates spell-like hits with their spell for client animation
	void markSpellLikeAttack(const CStack * attacker, BattleAttack & bat) const;

	void handleAfterAttackCasting(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, const BattleEventPayload & payload);
	void attackCasting(const CBattleInfoCallback & battle, bool ranged, BonusType attackMode, const battle::Unit * attacker, const CStack * defender);

	std::set<SpellID> getSpellsForAttackCasting(const TConstBonusListPtr & spells, const CStack *defender);

	/// Applies damage to one target and appends its result to the event payload
	void applyBattleEffects(const CBattleInfoCallback & battle, BattleAttack & bat, std::shared_ptr<battle::CUnitState> attackerState, BattleEventPayload & payload, const battle::Unit * def, int distance, bool secondary) const;

	void addGenericKilledLog(BattleLogMessage & blm, const CStack * defender, int32_t killed, bool multiple) const;
	void addGenericDamageLog(BattleLogMessage& blm, const std::shared_ptr<battle::CUnitState> &attackerState, int64_t damageDealt) const;

	/// Reports every text of the problem, or `fallback` if it has none
	void complain(const spells::Problem & problem, const std::string & fallback);

	/// Applies a valid action, or a turn skip of the unit of an invalid unit action. Returns false for an invalid action
	bool makeBattleActionImpl(const CBattleInfoCallback & battle, const BattleAction & ba);
	void removeBonuses(const CBattleInfoCallback & battle, const battle::Unit * stack, const BonusList & bonuses);
	// LotS (Legacy of the Silence) battle abilities
	void lotsMakeAttack(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, int distance, const BattleHex & targetHex, bool first, bool ranged, bool counter);
	void lotsPrecisionShot(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target);
	void lotsStormOnAction(const CBattleInfoCallback & battle, const CStack * stack);
	void lotsRandomSpellAfterShot(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target);
	void lotsAddBleed(const CBattleInfoCallback & battle, const CStack * unit, int64_t amount) const;
	void lotsClearBleed(const CBattleInfoCallback & battle, const CStack * unit) const;
	void lotsHunger(const CBattleInfoCallback & battle, const CStack * unit) const;
	void lotsRemoveBonuses(const CBattleInfoCallback & battle, const CStack * unit, const CSelector & selector) const;
	void lotsDispelOnShot(const CBattleInfoCallback & battle, const CStack * shooter, const CStack * target) const;
	void lotsChasten(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * target) const;
	void lotsSwampOnHit(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * target) const;
	void lotsShootOnMove(const CBattleInfoCallback & battle, const CStack * stack);
	void lotsBarrage(const CBattleInfoCallback & battle, const CStack * mover);
	void lotsJoinAdjacentShot(const CBattleInfoCallback & battle, const CStack * shooter, const CStack * target);
	int64_t lotsPartialDamage(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * victim, int percent) const;
	void lotsInjure(const CBattleInfoCallback & battle, const CStack * attacker, const std::vector<std::pair<const CStack *, int64_t>> & victims) const;
	void lotsLog(const CBattleInfoCallback & battle, const CStack * unit, const std::string & textID) const;
	void lotsAnimation(const CBattleInfoCallback & battle, const CStack * unit, BonusType ability, BattleHex hex) const;
	void lotsBurrowEmerge(const CBattleInfoCallback & battle, const CStack * stack);
	void lotsMeleeAfterAttack(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, int64_t targetHealthBefore);
	void lotsTrample(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, const BattleHexArray & path);
	void lotsAfterAttack(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, int32_t targetCountBefore);
	void lotsAfterAttackMore(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, bool ranged);
	void lotsGuardianStrike(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * target);
	void lotsStarAbsorb(const CBattleInfoCallback & battle, BattleSide casterSide);
	void lotsSpellEmpower(const CBattleInfoCallback & battle, BattleSide casterSide);
	void lotsSpellResonance(const CBattleInfoCallback & battle);
	void lotsBallistaFollowup(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target);
	void lotsSpellExtraTargets(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell, const CGHeroInstance * hero);
	void lotsDevastation(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell, const CGHeroInstance * hero);
	void lotsIceSlow(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell, const CGHeroInstance * hero);
	void lotsHitClone(const CBattleInfoCallback & battle, const CStack * stack);
	void lotsDoubleRetaliation(const CBattleInfoCallback & battle, const CStack * retaliator, const CStack * attacker);
	void lotsBombard(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, bool shot);
	void lotsMoveClone(const CBattleInfoCallback & battle, const CStack * stack, BattleHex startHex);
	void lotsEchoHeroSpell(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell);
	void lotsAwaken(const CBattleInfoCallback & battle, const BattleAction & ba);
	void lotsSetShield(const CBattleInfoCallback & battle, uint32_t unitId, int64_t points) const;
	void lotsAbsorbHit(const CBattleInfoCallback & battle, const CStack * def, BattleStackAttacked & bsa) const;
	void lotsRunesAndMarks(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, int32_t targetCountBefore);
	void lotsAllySpellOnShot(const CBattleInfoCallback & battle, const CStack * stack);
	void lotsTeleportToShooter(const CBattleInfoCallback & battle, const CStack * shooter, const CStack * target);
	/// LotS: what applyBattleEffects adds to one hit (damage modifiers, absorbing, marks); the attacker's state
	/// takes the LotS heals
	void lotsModifyHit(const CBattleInfoCallback & battle, BattleAttack & bat, std::shared_ptr<battle::CUnitState> attackerState, const CStack * def, BattleStackAttacked & bsa, bool secondary) const;
	void lotsAfterHit(const CBattleInfoCallback & battle, BattleAttack & bat, std::shared_ptr<battle::CUnitState> attackerState, const CStack * def, const BattleStackAttacked & bsa, bool secondary) const;
	/// LotS: before / after the action of a unit (bleeding, dance, clones, heat, stone skin ...)
	bool lotsBeforeUnitSpell(const CBattleInfoCallback & battle, const CStack * stack, SpellID spellID, const battle::Target & target);
	void lotsAfterAction(const CBattleInfoCallback & battle, const BattleAction & ba, const CStack * stack, BattleHex startHex);
	void lotsMeleeAction(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, const BattleHex & targetHex, int distance, bool retaliation);
	void lotsRangedAction(const CBattleInfoCallback & battle, const CStack * stack, const BattleHex & destination);
	void lotsAfterHeroSpell(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell, const CGHeroInstance * hero);

	/// LotS: the action being made (its type and where its unit started)
	BattleActionID lotsActionType = BattleActionID::NONE;
	BattleHex lotsActionStart;
	/// LotS: attacks added to the next attack sequence (devoured corpse, Dire Wolf)
	int lotsExtraAttacks = 0;
	mutable std::vector<std::pair<uint32_t, int64_t>> lotsRitualEchoes; ///< LotS Dark Ritual: marked unit and damage it takes after the attack
	mutable std::vector<std::pair<uint32_t, int64_t>> lotsMysticBreaks; ///< LotS Mystic Protection: attacker unit and damage owed for a broken shield
	BattleAction lotsCurrentAction;
	BattleHexArray lotsTramplePath;


public:
	explicit BattleActionProcessor(BattleProcessor * owner, CGameHandler * newGameHandler);

	void processBattleEventTriggers(const CBattleInfoCallback & battle, BattleEventType event, const battle::Unit * target, const battle::Unit * secondary, const BattleEventPayload & payload = BattleEventPayload());

	/// Dispatches SPELL_HIT to the deliberate-cast targets stored in `unitsBefore`
	void processSpellHitTriggers(const CBattleInfoCallback & battle, const spells::Spell & spell, const battle::Unit * casterUnit, const std::vector<std::shared_ptr<const battle::CUnitState>> & unitsBefore);

	/// Queues UNIT_DEATH events from casualties, including clones
	void noteDeaths(const CBattleInfoCallback & battle, const std::vector<BattleStackAttacked> & casualties);

	/// Queues BATTLE_SETUP for units added by the given change, such as summons and clones
	void noteSpawns(const CBattleInfoCallback & battle, const BattleUnitsChanged & changes);

	/// Dispatches queued BATTLE_SETUP and UNIT_DEATH events in batches until handlers queue no new ones
	void flushPendingEvents(const CBattleInfoCallback & battle);

	/// LotS: a location spell (sand swamp) on up to count random free hexes around a unit (count < 0: all of them)
	void lotsCastAround(const CBattleInfoCallback & battle, const CStack * caster, const CStack * center, SpellID spell, int count) const;
	bool lotsImmovable(const CBattleInfoCallback & battle, const battle::Unit * unit) const;
	void lotsAfterMove(const CBattleInfoCallback & battle, int unitId, BattleHex start);
	void lotsPlaceSpellObstacle(const CBattleInfoCallback & battle, const CStack * caster, const CSpell * spell, const BattleHex & hex, int power = 0) const;
	void lotsCheckProphecy(const CBattleInfoCallback & battle, int unitId);

	/// Discards queued events when a battle ends
	void forgetPendingEvents(const BattleID & battleID);

	bool makeAutomaticBattleAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool makePlayerBattleAction(const CBattleInfoCallback & battle, PlayerColor player, const BattleAction & ba);
};
