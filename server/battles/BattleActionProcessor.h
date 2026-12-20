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
#include "bonuses/Bonus.h"

VCMI_LIB_NAMESPACE_BEGIN

struct BattleLogMessage;
struct BattleAttack;
struct BattleStackAttacked;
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
struct HealInfo;
class CUnitState;
}

VCMI_LIB_NAMESPACE_END

class CGameHandler;
class BattleProcessor;

/// Processes incoming battle action queries and applies requested action(s)
class BattleActionProcessor : boost::noncopyable
{
	struct MovementResult
	{
		/// number of tiles unit moved through, unset for flying units
		int16_t distance;
		/// Unit failed to complete movement due to stepping into obstacle
		bool obstacleHit;
		/// Unit was unable to move to destination, e.g. invalid request
		bool invalidRequest;
	};

	using FireShieldInfo = std::vector<std::pair<const CStack *, int64_t>>;

	BattleProcessor * owner;
	CGameHandler * gameHandler;

	MovementResult moveStack(const CBattleInfoCallback & battle, int stack, BattleHex dest); //returned value - travelled distance
	void makeAttack(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, int distance, const BattleHex & targetHex, bool first, bool ranged, bool counter);

	void handleAttackBeforeCasting(const CBattleInfoCallback & battle, bool ranged, const CStack * attacker, const CStack * defender);

	void handleDeathStare(const CBattleInfoCallback &battle, bool ranged, const CStack *attacker, const CStack *defender);

	void handleAfterAttackCasting(const CBattleInfoCallback & battle, bool ranged, const CStack * attacker, const CStack * defender);
	void attackCasting(const CBattleInfoCallback & battle, bool ranged, BonusType attackMode, const battle::Unit * attacker, const CStack * defender);

	std::set<SpellID> getSpellsForAttackCasting(const TConstBonusListPtr & spells, const CStack *defender);

	// damage, drain life & fire shield; returns amount of drained life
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
	void lotsCastAround(const CBattleInfoCallback & battle, const CStack * caster, const CStack * center, SpellID spell, int count) const;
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
	void lotsSpellEmpower(const CBattleInfoCallback & battle);
	void lotsBallistaFollowup(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target);
	void lotsSpellExtraTargets(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell, const CGHeroInstance * hero);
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
	void applyBattleEffects(const CBattleInfoCallback & battle, BattleAttack & bat, std::shared_ptr<battle::CUnitState> attackerState, FireShieldInfo & fireShield, const CStack * def, battle::HealInfo & healInfo, int distance, bool secondary) const;

	void sendGenericKilledLog(const CBattleInfoCallback & battle, const CStack * defender, int32_t killed, bool multiple);
	void addGenericKilledLog(BattleLogMessage & blm, const CStack * defender, int32_t killed, bool multiple) const;
	void addGenericDamageLog(BattleLogMessage& blm, const std::shared_ptr<battle::CUnitState> &attackerState, int64_t damageDealt) const;
	void addGenericDrainedLifeLog(BattleLogMessage& blm, const std::shared_ptr<battle::CUnitState> &attackerState, const CStack* defender, int64_t drainedLife) const;
	void addGenericResurrectedLog(BattleLogMessage& blm, const std::shared_ptr<battle::CUnitState> &attackerState, const CStack* defender, int64_t resurrected) const;

	bool canStackAct(const CBattleInfoCallback & battle, const CStack * stack);

	bool doEmptyAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doEndTacticsAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doRetreatAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doSurrenderAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doHeroSpellAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doWalkAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doWaitAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doDefendAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doAttackAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doWalkAndSpellcastAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doShootAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doCatapultAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doUnitSpellAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool doHealAction(const CBattleInfoCallback & battle, const BattleAction & ba);

	bool dispatchBattleAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool makeBattleActionImpl(const CBattleInfoCallback & battle, const BattleAction & ba);
	void removeBonuses(const CBattleInfoCallback & battle, const CStack * stack, BonusList bonuses);

	void processBattleEventTriggers(const CBattleInfoCallback & battle, CombatEventType event, const CStack * target, const CStack * secondary);
public:
	explicit BattleActionProcessor(BattleProcessor * owner, CGameHandler * newGameHandler);

	bool makeAutomaticBattleAction(const CBattleInfoCallback & battle, const BattleAction & ba);
	bool makePlayerBattleAction(const CBattleInfoCallback & battle, PlayerColor player, const BattleAction & ba);
};
