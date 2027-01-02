/*
 * BattleActionProcessor.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "BattleActionProcessor.h"

#include "../../lib/battle/CUnitState.h"
#include "../../lib/battle/UnitTurnStatus.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/spells/CSpellHandler.h"
#include "BattleProcessor.h"

#include "../CGameHandler.h"

#include "../../lib/CStack.h"
#include "../../lib/GameLibrary.h"
#include "../../lib/IGameSettings.h"
#include "../../lib/ScopeGuard.h"
#include "../../lib/battle/CBattleInfoCallback.h"
#include "../../lib/battle/CObstacleInstance.h"
#include "../../lib/battle/IBattleState.h"
#include "../../lib/battle/BattleAction.h"
#include "../../lib/battle/actions/BattleActionType.h"
#include "../../lib/battle/actions/IBattleActionEnvironment.h"
#include "../../lib/bonuses/BonusParameters.h"
#include "../../lib/scripting/ScriptService.h"
#include "../../lib/battleScripts/IBattleEventScript.h"
#include "../../lib/callback/IGameInfoCallback.h"
#include "../../lib/callback/GameRandomizer.h"
#include "../../lib/entities/building/TownFortifications.h"
#include "../../lib/networkPacks/PacksForClientBattle.h"
#include "../../lib/networkPacks/PacksForClient.h"
#include "../../lib/networkPacks/SetStackEffect.h"
#include "../../lib/spells/AbilityCaster.h"
#include "../../lib/spells/ISpellMechanics.h"
#include "../../lib/spells/Problem.h"
#include "../../lib/spells/CSpell.h"
#include "../../lib/texts/Languages.h"

#include <vstd/RNG.h>

/// What a script reacting before an attack learns about a unit that is about to be hit. The damage
/// is not rolled yet, so only the identity of the unit and the health it has left are known.
static AttackedTarget unitAboutToBeAttacked(const battle::Unit * unit)
{
	AttackedTarget target;
	target.unit = unit;
	target.healthBeforeAttack = unit->getAvailableHealth();
	return target;
}

BattleActionProcessor::BattleActionProcessor(BattleProcessor * owner, CGameHandler * newGameHandler)
	: owner(owner)
	, gameHandler(newGameHandler)
{
}

void BattleActionProcessor::performAttackSequence(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, const BattleHex & targetHex, int distance, bool retaliation)
{
	int totalAttacks = attacker->getTotalAttacks(false);
	// LotS: attacks added for this sequence (a devoured corpse, LOTS_DEVOUR_STRIKES, Dire Wolf)
	totalAttacks += lotsExtraAttacks;
	lotsExtraAttacks = 0;

	static const auto firstStrikeSelector = Selector::typeSubtype(BonusType::FIRST_STRIKE, BonusCustomSubtype::damageTypeAll).Or(Selector::typeSubtype(BonusType::FIRST_STRIKE, BonusCustomSubtype::damageTypeMelee));
	const bool firstStrike = defender->hasBonus(firstStrikeSelector) && !defender->hasBonusOfType(BonusType::NOT_ACTIVE);

	bool ferocityApplied = false;
	int32_t defenderInitialQuantity = defender->getCount();

	// Bonuses added during the sequence, such as Blind, must survive this cleanup.
	BonusList attackerBonusesToRemove = *attacker->getAllBonuses(Bonus::untilAfterAttackSequence);
	BonusList defenderBonusesToRemove = *defender->getAllBonuses(Bonus::untilAfterAttackSequence);

	// LotS: LOTS_SPEAR_WALL (Atlantis Tritons) - an enemy that moved at least 3 hexes before attacking them in melee
	// first takes val% of their normal damage
	if(distance >= 3 && defender->alive() && attacker->alive() && defender->unitSide() != attacker->unitSide()
		&& defender->hasBonusOfType(BonusType::LOTS_SPEAR_WALL) && !defender->hasBonusOfType(BonusType::NOT_ACTIVE))
	{
		const int64_t damage = lotsPartialDamage(battle, defender, attacker, defender->valOfBonuses(BonusType::LOTS_SPEAR_WALL));
		if(damage > 0)
			lotsInjure(battle, defender, {{attacker, damage}});
		if(!attacker->alive())
			return;
	}

	for (int i = 0; i < totalAttacks; ++i)
	{
		if(i == 0 && firstStrike && defender->ableToRetaliate() && (!attacker->hasBonusOfType(BonusType::BLOCKS_RETALIATION) || defender->hasBonusOfType(BonusType::LOTS_IGNORES_RETALIATION_BLOCK)) && !attacker->isInvincible() && retaliation)
		{
			makeAttack(battle, defender, attacker, {.targetHex = attacker->getPosition(), .first = true, .counter = true});
			lotsDoubleRetaliation(battle, defender, attacker);
		}

		// Movement, FIRST_STRIKE, or their handlers may kill or disable either unit.
		if(attacker->alive() && !attacker->hasBonusOfType(BonusType::NOT_ACTIVE) && defender->alive())
		{
			makeAttack(battle, attacker, defender, {.targetHex = targetHex, .distance = (i ? 0 : distance), .attackIndex = i, .first = i == 0});

			if(!ferocityApplied && attacker->hasBonusOfType(BonusType::FEROCITY))
			{
				auto ferocityBonus = attacker->getBonus(Selector::type()(BonusType::FEROCITY));
				int32_t requiredCreaturesToKill = ferocityBonus->parameters ? ferocityBonus->parameters->toNumber() : 1;
				if(defenderInitialQuantity - defender->getCount() >= requiredCreaturesToKill)
				{
					ferocityApplied = true;
					int additionalAttacksCount = attacker->valOfBonuses(BonusType::FEROCITY);
					totalAttacks += additionalAttacksCount;
				}
			}
		}

		// FIRST_STRIKE eligibility is fixed before the attack; newly unblocked retaliation waits for the next sequence.
		if(attacker->alive()
			&& (!attacker->hasBonusOfType(BonusType::BLOCKS_RETALIATION) || defender->hasBonusOfType(BonusType::LOTS_IGNORES_RETALIATION_BLOCK))
			&& !attacker->isInvincible()
			&& retaliation
			&& (i == 0 && !firstStrike)
			&& defender->ableToRetaliate())
		{
			makeAttack(battle, defender, attacker, {.targetHex = attacker->getPosition(), .first = true, .counter = true});
			lotsDoubleRetaliation(battle, defender, attacker);
		}
	}

	removeBonuses(battle, attacker, attackerBonusesToRemove);
	removeBonuses(battle, defender, defenderBonusesToRemove);
}

void BattleActionProcessor::removeBonuses(const CBattleInfoCallback & battle, const battle::Unit * stack, const BonusList & bonuses)
{
	if (!stack)
	{
		logGlobal->error("Attempt at removing bonuses from nullptr!");
		return;
	}	

	if (bonuses.empty())
		return;

	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	std::vector<Bonus> buffer;
	for (const auto & bonus : bonuses)
		buffer.push_back(*bonus);
	sse.toRemove.emplace_back(stack->unitId(), buffer);

	gameHandler->sendAndApply(sse);
}

void BattleActionProcessor::makeRangedAttack(const CBattleInfoCallback & battle, const CStack * stack, const BattleHex & destination)
{
	const CStack * destinationStack = battle.battleGetStackByPos(destination);
	const bool emptyTileAreaAttack = battle.battleCanTargetEmptyHex(stack);

	// the rules of the action type, which a mod may change, are what should refuse such a shot
	if(!emptyTileAreaAttack && !destinationStack)
	{
		logMod->error("Ranged attack of %s at hex %d, which holds no unit, is not made", stack->getDescription(), destination.toInt());
		return;
	}

	bool firstStrike = false;
	if(!emptyTileAreaAttack)
	{
		static const auto firstStrikeSelector = Selector::typeSubtype(BonusType::FIRST_STRIKE, BonusCustomSubtype::damageTypeAll).Or(Selector::typeSubtype(BonusType::FIRST_STRIKE, BonusCustomSubtype::damageTypeRanged));
		firstStrike = destinationStack->hasBonus(firstStrikeSelector) && !destinationStack->hasBonusOfType(BonusType::NOT_ACTIVE);
	}

	if (!firstStrike)
		makeAttack(battle, stack, destinationStack, {.targetHex = destination, .first = true, .ranged = true});

	// Bonuses added during the sequence, such as Blind, must survive this cleanup.
	BonusList attackerBonusesToRemove = *stack->getAllBonuses(Bonus::untilAfterAttackSequence);
	BonusList defenderBonusesToRemove;
	if (destinationStack)
		defenderBonusesToRemove = *destinationStack->getAllBonuses(Bonus::untilAfterAttackSequence);

	if (!emptyTileAreaAttack
		&& destinationStack->hasBonusOfType(BonusType::RANGED_RETALIATION)
		&& !stack->hasBonusOfType(BonusType::BLOCKS_RANGED_RETALIATION)
		&& destinationStack->ableToRetaliate()
		&& battle.battleCanShoot(destinationStack, stack->getPosition())
		// Fire Shield may kill the attacker before retaliation.
		&& stack->alive())
	{
		makeAttack(battle, destinationStack, stack, {.targetHex = stack->getPosition(), .first = true, .ranged = true, .counter = true});
	}
	// LotS: a unit that cannot shoot but has RANGED_RETALIATION (Chaos Blader) strikes the shooter from afar
	else if (!emptyTileAreaAttack
		&& destinationStack->hasBonusOfType(BonusType::RANGED_RETALIATION)
		&& !destinationStack->hasBonusOfType(BonusType::SHOOTER)
		&& !stack->hasBonusOfType(BonusType::BLOCKS_RANGED_RETALIATION)
		&& destinationStack->ableToRetaliate()
		&& stack->alive())
	{
		makeAttack(battle, destinationStack, stack, {.targetHex = stack->getPosition(), .first = true, .counter = true});
	}
	int totalRangedAttacks = stack->getTotalAttacks(true);

	for(int i = firstStrike ? 0:1; i < totalRangedAttacks; ++i)
	{
		if(stack->alive()
			&& (emptyTileAreaAttack || destinationStack->alive())
			&& stack->shots.canUse())
		{
			// when the defender strikes first the opening shot above is skipped and this loop makes
			// it instead, so the shot that abilities fire on is the first one this loop makes
			makeAttack(battle, stack, destinationStack, {.targetHex = destination, .attackIndex = i, .first = i == 0, .ranged = true});
		}
	}

	removeBonuses(battle, stack, attackerBonusesToRemove);
	removeBonuses(battle, destinationStack, defenderBonusesToRemove);
}

void BattleActionProcessor::complain(const spells::Problem & problem, const std::string & fallback)
{
	std::vector<std::string> texts;
	problem.getAll(texts);
	if(texts.empty())
		gameHandler->complain(fallback);
	for(const auto & text : texts)
		gameHandler->complain(text);
}

class BattleActionProcessor::ActionEnvironment final : public IBattleActionEnvironment
{
	BattleActionProcessor & processor;
	const CBattleInfoCallback & battle;

public:
	ActionEnvironment(BattleActionProcessor & processor, const CBattleInfoCallback & battle)
		: processor(processor)
		, battle(battle)
	{
	}

	void updateUnitBonuses(const battle::Unit & unit, const std::vector<Bonus> & bonuses) override
	{
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		sse.toUpdate.emplace_back(unit.unitId(), bonuses);
		processor.gameHandler->sendAndApply(sse);
	}

	void addBattleLogLine(const MetaString & line) override
	{
		BattleLogMessage message;
		message.battleID = battle.getBattle()->getBattleID();
		message.lines.push_back(line);
		processor.gameHandler->sendAndApply(message);
	}

	void fireBattleEvent(BattleEventType event, const battle::Unit * unit, const battle::Unit * other, const CSpell * spell) override
	{
		BattleEventPayload payload;
		payload.spell = spell;
		processor.processBattleEventTriggers(battle, event, unit, other, payload);
	}

	void triggerObstaclesUnder(const battle::Unit & unit) override
	{
		battle.handleObstacleTriggersForUnit(*processor.gameHandler->spellEnv, unit);
	}

	UnitMoveResult moveUnit(const battle::Unit & unit, const BattleHex & destination) override
	{
		// the action was validated, so moveStack refuses the move only if a BEFORE_MOVE handler changed the battle;
		// it complains then, and the action still counts as made
		const BattleHex lotsFrom = unit.getPosition();
		// LotS: LOTS_TRAMPLE needs the path of the charge
		processor.lotsTramplePath.clear();
		if(processor.lotsActionType != BattleActionID::MOVE && unit.hasBonusOfType(BonusType::LOTS_TRAMPLE) && destination != lotsFrom)
			if(const CStack * charger = battle.battleGetStackByID(unit.unitId()))
				processor.lotsTramplePath = battle.getPath(lotsFrom, destination, charger).first;
		const auto result = processor.moveStack(battle, unit.unitId(), destination);
		// LotS: after moving - shots of the soldiers' allies (barrage), emerging from under the ground
		if(const CStack * moved = battle.battleGetStackByID(unit.unitId()); moved && moved->getPosition() != lotsFrom)
		{
			if(processor.lotsActionType != BattleActionID::MOVE)
				processor.lotsBarrage(battle, moved);
			if(moved->alive())
				processor.lotsBurrowEmerge(battle, moved);
		}
		return {result.distance, !result.obstacleHit && !result.invalidRequest};
	}

	void meleeAttack(const battle::Unit & attacker, const battle::Unit & defender, const BattleHex & targetHex, int distance, bool retaliation) override
	{
		const CStack * attackerStack = battle.battleGetStackByID(attacker.unitId());
		const CStack * defenderStack = battle.battleGetStackByID(defender.unitId());
		// the rules of the action type, which a mod may change, are what should refuse such an attack
		if(!attackerStack || !defenderStack || !attackerStack->alive() || !defenderStack->alive())
		{
			logMod->error("Melee attack of %s at %s, one of which is not a living unit, is not made", attacker.getDescription(), defender.getDescription());
			return;
		}
		processor.lotsMeleeAction(battle, attackerStack, defenderStack, targetHex, distance, retaliation);
	}

	void rangedAttack(const battle::Unit & attacker, const BattleHex & destination) override
	{
		processor.lotsRangedAction(battle, battle.battleGetStackByID(attacker.unitId()), destination);
	}

	void castSpell(const battle::Unit & caster, const CSpell * spell, spells::Mode mode, int level, const battle::Target & target) override
	{
		// LotS: per-battle cast limits, walking up to the target (whip), shots used by a volley
		if(mode == spells::Mode::CREATURE_ACTIVE)
		{
			const CStack * stack = battle.battleGetStackByID(caster.unitId());
			if(stack && !processor.lotsBeforeUnitSpell(battle, stack, spell->getId(), target))
				return;
		}
		spells::BattleCast parameters(&battle, &caster, mode, spell);
		parameters.setSpellLevel(level);
		parameters.cast(processor.gameHandler->spellcastEnvironment(), target);
		if(mode == spells::Mode::CREATURE_ACTIVE)
			processor.lotsSpellResonance(battle); // LotS
	}

	void castHeroSpell(BattleSide side, const CSpell * spell, const battle::Target & target) override
	{
		const CGHeroInstance * hero = battle.battleGetFightingHero(side);
		// LotS: class Extra Cast - a cast beyond the per-round limit uses one of the extra casts of this battle
		if(hero && hero->hasBonusOfType(BonusType::LOTS_EXTRA_CAST_PER_BATTLE)
			&& battle.battleCastSpells(side) >= hero->valOfBonuses(BonusType::HERO_SPELL_CASTS_PER_COMBAT_TURN)
				+ hero->valOfBonuses(BonusType::LOTS_EXTRA_POTION) + hero->valOfBonuses(BonusType::LOTS_EXTRA_OFFENSIVE_CAST))
		{
			GiveBonus used(GiveBonus::ETarget::OBJECT);
			used.id = hero->id;
			used.bonus = Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_EXTRA_CAST_USED, BonusSource::OTHER, 1, BonusSourceID());
			processor.gameHandler->sendAndApply(used);
		}
		spells::BattleCast parameters(&battle, hero, spells::Mode::HERO, spell);
		parameters.cast(processor.gameHandler->spellcastEnvironment(), target);
		processor.gameHandler->useChargeBasedSpell(hero->id, spell->getId());
		processor.lotsAfterHeroSpell(battle, processor.lotsCurrentAction, spell, hero); // LotS
	}

	vstd::RNG & getRandom() override
	{
		return processor.gameHandler->getRandomGenerator();
	}

	void endBattle(EBattleResult result, BattleSide winner) override
	{
		processor.owner->setBattleResult(battle, result, winner);
	}

	void giveResource(PlayerColor player, GameResID resource, int amount) override
	{
		processor.gameHandler->giveResource(player, resource, amount);
	}

	void endTacticsPhase() override
	{
		BattleTacticsEnded pack;
		pack.battleID = battle.getBattle()->getBattleID();
		processor.gameHandler->sendAndApply(pack);
	}
};

bool BattleActionProcessor::makeBattleActionImpl(const CBattleInfoCallback & battle, const BattleAction & requested)
{
	logGlobal->trace("Making action: %s", requested.toString());
	const CStack * stack = battle.battleGetStackByID(requested.stackNumber);

	const auto * requestedType = BattleActionType::find(requested);
	if(!requestedType)
	{
		gameHandler->complain("Unrecognized action type received!!");
		return false;
	}

	spells::detail::ProblemImpl problem;
	const bool valid = requestedType->validate(gameHandler->gameInfo(), battle, requested, problem);
	if(!valid)
	{
		complain(problem, "Battle action refused without a reason: " + requested.toString());

		if(!requested.isUnitAction() || !stack)
			return false;
	}

	// an invalid unit action skips the turn of the unit, so that an AI that repeats the action can't stall the battle
	const BattleAction ba = valid ? requested : BattleAction::makeSkipTurn(stack);

	// Events outside an action, such as round start or battle setup, add no action participants.
	actionParticipants.clear();
	if(stack && ba.isUnitAction())
		actionParticipants.push_back(stack->unitId());
	actionInProgress = true;
	auto finishAction = vstd::makeScopeGuard([this]() { actionInProgress = false; });

	// for these events client does not expects StartAction/EndAction wrapper
	if (!ba.isBattleEndAction())
	{
		StartAction startAction = BattleActionType::makeStartAction(battle, ba);
		gameHandler->sendAndApply(startAction);
	}

	// LotS: the action being made
	lotsActionType = ba.actionType;
	lotsActionStart = stack ? stack->getPosition() : BattleHex::INVALID;
	lotsCurrentAction = ba;
	lotsExtraAttacks = 0;
	// LotS: LOTS_SHOOT_ON_MOVE / LOTS_CHASTEN - only one designated target / marked enemy: designating again moves it
	if(stack && ba.actionType == BattleActionID::UNIT_SPELL && stack->hasBonusOfType(BonusType::LOTS_SHOOT_ON_MOVE, BonusSubtypeID(ba.spell)))
	{
		for(const auto * unit : battle.battleGetAllStacks(false))
			if(unit->hasBonusOfType(BonusType::LOTS_DESIGNATED) && unit->unitSide() != stack->unitSide())
				lotsRemoveBonuses(battle, unit, Selector::type()(BonusType::LOTS_DESIGNATED));
	}
	if(stack && ba.actionType == BattleActionID::UNIT_SPELL && stack->hasBonusOfType(BonusType::LOTS_CHASTEN, BonusSubtypeID(ba.spell)))
	{
		for(const auto * unit : battle.battleGetAllStacks(false))
			if(unit->hasBonusOfType(BonusType::LOTS_CHASTENED))
				lotsRemoveBonuses(battle, unit, Selector::type()(BonusType::LOTS_CHASTENED));
	}

	ActionEnvironment env(*this, battle);
	BattleActionType::find(ba)->apply(env, battle, ba);

	if(stack && !ba.isBattleEndAction())
		lotsAfterAction(battle, ba, stack, lotsActionStart); // LotS

	if(ba.isBattleEndAction())
		return valid;

	// Resolve deaths first so ACTION_FINISHED observes final alive states.
	flushPendingEvents(battle);

	// Obstacle triggers may kill a moving unit before ACTION_FINISHED.
	processActionFinishedTriggers(battle, stack);

	// EndAction closes the client animation batch, so send it after all action effects.
	EndAction endAction;
	endAction.battleID = battle.getBattle()->getBattleID();
	gameHandler->sendAndApply(endAction);

	return valid;
}

// LotS: after a unit moved - its hunters (LOTS_PREY_TRACKING) gain damage per hex, an anchored turtle (LOTS_ANCHOR)
// loses its anchor for the round

void BattleActionProcessor::lotsAfterMove(const CBattleInfoCallback & battle, int unitId, BattleHex start)
{
	const CStack * unit = battle.battleGetStackByID(unitId, false);
	if(!unit || !unit->alive() || unit->getPosition() == start)
		return;
	const int hexes = BattleHex::getDistance(start, unit->getPosition());
	const auto battleID = battle.getBattle()->getBattleID();
	for(const auto & mark : *unit->getBonusesOfType(BonusType::LOTS_PREY_MARK))
	{
		const CStack * hunter = battle.battleGetStackByID(mark->val - 1, false);
		if(!hunter || !hunter->alive() || !hunter->hasBonusOfType(BonusType::LOTS_PREY_TRACKING))
			continue;
		auto tracking = hunter->getBonus(Selector::type()(BonusType::LOTS_PREY_TRACKING));
		int cap = 45;
		if(tracking && tracking->parameters)
		{
			try { cap = tracking->parameters->toNumber(); } catch(...) {}
		}
		const int now = hunter->valOfBonuses(BonusType::LOTS_PREY_STACKS);
		const int add = std::min(cap - now, hexes * hunter->valOfBonuses(BonusType::LOTS_PREY_TRACKING));
		if(add <= 0)
			continue;
		SetStackEffect sse;
		sse.battleID = battleID;
		Bonus gain(BonusDuration::ONE_BATTLE, BonusType::LOTS_PREY_STACKS, BonusSource::OTHER, add, BonusSourceID());
		gain.stacking = "lotsPreyGain" + std::to_string(now + add);
		sse.toAdd.emplace_back(hunter->unitId(), std::vector<Bonus>{gain});
		gameHandler->sendAndApply(sse);
	}
	// LOTS_TETHER: every hex moved away from the hunter costs val damage per hunter; the tether breaks with the move
	if(unit->hasBonusOfType(BonusType::LOTS_TETHER_MARK))
	{
		std::vector<Bonus> marks;
		std::vector<std::pair<const CStack *, int64_t>> pain;
		for(const auto & mark : *unit->getBonusesOfType(BonusType::LOTS_TETHER_MARK))
		{
			marks.push_back(*mark);
			const CStack * hunter = battle.battleGetStackByID(mark->val - 1, false);
			if(!hunter || !hunter->alive())
				continue;
			const int away = static_cast<int>(BattleHex::getDistance(unit->getPosition(), hunter->getPosition()))
				- static_cast<int>(BattleHex::getDistance(start, hunter->getPosition()));
			if(away > 0)
				lotsInjure(battle, hunter, {{unit, static_cast<int64_t>(away) * hunter->valOfBonuses(BonusType::LOTS_TETHER) * hunter->getCount()}});
		}
		const CStack * still = battle.battleGetStackByID(unitId, false);
		if(still && still->alive())
		{
			SetStackEffect sse;
			sse.battleID = battleID;
			sse.toRemove.emplace_back(still->unitId(), marks);
			gameHandler->sendAndApply(sse);
		}
		unit = battle.battleGetStackByID(unitId, false);
		if(!unit || !unit->alive())
			return;
	}
	if(unit->hasBonusOfType(BonusType::LOTS_ANCHOR) && !unit->hasBonusOfType(BonusType::LOTS_ANCHOR_MOVED))
	{
		SetStackEffect sse;
		sse.battleID = battleID;
		Bonus moved(BonusDuration::N_TURNS, BonusType::LOTS_ANCHOR_MOVED, BonusSource::OTHER, 1, BonusSourceID());
		moved.turnsRemain = 1;
		sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{moved});
		gameHandler->sendAndApply(sse);
	}
}

BattleActionProcessor::MovementResult BattleActionProcessor::moveStack(const CBattleInfoCallback & battle, int stack, BattleHex dest)
{
	const CStack *currentUnit = battle.battleGetStackByID(stack);

	assert(currentUnit);
	assert(dest < GameConstants::BFIELD_SIZE);

	if (battle.battleGetTacticDist())
	{
		assert(battle.isInTacticRange(dest));
	}

	auto start = currentUnit->getPosition();
	if (start == dest)
		return { 0, false, false };

	// Dispatch here to cover every move call. Handlers run before path calculation and may change
	// movement range.
	processBattleEventTriggers(battle, BattleEventType::BEFORE_MOVE, currentUnit, nullptr);

	// A handler may kill, replace or displace the unit, so reload all movement state.
	currentUnit = battle.battleGetStackByID(stack);

	// A removed unit has no matching AFTER_MOVE event.
	if(!currentUnit)
		return { 0, false, false };

	// Every exit after BEFORE_MOVE dispatches the matching AFTER_MOVE.
	auto moveEnded = [&](const MovementResult & result)
	{
		processBattleEventTriggers(battle, BattleEventType::AFTER_MOVE, currentUnit, nullptr);
		lotsAfterMove(battle, stack, start);
		return result;
	};

	if(!currentUnit->alive() || currentUnit->getPosition() != start)
		return moveEnded({ 0, false, false });

	const CStack *stackAtEnd = battle.battleGetStackByPos(dest);

	//initing necessary tables
	auto accessibility = battle.getAccessibility(currentUnit);
	BattleHexArray passed;
	BattleHexArray lotsTrail; // LotS: hexes the unit walked through (LOTS_FIELD_TRAIL)
	//Ignore obstacles on starting position
	passed.insert(currentUnit->getPosition());
	if(currentUnit->doubleWide())
		passed.insert(currentUnit->occupiedHex());

	//shifting destination (if we have double wide stack and we can occupy dest but not be exactly there)
	if(!stackAtEnd && currentUnit->doubleWide() && !accessibility.accessible(dest, currentUnit))
	{
		BattleHex shifted = dest.cloneInDirection(currentUnit->headDirection(), false);

		if(accessibility.accessible(shifted, currentUnit))
			dest = shifted;
	}

	if((stackAtEnd && stackAtEnd!=currentUnit && stackAtEnd->alive()) || !accessibility.accessible(dest, currentUnit))
	{
		gameHandler->complain(boost::str(boost::format("Given destination is not accessible! %s can not move from %d to %d%s")
			% currentUnit->getDescription() % start.toInt() % dest.toInt() % (stackAtEnd ? ", occupied by " + stackAtEnd->getDescription() : "")));
		return moveEnded({ 0, false, true });
	}

	bool canUseGate = false;
	auto dbState = battle.battleGetGateState();
	if(battle.battleGetFortifications().wallsHealth > 0 && currentUnit->controllingSide() == BattleSide::DEFENDER &&
		dbState != EGateState::DESTROYED &&
		dbState != EGateState::BLOCKED)
	{
		canUseGate = true;
	}

	auto [unitPath, pathDistance] = battle.getPath(start, dest, currentUnit);
	bool movementSuccess = true;

	int unitMovementRange = currentUnit->getMovementRange(0);

	if (battle.battleGetTacticDist() > 0 && unitMovementRange > 0)
		unitMovementRange = GameConstants::BFIELD_SIZE;

	logGlobal->trace("%s moves from %d to %d, distance %d, movement range %d, path from destination: %s",
		currentUnit->getDescription(), start.toInt(), dest.toInt(), pathDistance, unitMovementRange, unitPath.toString());

	if (pathDistance > unitMovementRange)
	{
		gameHandler->complain(boost::str(boost::format("Given destination is not reachable! %s can not move from %d to %d: distance %d, movement range %d, path from destination: %s")
			% currentUnit->getDescription() % start.toInt() % dest.toInt() % pathDistance % unitMovementRange % unitPath.toString()));
		return moveEnded({ 0, false, true });
	}

	bool hasWideMoat = vstd::contains_if(battle.battleGetAllObstaclesOnPos(BattleHex(BattleHex::GATE_BRIDGE), false), [](const std::shared_ptr<const CObstacleInstance> & obst)
	{
		return obst->obstacleType == CObstacleInstance::MOAT;
	});

	auto isGateDrawbridgeHex = [&](const BattleHex & hex) -> bool
	{
		if (hasWideMoat && hex == BattleHex::GATE_BRIDGE)
			return true;
		if (hex == BattleHex::GATE_OUTER)
			return true;
		if (hex == BattleHex::GATE_INNER)
			return true;

		return false;
	};

	auto occupyGateDrawbridgeHex = [&](const BattleHex & hex) -> bool
	{
		if (isGateDrawbridgeHex(hex))
			return true;

		if (currentUnit->doubleWide())
		{
			BattleHex otherHex = currentUnit->occupiedHex(hex);
			if (otherHex.isValid() && isGateDrawbridgeHex(otherHex))
				return true;
		}

		return false;
	};

	if (currentUnit->hasBonusOfType(BonusType::FLYING) && !currentUnit->hasBonusOfType(BonusType::LOTS_GROUNDED)) // LotS: grounded units walk
	{
		if (pathDistance <= unitMovementRange && !unitPath.empty())
		{
			if (canUseGate && dbState != EGateState::OPENED &&
				occupyGateDrawbridgeHex(dest))
			{
				BattleUpdateGateState db;
				db.battleID = battle.getBattle()->getBattleID();
				db.state = EGateState::OPENED;
				gameHandler->sendAndApply(db);
			}

			//inform clients about move
			BattleStackMoved sm;
			sm.battleID = battle.getBattle()->getBattleID();
			sm.stack = currentUnit->unitId();
			BattleHexArray tiles;
			tiles.insert(unitPath[0]);
			sm.tilesToMove = tiles;
			sm.distance = pathDistance;
			sm.teleporting = false;
			gameHandler->sendAndApply(sm);
		}
	}
	else //for non-flying creatures
	{
		BattleHexArray tiles;
		const int tilesToMove = std::max<int>(unitPath.size() - unitMovementRange, 0);
		int movementsLeft = static_cast<int>(unitPath.size())-1;
		unitPath.insert(start);

		// check if gate need to be open or closed at some point
		BattleHex openGateAtHex;
		BattleHex gateMayCloseAtHex;
		if (canUseGate)
		{
			for (int i = static_cast<int>(unitPath.size())-1; i >= 0; i--)
			{
				auto needOpenGates = [hasWideMoat, i, unitPath = unitPath](const BattleHex & hex) -> bool
				{
					if (hasWideMoat && hex == BattleHex::GATE_BRIDGE)
						return true;
					if (hex == BattleHex::GATE_BRIDGE && i-1 >= 0 && unitPath[i-1] == BattleHex::GATE_OUTER)
						return true;
					if (hex == BattleHex::GATE_OUTER || hex == BattleHex::GATE_INNER)
						return true;

					return false;
				};

				auto hex = unitPath[i];
				if (!openGateAtHex.isValid() && dbState != EGateState::OPENED)
				{
					if (needOpenGates(hex) || needOpenGates(currentUnit->occupiedHex(hex)))
						openGateAtHex = unitPath[i+1];

					//gate may be opened and then closed during stack movement, but not other way around
					if (openGateAtHex.isValid())
						dbState = EGateState::OPENED;
				}

				if (!gateMayCloseAtHex.isValid() && dbState != EGateState::CLOSED)
				{
					if (hex == BattleHex::GATE_INNER && i-1 >= 0 && unitPath[i-1] != BattleHex::GATE_OUTER)
					{
						gateMayCloseAtHex = unitPath[i-1];
					}
					if (hasWideMoat)
					{
						if (hex == BattleHex::GATE_BRIDGE && i-1 >= 0 && unitPath[i-1] != BattleHex::GATE_OUTER)
						{
							gateMayCloseAtHex = unitPath[i-1];
						}
						else if (hex == BattleHex::GATE_OUTER && i-1 >= 0 &&
							unitPath[i-1] != BattleHex::GATE_INNER &&
							unitPath[i-1] != BattleHex::GATE_BRIDGE)
						{
							gateMayCloseAtHex = unitPath[i-1];
						}
					}
					else if (hex == BattleHex::GATE_OUTER && i-1 >= 0 && unitPath[i-1] != BattleHex::GATE_INNER)
					{
						gateMayCloseAtHex = unitPath[i-1];
					}
				}
			}
		}

		while(movementSuccess)
		{
			if (movementsLeft<tilesToMove)
				throw std::runtime_error("Movement terminated abnormally");

			bool gateStateChanging = false;
			//special handling for opening gate on from starting hex
			if (openGateAtHex.isValid() && openGateAtHex == start)
				gateStateChanging = true;
			else
			{
				for (bool obstacleHit = false; (!obstacleHit) && (!gateStateChanging) && (movementsLeft >= tilesToMove); --movementsLeft)
				{
					BattleHex hex = unitPath[movementsLeft];
					tiles.insert(hex);

					if ((openGateAtHex.isValid() && openGateAtHex == hex) ||
						(gateMayCloseAtHex.isValid() && gateMayCloseAtHex == hex))
					{
						gateStateChanging = true;
					}

					//if we walked onto something, finalize this portion of stack movement check into obstacle
					if(!battle.battleGetAllObstaclesOnPos(hex, false).empty())
						obstacleHit = true;

					if (currentUnit->doubleWide())
					{
						BattleHex otherHex = currentUnit->occupiedHex(hex);
						//two hex creature hit obstacle by backside
						auto obstacle2 = battle.battleGetAllObstaclesOnPos(otherHex, false);
						if(otherHex.isValid() && !obstacle2.empty())
							obstacleHit = true;
					}
					if(!obstacleHit)
						passed.insert(hex);
				}
			}

			if (!tiles.empty())
			{
				//commit movement
				BattleStackMoved sm;
				sm.battleID = battle.getBattle()->getBattleID();
				sm.stack = currentUnit->unitId();
				sm.distance = pathDistance;
				sm.teleporting = false;
				sm.tilesToMove = tiles;
				gameHandler->sendAndApply(sm);
				tiles.clear();
			}

			//we don't handle obstacle at the destination tile -> it's handled separately in the if at the end
			if (currentUnit->getPosition() != dest)
			{
				if(movementSuccess && start != currentUnit->getPosition())
				{
					movementSuccess &= battle.handleObstacleTriggersForUnit(*gameHandler->spellEnv, *currentUnit, passed);
					passed.insert(currentUnit->getPosition());
					if(currentUnit->doubleWide())
						passed.insert(currentUnit->occupiedHex());
					lotsTrail.insert(currentUnit->getPosition());
					if(currentUnit->doubleWide())
						lotsTrail.insert(currentUnit->occupiedHex());
				}
				if (gateStateChanging)
				{
					if (currentUnit->getPosition() == openGateAtHex)
					{
						openGateAtHex = BattleHex();
						//only open gate if stack is still alive
						if (currentUnit->alive())
						{
							BattleUpdateGateState db;
							db.battleID = battle.getBattle()->getBattleID();
							db.state = EGateState::OPENED;
							gameHandler->sendAndApply(db);
						}
					}
					else if (currentUnit->getPosition() == gateMayCloseAtHex)
					{
						gateMayCloseAtHex = BattleHex();
						owner->updateGateState(battle);
					}
				}
			}
			else
			{
				//movement finished normally: we reached destination
				break;
			}
		}
	}
	//handle last hex separately for deviation
	if (gameHandler->gameInfo().getSettings().getBoolean(EGameSettings::COMBAT_ONE_HEX_TRIGGERS_OBSTACLES))
	{
		if (dest == battle::Unit::occupiedHex(start, currentUnit->doubleWide(), currentUnit->unitSide())
			|| start == battle::Unit::occupiedHex(dest, currentUnit->doubleWide(), currentUnit->unitSide()))
			passed.clear(); //Just empty passed, obstacles will handled automatically
	}
	if(dest == start) 	//If dest is equal to start, then we should handle obstacles for it anyway
		passed.clear();	//Just empty passed, obstacles will handled automatically
	//handling obstacle on the final field (separate, because it affects both flying and walking stacks)
	movementSuccess &= battle.handleObstacleTriggersForUnit(*gameHandler->spellEnv, *currentUnit, passed);

	// LotS: LOTS_FIELD_TRAIL (Lava Dragon) - after moving, the unit casts its spell on the free hexes it left behind
	if(currentUnit->alive() && currentUnit->hasBonusOfType(BonusType::LOTS_FIELD_TRAIL) && currentUnit->getPosition() != start
		&& !battle.battleTacticDist())
	{
		const auto trailBonus = currentUnit->getBonus(Selector::type()(BonusType::LOTS_FIELD_TRAIL));
		const SpellID trailSpell = trailBonus->subtype.as<SpellID>();
		if(trailSpell.hasValue() && trailSpell.toSpell())
		{
			lotsTrail.insert(start);
			if(currentUnit->doubleWide())
				lotsTrail.insert(battle::Unit::occupiedHex(start, true, currentUnit->unitSide()));
			for(const auto & hex : lotsTrail)
			{
				if(!hex.isAvailable() || battle.battleGetUnitByPos(hex, true) || !battle.battleGetAllObstaclesOnPos(hex, false).empty())
					continue;
				spells::AbilityCaster caster(currentUnit, std::max(1, trailBonus->val));
				spells::Target spellTarget;
				spellTarget.emplace_back(hex);
				spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, trailSpell.toSpell());
				parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
			}
		}
	}

	// LotS: LOTS_SEA_CURRENT (Atlantis Hippocampi) - the unit leaves a sea current on the hexes it went through
	if(currentUnit->alive() && currentUnit->hasBonusOfType(BonusType::LOTS_SEA_CURRENT) && currentUnit->getPosition() != start
		&& !battle.battleTacticDist())
	{
		const CSpell * current = nullptr;
		for(size_t i = 0; i < LIBRARY->spellh->size(); i++)
		{
			const CSpell * spell = SpellID(static_cast<int>(i)).toSpell();
			if(spell && boost::ends_with(spell->getJsonKey(), ":lotsSeaCurrent"))
				current = spell;
		}
		if(current)
		{
			BattleHexArray trail = unitPath;
			trail.insert(start);
			if(currentUnit->doubleWide())
				trail.insert(battle::Unit::occupiedHex(start, true, currentUnit->unitSide()));
			const int power = currentUnit->valOfBonuses(BonusType::LOTS_SEA_CURRENT);
			for(const auto & hex : trail)
			{
				if(!hex.isAvailable() || currentUnit->coversPos(hex))
					continue;
				bool already = false;
				for(const auto & obstacle : battle.battleGetAllObstaclesOnPos(hex, false))
				{
					const auto * spellObstacle = dynamic_cast<const SpellCreatedObstacle *>(obstacle.get());
					already = already || (spellObstacle && spellObstacle->ID == current->getId().getNum()
						&& spellObstacle->casterSide == currentUnit->unitSide());
				}
				if(!already)
					lotsPlaceSpellObstacle(battle, currentUnit, current, hex, power);
			}
		}
	}

	return moveEnded({ static_cast<int16_t>(pathDistance), !movementSuccess, false });
}

void BattleActionProcessor::rollAttackFlags(const CBattleInfoCallback & battle, const CStack * attacker, BattleAttack & bat) const
{
	const int attackerLuck = attacker->luckVal();
	ObjectInstanceID ownerArmy = battle.getBattle()->getSideArmy(attacker->unitSide())->id;

	if(attackerLuck > 0 && gameHandler->randomizer->rollGoodLuck(ownerArmy, attackerLuck))
		bat.flags |= BattleAttack::LUCKY;

	if(attackerLuck < 0 && gameHandler->randomizer->rollBadLuck(ownerArmy, -attackerLuck))
		bat.flags |= BattleAttack::UNLUCKY;

	if (gameHandler->randomizer->rollCombatAbility(ownerArmy, attacker->valOfBonuses(BonusType::DOUBLE_DAMAGE_CHANCE)))
		bat.flags |= BattleAttack::DEATH_BLOW;

	// LotS: class Critical Strike - a separate roll, +20% damage
	if (gameHandler->randomizer->rollCombatAbility(ownerArmy, attacker->valOfBonuses(BonusType::LOTS_CRITICAL_STRIKE)))
		bat.flags |= BattleAttack::LOTS_CRITICAL;

	const auto * ownerHero = battle.battleGetFightingHero(attacker->unitSide());
	if(ownerHero)
	{
		int chance = ownerHero->valOfBonuses(BonusType::BONUS_DAMAGE_CHANCE, BonusSubtypeID(attacker->creatureId()));
		if (gameHandler->randomizer->rollCombatAbility(ownerArmy, chance))
			bat.flags |= BattleAttack::BALLISTA_DOUBLE_DMG;
	}
}

void BattleActionProcessor::describeUpcomingAttack(BattleEventPayload & payload, const CStack * defender, const battle::Units & secondaryTargets) const
{
	if(defender && defender->alive())
		payload.targets.push_back(unitAboutToBeAttacked(defender));

	for(const auto * unit : secondaryTargets)
		payload.targets.push_back(unitAboutToBeAttacked(unit));
}

battle::Units BattleActionProcessor::collectSecondaryTargets(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, const AttackDescriptor & attack, BattleAttack & bat) const
{
	battle::Units result;

	const auto & addOnce = [&result, defender](const battle::Unit * unit)
	{
		if(unit != defender && unit->alive() && !vstd::contains(result, unit)) //do not hit same unit twice
			result.push_back(unit);
	};

	//multiple-hex normal attack
	const auto & [attackedCreatures, useCustomAnimation] = battle.getAttackedCreatures(attacker, attack.targetHex, attack.ranged);

	for(const auto * unit : attackedCreatures)
		addOnce(unit);

	if (useCustomAnimation)
		bat.flags |= BattleAttack::CUSTOM_ANIMATION;

	std::shared_ptr<const Bonus> bonus = attacker->getBonus(Selector::type()(BonusType::SPELL_LIKE_ATTACK));

	if(!bonus || !attack.ranged || !bonus->subtype.hasValue()) //TODO: make it work in melee?
		return result;

	//this is need for displaying hit animation
	bat.flags |= BattleAttack::SPELL_LIKE;
	bat.spellID = bonus->subtype.as<SpellID>();

	//TODO: should spell override creature`s projectile?

	const auto * spell = bat.spellID.toSpell();

	battle::Target target;
	target.emplace_back(defender, attack.targetHex);

	spells::BattleCast event(&battle, attacker, spells::Mode::SPELL_LIKE_ATTACK, spell);
	event.setSpellLevel(bonus->val);

	//TODO: get exact attacked hex for defender

	for(const CStack * stack : spell->battleMechanics(&event)->getAffectedStacks(target))
		addOnce(stack);

	return result;
}

void BattleActionProcessor::markSpellLikeAttack(const CStack * attacker, BattleAttack & bat) const
{
	if(!bat.spellLike())
		return;

	//now add effect info for all attacked stacks
	for (BattleStackAttacked & bsa : bat.bsa)
	{
		if (bsa.attackerID == attacker->unitId()) //this is our attack and not f.e. fire shield
		{
			//this is need for displaying affect animation
			bsa.flags |= BattleStackAttacked::SPELL_EFFECT;
			bsa.spellID = bat.spellID;
		}
	}
}

void BattleActionProcessor::makeAttack(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, const AttackDescriptor & attack)
{
	// spell-casting abilities keep their own rule - once per attack action and never on a counter.
	// Battle event reactions are notified before every attack instead, further below
	if(defender && attack.first && !attack.counter)
		attackCasting(battle, attack.ranged, BonusType::SPELL_BEFORE_ATTACK, attacker, defender);

	// If the attacker or defender is not alive before the attack action, the action should be skipped.
	if((!attacker->alive()) || (defender && !defender->alive()))
		return;

	BattleAttack bat;
	BattleLogMessage blm;
	blm.battleID = battle.getBattle()->getBattleID();
	bat.battleID = battle.getBattle()->getBattleID();
	bat.attackerChanges.battleID = battle.getBattle()->getBattleID();
	bat.stackAttacking = attacker->unitId();
	bat.tile = attack.targetHex;

	if(attack.ranged)
		bat.flags |= BattleAttack::SHOT;
	if(attack.counter)
		bat.flags |= BattleAttack::COUNTER;

	// the same units feed the notification below and the damage further down
	const battle::Units secondaryTargets = collectSecondaryTargets(battle, attacker, defender, attack, bat);

	BattleEventPayload payload;
	payload.ranged = attack.ranged;
	payload.isCounter = attack.counter;
	payload.attackIndex = attack.attackIndex;

	BattleEventPayload upcoming = payload;
	describeUpcomingAttack(upcoming, defender, secondaryTargets);

	processAttackTriggers(battle, BattleEventType::BEFORE_ATTACK, BattleEventType::BEFORE_ATTACKED, attacker, defender, upcoming);

	// a reaction to the upcoming attack may have killed either side of it - a unit that died before
	// striking does not strike, and one that died before being hit is not hit again
	if((!attacker->alive()) || (defender && !defender->alive()))
		return;

	std::shared_ptr<battle::CUnitState> attackerState = attacker->acquireState();

	rollAttackFlags(battle, attacker, bat);

	// only primary target
	if(defender && defender->alive())
		applyBattleEffects(battle, bat, attackerState, payload, defender, attack.distance, false);

	for(const auto * unit : secondaryTargets)
	{
		// a reaction to the upcoming attack may have killed it before the hit landed
		if(!unit->alive())
			continue;

		applyBattleEffects(battle, bat, attackerState, payload, unit, attack.distance, true);
		removeBonuses(battle, unit, *unit->getAllBonuses(Bonus::UntilTakingIndirectDamage));
	}

	// LotS: LOTS_CHAMPION_CHARGE - a 2-hex target attacked head-on is hit a second, weaker time
	if(defender && defender->alive() && !attack.ranged && attacker->hasBonusOfType(BonusType::LOTS_CHAMPION_CHARGE))
	{
		const auto & [lotsAttacked, lotsCustom] = battle.getAttackedCreatures(attacker, attack.targetHex, false);
		if(vstd::contains(lotsAttacked, defender))
			applyBattleEffects(battle, bat, attackerState, payload, defender, attack.distance, true);
	}

	markSpellLikeAttack(attacker, bat);

	attackerState->afterAttack(attack.ranged, attack.counter);

	{
		UnitChanges info(attackerState->unitId(), UnitChanges::EOperation::UPDATE);
		info.data = attackerState->save();
		bat.attackerChanges.changedStacks.push_back(info);
	}

	// collected before the hit lands: a stack that dies to it loses its spell effects, and a shield
	// that was up when the stack was struck answers the strike that killed it
	std::vector<PendingTrigger> reactions;
	collectEventTriggers(battle, reactions, BattleEventType::AFTER_ATTACK, attacker, defender);

	for(const AttackedTarget & target : payload.targets)
		collectEventTriggers(battle, reactions, BattleEventType::AFTER_ATTACKED, target.unit, attacker);

	noteDeaths(battle, bat.bsa);
	gameHandler->sendAndApply(bat);

	{
		const bool multipleTargets = bat.bsa.size() > 1;

		int64_t totalDamage = 0;
		int32_t totalKills = 0;

		for(const BattleStackAttacked & bsa : bat.bsa)
		{
			totalDamage += bsa.damageAmount;
			totalKills += bsa.killedAmount;
		}

		if(!multipleTargets && defender)
		{
			const std::string textID = Languages::getPluralFormTextID(Languages::getPreferredLanguage(), attackerState->getCount(), "vcmi.battleWindow.log.damageToTarget");
			MetaString damageToTarget = MetaString::createFromTextID(textID);
			damageToTarget.replaceName(attackerState->creatureId(), attackerState->getCount());
			damageToTarget.replaceNumber(totalDamage);
			damageToTarget.replaceName(defender->unitType()->getId(), defender->getCount());
			blm.lines.push_back(std::move(damageToTarget));
		}
		else
		{
			addGenericDamageLog(blm, attackerState, totalDamage);
		}

		if(defender)
			addGenericKilledLog(blm, defender, totalKills, multipleTargets);
	}

	// sent before the triggers below so that anything they log lands after the attack description
	gameHandler->sendAndApply(blm);

	// LotS: LOTS_MAGMA_BLOOD (Lava Dragon) - a wounded unit splashes enemies within 2 hexes for val damage per creature
	for(const BattleStackAttacked & bsa : bat.bsa)
	{
		const CStack * bleeding = battle.battleGetStackByID(bsa.stackAttacked, true);
		if(!bleeding || !bleeding->alive() || bsa.damageAmount <= 0 || !bleeding->hasBonusOfType(BonusType::LOTS_MAGMA_BLOOD))
			continue;
		const int64_t splash = static_cast<int64_t>(bleeding->valOfBonuses(BonusType::LOTS_MAGMA_BLOOD)) * bleeding->getCount();
		if(splash <= 0)
			continue;
		std::vector<std::pair<const CStack *, int64_t>> victims;
		for(const auto * unit : battle.battleGetAllStacks())
		{
			if(!unit->alive() || unit->unitSide() == bleeding->unitSide() || unit->isTurret())
				continue;
			int distance = 3;
			for(const auto & a : bleeding->getHexes())
				for(const auto & b : unit->getHexes())
					distance = std::min(distance, static_cast<int>(BattleHex::getDistance(a, b)));
			if(distance <= 2)
				victims.emplace_back(unit, splash);
		}
		if(!victims.empty())
		{
			lotsInjure(battle, bleeding, victims);
			lotsLog(battle, bleeding, "vcmi.lotsBattle.magmaBlood");
		}
	}

	if(defender)
		handleAfterAttackCasting(battle, attacker, defender, payload);

	// priority alone decides what runs first, which is how life drain heals before a fire shield can
	// burn the attacker down and how a death stare only lands after it. Not gated on anyone being
	// alive: a reflecting ability answers a lethal hit while dying, so each reaction decides for itself
	runEventTriggers(battle, reactions, payload);
}

void BattleActionProcessor::attackCasting(const CBattleInfoCallback & battle, bool ranged, BonusType attackMode, const battle::Unit * attacker, const CStack * defender)
{
	// LotS: LOTS_SILENCE_ZONE - no spells before / after attack in the enemy's Zone of Silence
	if(battle.lotsIsSilenced(attacker))
		return;

	ObjectInstanceID ownerArmy = battle.getBattle()->getSideArmy(attacker->unitSide())->id;

	if(attacker->hasBonusOfType(attackMode))
	{
		TConstBonusListPtr spells = attacker->getBonuses(Selector::type()(attackMode));
		std::set<SpellID> spellsToCast = getSpellsForAttackCasting(spells, defender);

		for(SpellID spellID : spellsToCast)
		{
			bool castMe = false;
			if(!defender->alive())
			{
				logGlobal->debug("attackCasting: all attacked creatures have been killed");
				return;
			}
			int32_t spellLevel = 0;
			TConstBonusListPtr spellsByType = attacker->getBonuses(Selector::typeSubtype(attackMode, BonusSubtypeID(spellID)));
			for(const auto & sf : *spellsByType)
			{
				int meleeRanged = -1;
				if (sf->parameters)
				{
					vstd::amax(spellLevel, sf->parameters->toVector()[0]);
					meleeRanged = sf->parameters->toVector()[1];
				}

				if (meleeRanged == -1 || meleeRanged == 0 || (meleeRanged == 1 && ranged) || (meleeRanged == 2 && !ranged))
					castMe = true;
			}
			int chance = attacker->valOfBonuses(Selector::typeSubtype(attackMode, BonusSubtypeID(spellID)));
			vstd::amin(chance, 100);

			const CSpell * spell = SpellID(spellID).toSpell();
			spells::AbilityCaster caster(attacker, spellLevel);

			spells::Target target;
			target.emplace_back(defender);

			spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);

			auto m = spell->battleMechanics(&parameters);

			if(!m->canBeCastAt(target))
				continue;

			//check if spell should be cast (probability handling)
			if (!gameHandler->randomizer->rollCombatAbility(ownerArmy, chance))
				continue;

			//casting
			if(castMe)
			{
				parameters.cast(gameHandler->spellcastEnvironment(), target);
			}
		}
	}
}

std::set<SpellID> BattleActionProcessor::getSpellsForAttackCasting(const TConstBonusListPtr & spells, const CStack *defender)
{
	std::set<SpellID> spellsToCast;
	constexpr int unlayeredItemsInternalLayer = -1;

	std::map<int, std::vector<std::shared_ptr<Bonus>>> spellsWithBackupLayers;

	for(int i = 0; i < spells->size(); i++)
	{
		std::shared_ptr<Bonus> bonus = spells->operator[](i);
		int layer = bonus->parameters ? bonus->parameters->toVector()[2] : -1;
		vstd::amax(layer, -1);
		spellsWithBackupLayers[layer].push_back(bonus);
	}

	auto addSpellsFromLayer = [&](int layer) -> void
	{
		assert(spellsWithBackupLayers.find(layer) != spellsWithBackupLayers.end());

		for(const auto & spell : spellsWithBackupLayers[layer])
		{
			if (spell->subtype.as<SpellID>() != SpellID())
				spellsToCast.insert(spell->subtype.as<SpellID>());
			else
				logGlobal->error("Invalid spell to cast during attack!");
		}
	};

	if(spellsWithBackupLayers.find(unlayeredItemsInternalLayer) != spellsWithBackupLayers.end())
	{
		addSpellsFromLayer(unlayeredItemsInternalLayer);
		spellsWithBackupLayers.erase(unlayeredItemsInternalLayer);
	}

	for(auto item : spellsWithBackupLayers)
	{
		bool areCurrentLayerSpellsApplied = std::all_of(item.second.begin(), item.second.end(),
			[&](const std::shared_ptr<Bonus> spell)
			{
				std::vector<SpellWithMasteryID> activeCasts = defender->activeSpells();
				std::vector<SpellID> activeSpells;
				for (const SpellWithMasteryID & cast : activeCasts)
					activeSpells.push_back(cast.getSpellID());
				return vstd::find(activeSpells, spell->subtype.as<SpellID>()) != activeSpells.end();
			});

		if(!areCurrentLayerSpellsApplied || item.first == spellsWithBackupLayers.rbegin()->first)
		{
			addSpellsFromLayer(item.first);
			break;
		}
	}

	return spellsToCast;
}

/// Legacy spell-casting abilities only - battle event reactions run from makeAttack instead, and
/// deliberately without these gates.
void BattleActionProcessor::handleAfterAttackCasting(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, const BattleEventPayload & payload)
{
	if(!attacker->alive()) // can be already dead, e.g. from retaliation
		return;

	if(defender->alive())
		attackCasting(battle, payload.ranged, BonusType::SPELL_AFTER_ATTACK, attacker, defender);
}

void BattleActionProcessor::applyBattleEffects(const CBattleInfoCallback & battle, BattleAttack & bat, std::shared_ptr<battle::CUnitState> attackerState, BattleEventPayload & payload, const battle::Unit * def, int distance, bool secondary) const
{
	BattleStackAttacked bsa;
	if(secondary)
		bsa.flags |= BattleStackAttacked::SECONDARY; //all other targets do not suffer from spells & spell-like abilities

	bsa.attackerID = attackerState->unitId();
	bsa.stackAttacked = def->unitId();
	const CStack * lotsDef = battle.battleGetStackByID(def->unitId(), false);

	BattleAttackInfo bai(attackerState.get(), def, distance, bat.shot());
	bai.deathBlow = bat.deathBlow();
	bai.doubleDamage = bat.ballistaDoubleDmg();
	bai.lotsCritical = bat.lotsCritical();
	// SoD: lucky strike only affects creature that was directly attacked; HotA: affects every target of a multi-target attack
	bai.luckyStrike  = bat.lucky() && (!secondary || gameHandler->gameInfo().getSettings().getBoolean(EGameSettings::COMBAT_LUCKY_STRIKE_AFFECTS_ALL_TARGETS));
	bai.unluckyStrike  = bat.unlucky();

	auto range = battle.calculateDmgRange(bai);
	{
		bsa.damageAmount = battle.getBattle()->getActualDamage(range.damage, attackerState->getCount(), gameHandler->getRandomGenerator());
		// LotS: LOTS_FATE_MARK (Great Oracle) - the damage of an enemy attack is rolled twice, the lower roll counts
		if(def->hasBonusOfType(BonusType::LOTS_FATE_MARK) && def->unitSide() != attackerState->unitSide())
			vstd::amin(bsa.damageAmount, battle.getBattle()->getActualDamage(range.damage, attackerState->getCount(), gameHandler->getRandomGenerator()));
		if(lotsDef)
			lotsModifyHit(battle, bat, attackerState, lotsDef, bsa, secondary); // LotS
		CStack::prepareAttacked(bsa, gameHandler->getRandomGenerator(), bai.defender->acquireState()); //calculate casualties
	}
	if(lotsDef)
		lotsAfterHit(battle, bat, attackerState, lotsDef, bsa, secondary); // LotS

	bat.bsa.push_back(bsa); //add this stack to the list of victims after drain life has been calculated

	AttackedTarget target;
	target.unit = def;
	target.damage = bsa.damageAmount;
	target.killed = bsa.killedAmount;
	// scripts that reflect a strike, such as fire shield, work from the hit that actually landed,
	// so the roll is scaled back up by what the defences took off it rather than rolled again
	target.damageBeforeDefense = range.damage.max > 0
		? bsa.damageAmount * range.damageBeforeDefense.max / range.damage.max
		: 0;
	target.healthBeforeAttack = def->getAvailableHealth();
	payload.targets.push_back(target);
}

void BattleActionProcessor::addGenericKilledLog(BattleLogMessage & blm, const CStack * defender, int32_t killed, bool multiple) const
{
	if(killed > 0)
	{
		MetaString line;

		if (killed > 1)
		{
			line.appendTextID("core.genrltxt.379"); // %d %s perished
			line.replaceNumber(killed);
		}
		else
			line.appendTextID("core.genrltxt.378"); // One %s perishes

		if (multiple)
		{
			if (killed > 1)
				line.replaceTextID("core.genrltxt.43"); // creatures
			else
				line.replaceTextID("core.genrltxt.42"); // creature
		}
		else
			line.replaceName(defender->unitType()->getId(), killed);

		blm.lines.push_back(line);
	}
}

void BattleActionProcessor::addGenericDamageLog(BattleLogMessage& blm, const std::shared_ptr<battle::CUnitState> &attackerState, int64_t damageDealt) const
{
	MetaString text = attackerState->formatGeneralMessage(376);
	text.replaceNumber(damageDealt);
	blm.lines.push_back(std::move(text));
}

bool BattleActionProcessor::makeAutomaticBattleAction(const CBattleInfoCallback & battle, const BattleAction & ba)
{
	return makeBattleActionImpl(battle, ba);
}

bool BattleActionProcessor::makePlayerBattleAction(const CBattleInfoCallback & battle, PlayerColor player, const BattleAction &ba)
{
	if (ba.side != BattleSide::ATTACKER && ba.side != BattleSide::DEFENDER && gameHandler->complain("Can not make action - invalid battle side!"))
		return false;

	// the server makes these for units that lose their turn; they pass validation because automatic actions are validated too
	if (ba.actionType == BattleActionID::SKIP_TURN || ba.actionType == BattleActionID::BAD_MORALE)
	{
		gameHandler->complain("Can not make actions that only the server makes!");
		return false;
	}

	if(battle.battleGetTacticDist() != 0)
	{
		if(!ba.isTacticsAction())
		{
			gameHandler->complain("Can not make actions while in tactics mode!");
			return false;
		}

		if(player != battle.sideToPlayer(ba.side))
		{
			gameHandler->complain("Can not make actions in battles you are not part of!");
			return false;
		}
	}
	else
	{
		const auto * active = battle.battleActiveUnit();
		if(!active)
		{
			gameHandler->complain("No active unit in battle!");
			return false;
		}

		if (ba.isUnitAction() && ba.stackNumber != active->unitId())
		{
			gameHandler->complain("Can not make actions - stack is not active!");
			return false;
		}

		auto unitOwner = battle.battleGetOwner(active);

		if(player != unitOwner)
		{
			gameHandler->complain("Can not make actions in battles you are not part of!");
			return false;
		}
	}

	return makeBattleActionImpl(battle, ba);
}

void BattleActionProcessor::runPredefinedReaction(const CBattleInfoCallback & battle, const Bonus & bonus, const battle::Unit * self, const battle::Unit * other)
{
	const auto parameters = bonus.parameters->toCustom<BonusParametersOnCombatEvent>();

	for (const auto & effect : parameters.effects)
	{
		const auto * bonusEffect = std::get_if<BonusParametersOnCombatEvent::CombatEffectBonus>(&effect);
		const auto * spellEffect = std::get_if<BonusParametersOnCombatEvent::CombatEffectSpell>(&effect);

		if (bonusEffect)
		{
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			std::vector<Bonus> bonuses{*bonusEffect->bonus};
			if (bonusEffect->targetEnemy && other)
				sse.toAdd.emplace_back(other->unitId(), bonuses);
			if (!bonusEffect->targetEnemy)
				sse.toAdd.emplace_back(self->unitId(), bonuses);
			gameHandler->sendAndApply(sse);
		}
		if (spellEffect)
		{
			const CSpell * spell = spellEffect->spell.toSpell();
			spells::AbilityCaster spellCaster(self, spellEffect->masteryLevel);

			spells::Target spellTarget;
			if (spellEffect->targetEnemy && other)
				spellTarget.emplace_back(other);
			if (!spellEffect->targetEnemy)
				spellTarget.emplace_back(self);

			spells::BattleCast castParameters(&battle, &spellCaster, spells::Mode::PASSIVE, spell);

			auto m = spell->battleMechanics(&castParameters);

			if(m->canBeCastAt(spellTarget))
				castParameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
		}
	}
}

void BattleActionProcessor::collectEventTriggers(const CBattleInfoCallback & battle, std::vector<PendingTrigger> & pending, BattleEventType event, const battle::Unit * self, const battle::Unit * other)
{
	// Record all event targets because a unit may implement only ACTION_FINISHED.
	if(event != BattleEventType::ACTION_FINISHED && !vstd::contains(actionParticipants, self->unitId()))
		actionParticipants.push_back(self->unitId());

	auto add = [&pending, event, self, other](const std::shared_ptr<const Bonus> & bonus, int priority, const IBattleEventScript * script)
	{
		PendingTrigger trigger;
		trigger.event = event;
		trigger.self = self->unitId();
		trigger.other = other ? other->unitId() : noUnit;
		trigger.priority = priority;
		trigger.bonus = bonus;
		trigger.script = script;
		pending.push_back(trigger);
	};

	// predefined reactions name the event they react to in their subtype, and declare no priority
	for(const auto matchingBonuses = self->getBonusesOfType(BonusType::ON_COMBAT_EVENT, BonusCustomSubtype(static_cast<int>(event))); const auto & bonus : *matchingBonuses)
	{
		// what to do is the entire content of such a bonus, and the schema requires it, so one
		// without it is content that already failed validation and reacts to nothing
		if (bonus->parameters)
			add(bonus, 0, nullptr);
	}

	// a script instead reacts to every event it implements, so which script to run - the subtype -
	// is not part of the selector here
	for(const auto matchingBonuses = self->getBonusesOfType(BonusType::BATTLE_EVENT_TRIGGER); const auto & bonus : *matchingBonuses)
	{
		ScriptID scriptID = bonus->subtype.as<ScriptID>();

		// content declaring a script that does not exist, or one of another kind - reported on load,
		// and there is nothing to run for it here
		if (!scriptID.hasValue())
		{
			logMod->warn("Unit '%s' carries a battle event trigger that names no script!", self->getDescription());
			continue;
		}

		const auto & script = LIBRARY->scriptTypes()->getById(scriptID);

		if (!script.battleEventScript)
		{
			logMod->warn("Unit '%s' carries a battle event trigger running script '%s', which is not a battle event script!", self->getDescription(), script.scriptId);
			continue;
		}

		if (script.battleEventScript->handlesEvent(battle, event))
			add(bonus, script.priority, script.battleEventScript.get());
	}
}

void BattleActionProcessor::runEventTriggers(const CBattleInfoCallback & battle, std::vector<PendingTrigger> & pending, const BattleEventPayload & payload)
{
	std::ranges::stable_sort(pending, {}, &PendingTrigger::priority);

	// Battle events are only fired from battle actions, and neither the script API nor the spell
	// casts below can start one - both only emit netpacks. Adding a binding that re-enters this
	// class (making a unit attack or move) would make this recursive and need a depth guard.
	for (const auto & trigger : pending)
	{
		// an earlier reaction may have removed either unit - transmutation replaces the stack it
		// hits - so both are looked up again rather than kept as pointers. A removed unit is left
		// behind as a ghost with no bonuses and no health, which is why every script that acts on
		// one has to check that it is still alive
		const battle::Unit * self = battle.battleGetUnitByID(trigger.self);
		if (!self)
			continue;

		const battle::Unit * other = trigger.other == noUnit ? nullptr : battle.battleGetUnitByID(trigger.other);

		if (!trigger.script)
		{
			runPredefinedReaction(battle, *trigger.bonus, self, other);
			continue;
		}

		JsonNode parameters;
		if (trigger.bonus->parameters)
			parameters = trigger.bonus->parameters->toCustom<JsonNode>();

		// value of this bonus alone - another bonus running the same script is a reaction of its own,
		// with its own value, rather than something to sum into this one
		parameters["val"].Integer() = trigger.bonus->val;

		trigger.script->run(gameHandler->spellcastEnvironment(), battle, trigger.event, self, other, parameters, payload);
	}
}

void BattleActionProcessor::processBattleEventTriggers(const CBattleInfoCallback & battle, BattleEventType event, const battle::Unit * target, const battle::Unit * secondary, const BattleEventPayload & payload)
{
	std::vector<PendingTrigger> pending;
	collectEventTriggers(battle, pending, event, target, secondary);
	runEventTriggers(battle, pending, payload);
}

void BattleActionProcessor::processActionFinishedTriggers(const CBattleInfoCallback & battle, const battle::Unit * actor)
{
	// Clear the member before collecting ACTION_FINISHED handlers to avoid extending this iteration.
	const std::vector<uint32_t> participants = std::exchange(actionParticipants, {});

	std::vector<PendingTrigger> pending;

	for(uint32_t participant : participants)
	{
		const battle::Unit * unit = battle.battleGetUnitByID(participant);

		// Removed units cannot receive ACTION_FINISHED.
		if(unit)
			collectEventTriggers(battle, pending, BattleEventType::ACTION_FINISHED, unit, actor);
	}

	runEventTriggers(battle, pending, BattleEventPayload());

	// Deaths caused by ACTION_FINISHED handlers still belong to this action.
	flushPendingEvents(battle);
}

void BattleActionProcessor::noteDeaths(const CBattleInfoCallback & battle, const std::vector<BattleStackAttacked> & casualties)
{
	for(const BattleStackAttacked & casualty : casualties)
	{
		// Ignore zero-casualty hits, including subsequent hits on a corpse.
		if(!casualty.killed() || casualty.killedAmount == 0)
			continue;

		const battle::Unit * unit = battle.battleGetUnitByID(casualty.stackAttacked);
		if(!unit)
			continue;

		PendingDeath death{
			battle.getBattle()->getBattleID(),
			casualty.stackAttacked,
			casualty.attackerID,
			casualty.killedAmount,
			casualty.damageAmount,
			{}
		};
		collectEventTriggers(battle, death.triggers, BattleEventType::UNIT_DEATH, unit, battle.battleGetUnitByID(death.killer));
		pendingDeaths.push_back(std::move(death));
	}
}

void BattleActionProcessor::noteSpawns(const CBattleInfoCallback & battle, const BattleUnitsChanged & changes)
{
	for(const UnitChanges & change : changes.changedStacks)
		if(change.operation == UnitChanges::EOperation::ADD)
			pendingSpawns.push_back({battle.getBattle()->getBattleID(), change.id});
}

void BattleActionProcessor::flushPendingEvents(const CBattleInfoCallback & battle)
{
	const BattleID battleID = battle.getBattle()->getBattleID();

	while(true)
	{
		// Process newly queued events in the next batch and retain events from other battles.
		std::vector<PendingSpawn> spawns;
		std::ranges::copy_if(pendingSpawns, std::back_inserter(spawns), [battleID](const PendingSpawn & spawn){ return spawn.battle == battleID; });

		std::vector<PendingDeath> batch;
		std::ranges::copy_if(pendingDeaths, std::back_inserter(batch), [battleID](const PendingDeath & death){ return death.battle == battleID; });

		if(spawns.empty() && batch.empty())
			return;

		forgetPendingEvents(battleID);

		// A summoned war machine needs its setup-time stats just like one present from the start.
		std::vector<PendingTrigger> setup;
		for(const PendingSpawn & spawn : spawns)
		{
			const battle::Unit * unit = battle.battleGetUnitByID(spawn.unit);
			if(unit)
				collectEventTriggers(battle, setup, BattleEventType::BATTLE_SETUP, unit, nullptr);
		}
		runEventTriggers(battle, setup, BattleEventPayload());

		BattleEventPayload payload;
		std::vector<PendingTrigger> pending;

		for(const PendingDeath & death : batch)
		{
			const battle::Unit * unit = battle.battleGetUnitByID(death.unit);

			// An earlier death handler may remove the unit.
			if(!unit)
				continue;

			AttackedTarget target;
			target.unit = unit;
			target.damage = death.damage;
			target.killed = death.killed;
			payload.targets.push_back(target);

			pending.insert(pending.end(), death.triggers.begin(), death.triggers.end());
		}

		// One dispatch preserves priority ordering across units, including rebirth before final-death reactions.
		runEventTriggers(battle, pending, payload);
	}
}

void BattleActionProcessor::forgetPendingEvents(const BattleID & battleID)
{
	std::erase_if(pendingDeaths, [battleID](const PendingDeath & death){ return death.battle == battleID; });
	std::erase_if(pendingSpawns, [battleID](const PendingSpawn & spawn){ return spawn.battle == battleID; });
}

void BattleActionProcessor::processSpellHitTriggers(const CBattleInfoCallback & battle, const spells::Spell & spell, const battle::Unit * casterUnit, const std::vector<std::shared_ptr<const battle::CUnitState>> & unitsBefore)
{
	if(!actionInProgress)
	{
		actionParticipants.clear();
		if(casterUnit)
			actionParticipants.push_back(casterUnit->unitId());
	}

	BattleEventPayload payload;
	payload.spell = &spell;

	for(const auto & before : unitsBefore)
	{
		AttackedTarget target;
		target.unitBefore = before.get();
		target.unit = battle.battleGetUnitByID(before->unitId());
		target.healthBeforeAttack = before->getAvailableHealth();

		// Healing and resurrection report zero damage; compare with the snapshot for their effect.
		if(target.unit)
		{
			target.damage = std::max<int64_t>(0, target.healthBeforeAttack - target.unit->getAvailableHealth());
			target.killed = std::max<int32_t>(0, before->getCount() - target.unit->getCount());
		}

		payload.targets.push_back(target);
	}

	std::vector<PendingTrigger> pending;

	for(const AttackedTarget & target : payload.targets)
		if(target.unit)
			collectEventTriggers(battle, pending, BattleEventType::SPELL_HIT, target.unit, casterUnit);

	runEventTriggers(battle, pending, payload);

	// Enchanter casts run during stack activation, outside a battle action.
	if(!actionInProgress)
	{
		flushPendingEvents(battle);
		processActionFinishedTriggers(battle, casterUnit);
	}
}

void BattleActionProcessor::processAttackTriggers(const CBattleInfoCallback & battle, BattleEventType attackerEvent, BattleEventType targetEvent, const CStack * attacker, const CStack * defender, const BattleEventPayload & payload)
{
	std::vector<PendingTrigger> pending;
	collectEventTriggers(battle, pending, attackerEvent, attacker, defender);

	for(const AttackedTarget & target : payload.targets)
		collectEventTriggers(battle, pending, targetEvent, target.unit, attacker);

	runEventTriggers(battle, pending, payload);
}

// ======================================================================================================
// LotS (Legacy of the Silence) battle abilities. Ported from the 1.7.5 branch: the helpers below are called
// from the attack sequence, the action environment and the action processing above.
// ======================================================================================================

void BattleActionProcessor::lotsMakeAttack(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * defender, int distance, const BattleHex & targetHex, bool first, bool ranged, bool counter)
{
	makeAttack(battle, attacker, defender, {.targetHex = targetHex, .distance = distance, .first = first, .ranged = ranged, .counter = counter});
}

void BattleActionProcessor::lotsAwaken(const CBattleInfoCallback & battle, const BattleAction & ba)
{
	for(const auto & dest : ba.getTarget(&battle))
	{
		const battle::Unit * unit = dest.unitValue ? dest.unitValue : battle.battleGetUnitByPos(dest.hexValue, true);
		if(!unit || !unit->alive() || !unit->hasBonusOfType(BonusType::LOTS_AWAKENED) || unit->willMove())
			continue;
		auto state = unit->acquireState();
		state->setTurnStatus(battle::UnitTurnStatus::READY);
		state->hadMorale = false;
		BattleUnitsChanged pack;
		pack.battleID = battle.getBattle()->getBattleID();
		UnitChanges info(state->unitId(), UnitChanges::EOperation::UPDATE);
		info.data = state->save();
		pack.changedStacks.push_back(info);
		gameHandler->sendAndApply(pack);
	}
}

// LotS: LOTS_SPELL_EXTRA_TARGETS (Doom / Death sets, Hope) - the hero's spell is also cast on more units of the same side

void BattleActionProcessor::lotsSpellExtraTargets(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell, const CGHeroInstance * hero)
{
	auto bonus = hero->getBonus(Selector::typeSubtype(BonusType::LOTS_SPELL_EXTRA_TARGETS, BonusSubtypeID(spell->getId())));
	if(!bonus)
		return;
	int uses = 0;
	if(bonus->parameters)
	{
		try { uses = bonus->parameters->toNumber(); } catch(...) {}
	}
	if(uses > 0)
	{
		int castSoFar = 0;
		for(const auto & used : battle.getBattle()->getUsedSpells(ba.side))
			if(used == spell->getId())
				++castSoFar;
		if(castSoFar > uses)
			return;
	}
	const auto original = ba.getTarget(&battle);
	std::set<uint32_t> skip;
	for(const auto & dest : original)
		if(dest.unitValue)
			skip.insert(dest.unitValue->unitId());
	const BattleSide wanted = spell->isNegative() ? (ba.side == BattleSide::ATTACKER ? BattleSide::DEFENDER : BattleSide::ATTACKER) : ba.side;
	const int level = hero->getSpellSchoolLevel(spell);
	std::vector<const battle::Unit *> candidates;
	for(const auto * unit : battle.battleGetUnitsIf([&](const battle::Unit * u){ return u->unitSide() == wanted && !u->isGhost() && !skip.count(u->unitId()); }))
	{
		spells::BattleCast check(&battle, hero, spells::Mode::PASSIVE, spell);
		check.setSpellLevel(level);
		auto mechanics = spell->battleMechanics(&check);
		spells::detail::ProblemImpl problem;
		spells::Target target;
		target.emplace_back(unit);
		if(mechanics->canBeCastAt(target, problem))
			candidates.push_back(unit);
	}
	RandomGeneratorUtil::randomShuffle(candidates, gameHandler->getRandomGenerator());
	if(bonus->val > 0 && static_cast<int>(candidates.size()) > bonus->val)
		candidates.resize(bonus->val);
	for(const auto * unit : candidates)
	{
		spells::BattleCast parameters(&battle, hero, spells::Mode::PASSIVE, spell);
		parameters.setSpellLevel(level);
		spells::Target target;
		target.emplace_back(unit);
		parameters.cast(gameHandler->spellcastEnvironment(), target);
	}
}

// LotS: LOTS_ICE_SLOW (Robe of the Forgotten Wizard) - Ice Bolt and Frost Ring also lower the speed of the targets

void BattleActionProcessor::lotsIceSlow(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell, const CGHeroInstance * hero)
{
	if(!hero->hasBonusOfType(BonusType::LOTS_ICE_SLOW) || (spell->getId() != SpellID::ICE_BOLT && spell->getId() != SpellID::FROST_RING))
		return;
	const BattleSide enemy = ba.side == BattleSide::ATTACKER ? BattleSide::DEFENDER : BattleSide::ATTACKER;
	std::set<uint32_t> hit;
	for(const auto & dest : ba.getTarget(&battle))
	{
		if(dest.unitValue)
			hit.insert(dest.unitValue->unitId());
		else if(dest.hexValue.isValid())
		{
			// Frost Ring: the units around the chosen hex
			for(const auto & hex : dest.hexValue.getNeighbouringTiles())
				if(const auto * u = battle.battleGetUnitByPos(hex, true))
					hit.insert(u->unitId());
			if(const auto * u = battle.battleGetUnitByPos(dest.hexValue, true))
				hit.insert(u->unitId());
		}
	}
	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	for(auto id : hit)
	{
		const auto * unit = battle.battleGetUnitByID(id);
		if(!unit || !unit->alive() || unit->unitSide() != enemy || unit->hasBonusOfType(BonusType::LOTS_UNSTOPPABLE))
			continue;
		Bonus slow(BonusDuration::N_TURNS, BonusType::STACKS_SPEED, BonusSource::OTHER, -hero->valOfBonuses(BonusType::LOTS_ICE_SLOW), BonusSourceID());
		slow.turnsRemain = std::max(1, hero->getPrimSkillLevel(PrimarySkill::SPELL_POWER));
		sse.toAdd.emplace_back(id, std::vector<Bonus>{slow});
	}
	if(!sse.toAdd.empty())
		gameHandler->sendAndApply(sse);
}

// LotS: LOTS_ECHO_HERO_SPELL (Night / Shadow Mages) - the units cast the spell of their hero too, at expert level

void BattleActionProcessor::lotsEchoHeroSpell(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell)
{
	if(!spell || spell->getId() == SpellID::TELEPORT || spell->getId() == SpellID::CLONE)
		return;
	const auto target = ba.getTarget(&battle);
	auto casters = battle.battleGetStacksIf([&ba](const CStack * unit)
	{
		return unit->alive() && !unit->isClone() && unit->unitSide() == ba.side && unit->hasBonusOfType(BonusType::LOTS_ECHO_HERO_SPELL);
	});
	for(const auto * stack : casters)
	{
		if(!stack->alive())
			continue;
		spells::AbilityCaster caster(stack, 3);
		spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
		auto mechanics = spell->battleMechanics(&parameters);
		spells::detail::ProblemImpl problem;
		if(!mechanics->canBeCastAt(target, problem))
			continue;
		lotsAnimation(battle, stack, BonusType::LOTS_ECHO_HERO_SPELL, BattleHex());
		lotsLog(battle, stack, "vcmi.lotsBattle.echoSpell");
		parameters.cast(gameHandler->spellcastEnvironment(), target);
	}
}

// LotS: LOTS_STAR_ABSORB - a spell of the enemy hero gives the unit back one spell cast (up to its normal number)

void BattleActionProcessor::lotsStarAbsorb(const CBattleInfoCallback & battle, BattleSide casterSide)
{
	auto units = battle.battleGetUnitsIf([casterSide](const battle::Unit * unit)
	{
		return unit->alive() && !unit->isGhost() && unit->unitSide() != casterSide && unit->hasBonusOfType(BonusType::LOTS_STAR_ABSORB);
	});
	for(const auto * unit : units)
	{
		auto state = unit->acquireState();
		if(state->casts.isLimited() && state->casts.available() < state->casts.total())
		{
			state->casts.use(-1);
			BattleUnitsChanged changes;
			changes.battleID = battle.getBattle()->getBattleID();
			changes.changedStacks.emplace_back(state->unitId(), UnitChanges::EOperation::UPDATE);
			changes.changedStacks.back().data = state->save();
			gameHandler->sendAndApply(changes);
		}

		BattleLogMessage message;
		message.battleID = battle.getBattle()->getBattleID();
		MetaString text;
		text.appendTextID("vcmi.lotsBattle.starAbsorb");
		unit->addNameReplacement(text);
		message.lines.push_back(text);
		gameHandler->sendAndApply(message);
	}
}

// LotS: LOTS_SPELL_EMPOWER - after any hero spell, the unit regenerates (top creature back to full health)
// and its next own attack deals val% more damage (not cumulative)

// LotS: LOTS_SPELL_RESONANCE (Xel Colossus) - every spell cast in the battle: +val Attack, Defense and Speed, up to addInfo
void BattleActionProcessor::lotsSpellResonance(const CBattleInfoCallback & battle)
{
	for(const auto * unit : battle.battleGetAllStacks(false))
	{
		if(!unit->alive() || !unit->hasBonusOfType(BonusType::LOTS_SPELL_RESONANCE))
			continue;
		auto resonance = unit->getBonus(Selector::type()(BonusType::LOTS_SPELL_RESONANCE));
		int cap = 10;
		if(resonance && resonance->parameters)
		{
			try { cap = resonance->parameters->toNumber(); } catch(...) {}
		}
		const int add = std::min(unit->valOfBonuses(BonusType::LOTS_SPELL_RESONANCE), cap - unit->valOfBonuses(BonusType::LOTS_SPELL_RESONANCE_STACKS));
		if(add <= 0)
			continue;
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{
			Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_SPELL_RESONANCE_STACKS, BonusSource::OTHER, add, BonusSourceID()),
			Bonus(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, add, BonusSourceID(), BonusSubtypeID(PrimarySkill::ATTACK)),
			Bonus(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, add, BonusSourceID(), BonusSubtypeID(PrimarySkill::DEFENSE)),
			Bonus(BonusDuration::ONE_BATTLE, BonusType::STACKS_SPEED, BonusSource::OTHER, add, BonusSourceID())});
		gameHandler->sendAndApply(sse);
	}
}

void BattleActionProcessor::lotsSpellEmpower(const CBattleInfoCallback & battle, BattleSide casterSide)
{
	// LotS: LOTS_ENEMY_SPELL_REGEN (Great Hydraulic Dragon) - an enemy hero spell heals val HP per creature, raising the fallen
	auto regenerating = battle.battleGetUnitsIf([casterSide](const battle::Unit * unit)
	{
		return unit->alive() && !unit->isGhost() && unit->unitSide() != casterSide && unit->hasBonusOfType(BonusType::LOTS_ENEMY_SPELL_REGEN);
	});
	for(const auto * unit : regenerating)
	{
		auto state = unit->acquireState();
		int64_t toHeal = static_cast<int64_t>(unit->valOfBonuses(BonusType::LOTS_ENEMY_SPELL_REGEN)) * unit->getCount();
		auto healed = state->heal(toHeal, EHealLevel::RESURRECT, EHealPower::PERMANENT);
		if(healed.healedHealthPoints > 0)
		{
			BattleUnitsChanged pack;
			pack.battleID = battle.getBattle()->getBattleID();
			UnitChanges info(state->unitId(), UnitChanges::EOperation::UPDATE);
			info.healthDelta = healed.healedHealthPoints;
			info.data = state->save();
			pack.changedStacks.push_back(info);
			gameHandler->sendAndApply(pack);
		}
	}

	auto units = battle.battleGetUnitsIf([](const battle::Unit * unit)
	{
		return unit->alive() && !unit->isGhost() && unit->hasBonusOfType(BonusType::LOTS_SPELL_EMPOWER);
	});
	for(const auto * unit : units)
	{
		const int32_t lostHealth = static_cast<int32_t>(unit->getMaxHealth()) - unit->getFirstHPleft();
		// a unit with LOTS_ENEMY_SPELL_REGEN heals by its own rule above
		if(lostHealth > 0 && !unit->hasBonusOfType(BonusType::LOTS_ENEMY_SPELL_REGEN))
		{
			BattleTriggerEffect bte;
			bte.battleID = battle.getBattle()->getBattleID();
			bte.stackID = unit->unitId();
			bte.effect = BonusType::HP_REGENERATION;
			bte.val = lostHealth;
			gameHandler->sendAndApply(bte);
		}

		bool ready = false;
		for(const auto & bonus : *unit->getBonusesOfType(BonusType::GENERAL_DAMAGE_PREMY))
			if((bonus->duration & BonusDuration::UNTIL_OWN_ATTACK) && bonus->source == BonusSource::OTHER)
				ready = true;
		if(ready)
			continue;

		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus boost(BonusDuration::UNTIL_OWN_ATTACK, BonusType::GENERAL_DAMAGE_PREMY, BonusSource::OTHER,
			unit->valOfBonuses(BonusType::LOTS_SPELL_EMPOWER), BonusSourceID());
		sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{boost});
		gameHandler->sendAndApply(sse);
	}
}


void BattleActionProcessor::lotsAddBleed(const CBattleInfoCallback & battle, const CStack * unit, int64_t amount) const
{
	if(!unit || !unit->alive() || amount <= 0 || unit->hasBonusOfType(BonusType::LOTS_BLOODLESS))
		return;
	if(!unit->isLiving() && !unit->hasBonusOfType(BonusType::LOTS_FLESH_MARK))
		return;
	int64_t pool = unit->valOfBonuses(BonusType::LOTS_BLEEDING) + amount;
	lotsClearBleed(battle, unit);
	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	const BonusSourceID source(BonusCustomSource::lotsBleed);
	Bonus bleeding(BonusDuration::N_TURNS, BonusType::LOTS_BLEEDING, BonusSource::OTHER, static_cast<si32>(std::min<int64_t>(pool, 1000000000)), source);
	bleeding.turnsRemain = 5;
	Bonus fear(BonusDuration::N_TURNS, BonusType::MORALE, BonusSource::OTHER, -1, source);
	fear.turnsRemain = 5;
	sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{bleeding, fear});
	gameHandler->sendAndApply(sse);
}


void BattleActionProcessor::lotsClearBleed(const CBattleInfoCallback & battle, const CStack * unit) const
{
	std::vector<Bonus> old;
	for(const auto & bonus : *unit->getBonuses(Selector::source(BonusSource::OTHER, BonusSourceID(BonusCustomSource::lotsBleed))))
		old.push_back(*bonus);
	if(old.empty())
		return;
	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	sse.toRemove.emplace_back(unit->unitId(), old);
	gameHandler->sendAndApply(sse);
}


void BattleActionProcessor::lotsRemoveBonuses(const CBattleInfoCallback & battle, const CStack * unit, const CSelector & selector) const
{
	std::vector<Bonus> old;
	for(const auto & bonus : *unit->getBonuses(selector))
		if(bonus->source != BonusSource::CREATURE_ABILITY)
			old.push_back(*bonus);
	if(old.empty())
		return;
	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	sse.toRemove.emplace_back(unit->unitId(), old);
	gameHandler->sendAndApply(sse);
}

// LotS: LOTS_DISPEL_ON_SHOT - its shots remove the effects of the given spell from the target (Cantor: Anti-Magic)

void BattleActionProcessor::lotsDispelOnShot(const CBattleInfoCallback & battle, const CStack * shooter, const CStack * target) const
{
	if(!shooter || !target || !target->alive())
		return;
	for(const auto & bonus : *shooter->getBonusesOfType(BonusType::LOTS_DISPEL_ON_SHOT))
	{
		SpellID spell = bonus->subtype.as<SpellID>();
		lotsRemoveBonuses(battle, target, Selector::source(BonusSource::SPELL_EFFECT, BonusSourceID(spell)));
	}
}

// LotS: LOTS_CHASTEN - after its melee attack, the enemy it marked takes the damage this unit would deal to it

void BattleActionProcessor::lotsChasten(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * target) const
{
	if(!attacker || !attacker->alive() || !attacker->hasBonusOfType(BonusType::LOTS_CHASTEN))
		return;
	std::vector<std::pair<const CStack *, int64_t>> victims;
	for(const auto * unit : battle.battleGetAllStacks(false))
	{
		if(unit == target || !unit->alive() || unit->unitSide() == attacker->unitSide() || !unit->hasBonusOfType(BonusType::LOTS_CHASTENED))
			continue;
		victims.emplace_back(unit, lotsPartialDamage(battle, attacker, unit, 100));
	}
	if(victims.empty())
		return;
	lotsInjure(battle, attacker, victims);
	lotsLog(battle, attacker, "vcmi.lotsBattle.chasten");
}

// LotS: LOTS_SWAMP_ON_HIT - after its melee attack, a sand swamp (the spell) appears on val random free hexes next to the target

void BattleActionProcessor::lotsSwampOnHit(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * target) const
{
	if(!attacker || !target || !attacker->alive() || !attacker->hasBonusOfType(BonusType::LOTS_SWAMP_ON_HIT))
		return;
	auto bonus = attacker->getBonus(Selector::type()(BonusType::LOTS_SWAMP_ON_HIT));
	lotsCastAround(battle, attacker, target, bonus->subtype.as<SpellID>(), bonus->val);
}

// LotS: casts a location spell (e.g. a sand swamp) on up to count random free hexes around a unit (count < 0: all of them)

void BattleActionProcessor::lotsCastAround(const CBattleInfoCallback & battle, const CStack * caster, const CStack * center, SpellID spellID, int count) const
{
	if(!spellID.hasValue() || !caster || !center)
		return;
	const CSpell * spell = spellID.toSpell();
	if(!spell)
		return;
	std::vector<BattleHex> free;
	for(const auto & hex : center->getSurroundingHexes())
	{
		if(!hex.isAvailable() || battle.battleGetUnitByPos(hex, true) || !battle.battleGetAllObstaclesOnPos(hex, false).empty())
			continue;
		free.push_back(hex);
	}
	auto & rng = gameHandler->getRandomGenerator();
	if(count < 0)
		count = static_cast<int>(free.size());
	for(int i = 0; i < count && !free.empty(); ++i)
	{
		int index = rng.nextInt(0, static_cast<int>(free.size()) - 1);
		BattleHex hex = free[index];
		free.erase(free.begin() + index);
		spells::AbilityCaster abilityCaster(caster, 1);
		spells::Target spellTarget;
		spellTarget.emplace_back(hex);
		const int before = static_cast<int>(battle.battleGetAllObstacles(BattleSide::ALL_KNOWING).size());
		spells::BattleCast parameters(&battle, &abilityCaster, spells::Mode::PASSIVE, spell);
		parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
		const int after = static_cast<int>(battle.battleGetAllObstacles(BattleSide::ALL_KNOWING).size());
		if(after <= before)
			lotsPlaceSpellObstacle(battle, caster, spell, hex);
	}
	logGlobal->info("LotS: %s casts %s around %s, obstacles now %d", caster->getName(), spell->getJsonKey(), center->getName(),
		static_cast<int>(battle.battleGetAllObstacles(BattleSide::ALL_KNOWING).size()));
}

// LotS: the swamp spells cast by units (Sea Snake, Ocean Worm, Peryton) did not leave their obstacle when cast as a
// passive ability - this places the obstacle of the spell's obstacle effect directly on the hex

void BattleActionProcessor::lotsPlaceSpellObstacle(const CBattleInfoCallback & battle, const CStack * caster, const CSpell * spell, const BattleHex & hex, int power) const
{
	const JsonNode * config = nullptr;
	for(const auto & [name, effect] : spell->getLevelInfo(1).battleEffects.Struct())
		if(effect["type"].String() == "obstacle" || effect["type"].String() == "core:obstacle")
			config = &effect;
	if(!config)
	{
		logGlobal->warn("LotS: %s has no obstacle effect, nothing placed", spell->getJsonKey());
		return;
	}
	const JsonNode & side = (*config)[caster->unitSide() == BattleSide::ATTACKER ? "attacker" : "defender"];

	SpellCreatedObstacle obstacle;
	obstacle.uniqueID = battle.nextObstacleId();
	obstacle.pos = hex;
	obstacle.obstacleType = CObstacleInstance::SPELL_CREATED;
	obstacle.ID = spell->getId();
	obstacle.turnsRemaining = (*config)["turnsRemaining"].isNull() ? -1 : static_cast<int32_t>((*config)["turnsRemaining"].Integer());
	obstacle.casterSpellPower = power;
	obstacle.spellLevel = 1;
	obstacle.casterSide = caster->unitSide();
	obstacle.hidden = (*config)["hidden"].Bool();
	obstacle.passable = (*config)["passable"].Bool();
	obstacle.trap = (*config)["trap"].Bool();
	obstacle.removeOnTrigger = (*config)["removeOnTrigger"].Bool();
	obstacle.nativeVisible = !(*config)["hideNative"].Bool();
	obstacle.trigger = SpellID(SpellID::NONE);
	obstacle.appearSound = AudioPath::builtin(side["appearSound"].String());
	obstacle.appearAnimation = AnimationPath::builtin(side["appearAnimation"].String());
	obstacle.animation = AnimationPath::builtin(side["animation"].String());
	obstacle.removalAnimation = AnimationPath::builtin(side["removalAnimation"].String());
	obstacle.customSize.insert(hex);

	BattleObstaclesChanged pack;
	pack.battleID = battle.getBattle()->getBattleID();
	obstacle.toInfo(pack.change);
	gameHandler->sendAndApply(pack);
	logGlobal->info("LotS: %s placed directly on hex %d", spell->getJsonKey(), hex.toInt());
}

// LotS (Storm Aurelia): after a move without attack, shoots the enemy it designated, or a random one
// LotS: LOTS_BARRAGE (Farriery soldiers) - once per round, an enemy that ended its move next to an ally standing within
// 2 hexes of the soldiers takes a free shot from them

void BattleActionProcessor::lotsBarrage(const CBattleInfoCallback & battle, const CStack * mover)
{
	if(!mover || !mover->alive() || battle.battleTacticDist())
		return;
	for(const auto * soldiers : battle.battleGetAllStacks(false))
	{
		if(!mover->alive())
			return;
		if(!soldiers->alive() || soldiers->unitSide() == mover->unitSide() || !soldiers->hasBonusOfType(BonusType::LOTS_BARRAGE)
			|| soldiers->hasBonusOfType(BonusType::LOTS_BARRAGE_USED) || !soldiers->canShoot()
			|| !battle.battleCanShoot(soldiers, mover->getPosition()))
			continue;
		bool guarded = false;
		for(const auto * ally : battle.battleGetAllStacks(false))
		{
			if(!ally->alive() || ally->unitSide() != soldiers->unitSide() || ally->isTurret())
				continue;
			bool near = false;
			for(const auto & a : ally->getHexes())
				for(const auto & b : soldiers->getHexes())
					near = near || BattleHex::getDistance(a, b) <= 2;
			if(!near)
				continue;
			for(const auto & a : ally->getHexes())
				for(const auto & b : mover->getHexes())
					guarded = guarded || BattleHex::mutualPosition(a, b) != BattleHex::NONE;
			if(guarded)
				break;
		}
		if(!guarded)
			continue;
		SetStackEffect used;
		used.battleID = battle.getBattle()->getBattleID();
		Bonus tag(BonusDuration::N_TURNS, BonusType::LOTS_BARRAGE_USED, BonusSource::OTHER, 1, BonusSourceID());
		tag.turnsRemain = 1;
		used.toAdd.emplace_back(soldiers->unitId(), std::vector<Bonus>{tag});
		gameHandler->sendAndApply(used);
		lotsMakeAttack(battle, soldiers, mover, 0, mover->getPosition(), false, true, false);
	}
}


void BattleActionProcessor::lotsShootOnMove(const CBattleInfoCallback & battle, const CStack * stack)
{
	if(!stack || !stack->alive() || !stack->canShoot())
		return;
	std::vector<const CStack *> targets;
	const CStack * designated = nullptr;
	for(const auto * unit : battle.battleGetAllStacks(false))
	{
		if(!unit->alive() || unit->unitSide() == stack->unitSide() || unit->isTurret() || !battle.battleCanShoot(stack, unit->getPosition()))
			continue;
		targets.push_back(unit);
		if(unit->hasBonusOfType(BonusType::LOTS_DESIGNATED))
			designated = unit;
	}
	if(targets.empty())
		return;
	const CStack * target = designated ? designated : targets[gameHandler->getRandomGenerator().nextInt(0, static_cast<int>(targets.size()) - 1)];
	lotsMakeAttack(battle, stack, target, 0, target->getPosition(), false, true, false);
}

// LotS (Aurelia): when an allied unit shoots, the adjacent units with LOTS_JOIN_ADJACENT_SHOT shoot the same target

void BattleActionProcessor::lotsJoinAdjacentShot(const CBattleInfoCallback & battle, const CStack * shooter, const CStack * target)
{
	if(!shooter || !target || !target->alive())
		return;
	for(const auto & hex : shooter->getSurroundingHexes())
	{
		const auto * unit = battle.battleGetUnitByPos(hex, true);
		if(!unit || unit->unitSide() != shooter->unitSide() || unit->unitId() == shooter->unitId() || !unit->hasBonusOfType(BonusType::LOTS_JOIN_ADJACENT_SHOT))
			continue;
		const CStack * joiner = battle.battleGetStackByID(unit->unitId());
		if(joiner && target->alive() && joiner->canShoot() && battle.battleCanShoot(joiner, target->getPosition()))
			lotsMakeAttack(battle, joiner, target, 0, target->getPosition(), false, true, false);
	}
}

// LotS: LOTS_HUNGER - every hit taken: +val% damage until its next attack, up to addInfo%

void BattleActionProcessor::lotsHunger(const CBattleInfoCallback & battle, const CStack * unit) const
{
	auto hunger = unit->getBonus(Selector::type()(BonusType::LOTS_HUNGER));
	if(!hunger)
		return;
	int cap = hunger->parameters ? hunger->parameters->toNumber() : 60;
	int current = 0;
	for(const auto & bonus : *unit->getBonusesOfType(BonusType::GENERAL_DAMAGE_PREMY))
		if((bonus->duration & BonusDuration::UNTIL_OWN_ATTACK) && bonus->source == BonusSource::OTHER && bonus->sid == BonusSourceID(BonusCustomSource::lotsHunger))
			current += bonus->val;
	int add = std::min(hunger->val, cap - current);
	if(add <= 0)
		return;
	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	Bonus boost(BonusDuration::UNTIL_OWN_ATTACK, BonusType::GENERAL_DAMAGE_PREMY, BonusSource::OTHER, add, BonusSourceID(BonusCustomSource::lotsHunger));
	sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{boost});
	gameHandler->sendAndApply(sse);
}

// LotS: helper - damage of the unit's attack on the victim, val% of it

int64_t BattleActionProcessor::lotsPartialDamage(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * victim, int percent) const
{
	BattleAttackInfo bai(attacker, victim, 0, false);
	auto range = battle.calculateDmgRange(bai);
	return battle.getBattle()->getActualDamage(range.damage, attacker->getCount(), gameHandler->getRandomGenerator()) * percent / 100;
}

// LotS: a unit that cannot be pushed, pulled or thrown: LOTS_UNSTOPPABLE, or an adjacent allied LOTS_ANCHOR (Dai Viet
// turtles, Weight of Eternity) that has not moved this round

bool BattleActionProcessor::lotsImmovable(const CBattleInfoCallback & battle, const battle::Unit * unit) const
{
	if(!unit)
		return true;
	if(unit->hasBonusOfType(BonusType::LOTS_UNSTOPPABLE))
		return true;
	for(const auto * other : battle.battleAdjacentUnits(unit))
		if(other && other->alive() && other->unitSide() == unit->unitSide() && other->unitId() != unit->unitId()
			&& other->hasBonusOfType(BonusType::LOTS_ANCHOR) && !other->hasBonusOfType(BonusType::LOTS_ANCHOR_MOVED))
			return true;
	return false;
}

// LotS: deals damage to several stacks at once (no retaliation)

void BattleActionProcessor::lotsInjure(const CBattleInfoCallback & battle, const CStack * attacker, const std::vector<std::pair<const CStack *, int64_t>> & victims) const
{
	StacksInjured injured;
	injured.battleID = battle.getBattle()->getBattleID();
	for(const auto & [victim, damage] : victims)
	{
		if(!victim || !victim->alive() || damage <= 0)
			continue;
		BattleStackAttacked bsa;
		bsa.damageAmount = damage;
		bsa.stackAttacked = victim->unitId();
		bsa.attackerID = attacker ? attacker->unitId() : -1;
		CStack::prepareAttacked(bsa, gameHandler->getRandomGenerator(), victim->acquireState());
		injured.stacks.push_back(bsa);
	}
	if(!injured.stacks.empty())
		gameHandler->sendAndApply(injured);
}

// LotS: LOTS_DOUBLE_RETALIATION (Dragon Turtle) - the retaliating unit strikes the attacker a second time

void BattleActionProcessor::lotsDoubleRetaliation(const CBattleInfoCallback & battle, const CStack * retaliator, const CStack * attacker)
{
	if(!retaliator || !attacker || !retaliator->alive() || !attacker->alive() || !retaliator->hasBonusOfType(BonusType::LOTS_DOUBLE_RETALIATION)
		|| retaliator->hasBonusOfType(BonusType::NOT_ACTIVE) || attacker->isInvincible())
		return;
	lotsMakeAttack(battle, retaliator, attacker, 0, attacker->getPosition(), false, false, true);
}

// LotS: plays the animation of an ability (sprites/lotsAbilities/<bonus type>.def) on the unit or on a hex

void BattleActionProcessor::lotsAnimation(const CBattleInfoCallback & battle, const CStack * unit, BonusType ability, BattleHex hex) const
{
	if(!unit)
		return;
	BattleTriggerEffect bte;
	bte.battleID = battle.getBattle()->getBattleID();
	bte.stackID = unit->unitId();
	bte.effect = BonusType::LOTS_ANIMATION;
	bte.val = static_cast<int>(ability);
	bte.additionalInfo = hex.isValid() ? hex.toInt() + 1 : 0;
	gameHandler->sendAndApply(bte);
}


void BattleActionProcessor::lotsLog(const CBattleInfoCallback & battle, const CStack * unit, const std::string & textID) const
{
	BattleLogMessage message;
	message.battleID = battle.getBattle()->getBattleID();
	MetaString text;
	text.appendTextID(textID);
	unit->addNameReplacement(text);
	message.lines.push_back(text);
	gameHandler->sendAndApply(message);
}

// LotS: LOTS_BURROW_EMERGE - after moving, enemies around the unit take val% of its damage and cannot retaliate for a turn

void BattleActionProcessor::lotsBurrowEmerge(const CBattleInfoCallback & battle, const CStack * stack)
{
	if(!stack || !stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_BURROW_EMERGE))
		return;
	std::vector<std::pair<const CStack *, int64_t>> victims;
	for(const auto & hex : stack->getSurroundingHexes())
	{
		const CStack * unit = battle.battleGetStackByPos(hex);
		if(!unit || unit->unitSide() == stack->unitSide() || unit->isTurret())
			continue;
		bool seen = false;
		for(const auto & v : victims)
			seen = seen || v.first == unit;
		if(seen)
			continue;
		victims.emplace_back(unit, lotsPartialDamage(battle, stack, unit, stack->valOfBonuses(BonusType::LOTS_BURROW_EMERGE)));
	}

	// the animation: the spell given as the bonus subtype (e.g. earth bursting) on the unit and its victims
	auto emerge = stack->getBonus(Selector::type()(BonusType::LOTS_BURROW_EMERGE));
	if(emerge && emerge->subtype.as<SpellID>().hasValue())
	{
		BattleSpellCast sc;
		sc.battleID = battle.getBattle()->getBattleID();
		sc.activeCast = false;
		sc.castByHero = false;
		sc.side = stack->unitSide();
		sc.spellID = emerge->subtype.as<SpellID>();
		sc.tile = stack->getPosition();
		sc.casterStack = stack->unitId();
		sc.affectedCres.push_back(stack->unitId());
		for(const auto & v : victims)
			sc.affectedCres.push_back(v.first->unitId());
		gameHandler->sendAndApply(sc);
	}

	if(victims.empty())
		return;
	lotsInjure(battle, stack, victims);
	lotsLog(battle, stack, "vcmi.lotsBattle.emerge");

	// addInfo% chance for each of them to be stunned: no retaliation for one turn
	int stunChance = (emerge && emerge->parameters) ? emerge->parameters->toNumber() : 0;
	if(stunChance > 0)
	{
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		std::vector<const CStack *> stunned;
		for(const auto & v : victims)
		{
			if(!v.first->alive() || gameHandler->getRandomGenerator().nextInt(1, 100) > stunChance)
				continue;
			Bonus stun(BonusDuration::N_TURNS, BonusType::NO_RETALIATION, BonusSource::OTHER, 0, BonusSourceID());
			stun.turnsRemain = 1;
			sse.toAdd.emplace_back(v.first->unitId(), std::vector<Bonus>{stun});
			stunned.push_back(v.first);
		}
		if(!sse.toAdd.empty())
		{
			gameHandler->sendAndApply(sse);
			// shown on each stunned unit (the effect itself, no retaliation, has no icon of its own)
			for(const auto * unit : stunned)
			{
				lotsAnimation(battle, unit, BonusType::LOTS_BURROW_EMERGE, BattleHex());
				lotsLog(battle, unit, "vcmi.lotsBattle.emergeStunned");
			}
		}
	}
}

// LotS: abilities of melee attacks: swallow, tail swipe, acid blood, spawn on death (the defender's)

void BattleActionProcessor::lotsMeleeAfterAttack(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, int64_t targetHealthBefore)
{
	if(!stack || !target)
		return;

	// T-Rex: a weak enough stack is swallowed whole
	if(stack->alive() && target->alive() && stack->hasBonusOfType(BonusType::LOTS_SWALLOW)
		&& target->getAvailableHealth() < static_cast<int64_t>(stack->getMaxHealth()))
	{
		int64_t swallowed = target->getAvailableHealth();
		lotsInjure(battle, stack, {{target, swallowed}});
		// the swallowed stack leaves no corpse (item 44)
		if(!target->alive())
		{
			const auto battleID = battle.getBattle()->getBattleID();
			SetStackEffect sse;
			sse.battleID = battleID;
			Bonus destroyed(BonusDuration::ONE_BATTLE, BonusType::LOTS_CORPSE_DESTROYED, BonusSource::OTHER, 1, BonusSourceID());
			sse.toAdd.emplace_back(target->unitId(), std::vector<Bonus>{destroyed});
			gameHandler->sendAndApply(sse);
			BattleUnitsChanged removeCorpse;
			removeCorpse.battleID = battleID;
			removeCorpse.changedStacks.emplace_back(target->unitId(), UnitChanges::EOperation::REMOVE);
			gameHandler->sendAndApply(removeCorpse);
			StacksInjured fakeEvent; // forces the client to play the pending animations
			fakeEvent.battleID = battleID;
			gameHandler->sendAndApply(fakeEvent);
		}
		const int32_t lost = static_cast<int32_t>(stack->getMaxHealth()) - stack->getFirstHPleft();
		if(lost > 0)
		{
			BattleTriggerEffect bte;
			bte.battleID = battle.getBattle()->getBattleID();
			bte.stackID = stack->unitId();
			bte.effect = BonusType::HP_REGENERATION;
			bte.val = static_cast<int32_t>(std::min<int64_t>(lost, swallowed));
			gameHandler->sendAndApply(bte);
		}
		lotsLog(battle, stack, "vcmi.lotsBattle.swallow");
	}

	// T-Rex: the tail hits enemies right behind it
	if(stack->alive() && stack->hasBonusOfType(BonusType::LOTS_TAIL_SWIPE))
	{
		BattleHex rear = stack->doubleWide() ? stack->occupiedHex() : stack->getPosition();
		auto back = stack->unitSide() == BattleSide::ATTACKER ? BattleHex::LEFT : BattleHex::RIGHT;
		auto backUp = stack->unitSide() == BattleSide::ATTACKER ? BattleHex::TOP_LEFT : BattleHex::TOP_RIGHT;
		auto backDown = stack->unitSide() == BattleSide::ATTACKER ? BattleHex::BOTTOM_LEFT : BattleHex::BOTTOM_RIGHT;
		std::vector<std::pair<const CStack *, int64_t>> victims;
		for(auto dir : {back, backUp, backDown})
		{
			BattleHex hex = rear.cloneInDirection(dir, false);
			if(!hex.isValid())
				continue;
			const CStack * unit = battle.battleGetStackByPos(hex);
			if(!unit || unit->unitSide() == stack->unitSide() || unit == target || unit->isTurret())
				continue;
			bool seen = false;
			for(const auto & v : victims)
				seen = seen || v.first == unit;
			if(!seen)
				victims.emplace_back(unit, lotsPartialDamage(battle, stack, unit, stack->valOfBonuses(BonusType::LOTS_TAIL_SWIPE)));
		}
		if(!victims.empty())
		{
			lotsInjure(battle, stack, victims);
			lotsLog(battle, stack, "vcmi.lotsBattle.tail");
		}
	}

	// Bronze Colossus: the blow also hits every enemy near the target
	if(stack->alive() && stack->hasBonusOfType(BonusType::LOTS_MIGHTY_BLOW))
	{
		const BattleHexArray targetHexes = target->getHexes();
		const int radius = 2;
		std::vector<std::pair<const CStack *, int64_t>> victims;
		for(const auto * unit : battle.battleGetAllStacks())
		{
			if(!unit->alive() || unit->unitSide() == stack->unitSide() || unit == target || unit->isTurret())
				continue;
			int distance = radius + 1;
			for(const auto & a : targetHexes)
				for(const auto & b : unit->getHexes())
					distance = std::min(distance, static_cast<int>(BattleHex::getDistance(a, b)));
			// val% next to the target, half of it one hex further
			if(distance >= 1 && distance <= radius)
				victims.emplace_back(unit, lotsPartialDamage(battle, stack, unit, stack->valOfBonuses(BonusType::LOTS_MIGHTY_BLOW) >> (distance - 1)));
		}
		if(!victims.empty())
		{
			lotsInjure(battle, stack, victims);
			lotsLog(battle, stack, "vcmi.lotsBattle.mightyBlow");
		}
	}

	// Deep Worm: acid blood burns the melee attacker
	if(stack->alive() && target->hasBonusOfType(BonusType::LOTS_ACID_BLOOD))
	{
		auto acid = target->getBonus(Selector::type()(BonusType::LOTS_ACID_BLOOD));
		int64_t dealt = targetHealthBefore - (target->alive() ? target->getAvailableHealth() : 0);
		if(acid && dealt > 0)
		{
			lotsInjure(battle, target, {{stack, dealt * acid->val / 100}});
			int defenseLoss = acid->parameters ? acid->parameters->toNumber() : 0;
			if(defenseLoss > 0 && stack->alive())
			{
				SetStackEffect sse;
				sse.battleID = battle.getBattle()->getBattleID();
				Bonus corroded(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, -defenseLoss, BonusSourceID(), BonusSubtypeID(PrimarySkill::DEFENSE));
				sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{corroded});
				gameHandler->sendAndApply(sse);
			}
			lotsLog(battle, target, "vcmi.lotsBattle.acid");
		}
	}
}

// LotS: LOTS_TRAMPLE - every enemy stack next to the path of the charge (except the target) takes val% of the damage

void BattleActionProcessor::lotsTrample(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, const BattleHexArray & path)
{
	if(!stack || !stack->alive() || path.empty())
		return;
	std::set<uint32_t> trampled;
	for(const auto & hex : path)
		for(const auto & near : BattleHexArray::getNeighbouringTiles(hex))
		{
			const auto * unit = battle.battleGetUnitByPos(near);
			if(unit && unit->alive() && unit->unitSide() != stack->unitSide() && (!target || unit->unitId() != target->unitId()) && !unit->isTurret())
				trampled.insert(unit->unitId());
		}
	if(trampled.empty())
		return;

	StacksInjured injured;
	injured.battleID = battle.getBattle()->getBattleID();
	for(uint32_t id : trampled)
	{
		const CStack * victim = battle.battleGetStackByID(id);
		if(!victim)
			continue;
		BattleAttackInfo bai(stack, victim, 0, false);
		auto range = battle.calculateDmgRange(bai);
		BattleStackAttacked bsa;
		bsa.damageAmount = battle.getBattle()->getActualDamage(range.damage, stack->getCount(), gameHandler->getRandomGenerator())
			* stack->valOfBonuses(BonusType::LOTS_TRAMPLE) / 100;
		bsa.stackAttacked = id;
		bsa.attackerID = stack->unitId();
		CStack::prepareAttacked(bsa, gameHandler->getRandomGenerator(), victim->acquireState());
		injured.stacks.push_back(bsa);
	}
	gameHandler->sendAndApply(injured);

	BattleLogMessage message;
	message.battleID = battle.getBattle()->getBattleID();
	MetaString text;
	text.appendTextID("vcmi.lotsBattle.trample");
	stack->addNameReplacement(text);
	message.lines.push_back(text);
	gameHandler->sendAndApply(message);
}

// LotS: abilities that work after the whole attack sequence of an attacker
// LotS: abilities after any attack of the batch of 19.12 (LOTS_CHANGES.md)
// LotS: LOTS_GUARDIAN_STRIKE - allies next to both the attacked unit and its attacker strike the attacker (no limit)

void BattleActionProcessor::lotsGuardianStrike(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * target)
{
	if(!attacker || !target || attacker->unitSide() == target->unitSide())
		return;
	std::vector<uint32_t> guards;
	for(const auto * unit : battle.battleAdjacentUnits(target))
		if(unit->alive() && unit->unitSide() == target->unitSide() && unit->unitId() != target->unitId()
			&& unit->hasBonusOfType(BonusType::LOTS_GUARDIAN_STRIKE) && !unit->hasBonusOfType(BonusType::NOT_ACTIVE))
			guards.push_back(unit->unitId());
	for(auto id : guards)
	{
		const CStack * guard = battle.battleGetStackByID(id);
		if(!guard || !guard->alive() || !attacker->alive() || attacker->isInvincible())
			continue;
		bool nextToAttacker = false;
		for(const auto * unit : battle.battleAdjacentUnits(guard))
			nextToAttacker = nextToAttacker || unit->unitId() == attacker->unitId();
		if(!nextToAttacker)
			continue;
		lotsLog(battle, guard, "vcmi.lotsBattle.guardianStrike");
		lotsMakeAttack(battle, guard, attacker, 0, attacker->getPosition(), false, false, true);
	}
}


void BattleActionProcessor::lotsAfterAttackMore(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, bool ranged)
{
	if(!stack || !target)
		return;
	const auto battleID = battle.getBattle()->getBattleID();
	auto give = [&](const CStack * unit, const Bonus & bonus)
	{
		SetStackEffect sse;
		sse.battleID = battleID;
		sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{bonus});
		gameHandler->sendAndApply(sse);
	};

	// LotS: LOTS_TIDAL_WAVE (Leviathan) - the first melee attack of the battle rolls on through 3 more hexes in the line:
	// enemies there take val damage per creature, every enemy hit is pushed one hex back
	if(!ranged && stack->alive() && stack->hasBonusOfType(BonusType::LOTS_TIDAL_WAVE) && !stack->hasBonusOfType(BonusType::LOTS_TIDAL_WAVE_USED))
	{
		give(stack, Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_TIDAL_WAVE_USED, BonusSource::OTHER, 1, BonusSourceID()));
		BattleHex from = BattleHex::INVALID;
		BattleHex::EDir dir = BattleHex::NONE;
		for(const auto & a : stack->getHexes())
			for(const auto & b : target->getHexes())
				if(dir == BattleHex::NONE && BattleHex::mutualPosition(a, b) != BattleHex::NONE)
				{
					dir = BattleHex::mutualPosition(a, b);
					from = b;
				}
		if(dir != BattleHex::NONE)
		{
			std::vector<const CStack *> hit;
			if(target->alive())
				hit.push_back(target);
			std::vector<std::pair<const CStack *, int64_t>> victims;
			const int64_t damage = static_cast<int64_t>(stack->valOfBonuses(BonusType::LOTS_TIDAL_WAVE)) * stack->getCount();
			BattleHex hex = from;
			for(int i = 0; i < 3; ++i)
			{
				hex = hex.cloneInDirection(dir, false);
				if(!hex.isValid())
					break;
				const CStack * victim = battle.battleGetStackByPos(hex, true);
				if(!victim || victim->unitSide() == stack->unitSide() || vstd::contains(hit, victim))
					continue;
				hit.push_back(victim);
				victims.emplace_back(victim, damage);
			}
			lotsInjure(battle, stack, victims);
			for(const auto * victim : hit)
			{
				if(!victim->alive() || victim->doubleWide() || lotsImmovable(battle, victim))
					continue;
				const BattleHex back = victim->getPosition().cloneInDirection(dir, false);
				if(!back.isValid() || !back.isAvailable() || battle.battleGetUnitByPos(back, true)
					|| !battle.getAccessibility(victim).accessible(back, victim))
					continue;
				BattleStackMoved move;
				move.battleID = battleID;
				move.stack = victim->unitId();
				move.tilesToMove.insert(back);
				move.teleporting = true;
				gameHandler->sendAndApply(move);
				lotsLog(battle, victim, "vcmi.lotsBattle.knockback");
			}
		}
	}

	// LotS: LOTS_LINE_BREAK (Dai Viet elephants) - the target is pushed one hex back and the attacker takes its place;
	// with an enemy stack behind the target both take val% of the attack's damage
	if(!ranged && stack->alive() && target->alive() && target->unitSide() != stack->unitSide()
		&& stack->hasBonusOfType(BonusType::LOTS_LINE_BREAK))
	{
		BattleHex from = BattleHex::INVALID;
		BattleHex::EDir dir = BattleHex::NONE;
		for(const auto & a : stack->getHexes())
			for(const auto & b : target->getHexes())
				if(dir == BattleHex::NONE && BattleHex::mutualPosition(a, b) != BattleHex::NONE)
				{
					dir = BattleHex::mutualPosition(a, b);
					from = b;
				}
		if(dir != BattleHex::NONE)
		{
			// the hex behind the whole target, in the line of the attack
			BattleHex behind = from.cloneInDirection(dir, false);
			while(behind.isValid() && target->coversPos(behind))
				behind = behind.cloneInDirection(dir, false);
			const CStack * backer = behind.isValid() ? battle.battleGetStackByPos(behind, true) : nullptr;
			if(backer && backer->unitSide() != stack->unitSide() && backer->unitId() != target->unitId())
			{
				const int percent = stack->valOfBonuses(BonusType::LOTS_LINE_BREAK);
				lotsInjure(battle, stack, {{target, lotsPartialDamage(battle, stack, target, percent)},
					{backer, lotsPartialDamage(battle, stack, backer, percent)}});
				lotsLog(battle, stack, "vcmi.lotsBattle.lineBreak");
			}
			else if(!backer && !target->doubleWide() && !lotsImmovable(battle, target))
			{
				const BattleHex old = target->getPosition();
				const BattleHex back = old.cloneInDirection(dir, false);
				if(back.isValid() && back.isAvailable() && !battle.battleGetUnitByPos(back, true)
					&& battle.battleGetAllObstaclesOnPos(back, false).empty()
					&& battle.getAccessibility(target).accessible(back, target))
				{
					BattleStackMoved push;
					push.battleID = battleID;
					push.stack = target->unitId();
					push.tilesToMove.insert(back);
					push.teleporting = true;
					gameHandler->sendAndApply(push);
					// the elephant steps into the place of the pushed unit (its front hex there)
					if(stack->alive() && battle.getAccessibility(stack).accessible(old, stack))
					{
						BattleStackMoved step;
						step.battleID = battleID;
						step.stack = stack->unitId();
						step.tilesToMove.insert(old);
						step.teleporting = true;
						gameHandler->sendAndApply(step);
					}
					lotsLog(battle, target, "vcmi.lotsBattle.knockback");
				}
			}
		}
	}

	// LotS: LOTS_PROPHECY_MARK (Oracles) - the prophecy comes true when the unit has lost 20% of its health
	lotsCheckProphecy(battle, target ? target->unitId() : -1);
	lotsCheckProphecy(battle, stack->unitId());

	// LotS: LOTS_SPELL_ABSORB - the released energy is gone after the melee attack
	if(!ranged && stack->alive() && stack->hasBonusOfType(BonusType::LOTS_SPELL_ABSORB_STORED))
	{
		std::vector<Bonus> stored;
		for(const auto & b : *stack->getBonusesOfType(BonusType::LOTS_SPELL_ABSORB_STORED))
			stored.push_back(*b);
		SetStackEffect sse;
		sse.battleID = battleID;
		sse.toRemove.emplace_back(stack->unitId(), stored);
		gameHandler->sendAndApply(sse);
	}

	// LotS: LOTS_HARPOON_PULL (Atlantis harpooners) - the hit enemy is pulled up to val hexes towards the attacker
	if(stack->alive() && target->alive() && target->unitSide() != stack->unitSide() && !target->doubleWide()
		&& stack->hasBonusOfType(BonusType::LOTS_HARPOON_PULL) && !lotsImmovable(battle, target)
		&& !target->hasBonusOfType(BonusType::SIEGE_WEAPON))
	{
		BattleHex at = target->getPosition();
		const auto accessibility = battle.getAccessibility(target);
		for(int i = 0; i < stack->valOfBonuses(BonusType::LOTS_HARPOON_PULL); ++i)
		{
			int best = BattleHex::getDistance(at, stack->getPosition());
			for(const auto & a : stack->getHexes())
				vstd::amin(best, static_cast<int>(BattleHex::getDistance(at, a)));
			if(best <= 1)
				break;
			BattleHex next = BattleHex::INVALID;
			for(const auto & n : at.getNeighbouringTiles())
			{
				if(!n.isAvailable() || battle.battleGetUnitByPos(n, true) || !battle.battleGetAllObstaclesOnPos(n, false).empty()
					|| !accessibility.accessible(n, target))
					continue;
				int d = BattleHex::getDistance(n, stack->getPosition());
				for(const auto & a : stack->getHexes())
					vstd::amin(d, static_cast<int>(BattleHex::getDistance(n, a)));
				if(d < best)
				{
					best = d;
					next = n;
				}
			}
			if(!next.isValid())
				break;
			at = next;
		}
		if(at != target->getPosition())
		{
			BattleStackMoved pull;
			pull.battleID = battleID;
			pull.stack = target->unitId();
			pull.tilesToMove.insert(at);
			pull.teleporting = true;
			gameHandler->sendAndApply(pull);
			lotsLog(battle, target, "vcmi.lotsBattle.harpoonPull");
		}
	}

	// LotS: LOTS_TETHER (Leviathan Hunters) - the hit enemy is tethered until its next move
	if(stack->alive() && target->alive() && target->unitSide() != stack->unitSide() && stack->hasBonusOfType(BonusType::LOTS_TETHER))
	{
		const int mark = static_cast<int>(stack->unitId()) + 1;
		bool already = false;
		for(const auto & b : *target->getBonusesOfType(BonusType::LOTS_TETHER_MARK))
			already = already || b->val == mark;
		if(!already)
		{
			Bonus tether(BonusDuration::ONE_BATTLE, BonusType::LOTS_TETHER_MARK, BonusSource::OTHER, mark, BonusSourceID());
			tether.stacking = "lotsTether" + std::to_string(mark);
			give(target, tether);
		}
	}

	// LotS: LOTS_PREY_TRACKING (Dai Viet hunters) - the bonus of the attack against the prey is spent; the attacked
	// enemy becomes the prey (one prey per hunter)
	if(stack->alive() && stack->hasBonusOfType(BonusType::LOTS_PREY_TRACKING) && target->unitSide() != stack->unitSide())
	{
		const int mark = static_cast<int>(stack->unitId()) + 1;
		auto dropOwn = [&](const battle::Unit * unit, BonusType type, bool onlyMark)
		{
			std::vector<Bonus> old;
			for(const auto & b : *unit->getBonusesOfType(type))
				if(!onlyMark || b->val == mark)
					old.push_back(*b);
			if(old.empty())
				return;
			SetStackEffect sse;
			sse.battleID = battleID;
			sse.toRemove.emplace_back(unit->unitId(), old);
			gameHandler->sendAndApply(sse);
		};
		dropOwn(stack, BonusType::LOTS_PREY_STACKS, false);
		bool already = false;
		for(const auto & b : *target->getBonusesOfType(BonusType::LOTS_PREY_MARK))
			already = already || b->val == mark;
		if(!already && target->alive())
		{
			for(const auto * unit : battle.battleGetAllUnits())
				if(unit->unitId() != target->unitId())
					dropOwn(unit, BonusType::LOTS_PREY_MARK, true);
			Bonus prey(BonusDuration::ONE_BATTLE, BonusType::LOTS_PREY_MARK, BonusSource::OTHER, mark, BonusSourceID());
			prey.stacking = "lotsPrey" + std::to_string(mark);
			give(target, prey);
		}
	}

	// LOTS_ATTACKED_SIDE: who attacked a unit of which side (for LOTS_AVENGER)
	if(stack->alive())
	{
		const int side = static_cast<int>(target->unitSide());
		bool marked = false;
		for(const auto & mark : *stack->getBonusesOfType(BonusType::LOTS_ATTACKED_SIDE))
			marked = marked || mark->val == side;
		if(!marked)
			give(stack, Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_ATTACKED_SIDE, BonusSource::OTHER, side, BonusSourceID()));
	}

	// LOTS_PINCERS: the crab and its target hold each other (BIND_EFFECT naming the other unit: it ends when that
	// unit is dead or no longer adjacent, checked when the unit gets its turn)
	if(!ranged && stack->alive() && target->alive() && stack->hasBonusOfType(BonusType::LOTS_PINCERS)
		&& stack->unitSide() != target->unitSide())
	{
		bool held = false;
		for(const auto & b : *target->getBonusesOfType(BonusType::BIND_EFFECT))
			held = held || (b->parameters && b->parameters->toNumber() == static_cast<int>(stack->unitId()));
		if(!held)
		{
			auto hold = [&](const CStack * unit, const CStack * other)
			{
				Bonus bind(BonusDuration::ONE_BATTLE, BonusType::BIND_EFFECT, BonusSource::OTHER, 0,
					BonusSourceID(BonusCustomSource::lotsPincers));
				bind.parameters = std::make_shared<BonusParameters>(static_cast<int32_t>(other->unitId()));
				give(unit, bind);
			};
			hold(target, stack);
			hold(stack, target);
			lotsLog(battle, stack, "vcmi.lotsBattle.pincers");
		}
	}

	// LOTS_PURGE: the target's positive spells are removed (one random, or all)
	if(stack->alive() && target->alive() && stack->hasBonusOfType(BonusType::LOTS_PURGE) && stack->unitSide() != target->unitSide())
	{
		std::vector<SpellID> positive;
		for(const auto & b : *target->getBonuses(Selector::sourceTypeSel(BonusSource::SPELL_EFFECT)))
		{
			const SpellID sid = b->sid.as<SpellWithMasteryID>().getSpellID();
			if(sid.hasValue() && sid.toSpell()->isPositive() && !vstd::contains(positive, sid))
				positive.push_back(sid);
		}
		if(!positive.empty())
		{
			if(stack->valOfBonuses(BonusType::LOTS_PURGE) <= 0)
				positive = {positive[gameHandler->getRandomGenerator().nextInt(0, static_cast<int>(positive.size()) - 1)]};
			for(const auto & sid : positive)
				lotsRemoveBonuses(battle, target, Selector::source(BonusSource::SPELL_EFFECT, BonusSourceID(sid)));
		}
	}

	// LOTS_STEAL_BUFFS: the positive spell effects of the target move to the attacker
	if(stack->alive() && target->alive() && stack->hasBonusOfType(BonusType::LOTS_STEAL_BUFFS) && stack->unitSide() != target->unitSide())
	{
		std::map<SpellID, std::vector<Bonus>> stolen;
		for(const auto & b : *target->getBonuses(Selector::sourceTypeSel(BonusSource::SPELL_EFFECT)))
		{
			const SpellID sid = b->sid.as<SpellWithMasteryID>().getSpellID();
			if(sid.hasValue() && sid.toSpell()->isPositive())
				stolen[sid].push_back(*b);
		}
		if(!stolen.empty())
		{
			for(const auto & [sid, bonuses] : stolen)
			{
				lotsRemoveBonuses(battle, target, Selector::source(BonusSource::SPELL_EFFECT, BonusSourceID(sid)));
				SetStackEffect sse;
				sse.battleID = battle.getBattle()->getBattleID();
				sse.toAdd.emplace_back(stack->unitId(), bonuses);
				gameHandler->sendAndApply(sse);
			}
			lotsLog(battle, stack, "vcmi.lotsBattle.stealBuffs");
		}
	}

	// LOTS_RETALIATE_SHOOTERS: a shot unit strikes back at a shooter within its movement range
	if(ranged && stack->alive() && target->alive() && target->hasBonusOfType(BonusType::LOTS_RETALIATE_SHOOTERS)
		&& stack->unitSide() != target->unitSide() && target->ableToRetaliate()
		&& BattleHex::getDistance(target->getPosition(), stack->getPosition()) <= static_cast<int>(target->getMovementRange()))
	{
		lotsLog(battle, target, "vcmi.lotsBattle.shooterStrike");
		lotsMakeAttack(battle, target, stack, 0, stack->getPosition(), false, false, true);
	}

	// LOTS_FATE_ARROW: every second shot; the marker for the next one is toggled after each shot
	if(ranged && stack->alive() && stack->hasBonusOfType(BonusType::LOTS_FATE_ARROW))
	{
		if(stack->hasBonusOfType(BonusType::LOTS_FATE_ARROW_READY))
			lotsRemoveBonuses(battle, stack, Selector::type()(BonusType::LOTS_FATE_ARROW_READY));
		else
			give(stack, Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_FATE_ARROW_READY, BonusSource::OTHER, 1, BonusSourceID()));
	}

	// LOTS_SHELL_HARDEN: every attack on the unit gives Defense until its next turn (bonuses of source OTHER add up)
	if(target->alive() && target->hasBonusOfType(BonusType::LOTS_SHELL_HARDEN) && stack->unitSide() != target->unitSide())
		give(target, Bonus(BonusDuration::STACK_GETS_TURN, BonusType::PRIMARY_SKILL, BonusSource::OTHER,
			target->valOfBonuses(BonusType::LOTS_SHELL_HARDEN), BonusSourceID(), BonusSubtypeID(PrimarySkill::DEFENSE)));

	// LOTS_SPEED_WHEN_SHOT: hit by a shooter - more Speed for the next round (not stacking)
	if(ranged && target->alive() && target->hasBonusOfType(BonusType::LOTS_SPEED_WHEN_SHOT)
		&& !target->hasBonusFrom(BonusSource::OTHER, BonusSourceID(BonusCustomSource::lotsBurst)))
	{
		Bonus burst(BonusDuration::N_TURNS, BonusType::STACKS_SPEED, BonusSource::OTHER,
			target->valOfBonuses(BonusType::LOTS_SPEED_WHEN_SHOT), BonusSourceID(BonusCustomSource::lotsBurst));
		burst.turnsRemain = 2; // the rest of this round and the next one
		give(target, burst);
	}

	// LOTS_RAGE_WHEN_ATTACKED: the first time it is attacked - more Speed until the battle ends
	if(target->alive() && target->hasBonusOfType(BonusType::LOTS_RAGE_WHEN_ATTACKED) && !target->hasBonusOfType(BonusType::LOTS_RAGE_USED))
	{
		give(target, Bonus(BonusDuration::ONE_BATTLE, BonusType::STACKS_SPEED, BonusSource::OTHER,
			target->valOfBonuses(BonusType::LOTS_RAGE_WHEN_ATTACKED), BonusSourceID()));
		give(target, Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_RAGE_USED, BonusSource::OTHER, 0, BonusSourceID()));
	}

	// LOTS_STEAL_SPEED: a melee attack takes Speed from the target for the rest of the battle
	if(!ranged && stack->alive() && target->alive() && stack->hasBonusOfType(BonusType::LOTS_STEAL_SPEED)
		&& !target->hasBonusOfType(BonusType::LOTS_UNSTOPPABLE))
	{
		int amount = std::min<int>(stack->valOfBonuses(BonusType::LOTS_STEAL_SPEED), std::max(0, static_cast<int>(target->getMovementRange()) - 1));
		if(amount > 0)
		{
			give(target, Bonus(BonusDuration::ONE_BATTLE, BonusType::STACKS_SPEED, BonusSource::OTHER, -amount,
				BonusSourceID(BonusCustomSource::lotsSpeedTheft)));
			give(stack, Bonus(BonusDuration::ONE_BATTLE, BonusType::STACKS_SPEED, BonusSource::OTHER, amount,
				BonusSourceID(BonusCustomSource::lotsSpeedTheft)));
		}
	}

	// LOTS_KNOCKBACK: a shot may push a 1-hex target one hex away from the shooter
	if(ranged && stack->alive() && target->alive() && !target->doubleWide() && stack->hasBonusOfType(BonusType::LOTS_KNOCKBACK)
		&& !lotsImmovable(battle, target)
		&& gameHandler->getRandomGenerator().nextInt(1, 100) <= stack->valOfBonuses(BonusType::LOTS_KNOCKBACK))
	{
		const BattleHex from = target->getPosition();
		const int distance = BattleHex::getDistance(stack->getPosition(), from);
		BattleHex best = BattleHex::INVALID;
		int bestDistance = distance;
		auto accessibility = battle.getAccessibility(target);
		for(const auto & hex : from.getNeighbouringTiles())
		{
			if(!hex.isAvailable() || battle.battleGetUnitByPos(hex, true) || !accessibility.accessible(hex, target))
				continue;
			int d = BattleHex::getDistance(stack->getPosition(), hex);
			if(d > bestDistance)
			{
				bestDistance = d;
				best = hex;
			}
		}
		if(best.isValid())
		{
			BattleStackMoved move;
			move.battleID = battleID;
			move.stack = target->unitId();
			move.tilesToMove.insert(best);
			move.teleporting = true;
			gameHandler->sendAndApply(move);
			lotsLog(battle, target, "vcmi.lotsBattle.knockback");
		}
	}
}


void BattleActionProcessor::lotsAfterAttack(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, int32_t targetCountBefore)
{
	if(!lotsRitualEchoes.empty())
	{
		std::vector<std::pair<const CStack *, int64_t>> hit;
		for(const auto & [markedId, damage] : lotsRitualEchoes)
			if(const CStack * marked = battle.battleGetStackByID(markedId))
				hit.emplace_back(marked, damage);
		lotsRitualEchoes.clear();
		lotsInjure(battle, nullptr, hit);
	}
	// LotS class Mystic: a broken shield hurts the unit that broke it
	if(!lotsMysticBreaks.empty())
	{
		std::vector<std::pair<const CStack *, int64_t>> hit;
		for(const auto & [attackerId, damage] : lotsMysticBreaks)
			if(const CStack * breaker = battle.battleGetStackByID(attackerId))
				hit.emplace_back(breaker, damage);
		lotsMysticBreaks.clear();
		lotsInjure(battle, nullptr, hit);
	}
	if(!stack || !target)
		return;
	const auto battleID = battle.getBattle()->getBattleID();

	lotsRunesAndMarks(battle, stack, target, targetCountBefore);

	// LotS class Reaver: Blood Pact - a hit may be followed by a free expert spell of the hero on the target
	if(const auto * reaver = battle.battleGetFightingHero(stack->unitSide()); reaver && reaver->hasBonusOfType(BonusType::LOTS_REAVER_SPELL)
		&& target->alive() && target->unitSide() != stack->unitSide() && target->getCount() <= targetCountBefore
		&& gameHandler->getRandomGenerator().nextInt(1, 100) <= reaver->valOfBonuses(BonusType::LOTS_REAVER_SPELL))
	{
		static const std::vector<SpellID> normal = {SpellID::MAGIC_ARROW, SpellID::MAGIC_ARROW, SpellID::ICE_BOLT, SpellID::LIGHTNING_BOLT, SpellID::FIREBALL,
			SpellID::CURSE, SpellID::WEAKNESS, SpellID::DISRUPTING_RAY, SpellID::SLOW, SpellID::POISON, SpellID::DISEASE};
		static const std::vector<SpellID> strong = {SpellID::LIGHTNING_BOLT, SpellID::IMPLOSION, SpellID::CHAIN_LIGHTNING, SpellID::INFERNO, SpellID::CURSE,
			SpellID::DISRUPTING_RAY, SpellID::SLOW, SpellID::BERSERK, SpellID::POISON, SpellID::METEOR_SHOWER, SpellID::METEOR_SHOWER};
		SpellID chosen = *RandomGeneratorUtil::nextItem(reaver->hasBonusOfType(BonusType::LOTS_REAVER_SPELL_UPGRADE) ? strong : normal, gameHandler->getRandomGenerator());
		// own units are spared: a spell that hits an area falls back to Lightning Bolt when an ally stands near the target
		if(chosen == SpellID::FIREBALL || chosen == SpellID::INFERNO || chosen == SpellID::METEOR_SHOWER || chosen == SpellID::CHAIN_LIGHTNING)
			for(const auto * ally : battle.battleGetUnitsIf([stack](const battle::Unit * u){ return u->alive() && !u->isGhost() && u->unitSide() == stack->unitSide(); }))
				if(BattleHex::getDistance(ally->getPosition(), target->getPosition()) <= 3)
					chosen = SpellID::LIGHTNING_BOLT;
		const CSpell * extra = chosen.toSpell();
		spells::BattleCast parameters(&battle, reaver, spells::Mode::PASSIVE, extra);
		parameters.setSpellLevel(3);
		spells::Target dest;
		dest.emplace_back(target);
		auto mechanics = extra->battleMechanics(&parameters);
		spells::detail::ProblemImpl problem;
		if(mechanics->canBeCastAt(dest, problem))
			parameters.cast(gameHandler->spellcastEnvironment(), dest);
	}

	// LotS class Death Call: hitting an enemy under a negative spell may let the hero cast once more (one unused extra cast at most)
	if(const auto * hero = battle.battleGetFightingHero(stack->unitSide()); hero && hero->hasBonusOfType(BonusType::LOTS_DEATH_CALL_RECAST)
		&& target->unitSide() != stack->unitSide()
		&& hero->valOfBonuses(BonusType::LOTS_EXTRA_CAST_PER_BATTLE) <= hero->valOfBonuses(BonusType::LOTS_EXTRA_CAST_USED)
		&& battle.battleCastSpells(stack->unitSide()) > 0)
	{
		bool cursed = false;
		for(const auto & active : target->activeSpells())
			if(const CSpell * sp = active.getSpellID().toSpell(); sp && sp->isNegative())
				cursed = true;
		if(cursed && gameHandler->getRandomGenerator().nextInt(1, 100) <= hero->valOfBonuses(BonusType::LOTS_DEATH_CALL_RECAST))
		{
			GiveBonus extra(GiveBonus::ETarget::OBJECT);
			extra.id = hero->id;
			extra.bonus = Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_EXTRA_CAST_PER_BATTLE, BonusSource::OTHER, 1, BonusSourceID());
			extra.bonus.stacking = "ALWAYS";
			gameHandler->sendAndApply(extra);
			lotsLog(battle, stack, "vcmi.lotsBattle.deathCallRecast");
		}
	}

	// LotS: LOTS_GUARD_STANCE - the defense of the stance is gone once the unit attacks
	if(stack->alive())
		lotsRemoveBonuses(battle, stack, Selector::source(BonusSource::OTHER, BonusSourceID(BonusCustomSource::lotsGuard)));

	// LotS: LOTS_SPELL_WHEN_HIT - the hit unit casts its spell on itself (Owl: Haste)
	if(target->alive() && target->hasBonusOfType(BonusType::LOTS_SPELL_WHEN_HIT))
	{
		for(const auto & bonus : *target->getBonusesOfType(BonusType::LOTS_SPELL_WHEN_HIT))
		{
			SpellID spellID = bonus->subtype.as<SpellID>();
			if(!spellID.hasValue())
				continue;
			const CSpell * spell = spellID.toSpell();
			spells::AbilityCaster caster(target, std::max(1, bonus->val));
			spells::Target spellTarget;
			spellTarget.emplace_back(target);
			spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
			auto m = spell->battleMechanics(&parameters);
			if(m->canBeCastAt(spellTarget))
				parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
		}
	}

	// Moon Slayer: all allied shooters shoot the target too
	if(stack->alive() && target->alive() && stack->hasBonusOfType(BonusType::LOTS_ALLIED_VOLLEY))
	{
		auto shooters = battle.battleGetUnitsIf([stack](const battle::Unit * unit)
		{
			return unit->alive() && unit->unitSide() == stack->unitSide() && unit->unitId() != stack->unitId() && !unit->isTurret();
		});
		for(const auto * unit : shooters)
		{
			const CStack * shooter = battle.battleGetStackByID(unit->unitId());
			if(shooter && target->alive() && shooter->canShoot() && battle.battleCanShoot(shooter, target->getPosition()))
				lotsMakeAttack(battle, shooter, target, 0, target->getPosition(), false, true, false);
		}
	}

	// Sword Saint: its summoned swords strike its target too
	if(stack->alive() && target->alive() && stack->hasBonusOfType(BonusType::LOTS_SUMMONS_JOIN_ATTACK))
	{
		for(const auto & bonus : *stack->getBonusesOfType(BonusType::LOTS_SUMMONS_JOIN_ATTACK))
		{
			CreatureID helperType = bonus->subtype.as<CreatureID>();
			auto helpers = battle.battleGetUnitsIf([stack, helperType](const battle::Unit * unit)
			{
				return unit->alive() && unit->unitSide() == stack->unitSide() && unit->creatureId() == helperType;
			});
			for(const auto * unit : helpers)
			{
				const CStack * helper = battle.battleGetStackByID(unit->unitId());
				if(!helper || !target->alive() || helper->hasBonusOfType(BonusType::NOT_ACTIVE))
					continue;
				// the sword first flies up to the target, then strikes; out of its reach it does not strike
				BattleHex stand = battle.lotsApproachHex(helper, target);
				if(!stand.isValid())
					continue;
				if(stand != helper->getPosition())
					moveStack(battle, helper->unitId(), stand);
				helper = battle.battleGetStackByID(unit->unitId());
				if(helper && helper->alive() && target->alive() && helper->getPosition() == stand)
					lotsMakeAttack(battle, helper, target, 0, target->getPosition(), false, false, false);
			}
		}
	}

	// Philosopher's Stone: allied units with LOTS_JOINS_ALLY_ATTACKS shoot the same target
	if(target->alive() && !stack->hasBonusOfType(BonusType::LOTS_JOINS_ALLY_ATTACKS))
	{
		auto joiners = battle.battleGetUnitsIf([stack](const battle::Unit * unit)
		{
			return unit->alive() && unit->unitSide() == stack->unitSide() && unit->unitId() != stack->unitId()
				&& unit->hasBonusOfType(BonusType::LOTS_JOINS_ALLY_ATTACKS);
		});
		for(const auto * unit : joiners)
		{
			const CStack * joiner = battle.battleGetStackByID(unit->unitId());
			if(joiner && target->alive() && joiner->canShoot() && battle.battleCanShoot(joiner, target->getPosition()))
				lotsMakeAttack(battle, joiner, target, 0, target->getPosition(), false, true, false);
		}
	}

	// Infernal Witch: the attack jumps to more enemy stacks, halving the damage each time
	std::vector<const CStack *> lotsHit = {target};
	if(stack->alive() && stack->hasBonusOfType(BonusType::LOTS_CHAIN_ATTACK))
	{
		const CStack * last = target;
		int percent = 100;
		for(int jump = 0; jump < stack->valOfBonuses(BonusType::LOTS_CHAIN_ATTACK); ++jump)
		{
			percent /= 2;
			const CStack * next = nullptr;
			int best = 1000;
			for(const auto * unit : battle.battleGetUnitsIf([stack](const battle::Unit * u) { return u->alive() && !u->isGhost() && !u->isTurret() && u->unitSide() != stack->unitSide(); }))
			{
				const CStack * candidate = battle.battleGetStackByID(unit->unitId());
				if(!candidate || vstd::contains(lotsHit, candidate))
					continue;
				int distance = BattleHex::getDistance(candidate->getPosition(), last->getPosition());
				if(distance < best)
				{
					best = distance;
					next = candidate;
				}
			}
			if(!next || percent <= 0)
				break;
			lotsInjure(battle, stack, {{next, lotsPartialDamage(battle, stack, next, percent)}});
			lotsHit.push_back(next);
			last = next;
		}
	}

	// Demon Rider, Infernal Witch: bleeding targets of the attack take fire damage equal to their bleeding
	if(stack->hasBonusOfType(BonusType::LOTS_BLEED_FIRE))
	{
		std::vector<std::pair<const CStack *, int64_t>> burned;
		for(const auto * unit : lotsHit)
			if(unit->alive() && unit->hasBonusOfType(BonusType::LOTS_BLEEDING))
				burned.emplace_back(unit, unit->valOfBonuses(BonusType::LOTS_BLEEDING));
		if(!burned.empty())
		{
			lotsInjure(battle, stack, burned);
			lotsLog(battle, stack, "vcmi.lotsBattle.bleedFire");
		}
	}

	// Arbiter, Proxy: all other bleeding enemies take val% of its damage
	if(stack->alive() && stack->hasBonusOfType(BonusType::LOTS_STRIKE_ALL_BLEEDING))
	{
		std::vector<std::pair<const CStack *, int64_t>> victims;
		for(const auto * unit : battle.battleGetUnitsIf([stack](const battle::Unit * u) { return u->alive() && u->unitSide() != stack->unitSide() && u->hasBonusOfType(BonusType::LOTS_BLEEDING); }))
		{
			const CStack * victim = battle.battleGetStackByID(unit->unitId());
			if(victim && victim != target)
				victims.emplace_back(victim, lotsPartialDamage(battle, stack, victim, stack->valOfBonuses(BonusType::LOTS_STRIKE_ALL_BLEEDING)));
		}
		if(!victims.empty())
		{
			lotsInjure(battle, stack, victims);
			lotsLog(battle, stack, "vcmi.lotsBattle.strikeBleeding");
		}
	}

	// Chaos Blader: attacks random other enemy stacks too (without retaliation)
	if(stack->alive() && stack->hasBonusOfType(BonusType::LOTS_RANDOM_EXTRA_TARGETS))
	{
		auto others = battle.battleGetUnitsIf([stack, target](const battle::Unit * unit)
		{
			return unit->alive() && !unit->isGhost() && !unit->isTurret() && unit->unitSide() != stack->unitSide() && unit->unitId() != target->unitId();
		});
		int count = stack->valOfBonuses(BonusType::LOTS_RANDOM_EXTRA_TARGETS);
		for(int i = 0; i < count && !others.empty() && stack->alive(); ++i)
		{
			auto index = gameHandler->getRandomGenerator().nextInt(0, static_cast<int>(others.size()) - 1);
			const CStack * extra = battle.battleGetStackByID(others[index]->unitId());
			others.erase(others.begin() + index);
			if(extra && extra->alive())
				lotsMakeAttack(battle, stack, extra, 0, extra->getPosition(), false, false, false);
		}
	}

	// Judge: a stack left with LOTS_EXECUTE% or less of its starting count dies at once, and the Judge acts again
	if(stack->alive() && target->alive() && stack->hasBonusOfType(BonusType::LOTS_EXECUTE)
		&& static_cast<int64_t>(target->getCount()) * 100 <= static_cast<int64_t>(stack->valOfBonuses(BonusType::LOTS_EXECUTE)) * target->unitBaseAmount())
	{
		StacksInjured killed;
		killed.battleID = battleID;
		BattleStackAttacked bsa;
		bsa.damageAmount = target->getAvailableHealth();
		bsa.stackAttacked = target->unitId();
		bsa.attackerID = stack->unitId();
		CStack::prepareAttacked(bsa, gameHandler->getRandomGenerator(), target->acquireState());
		killed.stacks.push_back(bsa);
		gameHandler->sendAndApply(killed);

		BattleLogMessage message;
		message.battleID = battleID;
		MetaString text;
		text.appendTextID("vcmi.lotsBattle.execute");
		stack->addNameReplacement(text);
		message.lines.push_back(text);
		gameHandler->sendAndApply(message);
	}

	// Judge: the extra move also follows when the attack itself wiped the whole stack out
	// LOTS_KILL_EXTRA_TURN (Grim Hippogryphs): the same extra move after annihilating a stack
	if(stack->alive() && (stack->hasBonusOfType(BonusType::LOTS_EXECUTE) || stack->hasBonusOfType(BonusType::LOTS_KILL_EXTRA_TURN)) && !target->alive() && targetCountBefore > 0
		&& !stack->hasBonusOfType(BonusType::LOTS_EXTRA_TURN))
	{
		SetStackEffect sse;
		sse.battleID = battleID;
		Bonus extraTurn(BonusDuration::N_TURNS, BonusType::LOTS_EXTRA_TURN, BonusSource::OTHER, 0, BonusSourceID());
		extraTurn.turnsRemain = 1;
		sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{extraTurn});
		gameHandler->sendAndApply(sse);
	}

	// Spectral Dragon: an enemy stack annihilated by its attack rises on its side
	if(!target->alive() && targetCountBefore > 0 && stack->hasBonusOfType(BonusType::LOTS_RAISE_KILLED) && !target->isClone()
		&& !target->hasBonusOfType(BonusType::SIEGE_WEAPON))
	{
		BattleHex hex = battle.getAvailableHex(target->creatureId().toCreature(), stack->unitSide(), target->getPosition().toInt());
		if(hex.isValid())
		{
			battle::UnitInfo info;
			info.id = battle.battleNextUnitId();
			info.count = targetCountBefore;
			info.type = target->creatureId();
			info.side = stack->unitSide();
			info.position = hex;
			info.summoned = true;
			BattleUnitsChanged add;
			add.battleID = battleID;
			add.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
			info.save(add.changedStacks.back().data);
			gameHandler->sendAndApply(add);

			BattleLogMessage message;
			message.battleID = battleID;
			MetaString text;
			text.appendTextID("vcmi.lotsBattle.raiseKilled");
			stack->addNameReplacement(text);
			message.lines.push_back(text);
			gameHandler->sendAndApply(message);
		}
	}

	// Arcana: charms (hypnotizes for 2 turns) a target with total health up to own total health * val% + addInfo
	if(stack->alive() && target->alive() && stack->hasBonusOfType(BonusType::LOTS_CHARM) && !target->hasBonusOfType(BonusType::HYPNOTIZED))
	{
		auto charm = stack->getBonus(Selector::type()(BonusType::LOTS_CHARM));
		int64_t limit = stack->getAvailableHealth() * charm->val / 100 + (charm->parameters ? charm->parameters->toNumber() : 0);
		if(target->getAvailableHealth() <= limit && !target->hasBonusOfType(BonusType::MIND_IMMUNITY))
		{
			SetStackEffect sse;
			sse.battleID = battleID;
			Bonus hypnotized(BonusDuration::N_TURNS, BonusType::HYPNOTIZED, BonusSource::SPELL_EFFECT, 0, BonusSourceID(SpellID(SpellID::HYPNOTIZE)));
			hypnotized.turnsRemain = 2;
			sse.toAdd.emplace_back(target->unitId(), std::vector<Bonus>{hypnotized});
			gameHandler->sendAndApply(sse);

			BattleLogMessage message;
			message.battleID = battleID;
			MetaString text;
			text.appendTextID("vcmi.lotsBattle.charm");
			stack->addNameReplacement(text);
			message.lines.push_back(text);
			gameHandler->sendAndApply(message);
		}
	}

	// Frost Rune (core:lotsRuneCycle): the target is slowed by 2 until the end of its next turn
	if(target->alive() && stack->valOfBonuses(BonusType::LOTS_RUNE) == 1 && !target->hasBonusOfType(BonusType::LOTS_UNSTOPPABLE))
	{
		SetStackEffect sse;
		sse.battleID = battleID;
		Bonus chill(BonusDuration::N_TURNS, BonusType::STACKS_SPEED, BonusSource::OTHER, -2, BonusSourceID());
		chill.turnsRemain = 2;
		sse.toAdd.emplace_back(target->unitId(), std::vector<Bonus>{chill});
		gameHandler->sendAndApply(sse);
	}

	// LotS: LOTS_CORPSE_EXPLOSION (Grim Reaper) - an annihilated enemy stack explodes and hurts the units around it
	if(!target->alive() && !target->isClone() && targetCountBefore > 0 && target->unitSide() != stack->unitSide()
		&& stack->hasBonusOfType(BonusType::LOTS_CORPSE_EXPLOSION))
	{
		int64_t damage = static_cast<int64_t>(targetCountBefore) * target->getMaxHealth() * stack->valOfBonuses(BonusType::LOTS_CORPSE_EXPLOSION) / 100;
		std::vector<std::pair<const CStack *, int64_t>> victims;
		std::set<uint32_t> seen;
		for(const auto & hex : target->getSurroundingHexes())
		{
			const CStack * unit = battle.battleGetStackByPos(hex, true);
			if(unit && unit->unitSide() == target->unitSide() && unit->unitId() != target->unitId() && seen.insert(unit->unitId()).second)
				victims.emplace_back(unit, damage);
		}
		if(damage > 0)
		{
			lotsAnimation(battle, stack, BonusType::LOTS_CORPSE_EXPLOSION, target->getPosition());
			lotsLog(battle, target, "vcmi.lotsBattle.corpseExplosion");
			lotsInjure(battle, stack, victims);
		}
	}

	// LotS: LOTS_SUNDER (Mace Soldiers) - the target loses Defense for the rest of the battle (cumulative)
	if(target->alive() && target->unitSide() != stack->unitSide() && stack->hasBonusOfType(BonusType::LOTS_SUNDER))
	{
		auto sunderSelector = Selector::source(BonusSource::OTHER, BonusSourceID(BonusCustomSource::lotsSunder));
		int lowered = 0;
		for(const auto & old : *target->getBonuses(sunderSelector))
			lowered += old->val;
		lowered -= stack->valOfBonuses(BonusType::LOTS_SUNDER);
		lotsRemoveBonuses(battle, target, sunderSelector);
		SetStackEffect sse;
		sse.battleID = battleID;
		Bonus sunder(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, lowered,
			BonusSourceID(BonusCustomSource::lotsSunder), BonusSubtypeID(PrimarySkill::DEFENSE));
		sse.toAdd.emplace_back(target->unitId(), std::vector<Bonus>{sunder});
		gameHandler->sendAndApply(sse);
		lotsLog(battle, target, "vcmi.lotsBattle.sunder");
	}

	// LotS: LOTS_ATTACK_SPELL_ENEMIES (White Dragon, "corrupt energy") - spells on the enemies next to the attacker
	if(stack->alive() && stack->hasBonusOfType(BonusType::LOTS_ATTACK_SPELL_ENEMIES))
	{
		std::vector<const battle::Unit *> enemies;
		for(const auto * unit : battle.battleAdjacentUnits(stack))
			if(unit->alive() && unit->unitSide() != stack->unitSide())
				enemies.push_back(unit);
		if(!enemies.empty())
		{
			lotsAnimation(battle, stack, BonusType::LOTS_ATTACK_SPELL_ENEMIES, BattleHex());
			auto bonuses = stack->getBonusesOfType(BonusType::LOTS_ATTACK_SPELL_ENEMIES);
			for(const auto & bonus : *bonuses)
			{
				const CSpell * spell = bonus->subtype.as<SpellID>().hasValue() ? bonus->subtype.as<SpellID>().toSpell() : nullptr;
				if(!spell)
					continue;
				for(const auto * enemy : enemies)
				{
					if(!enemy->alive())
						continue;
					spells::AbilityCaster caster(stack, std::clamp(bonus->val, 0, 3));
					spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
					spells::Target spellTarget;
					spellTarget.emplace_back(enemy);
					parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
				}
			}
		}
	}

	// LotS: LOTS_ATTACK_SPELL_RANDOM_ENEMY (Wasp Queen) - after attacking casts the spell on a random enemy unit
	if(stack->alive() && stack->hasBonusOfType(BonusType::LOTS_ATTACK_SPELL_RANDOM_ENEMY))
	{
		for(const auto & bonus : *stack->getBonusesOfType(BonusType::LOTS_ATTACK_SPELL_RANDOM_ENEMY))
		{
			const CSpell * spell = bonus->subtype.as<SpellID>().hasValue() ? bonus->subtype.as<SpellID>().toSpell() : nullptr;
			if(!spell)
				continue;
			auto enemies = battle.battleGetUnitsIf([stack](const battle::Unit * u)
			{
				return u->alive() && !u->isGhost() && !u->isTurret() && u->unitSide() != stack->unitSide();
			});
			if(enemies.empty())
				break;
			RandomGeneratorUtil::randomShuffle(enemies, gameHandler->getRandomGenerator());
			spells::AbilityCaster caster(stack, std::clamp(bonus->val, 0, 3));
			for(const battle::Unit * enemy : enemies)
			{
				spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
				spells::Target spellTarget;
				spellTarget.emplace_back(enemy);
				// a target the spell can't affect (an undead for the wasp swarm) is skipped for the next one
				if(!spell->battleMechanics(&parameters)->canBeCastAt(spellTarget))
					continue;
				parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
				break;
			}
		}
	}

	// LotS: LOTS_DESTROY_CORPSES (Reapers) - the annihilated stack cannot be resurrected
	if(!target->alive() && target->unitSide() != stack->unitSide() && stack->hasBonusOfType(BonusType::LOTS_DESTROY_CORPSES)
		&& !target->hasBonusOfType(BonusType::LOTS_CORPSE_DESTROYED))
	{
		SetStackEffect sse;
		sse.battleID = battleID;
		Bonus destroyed(BonusDuration::ONE_BATTLE, BonusType::LOTS_CORPSE_DESTROYED, BonusSource::OTHER, 1, BonusSourceID());
		sse.toAdd.emplace_back(target->unitId(), std::vector<Bonus>{destroyed});
		gameHandler->sendAndApply(sse);
		lotsLog(battle, target, "vcmi.lotsBattle.corpseDestroyed");

		// the corpse disappears from the battlefield (as after Transmutation; the losses still count)
		BattleUnitsChanged removeCorpse;
		removeCorpse.battleID = battleID;
		removeCorpse.changedStacks.emplace_back(target->unitId(), UnitChanges::EOperation::REMOVE);
		gameHandler->sendAndApply(removeCorpse);
		StacksInjured fakeEvent; // forces the client to play the pending animations
		fakeEvent.battleID = battleID;
		gameHandler->sendAndApply(fakeEvent);
	}

	// LotS: LOTS_SUMMON_WHEN_HIT (Bone / Ghost Golems) - the hit unit summons undead next to itself
	if(target->alive() && targetCountBefore > 0 && target->hasBonusOfType(BonusType::LOTS_SUMMON_WHEN_HIT))
	{
		auto options = target->getBonusesOfType(BonusType::LOTS_SUMMON_WHEN_HIT);
		std::vector<std::shared_ptr<const Bonus>> valid;
		for(const auto & bonus : *options)
			if(bonus->subtype.as<CreatureID>().hasValue() && bonus->val > 0)
				valid.push_back(bonus);
		if(!valid.empty())
		{
			const auto & chosen = valid[gameHandler->getRandomGenerator().nextInt(0, static_cast<int>(valid.size()) - 1)];
			CreatureID summonType = chosen->subtype.as<CreatureID>();
			int32_t amount = std::max(1, target->getCount() * chosen->val / 100);
			// on a free hex next to the hit unit, else the nearest free one
			BattleHex hex;
			const bool wide = summonType.toCreature()->isDoubleWide();
			for(const auto & near : target->getSurroundingHexes())
			{
				bool free = near.isAvailable();
				for(const auto & part : battle::Unit::getHexes(near, wide, target->unitSide()))
					if(!part.isAvailable() || battle.battleGetUnitByPos(part, true) || !battle.battleGetAllObstaclesOnPos(part, true).empty())
						free = false;
				if(free)
				{
					hex = near;
					break;
				}
			}
			if(!hex.isValid())
				hex = battle.getAvailableHex(summonType.toCreature(), target->unitSide(), target->getPosition().toInt());
			if(hex.isValid() && battle.battleGetUnitByPos(hex, true))
				hex = BattleHex();
			if(hex.isValid())
			{
				// the summoning animation first (where they appear), then the units fade in
				lotsAnimation(battle, target, BonusType::LOTS_SUMMON_WHEN_HIT, hex);
				battle::UnitInfo info;
				info.id = battle.battleNextUnitId();
				info.count = amount;
				info.type = summonType;
				info.side = target->unitSide();
				info.position = hex;
				info.summoned = true;
				BattleUnitsChanged add;
				add.battleID = battleID;
				add.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
				info.save(add.changedStacks.back().data);
				gameHandler->sendAndApply(add);
				{
					StacksInjured lotsFakeEvent; // forces the client to show the new unit (as after Transmutation)
					lotsFakeEvent.battleID = battle.getBattle()->getBattleID();
					gameHandler->sendAndApply(lotsFakeEvent);
				}
				lotsLog(battle, target, "vcmi.lotsBattle.summonWhenHit");
			}
		}
	}

	// Deep Worm: killed worms leave smaller worms
	if(target->hasBonusOfType(BonusType::LOTS_SPAWN_ON_DEATH) && targetCountBefore > target->getCount() && !target->isClone())
	{
		auto spawn = target->getBonus(Selector::type()(BonusType::LOTS_SPAWN_ON_DEATH));
		int32_t amount = (targetCountBefore - target->getCount()) * spawn->val / 100;
		CreatureID spawnType = spawn->subtype.as<CreatureID>();
		if(!spawnType.hasValue())
			amount = 0;
		BattleHex near = target->alive() ? target->getPosition() : target->getPosition();
		BattleHex hex = amount > 0 ? battle.getAvailableHex(spawnType.toCreature(), target->unitSide(), near.toInt()) : BattleHex();
		if(amount > 0 && hex.isValid())
		{
			battle::UnitInfo info;
			info.id = battle.battleNextUnitId();
			info.count = amount;
			info.type = spawnType;
			info.side = target->unitSide();
			info.position = hex;
			info.summoned = true;
			BattleUnitsChanged add;
			add.battleID = battleID;
			add.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
			info.save(add.changedStacks.back().data);
			gameHandler->sendAndApply(add);
			lotsLog(battle, target, "vcmi.lotsBattle.spawn");
		}
	}

	// Sasquatch: the target cannot retaliate for one turn
	if(target->alive() && stack->hasBonusOfType(BonusType::LOTS_NO_RETALIATION_AFTER_HIT))
	{
		SetStackEffect sse;
		sse.battleID = battleID;
		Bonus noRetaliation(BonusDuration::N_TURNS, BonusType::NO_RETALIATION, BonusSource::OTHER, 0, BonusSourceID());
		noRetaliation.turnsRemain = 1;
		sse.toAdd.emplace_back(target->unitId(), std::vector<Bonus>{noRetaliation});
		gameHandler->sendAndApply(sse);
	}
}

// LotS: LOTS_PRECISION_KILL - each shot also kills val% of the shooters' count in target creatures
// LotS: runes of Flame and Lightning (Highlands) and the mark of Anubis (Pavilion)

void BattleActionProcessor::lotsRunesAndMarks(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, int32_t targetCountBefore)
{
	const auto battleID = battle.getBattle()->getBattleID();

	// a marked unit hit by its enemies: the Rune of Lightning deals its damage again, the Rune of Flame burns the units around
	if(target->alive() && stack->unitSide() != target->unitSide())
	{
		int64_t lightning = target->valOfBonuses(BonusType::LOTS_LIGHTNING_RUNE_MARK);
		if(lightning > 0)
		{
			lotsInjure(battle, stack, {{target, lightning}});
			lotsLog(battle, target, "vcmi.lotsBattle.lightningRune");
		}
		int64_t flame = target->valOfBonuses(BonusType::LOTS_FLAME_RUNE_MARK);
		if(flame > 0)
		{
			std::vector<std::pair<const CStack *, int64_t>> victims;
			for(const auto * unit : battle.battleAdjacentUnits(target))
			{
				const CStack * near = battle.battleGetStackByID(unit->unitId());
				if(near && near->alive() && near->unitSide() == target->unitSide() && near->unitId() != target->unitId())
					victims.emplace_back(near, flame);
			}
			if(!victims.empty())
			{
				lotsInjure(battle, stack, victims);
				lotsLog(battle, target, "vcmi.lotsBattle.flameRune");
			}
		}
	}

	// the attacker inscribes its rune or mark (2 rounds; a new rune replaces the old one)
	if(stack->alive() && target->alive() && stack->unitSide() != target->unitSide())
	{
		auto inscribe = [&](BonusType runeType, BonusType markType)
		{
			int perCreature = stack->valOfBonuses(runeType);
			if(perCreature <= 0)
				return;
			lotsRemoveBonuses(battle, target, Selector::type()(markType));
			SetStackEffect sse;
			sse.battleID = battleID;
			Bonus mark(BonusDuration::N_TURNS, markType, BonusSource::OTHER, perCreature * stack->getCount(), BonusSourceID());
			mark.turnsRemain = 2;
			sse.toAdd.emplace_back(target->unitId(), std::vector<Bonus>{mark});
			gameHandler->sendAndApply(sse);
		};
		inscribe(BonusType::LOTS_RUNE_OF_FLAME, BonusType::LOTS_FLAME_RUNE_MARK);
		inscribe(BonusType::LOTS_RUNE_OF_LIGHTNING, BonusType::LOTS_LIGHTNING_RUNE_MARK);

		if(stack->hasBonusOfType(BonusType::LOTS_ANUBIS_MARK) && !target->hasBonusOfType(BonusType::LOTS_ANUBIS_MARKED)
			&& !target->hasBonusOfType(BonusType::SIEGE_WEAPON))
		{
			SetStackEffect sse;
			sse.battleID = battleID;
			Bonus mark(BonusDuration::ONE_BATTLE, BonusType::LOTS_ANUBIS_MARKED, BonusSource::OTHER, 1, BonusSourceID(),
				stack->getBonus(Selector::type()(BonusType::LOTS_ANUBIS_MARK))->subtype);
			sse.toAdd.emplace_back(target->unitId(), std::vector<Bonus>{mark});
			gameHandler->sendAndApply(sse);
			lotsLog(battle, target, "vcmi.lotsBattle.anubisMark");
		}
	}

	// a marked stack annihilated by its enemies rises as mummies (by health) on their side
	if(!target->alive() && targetCountBefore > 0 && target->hasBonusOfType(BonusType::LOTS_ANUBIS_MARKED) && !target->isClone()
		&& stack->unitSide() != target->unitSide())
	{
		CreatureID riseAs = target->getBonus(Selector::type()(BonusType::LOTS_ANUBIS_MARKED))->subtype.as<CreatureID>();
		if(!riseAs.hasValue())
			return;
		int64_t health = static_cast<int64_t>(targetCountBefore) * target->getMaxHealth();
		int32_t count = static_cast<int32_t>(std::max<int64_t>(1, health / std::max<int32_t>(1, riseAs.toCreature()->getMaxHealth())));
		BattleHex hex = battle.getAvailableHex(riseAs.toCreature(), stack->unitSide(), target->getPosition().toInt());
		if(!hex.isValid())
			return;
		battle::UnitInfo info;
		info.id = battle.battleNextUnitId();
		info.count = count;
		info.type = riseAs;
		info.side = stack->unitSide();
		info.position = hex;
		info.summoned = true;
		BattleUnitsChanged add;
		add.battleID = battleID;
		add.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
		info.save(add.changedStacks.back().data);
		gameHandler->sendAndApply(add);
		lotsLog(battle, target, "vcmi.lotsBattle.anubisRise");
	}
}

// LotS: LOTS_ALLY_SPELL_ON_SHOT - after a shot, a chance to cast the spell on every allied unit (Priestess: Cure, Shield)

void BattleActionProcessor::lotsAllySpellOnShot(const CBattleInfoCallback & battle, const CStack * stack)
{
	if(!stack || !stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_ALLY_SPELL_ON_SHOT))
		return;
	for(const auto & bonus : *stack->getBonusesOfType(BonusType::LOTS_ALLY_SPELL_ON_SHOT))
	{
		SpellID spellID = bonus->subtype.as<SpellID>();
		if(!spellID.hasValue() || gameHandler->getRandomGenerator().nextInt(1, 100) > bonus->val)
			continue;
		const CSpell * spell = spellID.toSpell();
		auto allies = battle.battleGetUnitsIf([stack](const battle::Unit * unit)
		{
			return unit->alive() && unit->unitSide() == stack->unitSide() && !unit->isTurret();
		});
		for(const auto * ally : allies)
		{
			spells::AbilityCaster caster(stack, 3);
			spells::Target spellTarget;
			spellTarget.emplace_back(ally);
			spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
			parameters.setSpellLevel(1);
			auto m = spell->battleMechanics(&parameters);
			if(m->canBeCastAt(spellTarget))
				parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
		}
		lotsLog(battle, stack, "vcmi.lotsBattle.allySpell");
	}
}

// LotS: LOTS_TELEPORT_TO_SHOOTER - a shot unit moves next to the shooter (Silence)

void BattleActionProcessor::lotsTeleportToShooter(const CBattleInfoCallback & battle, const CStack * shooter, const CStack * target)
{
	if(!shooter || !target || !shooter->alive() || !target->alive() || !target->hasBonusOfType(BonusType::LOTS_TELEPORT_TO_SHOOTER))
		return;
	BattleHex destination;
	for(const auto & hex : shooter->getSurroundingHexes())
	{
		if(!hex.isAvailable())
			continue;
		BattleHex found = battle.getAvailableHex(target->creatureId().toCreature(), target->unitSide(), hex.toInt());
		if(found.isValid() && BattleHex::getDistance(found, shooter->getPosition()) <= 2)
		{
			destination = found;
			break;
		}
	}
	if(!destination.isValid() || destination == target->getPosition())
		return;
	BattleStackMoved move;
	move.battleID = battle.getBattle()->getBattleID();
	move.stack = target->unitId();
	move.tilesToMove.insert(destination);
	move.teleporting = true;
	gameHandler->sendAndApply(move);
	lotsLog(battle, target, "vcmi.lotsBattle.teleportToShooter");
}


void BattleActionProcessor::lotsPrecisionShot(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target)
{
	if(!stack || !target || !stack->alive() || !target->alive() || !stack->hasBonusOfType(BonusType::LOTS_PRECISION_KILL))
		return;
	int64_t scaled = static_cast<int64_t>(stack->getCount()) * stack->valOfBonuses(BonusType::LOTS_PRECISION_KILL);
	int64_t kills = scaled / 100;
	if(gameHandler->getRandomGenerator().nextInt(0, 99) < scaled % 100)
		kills++;
	if(kills <= 0)
		return;
	int64_t damage = kills >= target->getCount() ? target->getAvailableHealth()
		: target->getFirstHPleft() + (kills - 1) * static_cast<int64_t>(target->getMaxHealth());
	lotsInjure(battle, stack, {{target, damage}});
	lotsLog(battle, stack, "vcmi.lotsBattle.precision");
}

// LotS: LOTS_STORM_ON_ACTION - the spell of the bonus is cast at the unit's marked hex (LOTS_MARKED_HEX)

void BattleActionProcessor::lotsStormOnAction(const CBattleInfoCallback & battle, const CStack * stack)
{
	if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_STORM_ON_ACTION) || !stack->hasBonusOfType(BonusType::LOTS_MARKED_HEX))
		return;
	BattleHex hex(stack->valOfBonuses(BonusType::LOTS_MARKED_HEX) - 1);
	if(!hex.isValid())
		return;
	auto bonus = stack->getBonus(Selector::type()(BonusType::LOTS_STORM_ON_ACTION));
	if(!bonus || !bonus->subtype.as<SpellID>().hasValue())
		return;
	const CSpell * spell = bonus->subtype.as<SpellID>().toSpell();
	if(!spell)
		return;
	spells::AbilityCaster caster(stack, bonus->val);
	spells::Target spellTarget;
	spellTarget.emplace_back(hex);
	spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
	auto m = spell->battleMechanics(&parameters);
	if(m->canBeCastAt(spellTarget))
		parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
}

// LotS: LOTS_RANDOM_SPELL_AFTER_SHOT - after a shot one of the unit's spells, chosen at random, is cast at the target

void BattleActionProcessor::lotsRandomSpellAfterShot(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target)
{
	if(!stack || !target || !stack->alive() || !target->alive() || !stack->hasBonusOfType(BonusType::LOTS_RANDOM_SPELL_AFTER_SHOT))
		return;
	auto bonuses = stack->getBonusesOfType(BonusType::LOTS_RANDOM_SPELL_AFTER_SHOT);
	if(bonuses->empty())
		return;
	auto bonus = (*bonuses)[gameHandler->getRandomGenerator().nextInt(0, static_cast<int>(bonuses->size()) - 1)];
	if(!bonus->subtype.as<SpellID>().hasValue())
		return;
	const CSpell * spell = bonus->subtype.as<SpellID>().toSpell();
	if(!spell)
		return;

	spells::AbilityCaster caster(stack, bonus->val);
	spells::Target spellTarget;
	spellTarget.emplace_back(target);
	spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
	auto m = spell->battleMechanics(&parameters);
	if(m->canBeCastAt(spellTarget))
		parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
}

// LotS: LOTS_HIT_CLONE - once per turn, an attacked unit that survives leaves a clone where it stood
// and moves to a random free place of the battlefield

void BattleActionProcessor::lotsHitClone(const CBattleInfoCallback & battle, const CStack * stack)
{
	if(!stack || !stack->alive() || stack->isClone() || !stack->hasBonusOfType(BonusType::LOTS_HIT_CLONE)
		|| stack->hasBonusOfType(BonusType::LOTS_HIT_CLONE_USED))
		return;

	const BattleHex oldPosition = stack->getPosition();
	BattleHex newPosition = BattleHex::INVALID;
	for(int attempt = 0; attempt < 20 && !newPosition.isValid(); ++attempt)
	{
		BattleHex wanted(gameHandler->getRandomGenerator().nextInt(0, GameConstants::BFIELD_SIZE - 1));
		if(!wanted.isAvailable())
			continue;
		BattleHex found = battle.getAvailableHex(stack->creatureId().toCreature(), stack->unitSide(), wanted.toInt());
		if(found.isValid() && found != oldPosition)
			newPosition = found;
	}
	if(!newPosition.isValid())
		return;

	const auto battleID = battle.getBattle()->getBattleID();

	// the unit can do it only once this turn
	SetStackEffect used;
	used.battleID = battleID;
	Bonus usedTag(BonusDuration::N_TURNS, BonusType::LOTS_HIT_CLONE_USED, BonusSource::OTHER, 0, BonusSourceID());
	usedTag.turnsRemain = 1;
	used.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{usedTag});
	gameHandler->sendAndApply(used);

	BattleStackMoved move;
	move.battleID = battleID;
	move.stack = stack->unitId();
	move.tilesToMove.insert(newPosition);
	move.teleporting = true;
	gameHandler->sendAndApply(move);

	// the clone (dies from any damage, disappears after the battle)
	auto unitId = battle.battleNextUnitId();
	battle::UnitInfo info;
	info.id = unitId;
	info.count = stack->getCount();
	info.type = stack->creatureId();
	info.side = stack->unitSide();
	info.position = oldPosition;
	info.summoned = true;

	BattleUnitsChanged add;
	add.battleID = battleID;
	add.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
	info.save(add.changedStacks.back().data);
	gameHandler->sendAndApply(add);

	const auto * cloneUnit = battle.battleGetUnitByID(unitId);
	if(cloneUnit)
	{
		BattleUnitsChanged flags;
		flags.battleID = battleID;
		auto cloneState = cloneUnit->acquireState();
		cloneState->cloned = true;
		flags.changedStacks.emplace_back(cloneState->unitId(), UnitChanges::EOperation::UPDATE);
		flags.changedStacks.back().data = cloneState->save();
		gameHandler->sendAndApply(flags);

		// LotS: the clone of the Evil Sorceress stays 5 rounds (a clone without the marker vanishes after one)
		SetStackEffect lifetime;
		lifetime.battleID = battleID;
		Bonus marker(BonusDuration::N_TURNS, BonusType::NONE, BonusSource::SPELL_EFFECT, 0, BonusSourceID(SpellID(SpellID::CLONE)));
		marker.turnsRemain = 5;
		lifetime.toAdd.emplace_back(cloneState->unitId(), std::vector<Bonus>{marker});
		gameHandler->sendAndApply(lifetime);
	}

	BattleLogMessage message;
	message.battleID = battleID;
	MetaString text;
	text.appendTextID("vcmi.lotsBattle.hitClone");
	stack->addNameReplacement(text);
	message.lines.push_back(text);
	gameHandler->sendAndApply(message);

	StacksInjured fakeEvent; // forces the client to show the clone (as after Transmutation)
	fakeEvent.battleID = battleID;
	gameHandler->sendAndApply(fakeEvent);
}


void BattleActionProcessor::lotsMoveClone(const CBattleInfoCallback & battle, const CStack * stack, BattleHex startHex)
{
	if(!startHex.isValid() || stack->getPosition() == startHex || battle.battleGetUnitByPos(startHex, true))
		return;
	if(battle.battleTacticDist()) // no clone left behind in the tactics phase
		return;
	int limit = stack->valOfBonuses(BonusType::LOTS_MOVE_CLONE);
	int used = stack->valOfBonuses(BonusType::LOTS_MOVE_CLONE_USED);
	if(limit > 0 && used >= limit)
		return;

	const auto battleID = battle.getBattle()->getBattleID();
	if(limit > 0)
	{
		SetStackEffect count;
		count.battleID = battleID;
		Bonus usedTag(BonusDuration::ONE_BATTLE, BonusType::LOTS_MOVE_CLONE_USED, BonusSource::OTHER, 1, BonusSourceID());
		count.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{usedTag});
		gameHandler->sendAndApply(count);
	}

	// the clone (dies from any damage, disappears after the battle)
	auto unitId = battle.battleNextUnitId();
	battle::UnitInfo info;
	info.id = unitId;
	info.count = std::max(1, stack->getCount());
	info.type = stack->creatureId();
	info.side = stack->unitSide();
	info.position = startHex;
	info.summoned = true;

	BattleUnitsChanged add;
	add.battleID = battleID;
	add.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
	info.save(add.changedStacks.back().data);
	gameHandler->sendAndApply(add);

	if(const auto * cloneUnit = battle.battleGetUnitByID(unitId))
	{
		BattleUnitsChanged flags;
		flags.battleID = battleID;
		auto cloneState = cloneUnit->acquireState();
		cloneState->cloned = true;
		flags.changedStacks.emplace_back(cloneState->unitId(), UnitChanges::EOperation::UPDATE);
		flags.changedStacks.back().data = cloneState->save();
		gameHandler->sendAndApply(flags);

		// LotS: the clone of the Apparitions stays until it takes damage (clones die from any damage)
		SetStackEffect lifetime;
		lifetime.battleID = battleID;
		Bonus marker(BonusDuration::ONE_BATTLE, BonusType::NONE, BonusSource::SPELL_EFFECT, 0, BonusSourceID(SpellID(SpellID::CLONE)));
		lifetime.toAdd.emplace_back(cloneState->unitId(), std::vector<Bonus>{marker});
		gameHandler->sendAndApply(lifetime);
	}
{
	StacksInjured lotsFakeEvent; // forces the client to show the new unit (as after Transmutation)
	lotsFakeEvent.battleID = battle.getBattle()->getBattleID();
	gameHandler->sendAndApply(lotsFakeEvent);
}
	lotsLog(battle, stack, "vcmi.lotsBattle.moveClone");
}

// LotS: LOTS_BOMBARD (Stingers / Demolishers, shots) and LOTS_ROW_BOMBARD (Dreadnoughts / Juggernauts, melee):
// enemies around the target, or in its row(s), take a fixed damage per creature of the attacker

void BattleActionProcessor::lotsBombard(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target, bool shot)
{
	if(!stack || !target || stack->getCount() <= 0)
		return;
	const bool area = shot && stack->hasBonusOfType(BonusType::LOTS_BOMBARD);
	const bool row = !shot && stack->hasBonusOfType(BonusType::LOTS_ROW_BOMBARD);
	if(!area && !row)
		return;
	int rows = 0;
	int64_t perCreature = 0;
	if(area)
		perCreature = stack->valOfBonuses(BonusType::LOTS_BOMBARD);
	else
	{
		auto bonus = stack->getBonus(Selector::type()(BonusType::LOTS_ROW_BOMBARD));
		perCreature = bonus->val;
		rows = bonus->parameters ? std::max(0, bonus->parameters->toNumber()) : 0;
	}
	const int64_t damage = perCreature * stack->getCount();
	const BattleHex center = target->getPosition();
	std::vector<std::pair<const CStack *, int64_t>> victims;
	for(const auto * unit : battle.battleGetAllStacks(false))
	{
		if(!unit->alive() || unit->unitId() == target->unitId() || unit->unitSide() == stack->unitSide() || unit->isTurret())
			continue;
		bool hit = false;
		for(const auto & hex : unit->getHexes())
		{
			if(area ? BattleHex::getDistance(hex, center) <= 2 : std::abs(hex.getY() - center.getY()) <= rows)
				hit = true;
		}
		if(hit)
			victims.emplace_back(unit, damage);
	}
	if(damage > 0 && !victims.empty())
	{
		const BonusType kind = area ? BonusType::LOTS_BOMBARD : BonusType::LOTS_ROW_BOMBARD;
		lotsAnimation(battle, stack, kind, center);
		for(const auto & victim : victims)
			lotsAnimation(battle, stack, kind, victim.first->getPosition());
		lotsLog(battle, stack, "vcmi.lotsBattle.bombard");
		lotsInjure(battle, stack, victims);
	}
}

// LotS: LOTS_HIT_SHIELD - the first hits of a battle deal no damage; every absorbed hit uses one charge

void BattleActionProcessor::lotsSetShield(const CBattleInfoCallback & battle, uint32_t unitId, int64_t points) const
{
	const CStack * unit = battle.battleGetStackByID(unitId, false);
	if(!unit)
		return;
	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	std::vector<Bonus> old;
	for(const auto & bonus : *unit->getBonusesOfType(BonusType::LOTS_SHIELD))
		if(bonus->source == BonusSource::OTHER)
			old.push_back(*bonus);
	if(!old.empty())
	{
		sse.toRemove.emplace_back(unitId, old);
		gameHandler->sendAndApply(sse);
	}
	if(points > 0)
	{
		SetStackEffect add;
		add.battleID = battle.getBattle()->getBattleID();
		Bonus shield(BonusDuration::ONE_BATTLE, BonusType::LOTS_SHIELD, BonusSource::OTHER, static_cast<si32>(std::min<int64_t>(points, 1000000000)), BonusSourceID());
		add.toAdd.emplace_back(unitId, std::vector<Bonus>{shield});
		gameHandler->sendAndApply(add);
	}
}


void BattleActionProcessor::lotsAbsorbHit(const CBattleInfoCallback & battle, const CStack * def, BattleStackAttacked & bsa) const
{
	// LotS: LOTS_BLOCK_NEXT_ATTACK (after LOTS_DEFEND_BLOCK) - the attack is withstood
	if(bsa.damageAmount > 0 && def->hasBonusOfType(BonusType::LOTS_BLOCK_NEXT_ATTACK))
	{
		bsa.damageAmount = 0;
		lotsRemoveBonuses(battle, def, Selector::type()(BonusType::LOTS_BLOCK_NEXT_ATTACK));
		lotsLog(battle, def, "vcmi.lotsBattle.blockAttack");
		if(const auto * mystic = battle.battleGetFightingHero(def->unitSide()); mystic && mystic->hasBonusOfType(BonusType::LOTS_MYSTIC_PROTECTION))
			lotsMysticBreaks.emplace_back(bsa.attackerID, static_cast<int64_t>(mystic->valOfBonuses(BonusType::LOTS_MYSTIC_PROTECTION)) * std::max(1, mystic->getPrimSkillLevel(PrimarySkill::SPELL_POWER)));
		return;
	}

	// LotS: LOTS_EVADE - the attack hits only a shadow
	if(bsa.damageAmount > 0 && def->hasBonusOfType(BonusType::LOTS_EVADE)
		&& gameHandler->getRandomGenerator().nextInt(1, 100) <= def->valOfBonuses(BonusType::LOTS_EVADE))
	{
		bsa.damageAmount = 0;
		lotsAnimation(battle, def, BonusType::LOTS_EVADE, BattleHex());
		lotsLog(battle, def, "vcmi.lotsBattle.evade");
		return;
	}

	// LotS: LOTS_PARTIAL_BLOCK (War Banner) - val% chance to block half of the damage
	if(bsa.damageAmount > 1 && def->hasBonusOfType(BonusType::LOTS_PARTIAL_BLOCK)
		&& gameHandler->getRandomGenerator().nextInt(1, 100) <= def->valOfBonuses(BonusType::LOTS_PARTIAL_BLOCK))
	{
		bsa.damageAmount /= 2;
		lotsLog(battle, def, "vcmi.lotsBattle.partialBlock");
	}

	// LotS: LOTS_SHIELD - shield points absorb the damage of attacks
	if(bsa.damageAmount > 0 && def->hasBonusOfType(BonusType::LOTS_SHIELD))
	{
		int64_t shield = def->valOfBonuses(BonusType::LOTS_SHIELD);
		int64_t absorbed = std::min<int64_t>(shield, bsa.damageAmount);
		if(absorbed > 0)
		{
			bsa.damageAmount -= absorbed;
			lotsSetShield(battle, def->unitId(), shield - absorbed);

			BattleLogMessage message;
			message.battleID = battle.getBattle()->getBattleID();
			MetaString text;
			text.appendTextID("vcmi.lotsBattle.shieldAbsorb");
			def->addNameReplacement(text);
			text.replaceNumber(absorbed);
			text.replaceNumber(shield - absorbed);
			message.lines.push_back(text);
			gameHandler->sendAndApply(message);
		}
	}

	// LotS: LOTS_HARDEN - every hit taken this round makes the next ones weaker (Sapphire/Emerald Dragons)
	if(bsa.damageAmount > 0 && def->hasBonusOfType(BonusType::LOTS_HARDEN))
	{
		int cut = std::clamp(def->valOfBonuses(BonusType::LOTS_HARDENED), 0, 100);
		if(cut > 0)
			bsa.damageAmount -= bsa.damageAmount * cut / 100;
		int next = std::min(100, cut + def->valOfBonuses(BonusType::LOTS_HARDEN));
		lotsRemoveBonuses(battle, def, Selector::type()(BonusType::LOTS_HARDENED));
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus hardened(BonusDuration::N_TURNS, BonusType::LOTS_HARDENED, BonusSource::OTHER, next, BonusSourceID());
		hardened.turnsRemain = 1;
		sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{hardened});
		gameHandler->sendAndApply(sse);

		BattleLogMessage message;
		message.battleID = battle.getBattle()->getBattleID();
		MetaString text;
		text.appendTextID(cut > 0 ? "vcmi.lotsBattle.hardenCut" : "vcmi.lotsBattle.harden");
		def->addNameReplacement(text);
		if(cut > 0)
			text.replaceNumber(cut);
		text.replaceNumber(next);
		message.lines.push_back(text);
		gameHandler->sendAndApply(message);
	}

	// LotS class Slayer: Dark Ritual - the marked enemy takes the damage dealt to the other enemies
	if(bsa.damageAmount > 0 && !def->hasBonusOfType(BonusType::LOTS_RITUAL_MARK))
	{
		const BattleSide enemySide = def->unitSide() == BattleSide::ATTACKER ? BattleSide::DEFENDER : BattleSide::ATTACKER;
		if(const auto * slayer = battle.battleGetFightingHero(enemySide); slayer && slayer->hasBonusOfType(BonusType::LOTS_DARK_RITUAL))
			for(const auto * marked : battle.battleGetUnitsIf([](const battle::Unit * u){ return u->alive() && u->hasBonusOfType(BonusType::LOTS_RITUAL_MARK); }))
				if(marked->unitSide() == def->unitSide())
					lotsRitualEchoes.emplace_back(marked->unitId(), bsa.damageAmount);
	}

	if(bsa.damageAmount <= 0 || !def->hasBonusOfType(BonusType::LOTS_HIT_SHIELD))
		return;
	int charges = def->valOfBonuses(BonusType::LOTS_HIT_SHIELD) - def->valOfBonuses(BonusType::LOTS_HIT_SHIELD_USED);
	if(charges <= 0)
		return;

	bsa.damageAmount = 0;

	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	Bonus used(BonusDuration::ONE_BATTLE, BonusType::LOTS_HIT_SHIELD_USED, BonusSource::OTHER, 1, BonusSourceID());
	sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{used});
	gameHandler->sendAndApply(sse);

	BattleLogMessage message;
	message.battleID = battle.getBattle()->getBattleID();
	MetaString text;
	text.appendTextID("vcmi.lotsBattle.hitShield");
	def->addNameReplacement(text);
	text.replaceNumber(charges - 1);
	message.lines.push_back(text);
	gameHandler->sendAndApply(message);
}


void BattleActionProcessor::lotsBallistaFollowup(const CBattleInfoCallback & battle, const CStack * stack, const CStack * target)
{
	if(!stack || !target || !target->alive() || stack->hasBonusOfType(BonusType::SIEGE_WEAPON))
		return;
	const CGHeroInstance * hero = battle.battleGetFightingHero(stack->unitSide());
	if(!hero || !hero->hasBonusOfType(BonusType::LOTS_BALLISTA_FOLLOWUP))
		return;
	for(const auto * unit : battle.battleGetAllStacks(false))
	{
		if(!unit->alive() || unit->unitSide() != stack->unitSide() || !unit->hasBonusOfType(BonusType::SIEGE_WEAPON)
			|| !unit->hasBonusOfType(BonusType::SHOOTER) || unit->hasBonusOfType(BonusType::CATAPULT) || unit->hasBonusOfType(BonusType::HEALER))
			continue;
		lotsMakeAttack(battle, unit, target, 0, target->getPosition(), true, true, false);
		return;
	}
}

void BattleActionProcessor::lotsModifyHit(const CBattleInfoCallback & battle, BattleAttack & bat, std::shared_ptr<battle::CUnitState> attackerState, const CStack * def, BattleStackAttacked & bsa, bool secondary) const
{
	// LotS: LOTS_SPELL_ABSORB - the stored spell damage is released by the next melee attack (not a retaliation)
	if(!bat.shot() && !bat.counter() && !secondary && attackerState->hasBonusOfType(BonusType::LOTS_SPELL_ABSORB_STORED))
		bsa.damageAmount += attackerState->valOfBonuses(BonusType::LOTS_SPELL_ABSORB_STORED);
	// LotS: LOTS_METAL_MEMORY (Orichalcum Praetorian) - every further hit from the same enemy unit deals val% less, up to 3*val%
	if(def->hasBonusOfType(BonusType::LOTS_METAL_MEMORY) && def->unitSide() != attackerState->unitSide())
	{
		int hits = 0;
		for(const auto & b : *def->getBonusesOfType(BonusType::LOTS_METAL_MEMORY_HIT))
			hits += b->val == static_cast<int>(attackerState->unitId()) + 1 ? 1 : 0;
		const int step = def->valOfBonuses(BonusType::LOTS_METAL_MEMORY);
		const int cut = std::min(3 * step, hits * step);
		bsa.damageAmount -= bsa.damageAmount * cut / 100;
	}
	// LotS: LOTS_PREY_TRACKING - +LOTS_PREY_STACKS% against the prey of the hunter
	if(attackerState->hasBonusOfType(BonusType::LOTS_PREY_TRACKING))
	{
		bool prey = false;
		for(const auto & b : *def->getBonusesOfType(BonusType::LOTS_PREY_MARK))
			prey = prey || b->val == static_cast<int>(attackerState->unitId()) + 1;
		if(prey)
			bsa.damageAmount += bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_PREY_STACKS) / 100;
	}
	// LotS: LOTS_DEFERRED_SUFFERING (Dai Viet turtles) - part of the damage of an adjacent ally is dealt over 3 rounds
	if(bsa.damageAmount > 0)
	{
		int deferred = 0;
		for(const auto * one : battle.battleAdjacentUnits(def))
			if(one->alive() && one->unitSide() == def->unitSide() && one->unitId() != def->unitId())
				vstd::amax(deferred, one->valOfBonuses(BonusType::LOTS_DEFERRED_SUFFERING));
		vstd::abetween(deferred, 0, 100);
		const int64_t cut = bsa.damageAmount * deferred / 100;
		if(cut >= 3)
		{
			bsa.damageAmount -= cut;
			static int deferredCounter = 0;
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			// dealt at the start of the next 3 rounds (BattleFlowProcessor::lotsDeferredDamage counts them down)
			Bonus pain(BonusDuration::ONE_BATTLE, BonusType::LOTS_DEFERRED_DAMAGE, BonusSource::OTHER, static_cast<int>(cut / 3), BonusSourceID());
			pain.stacking = "lotsDeferred" + std::to_string(++deferredCounter) + "_r3"; // every deferred blow counts
			sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{pain});
			gameHandler->sendAndApply(sse);
		}
	}
	// LotS: LOTS_POINT_BLANK - shots at targets within 4 hexes deal +val% damage
	if(bat.shot() && attackerState->hasBonusOfType(BonusType::LOTS_POINT_BLANK)
		&& BattleHex::getDistance(attackerState->getPosition(), def->getPosition()) <= 4)
		bsa.damageAmount += bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_POINT_BLANK) / 100;
	// LotS: LOTS_ARROW_SHIELD_AURA (Forge shieldmen) - less damage from shots for the unit and its neighbours
	if(bat.shot())
	{
		int shield = def->valOfBonuses(BonusType::LOTS_ARROW_SHIELD_AURA);
		for(const auto * one : battle.battleAdjacentUnits(def))
			if(one->unitSide() == def->unitSide() && one->alive())
				vstd::amax(shield, one->valOfBonuses(BonusType::LOTS_ARROW_SHIELD_AURA));
		vstd::abetween(shield, 0, 100);
		if(shield > 0)
			bsa.damageAmount -= bsa.damageAmount * shield / 100;
	}
	// LotS: LOTS_LONG_SHOT - shots deal +val% damage per hex of distance
	if(bat.shot() && attackerState->hasBonusOfType(BonusType::LOTS_LONG_SHOT))
		bsa.damageAmount += bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_LONG_SHOT)
			* BattleHex::getDistance(attackerState->getPosition(), def->getPosition()) / 100;
	// LotS: LOTS_REVENGE - more damage against the enemy that hit the unit most recently
	if(attackerState->hasBonusOfType(BonusType::LOTS_REVENGE)
		&& attackerState->valOfBonuses(BonusType::LOTS_REVENGE_TARGET) == static_cast<int>(def->unitId()) + 1)
	{
		bsa.damageAmount += bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_REVENGE) / 100;
		if(const CStack * avenger = battle.battleGetStackByID(attackerState->unitId(), false))
		{
			lotsAnimation(battle, avenger, BonusType::LOTS_REVENGE, def->getPosition());
			lotsLog(battle, avenger, "vcmi.lotsBattle.revenge");
		}
	}
	// LotS: LOTS_CHAMPION_CHARGE - the units behind the target take only part of the damage
	if(secondary && attackerState->hasBonusOfType(BonusType::LOTS_CHAMPION_CHARGE))
		bsa.damageAmount = bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_CHAMPION_CHARGE) / 100;
	// LotS: LOTS_EXECUTIONER - more damage against units below half of their starting count
	if(attackerState->hasBonusOfType(BonusType::LOTS_EXECUTIONER) && def->unitBaseAmount() > 0
		&& def->getCount() * 2 < def->unitBaseAmount())
		bsa.damageAmount += bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_EXECUTIONER) / 100;
	// LotS: LOTS_ADAPTATION - resistance to this attacker grows with every attack it made on the unit
	if(def->hasBonusOfType(BonusType::LOTS_ADAPTATION) && attackerState->unitSide() != def->unitSide())
	{
		auto adaptation = def->getBonus(Selector::type()(BonusType::LOTS_ADAPTATION));
		int cap = 50;
		if(adaptation && adaptation->parameters)
		{
			try { cap = adaptation->parameters->toNumber(); } catch(...) {}
		}
		const int mark = static_cast<int>(attackerState->unitId()) + 1;
		int hits = 0;
		for(const auto & b : *def->getBonuses(Selector::type()(BonusType::LOTS_ADAPTED)))
			if(b->val == mark)
				++hits;
		const int resist = std::min(cap, hits * (adaptation ? adaptation->val : 5));
		if(resist > 0)
			bsa.damageAmount -= bsa.damageAmount * resist / 100;
		if(resist < cap)
		{
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			Bonus tag(BonusDuration::ONE_BATTLE, BonusType::LOTS_ADAPTED, BonusSource::OTHER, mark, BonusSourceID());
			tag.stacking = "lotsAdapted" + std::to_string(mark) + "_" + std::to_string(hits + 1); // every marker counts
			sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{tag});
			gameHandler->sendAndApply(sse);
		}
	}
	// LotS: LOTS_PURGE - +addInfo% (50) against undead, non-living and plants
	if(attackerState->hasBonusOfType(BonusType::LOTS_PURGE)
		&& (def->hasBonusOfType(BonusType::UNDEAD) || def->hasBonusOfType(BonusType::NON_LIVING) || def->hasBonusOfType(BonusType::LOTS_PLANT)
			|| !def->isLiving()))
	{
		int extra = 50;
		auto purge = attackerState->getBonus(Selector::type()(BonusType::LOTS_PURGE));
		if(purge && purge->parameters)
		{
			try { extra = purge->parameters->toNumber(); } catch(...) {}
		}
		bsa.damageAmount += bsa.damageAmount * extra / 100;
	}
	// LotS: LOTS_RETALIATION_DAMAGE (Hell Baron's Gauntlets) - stronger retaliations
	if(bat.counter() && attackerState->hasBonusOfType(BonusType::LOTS_RETALIATION_DAMAGE))
		bsa.damageAmount += bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_RETALIATION_DAMAGE) / 100;
	// LotS: LOTS_UNDEAD_SLAYER (Sacred Mace) - more damage against undead
	if(def->hasBonusOfType(BonusType::UNDEAD) && attackerState->hasBonusOfType(BonusType::LOTS_UNDEAD_SLAYER))
		bsa.damageAmount += bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_UNDEAD_SLAYER) / 100;
	// LotS: LOTS_HEAT - the heated flamethrower (not in retaliation)
	if(!bat.counter() && attackerState->hasBonusOfType(BonusType::LOTS_HEAT))
		bsa.damageAmount += bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_HEAT) / 100;
	// LotS: LOTS_MOON_FULL - +30% damage; LOTS_MOON_WANING - enemies next to the Moon Reaper deal 20% less
	if(attackerState->hasBonusOfType(BonusType::LOTS_MOON_FULL))
		bsa.damageAmount += bsa.damageAmount * 30 / 100;
	{
		auto reapers = battle.battleGetUnitsIf([&attackerState](const battle::Unit * u)
		{
			return u->alive() && u->unitSide() != attackerState->unitSide() && u->hasBonusOfType(BonusType::LOTS_MOON_WANING);
		});
		bool weakened = false;
		for(const auto * reaper : reapers)
			for(const auto & a : reaper->getHexes())
				for(const auto & b : attackerState->getHexes())
					weakened = weakened || BattleHex::mutualPosition(a, b) != BattleHex::NONE;
		if(weakened)
			bsa.damageAmount -= bsa.damageAmount * 20 / 100;
	}
	// LotS: LOTS_DEFIANCE (Xingtian) - +1% damage per 1% of the health its stack is missing, up to val%
	if(attackerState->hasBonusOfType(BonusType::LOTS_DEFIANCE))
	{
		const int64_t full = static_cast<int64_t>(attackerState->getMaxHealth()) * attackerState->unitBaseAmount();
		if(full > 0)
		{
			const int64_t missing = std::max<int64_t>(0, 100 - attackerState->getAvailableHealth() * 100 / full);
			bsa.damageAmount += bsa.damageAmount * std::min<int64_t>(missing, attackerState->valOfBonuses(BonusType::LOTS_DEFIANCE)) / 100;
		}
	}
	// LotS: LOTS_WOUNDED_PREY (Nidhogg) - val% more damage to an enemy stack that is not at full health
	if(attackerState->hasBonusOfType(BonusType::LOTS_WOUNDED_PREY) && attackerState->unitSide() != def->unitSide()
		&& def->getAvailableHealth() < static_cast<int64_t>(def->getMaxHealth()) * def->unitBaseAmount())
		bsa.damageAmount += bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_WOUNDED_PREY) / 100;
	// LotS: LOTS_DRAGON_RAIN (Seiryu) - enemy shots at the side of the raining dragon deal val% less
	if(bat.shot())
	{
		int rain = 0;
		for(const auto * u : battle.battleGetUnitsIf([&attackerState](const battle::Unit * x)
			{ return x->alive() && x->unitSide() != attackerState->unitSide() && x->hasBonusOfType(BonusType::LOTS_DRAGON_RAIN); }))
			rain = std::max(rain, u->valOfBonuses(BonusType::LOTS_DRAGON_RAIN));
		if(rain > 0)
			bsa.damageAmount -= bsa.damageAmount * std::min(100, rain) / 100;
	}
	// LotS: LOTS_HEAL_BLOCK_ON_HIT (Nidhogg, Hydra) - the enemy hit cannot be healed or resurrected for val rounds
	if(attackerState->hasBonusOfType(BonusType::LOTS_HEAL_BLOCK_ON_HIT) && attackerState->unitSide() != def->unitSide()
		&& !def->hasBonusOfType(BonusType::LOTS_HEAL_BLOCKED))
	{
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus blocked(BonusDuration::N_TURNS, BonusType::LOTS_HEAL_BLOCKED, BonusSource::OTHER, 1, BonusSourceID());
		blocked.turnsRemain = std::max(1, attackerState->valOfBonuses(BonusType::LOTS_HEAL_BLOCK_ON_HIT));
		sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{blocked});
		gameHandler->sendAndApply(sse);
	}
	// LotS: LOTS_HIT_GROWTH (Xingtian) - every blow it takes gives +val Attack, up to addInfo
	if(def->hasBonusOfType(BonusType::LOTS_HIT_GROWTH) && bsa.damageAmount > 0)
	{
		auto growth = def->getBonus(Selector::type()(BonusType::LOTS_HIT_GROWTH));
		int cap = 10;
		if(growth && growth->parameters)
		{
			try { cap = growth->parameters->toNumber(); } catch(...) {}
		}
		const int add = std::min(def->valOfBonuses(BonusType::LOTS_HIT_GROWTH), cap - def->valOfBonuses(BonusType::LOTS_HIT_GROWTH_STACKS));
		if(add > 0)
		{
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{
				Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_HIT_GROWTH_STACKS, BonusSource::OTHER, add, BonusSourceID()),
				Bonus(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, add, BonusSourceID(), BonusSubtypeID(PrimarySkill::ATTACK))});
			gameHandler->sendAndApply(sse);
		}
	}
	// LotS: LOTS_ILL_OMEN - the target cannot have good morale or luck for val turns
	if(!secondary && attackerState->hasBonusOfType(BonusType::LOTS_ILL_OMEN) && attackerState->unitSide() != def->unitSide())
	{
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus omen(BonusDuration::N_TURNS, BonusType::LOTS_OMENED, BonusSource::OTHER, 1, BonusSourceID(BonusCustomSource::lotsGuard));
		omen.turnsRemain = std::max(1, attackerState->valOfBonuses(BonusType::LOTS_ILL_OMEN));
		if(!def->hasBonusOfType(BonusType::LOTS_OMENED))
		{
			sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{omen});
			gameHandler->sendAndApply(sse);
		}
	}
	// LotS: LOTS_FIRST_HIT_GUARD - the first attack on the unit each round is weaker
	if(!secondary && def->hasBonusOfType(BonusType::LOTS_FIRST_HIT_GUARD) && !def->hasBonusOfType(BonusType::LOTS_FIRST_HIT_TAKEN))
	{
		bsa.damageAmount -= bsa.damageAmount * std::min(100, def->valOfBonuses(BonusType::LOTS_FIRST_HIT_GUARD)) / 100;
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus mark(BonusDuration::N_TURNS, BonusType::LOTS_FIRST_HIT_TAKEN, BonusSource::OTHER, 1, BonusSourceID());
		mark.turnsRemain = 1;
		sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{mark});
		gameHandler->sendAndApply(sse);
	}
	// LotS: LOTS_STORE_DAMAGE - the stored damage is added to its next melee strike
	if(!secondary && !bat.shot() && !bat.counter() && attackerState->hasBonusOfType(BonusType::LOTS_STORED_DAMAGE))
	{
		bsa.damageAmount += attackerState->valOfBonuses(BonusType::LOTS_STORED_DAMAGE);
		if(const CStack * attackerStack = battle.battleGetStackByID(attackerState->unitId(), false))
			lotsRemoveBonuses(battle, attackerStack, Selector::type()(BonusType::LOTS_STORED_DAMAGE));
	}
	lotsAbsorbHit(battle, def, bsa);
	// LotS: LOTS_MARTYR (spell Martyr) - an allied unit under the spell takes the damage of all its allies
	if(bsa.damageAmount > 0 && !def->hasBonusOfType(BonusType::LOTS_MARTYR))
	{
		for(const auto * unit : battle.battleGetUnitsIf([def](const battle::Unit * u){ return u->alive() && u->unitSide() == def->unitSide() && u->unitId() != def->unitId() && u->hasBonusOfType(BonusType::LOTS_MARTYR); }))
		{
			const CStack * martyr = battle.battleGetStackByID(unit->unitId());
			if(!martyr)
				continue;
			lotsInjure(battle, battle.battleGetStackByID(attackerState->unitId(), false), {{martyr, static_cast<int64_t>(bsa.damageAmount)}});
			lotsLog(battle, martyr, "vcmi.lotsBattle.martyr");
			bsa.damageAmount = 0;
			break;
		}
	}
	// LotS: LOTS_ABSORB_ADJACENT - an adjacent allied unit with it takes the damage instead (Crabs)
	if(bsa.damageAmount > 0 && !def->hasBonusOfType(BonusType::LOTS_ABSORB_ADJACENT))
	{
		for(const auto & hex : def->getSurroundingHexes())
		{
			const auto * unit = battle.battleGetUnitByPos(hex, true);
			if(!unit || unit->unitSide() != def->unitSide() || unit->unitId() == def->unitId() || !unit->hasBonusOfType(BonusType::LOTS_ABSORB_ADJACENT))
				continue;
			if(const CStack * guard = battle.battleGetStackByID(unit->unitId()))
			{
				const CStack * attackerStack = battle.battleGetStackByID(attackerState->unitId(), false);
				lotsInjure(battle, attackerStack, {{guard, static_cast<int64_t>(bsa.damageAmount)}});
				lotsLog(battle, guard, "vcmi.lotsBattle.absorbAdjacent");
				bsa.damageAmount = 0;
				break;
			}
		}
	}
	// LotS: LOTS_SHARE_DAMAGE - an adjacent ally with it takes a part of the damage
	if(bsa.damageAmount > 0)
	{
		for(const auto * unit : battle.battleAdjacentUnits(def))
		{
			if(!unit->alive() || unit->unitSide() != def->unitSide() || unit->unitId() == def->unitId() || !unit->hasBonusOfType(BonusType::LOTS_SHARE_DAMAGE))
				continue;
			int64_t part = bsa.damageAmount * std::min(100, unit->valOfBonuses(BonusType::LOTS_SHARE_DAMAGE)) / 100;
			const CStack * guard = battle.battleGetStackByID(unit->unitId());
			if(part > 0 && guard)
			{
				lotsInjure(battle, battle.battleGetStackByID(attackerState->unitId(), false), {{guard, part}});
				lotsLog(battle, guard, "vcmi.lotsBattle.shareDamage");
				bsa.damageAmount -= part;
			}
			break;
		}
	}
	// LotS: LOTS_STONE_SKIN - the damage is stored, the unit takes it when it acts
	if(bsa.damageAmount > 0 && def->hasBonusOfType(BonusType::LOTS_STONE_SKIN))
	{
		int64_t stored = def->valOfBonuses(BonusType::LOTS_STONE_STORED) + bsa.damageAmount;
		lotsRemoveBonuses(battle, def, Selector::type()(BonusType::LOTS_STONE_STORED));
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus store(BonusDuration::ONE_BATTLE, BonusType::LOTS_STONE_STORED, BonusSource::OTHER,
			static_cast<si32>(std::min<int64_t>(stored, 1000000000)), BonusSourceID(BonusCustomSource::lotsStone));
		sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{store});
		gameHandler->sendAndApply(sse);
		bsa.damageAmount = 0;
	}
	// LotS: LOTS_GROUNDS_TARGET - melee hits take the target's flying ability for the battle
	const bool lotsStealFlight = attackerState->hasBonusOfType(BonusType::LOTS_STEAL_FLIGHT);
	if(!bat.shot() && !secondary && (lotsStealFlight || attackerState->hasBonusOfType(BonusType::LOTS_GROUNDS_TARGET))
		&& def->hasBonusOfType(BonusType::FLYING) && !def->hasBonusOfType(BonusType::LOTS_GROUNDED))
	{
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus grounded(BonusDuration::ONE_BATTLE, BonusType::LOTS_GROUNDED, BonusSource::OTHER, 1, BonusSourceID(BonusCustomSource::lotsStone));
		sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{grounded});
		// LOTS_STEAL_FLIGHT: the attacker takes the flight (Deadly Spawn)
		if(lotsStealFlight && (!attackerState->hasBonusOfType(BonusType::FLYING) || attackerState->hasBonusOfType(BonusType::LOTS_GROUNDED)))
			sse.toAdd.emplace_back(attackerState->unitId(), std::vector<Bonus>{
				Bonus(BonusDuration::ONE_BATTLE, BonusType::FLYING, BonusSource::OTHER, 0, BonusSourceID(BonusCustomSource::lotsStone))});
		gameHandler->sendAndApply(sse);
	}
}

void BattleActionProcessor::lotsAfterHit(const CBattleInfoCallback & battle, BattleAttack & bat, std::shared_ptr<battle::CUnitState> attackerState, const CStack * def, const BattleStackAttacked & bsa, bool secondary) const
{
	// LotS: LOTS_METAL_MEMORY - the unit remembers each hit of an enemy unit
	if(!bsa.killed() && def->hasBonusOfType(BonusType::LOTS_METAL_MEMORY) && attackerState->unitSide() != def->unitSide())
	{
		int hits = 0;
		for(const auto & b : *def->getBonusesOfType(BonusType::LOTS_METAL_MEMORY_HIT))
			hits += b->val == static_cast<int>(attackerState->unitId()) + 1 ? 1 : 0;
		if(hits < 3)
		{
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			Bonus hit(BonusDuration::ONE_BATTLE, BonusType::LOTS_METAL_MEMORY_HIT, BonusSource::OTHER,
				static_cast<int>(attackerState->unitId()) + 1, BonusSourceID());
			hit.stacking = "lotsMetal" + std::to_string(attackerState->unitId()) + "_" + std::to_string(hits);
			sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{hit});
			gameHandler->sendAndApply(sse);
		}
	}
	// LotS: LOTS_REVENGE - the unit remembers the enemy that hit it
	if(!bsa.killed() && def->hasBonusOfType(BonusType::LOTS_REVENGE) && attackerState->unitSide() != def->unitSide()
		&& def->valOfBonuses(BonusType::LOTS_REVENGE_TARGET) != static_cast<int>(attackerState->unitId()) + 1)
	{
		lotsRemoveBonuses(battle, def, Selector::type()(BonusType::LOTS_REVENGE_TARGET));
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus mark(BonusDuration::ONE_BATTLE, BonusType::LOTS_REVENGE_TARGET, BonusSource::OTHER,
			static_cast<int>(attackerState->unitId()) + 1, BonusSourceID());
		sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{mark});
		gameHandler->sendAndApply(sse);
	}
	if(bsa.damageAmount > 0 && def->hasBonusOfType(BonusType::LOTS_HUNGER) && !bsa.killed())
		lotsHunger(battle, def);
	if(bsa.damageAmount > 0 && !bsa.killed() && def->hasBonusOfType(BonusType::LOTS_STORE_DAMAGE))
	{
		int64_t stored = def->valOfBonuses(BonusType::LOTS_STORED_DAMAGE) + bsa.damageAmount * def->valOfBonuses(BonusType::LOTS_STORE_DAMAGE) / 100;
		lotsRemoveBonuses(battle, def, Selector::type()(BonusType::LOTS_STORED_DAMAGE));
		if(stored > 0)
		{
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			Bonus store(BonusDuration::ONE_BATTLE, BonusType::LOTS_STORED_DAMAGE, BonusSource::OTHER,
				static_cast<si32>(std::min<int64_t>(stored, 1000000000)), BonusSourceID(BonusCustomSource::lotsStore));
			sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{store});
			gameHandler->sendAndApply(sse);
		}
	}
	if(bsa.damageAmount > 0 && !bsa.killed() && attackerState->hasBonusOfType(BonusType::LOTS_INFLICT_BLEED))
		lotsAddBleed(battle, def, bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_INFLICT_BLEED) / 100);
	if(bsa.damageAmount > 0 && attackerState->hasBonusOfType(BonusType::LOTS_SHIELD_FROM_DAMAGE))
		lotsSetShield(battle, attackerState->unitId(), attackerState->valOfBonuses(BonusType::LOTS_SHIELD)
			+ bsa.damageAmount * attackerState->valOfBonuses(BonusType::LOTS_SHIELD_FROM_DAMAGE) / 100);

	// LotS: LOTS_DEATH_MARKED - melee attackers of the marked unit drain life from it (resurrecting)
	if(!bat.shot() && bsa.damageAmount > 0 && def->hasBonusOfType(BonusType::LOTS_DEATH_MARKED) && attackerState->unitSide() != def->unitSide()
		&& attackerState->getTotalHealth() != attackerState->getAvailableHealth())
	{
		int64_t toHeal = bsa.damageAmount * def->valOfBonuses(BonusType::LOTS_DEATH_MARKED) / 100;
		attackerState->heal(toHeal, EHealLevel::RESURRECT, EHealPower::PERMANENT);
	}
	// LotS: LOTS_DEATH_MARK - its shots mark the target
	if(bat.shot() && !secondary && !bsa.killed() && attackerState->hasBonusOfType(BonusType::LOTS_DEATH_MARK))
	{
		lotsRemoveBonuses(battle, def, Selector::type()(BonusType::LOTS_DEATH_MARKED));
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus mark(BonusDuration::N_TURNS, BonusType::LOTS_DEATH_MARKED, BonusSource::OTHER, 50, BonusSourceID());
		mark.turnsRemain = std::max(1, attackerState->valOfBonuses(BonusType::LOTS_DEATH_MARK));
		sse.toAdd.emplace_back(def->unitId(), std::vector<Bonus>{mark});
		gameHandler->sendAndApply(sse);
		lotsLog(battle, def, "vcmi.lotsBattle.deathMark");
	}

	// LotS: LOTS_MOON_CRESCENT (Moon Reaper) - drains 20% of the damage dealt as health (any target)
	if(attackerState->hasBonusOfType(BonusType::LOTS_MOON_CRESCENT) && bsa.damageAmount > 0 && attackerState->getTotalHealth() != attackerState->getAvailableHealth())
	{
		int64_t toHeal = bsa.damageAmount * 20 / 100;
		attackerState->heal(toHeal, EHealLevel::RESURRECT, EHealPower::PERMANENT);
	}

}

void BattleActionProcessor::lotsAfterAction(const CBattleInfoCallback & battle, const BattleAction & ba, const CStack * stack, BattleHex lotsStartHex)
{
	const bool lotsMelee = ba.actionType == BattleActionID::MELEE_ATTACK || ba.actionType == BattleActionID::MELEE_ATTACK_AND_RETURN
		|| ba.actionType == BattleActionID::LONG_WEAPON_ATTACK;

	if(ba.actionType == BattleActionID::DEFEND && stack->alive())
	{
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
	// LotS: LOTS_DEFEND_GROWTH - every Defend gives permanent Defense (bonuses of source OTHER add up)
	if(stack->hasBonusOfType(BonusType::LOTS_DEFEND_GROWTH))
	{
		Bonus growth(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER,
			stack->valOfBonuses(BonusType::LOTS_DEFEND_GROWTH), BonusSourceID(), BonusSubtypeID(PrimarySkill::DEFENSE));
		sse.toAdd.emplace_back(ba.stackNumber, std::vector<Bonus>{growth});
	}

	// LotS: LOTS_DEFEND_BLOCK - after defending the next attack on the unit deals no damage
	const auto * lotsMystic = battle.battleGetFightingHero(stack->unitSide());
	const bool lotsMysticShield = lotsMystic && lotsMystic->hasBonusOfType(BonusType::LOTS_MYSTIC_PROTECTION);
	if((stack->hasBonusOfType(BonusType::LOTS_DEFEND_BLOCK) || lotsMysticShield) && !stack->hasBonusOfType(BonusType::LOTS_BLOCK_NEXT_ATTACK))
	{
		Bonus block(BonusDuration::ONE_BATTLE, BonusType::LOTS_BLOCK_NEXT_ATTACK, BonusSource::OTHER, 1, BonusSourceID());
		sse.toAdd.emplace_back(ba.stackNumber, std::vector<Bonus>{block});
		// LotS class Mystic: the renewed shield hurts the enemies next to the unit
		if(lotsMysticShield)
		{
			const int64_t damage = static_cast<int64_t>(lotsMystic->valOfBonuses(BonusType::LOTS_MYSTIC_PROTECTION)) * std::max(1, lotsMystic->getPrimSkillLevel(PrimarySkill::SPELL_POWER));
			std::vector<std::pair<const CStack *, int64_t>> hit;
			for(const auto * unit : battle.battleAdjacentUnits(stack))
				if(const CStack * enemy = battle.battleGetStackByID(unit->unitId()); enemy && enemy->alive() && enemy->unitSide() != stack->unitSide() && !enemy->isTurret())
					hit.emplace_back(enemy, damage);
			lotsInjure(battle, stack, hit);
		}
	}

	// LotS: defending gives back charges of LOTS_HIT_SHIELD
	int lotsRestore = std::min(stack->valOfBonuses(BonusType::LOTS_HIT_SHIELD_DEFEND), stack->valOfBonuses(BonusType::LOTS_HIT_SHIELD_USED));
	if(lotsRestore > 0)
	{
		Bonus restored(BonusDuration::ONE_BATTLE, BonusType::LOTS_HIT_SHIELD_USED, BonusSource::OTHER, -lotsRestore, BonusSourceID());
		sse.toAdd.emplace_back(ba.stackNumber, std::vector<Bonus>{restored});
	}
		if(!sse.toAdd.empty())
			gameHandler->sendAndApply(sse);
	}

	// LotS: LOTS_MOVED_THIS_ROUND - the unit moved to another hex this round (for LOTS_HUNT_MOVED)
	if(stack && stack->alive() && lotsStartHex.isValid() && stack->getPosition() != lotsStartHex
		&& !stack->hasBonusOfType(BonusType::LOTS_MOVED_THIS_ROUND))
	{
		Bonus moved(BonusDuration::N_TURNS, BonusType::LOTS_MOVED_THIS_ROUND, BonusSource::OTHER, 0, BonusSourceID());
		moved.turnsRemain = 1;
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{moved});
		gameHandler->sendAndApply(sse);
	}

	// LotS: LOTS_DANCE - remember how far the unit moved, until its next turn
	if(stack && stack->alive() && lotsStartHex.isValid() && stack->getPosition() != lotsStartHex
		&& stack->hasBonusOfType(BonusType::LOTS_DANCE))
	{
		int hexes = static_cast<int>(battle.getPath(lotsStartHex, stack->getPosition(), stack).first.size());
		if(hexes <= 0)
			hexes = BattleHex::getDistance(lotsStartHex, stack->getPosition());
		lotsRemoveBonuses(battle, stack, Selector::type()(BonusType::LOTS_DANCE_HEXES));
		Bonus dance(BonusDuration::STACK_GETS_TURN, BonusType::LOTS_DANCE_HEXES, BonusSource::OTHER, hexes, BonusSourceID());
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{dance});
		gameHandler->sendAndApply(sse);
	}

	// LotS: LOTS_MOVE_CLONE - a clone stays on the hex the unit left
	if(stack && (ba.actionType == BattleActionID::MOVE || lotsMelee)
		&& stack->hasBonusOfType(BonusType::LOTS_MOVE_CLONE) && !stack->isClone())
		lotsMoveClone(battle, stack, lotsStartHex);

	// LotS: bleeding - acting (move, attack, shot, creature spell) deals the accumulated bleeding, defending stops it
	if(stack && stack->alive() && stack->hasBonusOfType(BonusType::LOTS_BLEEDING))
	{
		if(ba.actionType == BattleActionID::DEFEND)
			lotsClearBleed(battle, stack);
		else if(ba.actionType == BattleActionID::MOVE || lotsMelee
			|| ba.actionType == BattleActionID::RANGED_ATTACK || ba.actionType == BattleActionID::UNIT_SPELL)
		{
			int64_t bleed = stack->valOfBonuses(BonusType::LOTS_BLEEDING);
			lotsClearBleed(battle, stack);
			if(bleed > 0)
			{
				lotsInjure(battle, nullptr, {{stack, bleed}});
				lotsLog(battle, stack, "vcmi.lotsBattle.bleed");
			}
		}
	}

	// LotS: LOTS_BARRAGE - a unit that walked next to the soldiers' allies is shot at
	if(stack && stack->alive() && ba.actionType == BattleActionID::MOVE)
		lotsBarrage(battle, stack);

	// LotS: LOTS_HEAT_UP - every turn in a row with an attack heats the flamethrower; a turn without an attack resets it
	if(stack && stack->hasBonusOfType(BonusType::LOTS_HEAT_UP))
	{
		const bool attacked = lotsMelee || ba.actionType == BattleActionID::RANGED_ATTACK;
		const bool other = ba.actionType == BattleActionID::MOVE || ba.actionType == BattleActionID::DEFEND || ba.actionType == BattleActionID::UNIT_SPELL;
		if(attacked || other)
		{
			auto heatUp = stack->getBonus(Selector::type()(BonusType::LOTS_HEAT_UP));
			int cap = 30;
			if(heatUp && heatUp->parameters)
			{
				try { cap = heatUp->parameters->toNumber(); } catch(...) {}
			}
			const int now = stack->valOfBonuses(BonusType::LOTS_HEAT);
			const int next = attacked ? std::min(cap, now + (heatUp ? heatUp->val : 10)) : 0;
			if(next != now && stack->alive())
			{
				lotsRemoveBonuses(battle, stack, Selector::type()(BonusType::LOTS_HEAT));
				if(next > 0)
				{
					SetStackEffect sse;
					sse.battleID = battle.getBattle()->getBattleID();
					sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{
						Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_HEAT, BonusSource::OTHER, next, BonusSourceID())});
					gameHandler->sendAndApply(sse);
				}
			}
		}
	}

	// LotS: LOTS_SHOOT_ON_MOVE and LOTS_SWAMP_AROUND_MOVE
	if(stack && stack->alive() && ba.actionType == BattleActionID::MOVE && stack->hasBonusOfType(BonusType::LOTS_SHOOT_ON_MOVE))
		lotsShootOnMove(battle, stack);
	if(stack && stack->alive() && (ba.actionType == BattleActionID::MOVE || lotsMelee)
		&& stack->hasBonusOfType(BonusType::LOTS_SWAMP_AROUND_MOVE) && !battle.battleTacticDist()) // not in the tactics phase
		lotsCastAround(battle, stack, stack, stack->getBonus(Selector::type()(BonusType::LOTS_SWAMP_AROUND_MOVE))->subtype.as<SpellID>(), -1);

	// LotS: LOTS_STONE_SKIN - the stored damage is taken when the unit acts (val% of it when it defends)
	if(stack && stack->alive() && stack->hasBonusOfType(BonusType::LOTS_STONE_STORED)
		&& (ba.actionType == BattleActionID::DEFEND || ba.actionType == BattleActionID::MOVE || lotsMelee
			|| ba.actionType == BattleActionID::RANGED_ATTACK || ba.actionType == BattleActionID::UNIT_SPELL))
	{
		int64_t stored = stack->valOfBonuses(BonusType::LOTS_STONE_STORED);
		if(ba.actionType == BattleActionID::DEFEND)
			stored = stored * std::max(0, stack->valOfBonuses(BonusType::LOTS_STONE_SKIN)) / 100;
		lotsRemoveBonuses(battle, stack, Selector::type()(BonusType::LOTS_STONE_STORED));
		if(stored > 0)
		{
			lotsInjure(battle, nullptr, {{stack, stored}});
			lotsLog(battle, stack, "vcmi.lotsBattle.stoneSkin");
		}
	}

	// LotS: LOTS_STORM_ON_ACTION - after its actions the unit casts its storm at its marked hex
	if(stack && (ba.actionType == BattleActionID::MOVE || lotsMelee
		|| ba.actionType == BattleActionID::RANGED_ATTACK || ba.actionType == BattleActionID::DEFEND))
		lotsStormOnAction(battle, stack);
}

bool BattleActionProcessor::lotsBeforeUnitSpell(const CBattleInfoCallback & battle, const CStack * stack, SpellID spellID, const battle::Target & target)
{
	// LotS: per-battle limit of this spell
	if(stack->hasBonusOfType(BonusType::LOTS_SPELL_CASTS_LIMIT, BonusSubtypeID(spellID)))
	{
		if(stack->valOfBonuses(BonusType::LOTS_SPELL_CASTS_USED, BonusSubtypeID(spellID)) >= stack->valOfBonuses(BonusType::LOTS_SPELL_CASTS_LIMIT, BonusSubtypeID(spellID)))
		{
			gameHandler->complain("This spell was already used as many times as allowed in this battle!");
			return false;
		}
		SetStackEffect used;
		used.battleID = battle.getBattle()->getBattleID();
		Bonus usedTag(BonusDuration::ONE_BATTLE, BonusType::LOTS_SPELL_CASTS_USED, BonusSource::OTHER, 1, BonusSourceID(), BonusSubtypeID(spellID));
		std::vector<Bonus> usedTags{usedTag};
		// a shared limit: the spells whose limits have the same addInfo group count each other's casts (Oracle's summons)
		auto castGroup = [](const std::shared_ptr<const Bonus> & bonus) -> int
		{
			if(!bonus || !bonus->parameters)
				return 0;
			try
			{
				return bonus->parameters->toNumber();
			}
			catch(...)
			{
				return 0;
			}
		};
		const auto limit = stack->getBonus(Selector::typeSubtype(BonusType::LOTS_SPELL_CASTS_LIMIT, BonusSubtypeID(spellID)));
		if(castGroup(limit) != 0)
		{
			for(const auto & other : *stack->getBonusesOfType(BonusType::LOTS_SPELL_CASTS_LIMIT))
			{
				if(other->subtype == BonusSubtypeID(spellID) || castGroup(other) != castGroup(limit))
					continue;
				Bonus tag = usedTag;
				tag.subtype = other->subtype;
				usedTags.push_back(tag);
			}
		}
		used.toAdd.emplace_back(stack->unitId(), usedTags);
		gameHandler->sendAndApply(used);
	}

	// LotS: LOTS_WHIP_STRIKE - the unit walks up to the allied target and strikes it (no damage) before the spell works
	// LOTS_APPROACH_CAST: the same walk, without the strike (Holy Champion's Healing Hands)
	const bool lotsWhip = stack->hasBonusOfType(BonusType::LOTS_WHIP_STRIKE, BonusSubtypeID(spellID));
	if((lotsWhip || stack->hasBonusOfType(BonusType::LOTS_APPROACH_CAST, BonusSubtypeID(spellID))) && !target.empty())
	{
		const battle::Unit * subject = target[0].unitValue ? target[0].unitValue : battle.battleGetUnitByPos(target[0].hexValue, true);
		const CStack * whipped = subject ? battle.battleGetStackByID(subject->unitId()) : nullptr;
		BattleHex stand = whipped ? battle.lotsApproachHex(stack, whipped) : BattleHex();
		if(!stand.isValid())
		{
			gameHandler->complain("The unit cannot reach its target!");
			return false;
		}
		if(stand != stack->getPosition())
			moveStack(battle, stack->unitId(), stand);
		if(lotsWhip && stack->alive() && whipped->alive() && stack->getPosition() == stand)
		{
			BattleAttack bat;
			bat.battleID = battle.getBattle()->getBattleID();
			bat.stackAttacking = stack->unitId();
			bat.tile = whipped->getPosition();
			BattleStackAttacked bsa;
			bsa.stackAttacked = whipped->unitId();
			bsa.attackerID = stack->unitId();
			bsa.damageAmount = 0;
			CStack::prepareAttacked(bsa, gameHandler->getRandomGenerator(), whipped->acquireState());
			bat.bsa.push_back(bsa);
			gameHandler->sendAndApply(bat);
		}
		if(!stack->alive() || !whipped->alive())
			return false;
	}

	// LotS: LOTS_CAST_ADJACENT - the unit walks up to the targeted part of the walls before striking it
	if(stack->hasBonusOfType(BonusType::LOTS_CAST_ADJACENT, BonusSubtypeID(spellID)) && !target.empty() && target[0].hexValue.isValid())
	{
		BattleHexArray wallHex;
		wallHex.insert(target[0].hexValue);
		BattleHex stand = battle.lotsApproachHexes(stack, wallHex);
		if(!stand.isValid())
		{
			gameHandler->complain("The unit cannot reach the walls!");
			return false;
		}
		if(stand != stack->getPosition())
			moveStack(battle, stack->unitId(), stand);
		if(!stack->alive() || stack->getPosition() != stand)
			return false;
	}

	// LotS: LOTS_CAST_USES_SHOT - the volley uses one shot
	if(stack->hasBonusOfType(BonusType::LOTS_CAST_USES_SHOT, BonusSubtypeID(spellID)))
	{
		auto state = stack->acquireState();
		state->shots.use();
		BattleUnitsChanged changes;
		changes.battleID = battle.getBattle()->getBattleID();
		changes.changedStacks.emplace_back(state->unitId(), UnitChanges::EOperation::UPDATE);
		changes.changedStacks.back().data = state->save();
		gameHandler->sendAndApply(changes);
	}

	return true;
}

void BattleActionProcessor::lotsMeleeAction(const CBattleInfoCallback & battle, const CStack * stack, const CStack * destinationStack, const BattleHex & targetHex, int distance, bool retaliation)
{
	// LotS: LOTS_DEVOUR_ON_ATTACK - standing on a corpse, the unit eats it at once (no turn spent) and strikes more
	int lotsDevouredStrikes = 0;
	if(stack->hasBonusOfType(BonusType::LOTS_DEVOUR_ON_ATTACK))
	{
		auto corpses = battle.battleGetUnitsIf([stack](const battle::Unit * unit)
		{
			return !unit->alive() && !unit->isGhost() && unit->unitId() != stack->unitId()
				&& !unit->hasBonusOfType(BonusType::LOTS_CORPSE_DESTROYED) && stack->coversPos(unit->getPosition());
		});
		if(!corpses.empty())
		{
			const battle::Unit * corpse = corpses.front();
			SetStackEffect destroyed;
			destroyed.battleID = battle.getBattle()->getBattleID();
			destroyed.toAdd.emplace_back(corpse->unitId(), std::vector<Bonus>{
				Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_CORPSE_DESTROYED, BonusSource::OTHER, 1, BonusSourceID())});
			gameHandler->sendAndApply(destroyed);
			BattleUnitsChanged remove;
			remove.battleID = battle.getBattle()->getBattleID();
			remove.changedStacks.emplace_back(corpse->unitId(), UnitChanges::EOperation::REMOVE);
			gameHandler->sendAndApply(remove);
			BattleTriggerEffect anim;
			anim.battleID = battle.getBattle()->getBattleID();
			anim.stackID = stack->unitId();
			anim.effect = BonusType::LOTS_ANIMATION;
			anim.val = static_cast<int>(BonusType::LOTS_DEVOUR_STRIKES);
			gameHandler->sendAndApply(anim);
			lotsDevouredStrikes = stack->valOfBonuses(BonusType::LOTS_DEVOUR_ON_ATTACK);
		}
	}

	lotsExtraAttacks = stack->valOfBonuses(BonusType::LOTS_DEVOUR_STRIKES) + lotsDevouredStrikes; // LotS: a devoured corpse
	if(stack->hasBonusOfType(BonusType::LOTS_DOUBLE_ATTACK_BLEEDING) && destinationStack->hasBonusOfType(BonusType::LOTS_BLEEDING))
		lotsExtraAttacks += 1; // LotS: Dire Wolf
	if(const auto * mystic = battle.battleGetFightingHero(stack->unitSide()); mystic && mystic->hasBonusOfType(BonusType::LOTS_ILLUSION_ARMY))
		lotsExtraAttacks += 1; // LotS class Mystic: Illusion Army

	const int64_t lotsDefenderHealthBefore = destinationStack->getAvailableHealth();
	const int32_t defenderInitialQuantity = destinationStack->getCount();
	const BattleHexArray lotsPath = lotsTramplePath;
	lotsTramplePath.clear();

	performAttackSequence(battle, stack, destinationStack, targetHex, distance, retaliation);

	lotsTrample(battle, stack, destinationStack, lotsPath);
	lotsMeleeAfterAttack(battle, stack, destinationStack, lotsDefenderHealthBefore);
	lotsAfterAttack(battle, stack, destinationStack, defenderInitialQuantity);
	lotsAfterAttackMore(battle, stack, destinationStack, false);
	lotsGuardianStrike(battle, stack, destinationStack);
	lotsBombard(battle, stack, destinationStack, false);
	lotsChasten(battle, stack, destinationStack);
	lotsSwampOnHit(battle, stack, destinationStack);
	lotsHitClone(battle, destinationStack);
	lotsBallistaFollowup(battle, stack, destinationStack);
}

void BattleActionProcessor::lotsRangedAction(const CBattleInfoCallback & battle, const CStack * stack, const BattleHex & destination)
{
	const CStack * destinationStack = battle.battleGetStackByPos(destination);
	const int32_t lotsDefenderCount = destinationStack ? destinationStack->getCount() : 0;

	makeRangedAttack(battle, stack, destination);

	// LotS class Mystic: Illusion Army - an illusion of the shooter shoots too (it uses no ammunition)
	if(const auto * mystic = battle.battleGetFightingHero(stack->unitSide()); mystic && mystic->hasBonusOfType(BonusType::LOTS_ILLUSION_ARMY)
		&& stack->alive() && destinationStack && destinationStack->alive())
	{
		const int64_t shotsBefore = stack->shots.available();
		makeRangedAttack(battle, stack, destination);
		const int64_t used = shotsBefore - stack->shots.available();
		if(used > 0)
		{
			BattleUnitsChanged ammo;
			ammo.battleID = battle.getBattle()->getBattleID();
			auto state = stack->acquireState();
			state->shots.use(-static_cast<int32_t>(used));
			UnitChanges info(state->unitId(), UnitChanges::EOperation::UPDATE);
			info.data = state->save();
			ammo.changedStacks.push_back(info);
			gameHandler->sendAndApply(ammo);
		}
	}

	lotsAfterAttack(battle, stack, destinationStack, lotsDefenderCount);
	lotsAfterAttackMore(battle, stack, destinationStack, true);
	lotsBombard(battle, stack, destinationStack, true);
	lotsDispelOnShot(battle, stack, destinationStack);
	lotsJoinAdjacentShot(battle, stack, destinationStack);
	lotsRandomSpellAfterShot(battle, stack, destinationStack);
	lotsPrecisionShot(battle, stack, destinationStack);
	lotsAllySpellOnShot(battle, stack);
	lotsTeleportToShooter(battle, stack, destinationStack);
	lotsHitClone(battle, destinationStack);

	// LotS: LOTS_FLEE_WHEN_SHOT (Pacifism) - the target moves away from the shooter as far as it can
	if(destinationStack && destinationStack->alive() && stack->alive() && destinationStack->hasBonusOfType(BonusType::LOTS_FLEE_WHEN_SHOT)
		&& !destinationStack->hasBonusOfType(BonusType::NOT_ACTIVE) && destinationStack->getMovementRange() > 0)
	{
		const BattleHex from = stack->getPosition();
		BattleHex best = destinationStack->getPosition();
		int bestDistance = BattleHex::getDistance(best, from);
		for(const auto & hex : battle.battleGetAvailableHexes(destinationStack, true))
		{
			const int distance = BattleHex::getDistance(hex, from);
			if(distance > bestDistance)
			{
				bestDistance = distance;
				best = hex;
			}
		}
		if(best != destinationStack->getPosition())
			moveStack(battle, destinationStack->unitId(), best);
	}
}

void BattleActionProcessor::lotsAfterHeroSpell(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * s, const CGHeroInstance * h)
{
	lotsSpellEmpower(battle, ba.side);
	lotsSpellResonance(battle);
	lotsStarAbsorb(battle, ba.side);
	lotsEchoHeroSpell(battle, ba, s);
	lotsAwaken(battle, ba);
	lotsSpellExtraTargets(battle, ba, s, h);
	lotsIceSlow(battle, ba, s, h);
	lotsDevastation(battle, ba, s, h);
}

// LotS class Devastation: every spell of the hero (but healing and raising ones) is followed by a free damage spell
// at expert level on a random enemy; spells hitting an area are used only where they would not reach own units
void BattleActionProcessor::lotsDevastation(const CBattleInfoCallback & battle, const BattleAction & ba, const CSpell * spell, const CGHeroInstance * hero)
{
	if(!hero || !hero->hasBonusOfType(BonusType::LOTS_DEVASTATION))
		return;
	if(spell->getId() == SpellID::CURE || spell->getId() == SpellID::RESURRECTION || spell->getId() == SpellID::ANIMATE_DEAD || spell->getId() == SpellID::SACRIFICE)
		return;
	auto & rng = gameHandler->getRandomGenerator();
	const BattleSide enemy = ba.side == BattleSide::ATTACKER ? BattleSide::DEFENDER : BattleSide::ATTACKER;
	auto enemies = battle.battleGetUnitsIf([enemy](const battle::Unit * u)
	{
		return u->unitSide() == enemy && u->alive() && !u->isGhost() && !u->isTurret() && !u->creatureId().toCreature()->warMachine.hasValue();
	});
	if(enemies.empty())
		return;
	const battle::Unit * target = *RandomGeneratorUtil::nextItem(enemies, rng);
	int nearestAlly = 100;
	for(const auto * u : battle.battleGetUnitsIf([&ba](const battle::Unit * u){ return u->unitSide() == ba.side && u->alive() && !u->isGhost(); }))
		nearestAlly = std::min(nearestAlly, static_cast<int>(BattleHex::getDistance(u->getPosition(), target->getPosition())));

	std::vector<SpellID> pool = {SpellID::MAGIC_ARROW, SpellID::ICE_BOLT, SpellID::LIGHTNING_BOLT, SpellID::IMPLOSION};
	if(nearestAlly > 2)
		pool.insert(pool.end(), {SpellID::FIREBALL, SpellID::METEOR_SHOWER});
	if(nearestAlly > 3)
		pool.insert(pool.end(), {SpellID::INFERNO, SpellID::CHAIN_LIGHTNING});
	// Legend Mage's Robe: strong spells only; Armageddon would hit own units, Frost Ring stands in for Blizzard
	if(hero->hasBonusOfType(BonusType::LOTS_DEVASTATION_UPGRADE))
	{
		pool = {SpellID::IMPLOSION};
		if(nearestAlly > 2)
			pool.insert(pool.end(), {SpellID::METEOR_SHOWER, SpellID::FROST_RING});
		if(nearestAlly > 3)
			pool.push_back(SpellID::CHAIN_LIGHTNING);
	}
	RandomGeneratorUtil::randomShuffle(pool, rng);
	for(const SpellID id : pool)
	{
		const CSpell * extra = id.toSpell();
		spells::BattleCast parameters(&battle, hero, spells::Mode::PASSIVE, extra);
		parameters.setSpellLevel(3);
		spells::Target dest;
		dest.emplace_back(target);
		auto mechanics = extra->battleMechanics(&parameters);
		spells::detail::ProblemImpl problem;
		if(!mechanics->canBeCastAt(dest, problem))
			continue;
		parameters.cast(gameHandler->spellcastEnvironment(), dest);
		break;
	}
}

// LotS: LOTS_PROPHECY_MARK (Atlantis Oracles) - when the marked unit has lost 20% of the health it had when it was
// marked, the prophecy comes true: it takes 10% of that health as extra damage, and the mark is gone
void BattleActionProcessor::lotsCheckProphecy(const CBattleInfoCallback & battle, int unitId)
{
	const CStack * unit = unitId >= 0 ? battle.battleGetStackByID(unitId, true) : nullptr;
	if(!unit || !unit->hasBonusOfType(BonusType::LOTS_PROPHECY_MARK))
		return;
	std::vector<Bonus> marks;
	int64_t marked = 0;
	for(const auto & b : *unit->getBonusesOfType(BonusType::LOTS_PROPHECY_MARK))
	{
		marks.push_back(*b);
		vstd::amax(marked, static_cast<int64_t>(b->val));
	}
	if(marked <= 0 || unit->getAvailableHealth() * 100 > marked * 80)
		return;
	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	sse.toRemove.emplace_back(unit->unitId(), marks);
	gameHandler->sendAndApply(sse);
	lotsInjure(battle, nullptr, {{unit, std::max<int64_t>(1, marked / 10)}});
}
