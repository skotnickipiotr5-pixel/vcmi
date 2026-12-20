/*
 * BattleFlowProcessor.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "BattleFlowProcessor.h"

#include "BattleProcessor.h"

#include "../CGameHandler.h"
#include "../TurnTimerHandler.h"

#include "../../lib/CStack.h"
#include "../../lib/battle/CBattleInfoCallback.h"
#include "../../lib/battle/IBattleState.h"
#include "../../lib/bonuses/BonusCustomTypes.h"
#include "../../lib/bonuses/BonusParameters.h"
#include "../../lib/callback/GameRandomizer.h"
#include "../../lib/entities/building/TownFortifications.h"
#include "../../lib/mapObjects/CGTownInstance.h"
#include "../../lib/entities/building/CBuilding.h"
#include "../../lib/entities/faction/CTown.h"
#include "../../lib/networkPacks/PacksForClientBattle.h"
#include "../../lib/networkPacks/SetStackEffect.h"
#include "../../lib/spells/AbilityCaster.h"
#include "../../lib/spells/BonusCaster.h"
#include "../../lib/spells/CSpellHandler.h"
#include "../../lib/spells/ISpellMechanics.h"
#include "../../lib/spells/ObstacleCasterProxy.h"

#include <vstd/RNG.h>

BattleFlowProcessor::BattleFlowProcessor(BattleProcessor * owner, CGameHandler * newGameHandler)
	: owner(owner)
	, gameHandler(newGameHandler)
{
}

void BattleFlowProcessor::summonGuardiansHelper(const CBattleInfoCallback & battle, BattleHexArray & output, const BattleHex & targetPosition, BattleSide side, bool targetIsTwoHex) //return hexes for summoning two hex monsters in output, target = unit to guard
{
	int x = targetPosition.getX();
	int y = targetPosition.getY();

	const bool targetIsAttacker = side == BattleSide::ATTACKER;

	if (targetIsAttacker) //handle front guardians, TODO: should we handle situation when units start battle near opposite side of the battlefield? Cannot happen in normal H3...
		output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::RIGHT, false).cloneInDirection(BattleHex::EDir::RIGHT, false));
	else
		output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::LEFT, false).cloneInDirection(BattleHex::EDir::LEFT, false));

	//guardian spawn locations for four default position cases for attacker and defender, non-default starting location for att and def is handled in first two if's
	if (targetIsAttacker && ((y % 2 == 0) || (x > 1)))
	{
		if (targetIsTwoHex && (y % 2 == 1) && (x == 2)) //handle exceptional case
		{
			output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::TOP_RIGHT, false));
			output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::BOTTOM_RIGHT, false));
		}
		else
		{	//add back-side guardians for two-hex target, side guardians for one-hex
			output.checkAndPush(targetPosition.cloneInDirection(targetIsTwoHex ? BattleHex::EDir::TOP_LEFT : BattleHex::EDir::TOP_RIGHT, false));
			output.checkAndPush(targetPosition.cloneInDirection(targetIsTwoHex ? BattleHex::EDir::BOTTOM_LEFT : BattleHex::EDir::BOTTOM_RIGHT, false));

			if (!targetIsTwoHex && x > 2) //back guard for one-hex
				output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::LEFT, false));
			else if (targetIsTwoHex)//front-side guardians for two-hex target
			{
				output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::RIGHT, false).cloneInDirection(BattleHex::EDir::TOP_RIGHT, false));
				output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::RIGHT, false).cloneInDirection(BattleHex::EDir::BOTTOM_RIGHT, false));
				if (x > 3) //back guard for two-hex
					output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::LEFT, false).cloneInDirection(BattleHex::EDir::LEFT, false));
			}
		}

	}

	else if (!targetIsAttacker && ((y % 2 == 1) || (x < GameConstants::BFIELD_WIDTH - 2)))
	{
		if (targetIsTwoHex && (y % 2 == 0) && (x == GameConstants::BFIELD_WIDTH - 3)) //handle exceptional case... equivalent for above for defender side
		{
			output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::TOP_LEFT, false));
			output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::BOTTOM_LEFT, false));
		}
		else
		{
			output.checkAndPush(targetPosition.cloneInDirection(targetIsTwoHex ? BattleHex::EDir::TOP_RIGHT : BattleHex::EDir::TOP_LEFT, false));
			output.checkAndPush(targetPosition.cloneInDirection(targetIsTwoHex ? BattleHex::EDir::BOTTOM_RIGHT : BattleHex::EDir::BOTTOM_LEFT, false));

			if (!targetIsTwoHex && x < GameConstants::BFIELD_WIDTH - 3)
				output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::RIGHT, false));
			else if (targetIsTwoHex)
			{
				output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::LEFT, false).cloneInDirection(BattleHex::EDir::TOP_LEFT, false));
				output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::LEFT, false).cloneInDirection(BattleHex::EDir::BOTTOM_LEFT, false));
				if (x < GameConstants::BFIELD_WIDTH - 4)
					output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::RIGHT, false).cloneInDirection(BattleHex::EDir::RIGHT, false));
			}
		}
	}

	else if (!targetIsAttacker && y % 2 == 0)
	{
		output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::LEFT, false).cloneInDirection(BattleHex::EDir::TOP_LEFT, false));
		output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::LEFT, false).cloneInDirection(BattleHex::EDir::BOTTOM_LEFT, false));
	}

	else if (targetIsAttacker && y % 2 == 1)
	{
		output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::RIGHT, false).cloneInDirection(BattleHex::EDir::TOP_RIGHT, false));
		output.checkAndPush(targetPosition.cloneInDirection(BattleHex::EDir::RIGHT, false).cloneInDirection(BattleHex::EDir::BOTTOM_RIGHT, false));
	}
}

void BattleFlowProcessor::tryPlaceMoats(const CBattleInfoCallback & battle)
{
	const auto * town = battle.battleGetDefendedTown();

	if (!town)
		return;

	const auto & fortifications = town->fortificationsLevel();

	//Moat should be initialized here, because only here we can use spellcasting
	if (fortifications.hasMoat)
	{
		const auto * h = battle.battleGetFightingHero(BattleSide::DEFENDER);
		const auto * actualCaster = h ? static_cast<const spells::Caster*>(h) : nullptr;
		auto moatCaster = spells::SilentCaster(battle.sideToPlayer(BattleSide::DEFENDER), actualCaster);
		auto cast = spells::BattleCast(&battle, &moatCaster, spells::Mode::PASSIVE, fortifications.moatSpell.toSpell());
		auto target = spells::Target();
		cast.cast(gameHandler->spellcastEnvironment(), target);
	}
}

void BattleFlowProcessor::onBattleStarted(const CBattleInfoCallback & battle)
{
	tryPlaceMoats(battle);

	gameHandler->turnTimerHandler->onBattleStart(battle.getBattle()->getBattleID());

	if (battle.battleGetTacticDist() == 0)
		onTacticsEnded(battle);
}

void BattleFlowProcessor::trySummonGuardians(const CBattleInfoCallback & battle, const CStack * stack)
{
	if (!stack->hasBonusOfType(BonusType::SUMMON_GUARDIANS))
		return;

	std::shared_ptr<const Bonus> summonInfo = stack->getBonus(Selector::type()(BonusType::SUMMON_GUARDIANS));
	auto accessibility = battle.getAccessibility();
	CreatureID creatureData = summonInfo->subtype.as<CreatureID>();
	if (!creatureData.hasValue())
	{
		logGlobal->error("Unable to summon guardians - bonus SUMMON_GUARDIANS has invalid creature ID!");
		return;
	}
	BattleHexArray targetHexes;
	const bool targetIsBig = stack->unitType()->isDoubleWide(); //target = creature to guard
	const bool guardianIsBig = creatureData.toCreature()->isDoubleWide();

	/*Chosen idea for two hex units was to cover all possible surrounding hexes of target unit with as small number of stacks as possible.
		For one-hex targets there are four guardians - front, back and one per side (up + down).
		Two-hex targets are wider and the difference is there are two guardians per side to cover 3 hexes + extra hex in the front
		Additionally, there are special cases for starting positions etc., where guardians would be outside of battlefield if spawned normally*/
	if (!guardianIsBig)
		targetHexes = stack->getSurroundingHexes();
	else
		summonGuardiansHelper(battle, targetHexes, stack->getPosition(), stack->unitSide(), targetIsBig);

	for(const auto & hex : targetHexes)
	{
		if(accessibility.accessible(hex, guardianIsBig, stack->unitSide())) //without this multiple creatures can occupy one hex
		{
			battle::UnitInfo info;
			info.id = battle.battleNextUnitId();
			info.count =  std::max(1, stack->getCount() * summonInfo->val / 100);
			info.type = creatureData;
			info.side = stack->unitSide();
			info.position = hex;
			info.summoned = true;

			BattleUnitsChanged pack;
			pack.battleID = battle.getBattle()->getBattleID();
			pack.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
			info.save(pack.changedStacks.back().data);
			gameHandler->sendAndApply(pack);
		}
	}

	// send empty event to client
	// temporary(?) workaround to force animations to trigger
	StacksInjured fakeEvent;
	fakeEvent.battleID = battle.getBattle()->getBattleID();
	gameHandler->sendAndApply(fakeEvent);
}

void BattleFlowProcessor::castOpeningSpells(const CBattleInfoCallback & battle)
{
	for(auto i : {BattleSide::ATTACKER, BattleSide::DEFENDER})
	{
		const auto * h = battle.battleGetFightingHero(i);
		if (!h)
			continue;

		TConstBonusListPtr bl = h->getBonusesOfType(BonusType::OPENING_BATTLE_SPELL);

		for (const auto & b : *bl)
		{
			spells::BonusCaster caster(h, b);

			SpellID spellID = b->subtype.as<SpellID>();
			if (!spellID.hasValue())
			{
				logGlobal->error("unable to cast spell - OPENING_BATTLE_SPELL has invalid spell set!");
				continue;
			}
			const CSpell * spell = spellID.toSpell();

			spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
			int32_t spellLevel = b->parameters ? b->parameters->toNumber() : 3;
			parameters.setSpellLevel(spellLevel);
			parameters.setEffectDuration(b->val);
			parameters.massive = true;
			parameters.castIfPossible(gameHandler->spellcastEnvironment(), spells::Target());
		}
	}
}

void BattleFlowProcessor::onTacticsEnded(const CBattleInfoCallback & battle)
{
	//initial stacks appearance triggers, e.g. built-in bonus spells
	auto initialStacks = battle.battleGetAllStacks(true);

	for (const CStack * stack : initialStacks)
	{
		trySummonGuardians(battle, stack);
		stackEnchantedTrigger(battle, stack);
	}

	// LotS: artifacts acting when the battle starts (summons, shields, spells)
	lotsArtifactEffects(battle, true);

	// LotS: LOTS_GUARD_STANCE - extra defense from the start of combat until the unit attacks (Mountain Guard)
	for (const CStack * stack : initialStacks)
	{
		if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_GUARD_STANCE))
			continue;
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus stance(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, stack->valOfBonuses(BonusType::LOTS_GUARD_STANCE),
			BonusSourceID(BonusCustomSource::lotsGuard), BonusSubtypeID(PrimarySkill::DEFENSE));
		sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{stance});
		gameHandler->sendAndApply(sse);
	}

	// LotS: LOTS_SHIP_SPEED - more speed in a battle on a ship (the "ship" and "ship_to_ship" battlefields)
	if(battle.battleGetBattlefieldType().encode(battle.battleGetBattlefieldType().getNum()).find("ship") != std::string::npos)
	{
		for(const CStack * stack : initialStacks)
		{
			if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_SHIP_SPEED))
				continue;
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			const int extra = stack->getMovementRange() * stack->valOfBonuses(BonusType::LOTS_SHIP_SPEED) / 100;
			Bonus speed(BonusDuration::ONE_BATTLE, BonusType::STACKS_SPEED, BonusSource::OTHER, std::max(1, extra),
				BonusSourceID(BonusCustomSource::lotsGuard));
			sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{speed});
			gameHandler->sendAndApply(sse);
		}
	}

	// LotS: LOTS_DRAGON_MORALE - more morale for the battle when the enemy army has a dragon (Dragonslayer)
	for (const CStack * stack : initialStacks)
	{
		if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_DRAGON_MORALE))
			continue;
		bool dragon = false;
		for(const CStack * enemy : initialStacks)
			dragon = dragon || (enemy->alive() && enemy->unitSide() != stack->unitSide() && enemy->hasBonusOfType(BonusType::DRAGON_NATURE));
		if(!dragon)
			continue;
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus morale(BonusDuration::ONE_BATTLE, BonusType::MORALE, BonusSource::OTHER, stack->valOfBonuses(BonusType::LOTS_DRAGON_MORALE),
			BonusSourceID(BonusCustomSource::lotsGuard));
		sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{morale});
		gameHandler->sendAndApply(sse);
	}

	// LotS: LOTS_SWAMP_AROUND_START - the unit casts a swamp spell on the free hexes around itself (Sea Snake)
	for (const CStack * stack : initialStacks)
	{
		if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_SWAMP_AROUND_START))
			continue;
		SpellID swampSpell = stack->getBonus(Selector::type()(BonusType::LOTS_SWAMP_AROUND_START))->subtype.as<SpellID>();
		if(!swampSpell.hasValue())
			continue;
		const CSpell * spell = swampSpell.toSpell();
		if(!spell)
			continue;
		for(const auto & hex : stack->getSurroundingHexes())
		{
			if(!hex.isAvailable() || battle.battleGetUnitByPos(hex, true) || !battle.battleGetAllObstaclesOnPos(hex, false).empty())
				continue;
			spells::AbilityCaster caster(stack, 1);
			spells::Target spellTarget;
			spellTarget.emplace_back(hex);
			spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
			parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
		}
	}

	castOpeningSpells(battle);

	// it is possible that due to opening spells one side was eliminated -> check for end of battle
	if (owner->checkBattleStateChanges(battle))
		return;

	startNextRound(battle, true);
	activateNextStack(battle);
}

void BattleFlowProcessor::startNextRound(const CBattleInfoCallback & battle, bool isFirstRound)
{
	BattleNextRound bnr;
	bnr.battleID = battle.getBattle()->getBattleID();
	logGlobal->debug("Next round starts");
	gameHandler->sendAndApply(bnr);

	// operate on copy - removing obstacles will invalidate iterator on 'battle' container
	auto obstacles = battle.battleGetAllObstacles();
	for (const auto & obstPtr : obstacles)
	{
		const auto * sco = dynamic_cast<const SpellCreatedObstacle *>(obstPtr.get());
		if (sco && sco->turnsRemaining == 0)
			removeObstacle(battle, *obstPtr);
	}

	// LotS: LOTS_MARTYR (spell Martyr) - the martyr heals and revives val x the Power of its side's hero every round
	for(const auto * stack : battle.battleGetAllStacks(true))
	{
		if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_MARTYR))
			continue;
		const auto * martyrHero = battle.battleGetFightingHero(stack->unitSide());
		const int64_t toHeal = static_cast<int64_t>(stack->valOfBonuses(BonusType::LOTS_MARTYR)) * (martyrHero ? std::max(1, martyrHero->getPrimSkillLevel(PrimarySkill::SPELL_POWER)) : 1);
		auto state = stack->acquire();
		auto healed = state->heal(toHeal, EHealLevel::RESURRECT, EHealPower::PERMANENT);
		if(healed.healedHealthPoints > 0)
		{
			BattleUnitsChanged pack;
			pack.battleID = battle.getBattle()->getBattleID();
			UnitChanges info(state->unitId(), UnitChanges::EOperation::RESET_STATE);
			info.healthDelta = healed.healedHealthPoints;
			state->save(info.data);
			pack.changedStacks.push_back(info);
			gameHandler->sendAndApply(pack);
		}
	}

	for(const auto * stack : battle.battleGetAllStacks(true))
	{
		// LotS: also in the first round - an effect cast when the battle starts lasting 1 turn has already expired
		// here (the Preserve wolves' Pack works from the first round, the user's wish)
		if(stack->alive())
			stackEnchantedTrigger(battle, stack);
	}

	// LotS: LOTS_RANDOM_MODULE (Dalek) - every round a random module for this round: +3*val Attack, +3*val Defense
	// or +2*val Speed
	for(const auto * stack : battle.battleGetAllStacks(false))
	{
		if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_RANDOM_MODULE))
			continue;
		const int mult = std::max(1, stack->valOfBonuses(BonusType::LOTS_RANDOM_MODULE));
		const int roll = gameHandler->getRandomGenerator().nextInt(0, 2);
		Bonus module = roll == 2
			? Bonus(BonusDuration::N_TURNS, BonusType::STACKS_SPEED, BonusSource::OTHER, 2 * mult, BonusSourceID(BonusCustomSource::lotsModule))
			: Bonus(BonusDuration::N_TURNS, BonusType::PRIMARY_SKILL, BonusSource::OTHER, 3 * mult, BonusSourceID(BonusCustomSource::lotsModule),
				BonusSubtypeID(roll == 0 ? PrimarySkill::ATTACK : PrimarySkill::DEFENSE));
		module.turnsRemain = 1;
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{module});
		gameHandler->sendAndApply(sse);
		BattleLogMessage blm;
		blm.battleID = battle.getBattle()->getBattleID();
		MetaString text;
		text.appendTextID(roll == 0 ? "vcmi.lotsBattle.moduleAssault" : roll == 1 ? "vcmi.lotsBattle.moduleProtection" : "vcmi.lotsBattle.moduleMobility");
		stack->addNameReplacement(text);
		blm.lines.push_back(text);
		gameHandler->sendAndApply(blm);
	}

	// LotS: LOTS_MOON_PHASES (Moon Reaper) - the phase of this round: new, crescent, full, waning (a marker for 1 round)
	for(const auto * stack : battle.battleGetAllStacks(false))
	{
		if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_MOON_PHASES))
			continue;
		static const BonusType phases[] = {BonusType::LOTS_MOON_NEW, BonusType::LOTS_MOON_CRESCENT, BonusType::LOTS_MOON_FULL, BonusType::LOTS_MOON_WANING};
		const int round = std::max(0, battle.battleGetRound());
		Bonus phase(BonusDuration::N_TURNS, phases[round % 4], BonusSource::OTHER, 1, BonusSourceID(BonusCustomSource::lotsModule));
		phase.turnsRemain = 1;
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{phase});
		gameHandler->sendAndApply(sse);
	}

	// LotS: LOTS_ROUND_SUMMON (Iris / Aurora) - every few rounds summons creatures next to itself
	for(const auto * stack : battle.battleGetAllStacks(false))
	{
		if(!stack->alive() || stack->isClone() || !stack->hasBonusOfType(BonusType::LOTS_ROUND_SUMMON))
			continue;
		auto summon = stack->getBonus(Selector::type()(BonusType::LOTS_ROUND_SUMMON));
		int period = 2;
		try
		{
			if(summon->parameters)
				period = std::max(1, summon->parameters->toNumber());
		}
		catch(const std::runtime_error &)
		{
		}
		if(battle.battleGetRound() < 1 || battle.battleGetRound() % period != 0)
			continue;
		CreatureID creature = summon->subtype.as<CreatureID>();
		if(!creature.hasValue())
			continue;
		const bool big = creature.toCreature()->isDoubleWide();
		auto accessibility = battle.getAccessibility();
		for(const auto & hex : stack->getSurroundingHexes())
		{
			if(!accessibility.accessible(hex, big, stack->unitSide()))
				continue;
			battle::UnitInfo info;
			info.id = battle.battleNextUnitId();
			info.count = std::max(1, stack->getCount() * summon->val / 100);
			info.type = creature;
			info.side = stack->unitSide();
			info.position = hex;
			info.summoned = true;
			BattleUnitsChanged pack;
			pack.battleID = battle.getBattle()->getBattleID();
			pack.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
			info.save(pack.changedStacks.back().data);
			gameHandler->sendAndApply(pack);
			BattleLogMessage blm;
			blm.battleID = battle.getBattle()->getBattleID();
			MetaString text;
			text.appendTextID("vcmi.lotsBattle.summon");
			stack->addNameReplacement(text);
			blm.lines.push_back(text);
			gameHandler->sendAndApply(blm);
			StacksInjured fakeEvent; // forces the client to play the pending animations
			fakeEvent.battleID = battle.getBattle()->getBattleID();
			gameHandler->sendAndApply(fakeEvent);
			break;
		}
	}

	// LotS: LOTS_ROUND_SPELL_ALLIES (Blue / White Dragons, "divine energy") - every round the unit casts its spells
	// on the adjacent allied units
	for(const auto * stack : battle.battleGetAllStacks(false))
	{
		if(!stack->alive() || stack->isClone() || !stack->hasBonusOfType(BonusType::LOTS_ROUND_SPELL_ALLIES))
			continue;
		std::vector<const battle::Unit *> allies;
		for(const auto * unit : battle.battleAdjacentUnits(stack))
			if(unit->alive() && unit->unitSide() == stack->unitSide() && unit->unitId() != stack->unitId())
				allies.push_back(unit);
		if(allies.empty())
			continue;
		BattleTriggerEffect bte;
		bte.battleID = battle.getBattle()->getBattleID();
		bte.stackID = stack->unitId();
		bte.effect = BonusType::LOTS_ANIMATION;
		bte.val = static_cast<int>(BonusType::LOTS_ROUND_SPELL_ALLIES);
		bte.additionalInfo = 0;
		gameHandler->sendAndApply(bte);
		auto bonuses = stack->getBonusesOfType(BonusType::LOTS_ROUND_SPELL_ALLIES);
		for(const auto & bonus : *bonuses)
		{
			const CSpell * spell = bonus->subtype.as<SpellID>().hasValue() ? bonus->subtype.as<SpellID>().toSpell() : nullptr;
			if(!spell)
				continue;
			for(const auto * ally : allies)
			{
				if(!ally->alive())
					continue;
				spells::AbilityCaster caster(stack, std::clamp(bonus->val, 0, 3));
				spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, spell);
				spells::Target target;
				target.emplace_back(ally);
				parameters.cast(gameHandler->spellcastEnvironment(), target);
			}
		}
	}

	// LotS: artifacts acting at the start of every round
	lotsArtifactEffects(battle, false);

	// LotS: Mark of Fear (lotsSiegeFear) - in a siege of the town the attacking creatures cannot move in the first round
	const CGTownInstance * fearTown = battle.battleGetDefendedTown();
	if(isFirstRound && fearTown)
	{
		bool fear = false;
		for(const auto & bid : fearTown->getBuildings())
			if(fearTown->getTown()->buildings.count(bid) && fearTown->getTown()->buildings.at(bid)->lotsSiegeFear)
				fear = true;
		if(fear)
		{
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			for(const auto * unit : battle.battleGetUnitsIf([](const battle::Unit * u){ return u->alive() && u->unitSide() == BattleSide::ATTACKER && !u->hasBonusOfType(BonusType::SIEGE_WEAPON); }))
			{
				Bonus stop(BonusDuration::N_TURNS, BonusType::STACKS_SPEED, BonusSource::OTHER, -100, BonusSourceID(), BonusSubtypeID(), BonusValueType::PERCENT_TO_ALL);
				stop.turnsRemain = 1;
				stop.stacking = "lotsMarkOfFear";
				sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{stop});
			}
			if(!sse.toAdd.empty())
				gameHandler->sendAndApply(sse);
		}
	}

	// LotS: LOTS_FIRST_ROUND_HASTE (Taa Vaa's Crystal of Time) - in the first round own units get +val speed and act before the enemies
	if(isFirstRound)
	{
		for(auto side : {BattleSide::ATTACKER, BattleSide::DEFENDER})
		{
			const auto * hero = battle.battleGetFightingHero(side);
			if(!hero || !hero->hasBonusOfType(BonusType::LOTS_FIRST_ROUND_HASTE))
				continue;
			const int speed = hero->valOfBonuses(BonusType::LOTS_FIRST_ROUND_HASTE);
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			for(const auto * unit : battle.battleGetUnitsIf([side](const battle::Unit * u){ return u->alive() && u->unitSide() == side; }))
			{
				std::vector<Bonus> haste;
				haste.emplace_back(BonusDuration::N_TURNS, BonusType::STACKS_SPEED, BonusSource::OTHER, speed, BonusSourceID());
				haste.emplace_back(BonusDuration::N_TURNS, BonusType::LOTS_FIRST_ROUND_MARK, BonusSource::OTHER, 1, BonusSourceID());
				for(auto & b : haste)
				{
					b.turnsRemain = 1;
					b.stacking = "lotsCrystalOfTime";
				}
				sse.toAdd.emplace_back(unit->unitId(), haste);
			}
			if(!sse.toAdd.empty())
				gameHandler->sendAndApply(sse);
		}
	}
}

// LotS: hero artifacts acting at the start of the battle (battleStart) or of every round
void BattleFlowProcessor::lotsArtifactEffects(const CBattleInfoCallback & battle, bool battleStart)
{
	auto param = [](const auto & b, size_t index, int def) -> int
	{
		if(!b->parameters)
			return def;
		try
		{
			const auto & v = b->parameters->toVector();
			return index < v.size() ? v[index] : def;
		}
		catch(...)
		{
			try { return index == 0 ? b->parameters->toNumber() : def; } catch(...) { return def; }
		}
	};
	auto & rng = gameHandler->getRandomGenerator();

	// LotS town buildings in a siege: a creature joins the defenders, the attacker loses the Catapult
	const CGTownInstance * siegedTown = battle.battleGetDefendedTown();
	if(battleStart && siegedTown)
	{
		for(const auto & bid : siegedTown->getBuildings())
		{
			if(!siegedTown->getTown()->buildings.count(bid))
				continue;
			const auto & building = siegedTown->getTown()->buildings.at(bid);
			if(building->lotsSiegeSummon.hasValue())
			{
				const CreatureID creature = building->lotsSiegeSummon;
				const bool big = creature.toCreature()->isDoubleWide();
				auto accessibility = battle.getAccessibility();
				BattleHex place;
				for(int column = 0; column < GameConstants::BFIELD_WIDTH && !place.isValid(); ++column)
				{
					const int x = GameConstants::BFIELD_WIDTH - 2 - column;
					if(x < 1)
						break;
					for(int y = 0; y < GameConstants::BFIELD_HEIGHT; ++y)
					{
						BattleHex hex(x, y);
						if(hex.isAvailable() && accessibility.accessible(hex, big, BattleSide::DEFENDER))
						{
							place = hex;
							break;
						}
					}
				}
				if(place.isValid())
				{
					battle::UnitInfo info;
					info.id = battle.battleNextUnitId();
					info.count = building->lotsSiegeSummonCount;
					const auto * defHero = battle.battleGetFightingHero(BattleSide::DEFENDER);
					if(building->lotsSiegeSummonPerLevels > 0 && defHero)
						info.count = std::max<int>(info.count, static_cast<int>(defHero->level) / building->lotsSiegeSummonPerLevels);
					info.type = creature;
					info.side = BattleSide::DEFENDER;
					info.position = place;
					info.summoned = true;
					BattleUnitsChanged pack;
					pack.battleID = battle.getBattle()->getBattleID();
					pack.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
					info.save(pack.changedStacks.back().data);
					gameHandler->sendAndApply(pack);
				}
			}
			if(building->lotsSiegeNoCatapult)
			{
				BattleUnitsChanged pack;
				pack.battleID = battle.getBattle()->getBattleID();
				for(const auto * unit : battle.battleGetUnitsIf([](const battle::Unit * u){ return u->unitSide() == BattleSide::ATTACKER && u->creatureId() == CreatureID::CATAPULT; }))
					pack.changedStacks.emplace_back(unit->unitId(), UnitChanges::EOperation::REMOVE);
				if(!pack.changedStacks.empty())
					gameHandler->sendAndApply(pack);
			}
		}
	}

	if(battleStart)
	{
		const CGHeroInstance * heroes[2] = {battle.battleGetFightingHero(BattleSide::ATTACKER), battle.battleGetFightingHero(BattleSide::DEFENDER)};

		// LOTS_RANDOM_POSITIONS (Jester's Bell Hat) - all units get random places
		if((heroes[0] && heroes[0]->hasBonusOfType(BonusType::LOTS_RANDOM_POSITIONS)) || (heroes[1] && heroes[1]->hasBonusOfType(BonusType::LOTS_RANDOM_POSITIONS)))
		{
			auto units = battle.battleGetUnitsIf([](const battle::Unit * u){ return u->alive() && !u->isTurret() && !u->hasBonusOfType(BonusType::SIEGE_WEAPON); });
			RandomGeneratorUtil::randomShuffle(units, rng);
			for(const auto * unit : units)
			{
				auto accessibility = battle.getAccessibility(unit);
				std::vector<BattleHex> free;
				for(int x = 1; x < GameConstants::BFIELD_WIDTH - 1; ++x)
					for(int y = 0; y < GameConstants::BFIELD_HEIGHT; ++y)
					{
						BattleHex hex(x, y);
						if(hex.isAvailable() && accessibility.accessible(hex, unit))
							free.push_back(hex);
					}
				if(free.empty())
					continue;
				BattleStackMoved move;
				move.battleID = battle.getBattle()->getBattleID();
				move.stack = unit->unitId();
				move.tilesToMove.insert(*RandomGeneratorUtil::nextItem(free, rng));
				move.distance = 0;
				move.teleporting = true;
				gameHandler->sendAndApply(move);
			}
		}

		// LOTS_SWAP_HEROES (Cloak of Despair) - a chance that the troops fight with the other hero's skills
		// and the heroes swap their mana
		for(int s = 0; s < 2; ++s)
		{
			const CGHeroInstance * owner = heroes[s];
			const CGHeroInstance * other = heroes[1 - s];
			if(!owner || !other || !owner->hasBonusOfType(BonusType::LOTS_SWAP_HEROES))
				continue;
			if(rng.nextInt(1, 100) > owner->valOfBonuses(BonusType::LOTS_SWAP_HEROES))
				break;
			for(int t = 0; t < 2; ++t)
			{
				const CGHeroInstance * mine = heroes[t];
				const CGHeroInstance * theirs = heroes[1 - t];
				const BattleSide side = t == 0 ? BattleSide::ATTACKER : BattleSide::DEFENDER;
				const int attack = theirs->getPrimSkillLevel(PrimarySkill::ATTACK) - mine->getPrimSkillLevel(PrimarySkill::ATTACK);
				const int defence = theirs->getPrimSkillLevel(PrimarySkill::DEFENSE) - mine->getPrimSkillLevel(PrimarySkill::DEFENSE);
				SetStackEffect sse;
				sse.battleID = battle.getBattle()->getBattleID();
				for(const auto * unit : battle.battleGetUnitsIf([side](const battle::Unit * u){ return u->alive() && u->unitSide() == side; }))
				{
					std::vector<Bonus> swap;
					swap.emplace_back(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, attack, BonusSourceID(), BonusSubtypeID(PrimarySkill::ATTACK));
					swap.emplace_back(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, defence, BonusSourceID(), BonusSubtypeID(PrimarySkill::DEFENSE));
					sse.toAdd.emplace_back(unit->unitId(), swap);
				}
				if(!sse.toAdd.empty())
					gameHandler->sendAndApply(sse);
			}
			const int manaA = heroes[0]->mana;
			const int manaD = heroes[1]->mana;
			gameHandler->setManaPoints(heroes[0]->id, manaD);
			gameHandler->setManaPoints(heroes[1]->id, manaA);
			break;
		}
	}

	for(auto side : {BattleSide::ATTACKER, BattleSide::DEFENDER})
	{
		const CGHeroInstance * hero = battle.battleGetFightingHero(side);
		if(!hero)
			continue;
		const BattleSide enemySide = side == BattleSide::ATTACKER ? BattleSide::DEFENDER : BattleSide::ATTACKER;

		if(battleStart)
		{
			// LOTS_ART_SUMMON - summoned stacks next to the own starting columns
			for(const auto & b : *hero->getBonusesOfType(BonusType::LOTS_ART_SUMMON))
			{
				CreatureID creature = b->subtype.as<CreatureID>();
				if(!creature.hasValue())
					continue;
				int count = b->val;
				const int mode = param(b, 0, 0);
				const int mult = param(b, 1, 0);
				const int divisor = std::max(1, param(b, 2, 1));
				if(mode == 1)
					count += mult * hero->getPrimSkillLevel(PrimarySkill::SPELL_POWER) / divisor;
				else if(mode == 2)
					count += mult * static_cast<int>(hero->level) / divisor;
				if(count <= 0)
					continue;
				const bool big = creature.toCreature()->isDoubleWide();
				auto accessibility = battle.getAccessibility();
				BattleHex place;
				// columns closest to the own edge first
				for(int column = 0; column < GameConstants::BFIELD_WIDTH && !place.isValid(); ++column)
				{
					const int x = side == BattleSide::ATTACKER ? 1 + column : GameConstants::BFIELD_WIDTH - 2 - column;
					if(x < 1 || x > GameConstants::BFIELD_WIDTH - 2)
						continue;
					for(int y = 0; y < GameConstants::BFIELD_HEIGHT; ++y)
					{
						BattleHex hex(x, y);
						if(hex.isAvailable() && accessibility.accessible(hex, big, side))
						{
							place = hex;
							break;
						}
					}
				}
				if(!place.isValid())
					continue;
				battle::UnitInfo info;
				info.id = battle.battleNextUnitId();
				info.count = count;
				info.type = creature;
				info.side = side;
				info.position = place;
				info.summoned = true;
				BattleUnitsChanged pack;
				pack.battleID = battle.getBattle()->getBattleID();
				pack.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
				info.save(pack.changedStacks.back().data);
				gameHandler->sendAndApply(pack);
			}

			// LOTS_ART_SHIELD - shield worth a part of the total health of every own unit
			if(hero->hasBonusOfType(BonusType::LOTS_ART_SHIELD))
			{
				const int percent = hero->valOfBonuses(BonusType::LOTS_ART_SHIELD);
				SetStackEffect sse;
				sse.battleID = battle.getBattle()->getBattleID();
				for(const auto * unit : battle.battleGetUnitsIf([side](const battle::Unit * u){ return u->alive() && u->unitSide() == side && !u->isClone(); }))
				{
					const int64_t total = unit->getAvailableHealth();
					const int points = static_cast<int>(std::min<int64_t>(total * percent / 100, 1000000000));
					if(points <= 0)
						continue;
					Bonus shield(BonusDuration::ONE_BATTLE, BonusType::LOTS_SHIELD, BonusSource::OTHER, points, BonusSourceID());
					sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{shield});
				}
				if(!sse.toAdd.empty())
					gameHandler->sendAndApply(sse);
			}
		}

		// LOTS_ROUND_GROWTH (Warlord's Helmet) - every round own units get stronger until the battle ends
		if(!battleStart && hero->hasBonusOfType(BonusType::LOTS_ROUND_GROWTH))
		{
			const int growth = hero->valOfBonuses(BonusType::LOTS_ROUND_GROWTH);
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			for(const auto * unit : battle.battleGetUnitsIf([side](const battle::Unit * u){ return u->alive() && u->unitSide() == side; }))
			{
				std::vector<Bonus> grow;
				grow.emplace_back(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, growth, BonusSourceID(), BonusSubtypeID(PrimarySkill::ATTACK));
				grow.emplace_back(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, growth, BonusSourceID(), BonusSubtypeID(PrimarySkill::DEFENSE));
				grow[0].stacking = grow[1].stacking = "lotsRoundGrowth" + std::to_string(battle.battleGetRound());
				sse.toAdd.emplace_back(unit->unitId(), grow);
			}
			if(!sse.toAdd.empty())
				gameHandler->sendAndApply(sse);
		}

		// LOTS_ART_SPELL - spells on own / enemy units
		for(const auto & b : *hero->getBonusesOfType(BonusType::LOTS_ART_SPELL))
		{
			const int when = param(b, 0, 0);
			if((when == 0) != battleStart)
				continue;
			const SpellID spellID = b->subtype.as<SpellID>();
			if(!spellID.hasValue())
				continue;
			const CSpell * spell = spellID.toSpell();
			const BattleSide targetSide = param(b, 1, 0) == 1 ? enemySide : side;
			const int targets = param(b, 2, 0);
			int rounds = param(b, 3, 0);
			if(rounds <= 0)
				rounds = std::max(1, hero->getPrimSkillLevel(PrimarySkill::SPELL_POWER));

			if(targets == -3)
			{
				// a spell without a target (e.g. Land Mine)
				spells::BattleCast parameters(&battle, hero, spells::Mode::PASSIVE, spell);
				parameters.setSpellLevel(std::clamp(b->val, 0, 3));
				parameters.setEffectDuration(rounds);
				parameters.castIfPossible(gameHandler->spellcastEnvironment(), spells::Target());
				continue;
			}
			if(targets == -2)
			{
				// the middle of the battlefield (e.g. Force Field)
				spells::BattleCast parameters(&battle, hero, spells::Mode::PASSIVE, spell);
				parameters.setSpellLevel(std::clamp(b->val, 0, 3));
				parameters.setEffectDuration(rounds);
				spells::Target target;
				target.emplace_back(BattleHex(GameConstants::BFIELD_WIDTH / 2, GameConstants::BFIELD_HEIGHT / 2));
				parameters.castIfPossible(gameHandler->spellcastEnvironment(), target);
				continue;
			}
			std::vector<const battle::Unit *> units;
			if(targets == -1)
			{
				// the enemy unit that acts first
				std::vector<battle::Units> q;
				battle.battleGetTurnOrder(q, 50, 0);
				for(const auto & turn : q)
				{
					for(const auto * u : turn)
						if(u->alive() && u->unitSide() == targetSide && !u->isClone() && !u->hasBonusOfType(BonusType::SIEGE_WEAPON))
						{
							units.push_back(u);
							break;
						}
					if(!units.empty())
						break;
				}
			}
			else
			{
				auto all = battle.battleGetUnitsIf([targetSide](const battle::Unit * u){ return u->alive() && u->unitSide() == targetSide && !u->isClone(); });
				units.assign(all.begin(), all.end());
				RandomGeneratorUtil::randomShuffle(units, rng);
				if(targets > 0 && static_cast<int>(units.size()) > targets)
					units.resize(targets);
			}
			for(const auto * unit : units)
			{
				if(!unit->alive())
					continue;
				spells::BattleCast parameters(&battle, hero, spells::Mode::PASSIVE, spell);
				parameters.setSpellLevel(std::clamp(b->val, 0, 3));
				parameters.setEffectDuration(rounds);
				spells::Target target;
				target.emplace_back(unit);
				parameters.castIfPossible(gameHandler->spellcastEnvironment(), target);
			}
		}
	}
}

const CStack * BattleFlowProcessor::getNextStack(const CBattleInfoCallback & battle)
{
	std::vector<battle::Units> q;
	battle.battleGetTurnOrder(q, 1, 0, -1); //todo: get rid of "turn -1"

	if(q.empty())
		return nullptr;

	if(q.front().empty())
		return nullptr;

	const auto * next = q.front().front();
	const auto * stack = dynamic_cast<const CStack *>(next);

	// regeneration takes place before everything else but only during first turn attempt in each round
	// also works under blind and similar effects
	if(stack && stack->alive() && !stack->waiting)
	{
		BattleTriggerEffect bte;
		bte.battleID = battle.getBattle()->getBattleID();
		bte.stackID = stack->unitId();
		bte.effect = BonusType::HP_REGENERATION;

		const int32_t lostHealth = stack->getMaxHealth() - stack->getFirstHPleft();
		if(stack->hasBonusOfType(BonusType::HP_REGENERATION))
			bte.val = std::min(lostHealth, stack->valOfBonuses(BonusType::HP_REGENERATION));

		// LotS: LOTS_REGEN_RESURRECT - the regeneration beyond the first unit's health brings units back
		if(stack->hasBonusOfType(BonusType::HP_REGENERATION) && stack->hasBonusOfType(BonusType::LOTS_REGEN_RESURRECT))
		{
			auto state = stack->acquire();
			int64_t toHeal = stack->valOfBonuses(BonusType::HP_REGENERATION);
			auto healed = state->heal(toHeal, EHealLevel::RESURRECT, EHealPower::PERMANENT);
			if(healed.healedHealthPoints > 0)
			{
				BattleUnitsChanged pack;
				pack.battleID = battle.getBattle()->getBattleID();
				UnitChanges info(state->unitId(), UnitChanges::EOperation::RESET_STATE);
				info.healthDelta = healed.healedHealthPoints;
				state->save(info.data);
				pack.changedStacks.push_back(info);
				gameHandler->sendAndApply(pack);
			}
			bte.val = 0;
		}

		if(bte.val) // anything to heal
			gameHandler->sendAndApply(bte);
	}

	if(!next || !next->willMove())
		return nullptr;

	return stack;
}

void BattleFlowProcessor::activateNextStack(const CBattleInfoCallback & battle)
{
	// Find next stack that requires manual control
	for (;;)
	{
		// battle has ended
		if (owner->checkBattleStateChanges(battle))
			return;

		const CStack * next = getNextStack(battle);

		if (!next)
		{
			// No stacks to move - start next round
			startNextRound(battle, false);
			next = getNextStack(battle);
			if (!next)
				throw std::runtime_error("Failed to find valid stack to act!");
		}

		BattleUnitsChanged removeGhosts;
		removeGhosts.battleID = battle.getBattle()->getBattleID();

		auto pendingGhosts = battle.battleGetStacksIf([](const CStack * stack){
			return stack->ghostPending;
		});

		for(const auto * stack : pendingGhosts)
			removeGhosts.changedStacks.emplace_back(stack->unitId(), UnitChanges::EOperation::REMOVE);

		if(!removeGhosts.changedStacks.empty())
			gameHandler->sendAndApply(removeGhosts);

		gameHandler->turnTimerHandler->onBattleNextStack(battle.getBattle()->getBattleID(), *next);

		if (!tryMakeAutomaticAction(battle, next))
		{
			if(next->alive()) {
				setActiveStack(battle, next, BattleUnitTurnReason::TURN_QUEUE);
				break;
			}
		}
	}
}

bool BattleFlowProcessor::tryMakeAutomaticAction(const CBattleInfoCallback & battle, const CStack * next)
{
	if(tryActivateMoralePenalty(battle, next))
		return true;

	if(tryActivateBerserkPenalty(battle, next))
		return true;

	if(handleForcedCpuControlledUnit(battle, next))
		return true;

	stackTurnTrigger(battle, next); //various effects

	if(next->fear)
	{
		makeStackDoNothing(battle, next); //end immediately if stack was affected by fear
		return true;
	}

	return false;
}

bool BattleFlowProcessor::tryActivateMoralePenalty(const CBattleInfoCallback & battle, const CStack * next)
{
	// check for bad morale => freeze
	int nextStackMorale = next->moraleVal();
	if(!next->hadMorale && !next->waited() && nextStackMorale < 0)
	{
		ObjectInstanceID ownerArmy = battle.getBattle()->getSideArmy(next->unitSide())->id;
		if (gameHandler->randomizer->rollBadMorale(ownerArmy, -nextStackMorale))
		{
			//unit loses its turn - empty freeze action
			BattleAction ba;
			ba.actionType = EActionType::BAD_MORALE;
			ba.side = next->unitSide();
			ba.stackNumber = next->unitId();

			makeAutomaticAction(battle, next, ba);
			return true;
		}
	}
	return false;
}

bool BattleFlowProcessor::tryActivateBerserkPenalty(const CBattleInfoCallback & battle, const CStack * next)
{
	if (next->hasBonusOfType(BonusType::ATTACKS_NEAREST_CREATURE)) //while in berserk
	{
		ForcedAction forcedAction = battle.getBerserkForcedAction(next);
		if (forcedAction.type == EActionType::SHOOT)
		{
			BattleAction rangeAttack;
			rangeAttack.actionType = EActionType::SHOOT;
			rangeAttack.side = next->unitSide();
			rangeAttack.stackNumber = next->unitId();
			rangeAttack.aimToUnit(forcedAction.target);
			makeAutomaticAction(battle, next, rangeAttack);
		}
		else if (forcedAction.type == EActionType::WALK_AND_ATTACK)
		{
			BattleAction meleeAttack;
			meleeAttack.actionType = EActionType::WALK_AND_ATTACK;
			meleeAttack.side = next->unitSide();
			meleeAttack.stackNumber = next->unitId();
			meleeAttack.aimToHex(forcedAction.position);
			meleeAttack.aimToUnit(forcedAction.target);
			makeAutomaticAction(battle, next, meleeAttack);
		} else if (forcedAction.type == EActionType::WALK)
		{
			BattleAction movement;
			movement.actionType = EActionType::WALK;
			movement.stackNumber = next->unitId();
			movement.aimToHex(forcedAction.position);
			makeAutomaticAction(battle, next, movement);
		}
		else
		{
			makeStackDoNothing(battle, next);
		}
		return true;
	}
	return false;
}

bool BattleFlowProcessor::handleForcedCpuControlledUnit(const CBattleInfoCallback & battle, const CStack * next)
{
	if (tryMakeAutomaticActionOfRangedUnit(battle, next))
		return true;

	if (tryMakeAutomaticActionOfMeleeUnit(battle, next))
		return true;

	if (tryMakeAutomaticActionOfCatapult(battle, next))
		return true;

	if (tryMakeAutomaticActionOfFirstAidTent(battle, next))
		return true;

	return false;
}

bool BattleFlowProcessor::tryMakeAutomaticActionOfRangedUnit(const CBattleInfoCallback & battle, const CStack * next) //TODO: optimize readability based on tryMakeAutomaticActionOfMeleeUnit
{
	const CGHeroInstance * curOwner = battle.battleGetOwnerHero(next);
	const CreatureID stackCreatureId = next->unitType()->getId();

	if (next->hasBonusOfType(BonusType::CPU_CONTROLLED) && (battle.battleCanShoot(next) || !next->isMeleeAttacker())
		&& (!curOwner || !gameHandler->randomizer->rollCombatAbility(curOwner->id, curOwner->valOfBonuses(BonusType::MANUAL_CONTROL, BonusSubtypeID(stackCreatureId)))))
	{
		BattleAction attack;
		attack.actionType = EActionType::SHOOT;
		attack.side = next->unitSide();
		attack.stackNumber = next->unitId();

		const TStacks possibleTargets = battle.battleGetStacksIf([&next, &battle](const CStack * s)
		{
			return s->unitOwner() != next->unitOwner() && s->isValidTarget() && battle.battleCanShoot(next, s->getPosition());
		});

		struct TargetInfo
		{
			bool insideTheWalls;
			bool canAttackNextTurn;
			bool isParalyzed;
			bool isMachine;
			double towerAttackValue;
			const CStack * stack;
		};

		const auto & getCanAttackNextTurn = [&battle] (const battle::Unit * unit)
		{
			if (battle.battleCanShoot(unit))
				return true;

			auto units = battle.battleAliveUnits();
			auto availableHexes = battle.battleGetAvailableHexes(unit, true);

			for (const auto * otherUnit : units)
			{
				if (battle.battleCanAttackUnit(unit, otherUnit))
					for (auto position : otherUnit->getHexes())
					{
						if (battle.battleCanAttackHex(availableHexes, unit, position))
							return true;
					}
			}
			return false;
		};

		std::vector<TargetInfo> targetsInfo;

		for (const CStack * possibleTarget : possibleTargets)
		{
			bool isMachine = possibleTarget->unitType()->warMachine != ArtifactID::NONE;
			bool isParalyzed = possibleTarget->hasBonusOfType(BonusType::NOT_ACTIVE) && !isMachine;
			const TargetInfo targetInfo =
			{
				battle.battleIsInsideWalls(possibleTarget->getPosition()),
				getCanAttackNextTurn(possibleTarget),
				isParalyzed,
				isMachine,
				calculateTowerAttackValue(battle, next, possibleTarget),
				possibleTarget
			};
			targetsInfo.push_back(targetInfo);
		}

		const auto & isBetterTarget = [](const TargetInfo & candidate, const TargetInfo & current)
		{
			if (candidate.isParalyzed != current.isParalyzed)
				return candidate.isParalyzed < current.isParalyzed;

			if (candidate.isMachine != current.isMachine)
				return candidate.isMachine < current.isMachine;

			if (candidate.canAttackNextTurn != current.canAttackNextTurn)
				return candidate.canAttackNextTurn > current.canAttackNextTurn;

			if (candidate.insideTheWalls != current.insideTheWalls)
				return candidate.insideTheWalls > current.insideTheWalls;

			return candidate.towerAttackValue > current.towerAttackValue;
		};

		const TargetInfo * target = nullptr;

		for(const auto & elem : targetsInfo)
		{
			if (target == nullptr || isBetterTarget(elem, *target))
				target = &elem;
		}

		if(target == nullptr)
		{
			makeStackDoNothing(battle, next);
		}
		else
		{
			attack.aimToUnit(target->stack);
			makeAutomaticAction(battle, next, attack);
		}
		return true;
	}
	return false;
}

bool BattleFlowProcessor::tryMakeAutomaticActionOfMeleeUnit(const CBattleInfoCallback & battle, const CStack * actingStack)
{
	struct TargetInfo
	{
		bool isMachine = false;
		bool isParalyzed = false;
		bool isReachable = false;
		BattleHex attackableFromHex = BattleHex::INVALID;
		double attackValue = -1.0;
		const CStack * stack = nullptr;

		bool isBetterThan(const TargetInfo & other) const
		{
			if (isParalyzed != other.isParalyzed) return isParalyzed < other.isParalyzed;
			if (isMachine != other.isMachine) return isMachine < other.isMachine;
			if (isReachable != other.isReachable) return isReachable > other.isReachable;
			return attackValue > other.attackValue;
		}
	};

	const CGHeroInstance * curOwner = battle.battleGetOwnerHero(actingStack);
	const CreatureID stackCreatureId = actingStack->unitType()->getId();

	if (!actingStack->hasBonusOfType(BonusType::CPU_CONTROLLED) || battle.battleCanShoot(actingStack))
		return false;

	if (curOwner && gameHandler->randomizer->rollCombatAbility(curOwner->id, curOwner->valOfBonuses(BonusType::MANUAL_CONTROL, BonusSubtypeID(stackCreatureId))))
		return false;

	ReachabilityInfo reachabilityCache = battle.getReachability(actingStack);

	const TStacks possibleTargets = battle.battleGetStacksIf([&actingStack, &battle](const CStack * s)
	{
		return s->unitOwner() != actingStack->unitOwner() && s->isValidTarget()
		&& (!battle.isEnemyUnitWithinSpecifiedRange(actingStack->position, s, actingStack->getMovementRange())
		|| (battle.isEnemyUnitWithinSpecifiedRange(actingStack->position, s, actingStack->getMovementRange()) && !s->getAttackableHexes(actingStack).empty()));
	});

	TargetInfo bestTarget;

	for (const CStack * possibleTarget : possibleTargets)
	{
		bool isMachine = possibleTarget->unitType()->warMachine != ArtifactID::NONE;
		bool isParalyzed = possibleTarget->hasBonusOfType(BonusType::NOT_ACTIVE) && !isMachine;

		BattleHexArray attackableHexes;
		const auto availableHexes = battle.battleGetAvailableHexes(reachabilityCache, actingStack, true);

		for(const BattleHex & targetHex : possibleTarget->getHexes())
		{
			for(int direction = 0; direction < 8; ++direction)
			{
				auto directionEnum = static_cast<BattleHex::EDir>(direction);
				if(!battle.battleCanAttackHex(availableHexes, actingStack, targetHex, directionEnum))
					continue;

				BattleHex attackFromHex = battle.fromWhichHexAttack(actingStack, targetHex, directionEnum);
				if(availableHexes.contains(attackFromHex))
					attackableHexes.insert(attackFromHex);
			}
		}

		bool isReachable = !attackableHexes.empty();
		if(!isReachable)
			continue;

		BattleHex closestTargetAdjacentHex = boost::min_element(attackableHexes, [&reachabilityCache](const BattleHex & lhs, const BattleHex & rhs)
		{
			return reachabilityCache.distances[lhs.toInt()] < reachabilityCache.distances[rhs.toInt()];
		})[0];

		TargetInfo currentTarget =
		{
			isMachine,
			isParalyzed,
			isReachable,
			closestTargetAdjacentHex,
			calculateTowerAttackValue(battle, actingStack, possibleTarget),
			possibleTarget
		};

		if (!bestTarget.stack || currentTarget.isBetterThan(bestTarget))
			bestTarget = currentTarget;
	}

	if(!bestTarget.stack)
	{
		makeStackDoNothing(battle, actingStack);
	}
	else
	{
		if(bestTarget.isReachable)
		{
			BattleAction meleeAttack = BattleAction::makeMeleeAttack(actingStack, bestTarget.stack, bestTarget.attackableFromHex);
			makeAutomaticAction(battle, actingStack, meleeAttack);
		}
		else if(actingStack->getMovementRange() > 0)
		{
			BattleHex intermediaryHex = battle.getClosestHexToTargetInRange(reachabilityCache, *actingStack, bestTarget.attackableFromHex);
			if(intermediaryHex == BattleHex::INVALID)
			{
				makeStackDoNothing(battle, actingStack);
			}

			BattleAction moveAction = BattleAction::makeMove(actingStack, intermediaryHex);
			makeAutomaticAction(battle, actingStack, moveAction);
		}
		else
		{
			makeStackDoNothing(battle, actingStack);
		}
	}

	return true;
}

bool BattleFlowProcessor::tryMakeAutomaticActionOfCatapult(const CBattleInfoCallback & battle, const CStack * next)
{
	const CGHeroInstance * curOwner = battle.battleGetOwnerHero(next);
	if (next->unitType()->getId() == CreatureID::CATAPULT)
	{
		const auto & attackableBattleHexes = battle.getAttackableWallParts();

		if (attackableBattleHexes.empty())
		{
			makeStackDoNothing(battle, next);
			return true;
		}

		if (!curOwner || !gameHandler->randomizer->rollCombatAbility(curOwner->id, curOwner->valOfBonuses(BonusType::MANUAL_CONTROL, BonusSubtypeID(CreatureID(CreatureID::CATAPULT)))))
		{
			BattleAction attack;
			attack.actionType = EActionType::CATAPULT;
			attack.side = next->unitSide();
			attack.stackNumber = next->unitId();

			makeAutomaticAction(battle, next, attack);
			return true;
		}
	}
	return false;
}

bool BattleFlowProcessor::tryMakeAutomaticActionOfFirstAidTent(const CBattleInfoCallback & battle, const CStack * next)
{
	const CGHeroInstance * curOwner = battle.battleGetOwnerHero(next);
	if (next->unitType()->getId() == CreatureID::FIRST_AID_TENT)
	{
		TStacks possibleStacks = battle.battleGetStacksIf([&next](const CStack * s)
		{
			return s->unitOwner() == next->unitOwner() && s->canBeHealed();
		});

		if (possibleStacks.empty())
		{
			makeStackDoNothing(battle, next);
			return true;
		}

		if (!curOwner || !gameHandler->randomizer->rollCombatAbility(curOwner->id, curOwner->valOfBonuses(BonusType::MANUAL_CONTROL, BonusSubtypeID(CreatureID(CreatureID::FIRST_AID_TENT)))))
		{
			RandomGeneratorUtil::randomShuffle(possibleStacks, gameHandler->getRandomGenerator());
			const CStack * toBeHealed = possibleStacks.front();

			BattleAction heal;
			heal.actionType = EActionType::STACK_HEAL;
			heal.aimToUnit(toBeHealed);
			heal.side = next->unitSide();
			heal.stackNumber = next->unitId();

			makeAutomaticAction(battle, next, heal);
			return true;
		}
	}
	return false;
}

bool BattleFlowProcessor::rollGoodMorale(const CBattleInfoCallback & battle, const CStack * next)
{
	//check for good morale
	auto nextStackMorale = next->moraleVal();
	if(    !next->hadMorale
		&& !next->defending
		&& !next->waited()
		&& !next->fear
		&& next->alive()
		&& next->canMove()
		&& nextStackMorale > 0)
	{
		ObjectInstanceID ownerArmy = battle.getBattle()->getSideArmy(next->unitSide())->id;
		if (gameHandler->randomizer->rollGoodMorale(ownerArmy, nextStackMorale))
		{
			BattleTriggerEffect bte;
			bte.battleID = battle.getBattle()->getBattleID();
			bte.stackID = next->unitId();
			bte.effect = BonusType::MORALE;
			bte.val = 1;
			bte.additionalInfo = 0;
			gameHandler->sendAndApply(bte); //play animation
			return true;
		}
	}
	return false;
}

void BattleFlowProcessor::onActionMade(const CBattleInfoCallback & battle, const BattleAction &ba)
{
	const auto * actedStack = battle.battleGetStackByID(ba.stackNumber, false);
	const auto * activeStack = battle.battleActiveUnit();
	if (ba.actionType == EActionType::END_TACTIC_PHASE)
	{
		onTacticsEnded(battle);
		return;
	}


	//we're after action, all results applied

	// LotS: LOTS_LAMENT (Dark Mourner) - every whole unit that died within 3 hexes of it: +val% damage for the battle
	// (up to addInfo%), and the enemies next to it -1 morale for a turn
	for(const auto * dead : battle.battleGetUnitsIf([](const battle::Unit * u)
		{
			return !u->alive() && !u->isGhost() && !u->hasBonusOfType(BonusType::LOTS_LAMENTED);
		}))
	{
		SetStackEffect mark;
		mark.battleID = battle.getBattle()->getBattleID();
		mark.toAdd.emplace_back(dead->unitId(), std::vector<Bonus>{
			Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_LAMENTED, BonusSource::OTHER, 1, BonusSourceID())});
		gameHandler->sendAndApply(mark);
		for(const auto * mourner : battle.battleGetUnitsIf([](const battle::Unit * u)
			{
				return u->alive() && !u->isGhost() && u->hasBonusOfType(BonusType::LOTS_LAMENT);
			}))
		{
			if(BattleHex::getDistance(mourner->getPosition(), dead->getPosition()) > 3)
				continue;
			auto lament = mourner->getBonus(Selector::type()(BonusType::LOTS_LAMENT));
			int cap = 50;
			if(lament && lament->parameters)
			{
				try { cap = lament->parameters->toNumber(); } catch(...) {}
			}
			const int have = mourner->valOfBonuses(BonusType::LOTS_LAMENT_STACKS);
			const int add = std::min(lament ? lament->val : 10, cap - have);
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			if(add > 0)
				sse.toAdd.emplace_back(mourner->unitId(), std::vector<Bonus>{
					Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_LAMENT_STACKS, BonusSource::OTHER, add, BonusSourceID()),
					Bonus(BonusDuration::ONE_BATTLE, BonusType::GENERAL_DAMAGE_PREMY, BonusSource::OTHER, add, BonusSourceID())});
			for(const auto * enemy : battle.battleGetUnitsIf([mourner](const battle::Unit * u)
				{
					return u->alive() && !u->isGhost() && u->unitSide() != mourner->unitSide();
				}))
			{
				bool next = false;
				for(const auto & a : mourner->getHexes())
					for(const auto & b : enemy->getHexes())
						next = next || BattleHex::mutualPosition(a, b) != BattleHex::NONE;
				if(!next)
					continue;
				Bonus morale(BonusDuration::N_TURNS, BonusType::MORALE, BonusSource::OTHER, -1, BonusSourceID());
				morale.turnsRemain = 1;
				sse.toAdd.emplace_back(enemy->unitId(), std::vector<Bonus>{morale});
			}
			if(!sse.toAdd.empty())
				gameHandler->sendAndApply(sse);
		}
	}

	// check whether action has ended the battle
	if(owner->checkBattleStateChanges(battle))
		return;

	// tactics - next stack will be selected by player
	if(battle.battleGetTacticDist() != 0)
		return;

	// creature will not skip the turn after casting a spell if spell uses canCastWithoutSkip
	if(ba.actionType == EActionType::MONSTER_SPELL)
	{
		assert(activeStack != nullptr);
		assert(actedStack != nullptr);

		// NOTE: in case of random spellcaster, (e.g. Master Genie) spell has been selected by server and was not present in action received from player
		if(actedStack->castSpellThisTurn && ba.spell.hasValue() && ba.spell.toSpell()->canCastWithoutSkip())
		{
			setActiveStack(battle, actedStack, BattleUnitTurnReason::UNIT_SPELLCAST);
			return;
		}
	}

	if (ba.isUnitAction())
	{
		assert(activeStack != nullptr);
		assert(actedStack != nullptr);

		// LotS: LOTS_ACT_AGAIN_WHEN_WHIPPED - the unit an ally cast the whip spell on acts at once (Ammut)
		if(ba.actionType == EActionType::MONSTER_SPELL && ba.spell.hasValue())
		{
			auto targets = ba.getTarget(&battle);
			const battle::Unit * whipped = targets.empty() ? nullptr : targets.front().unitValue;
			if(!whipped && !targets.empty())
				whipped = battle.battleGetUnitByPos(targets.front().hexValue, true);
			const CStack * whippedStack = whipped ? battle.battleGetStackByID(whipped->unitId()) : nullptr;
			if(whippedStack && whippedStack->alive() && whippedStack->unitId() != actedStack->unitId()
				&& whippedStack->unitSide() == actedStack->unitSide()
				&& whippedStack->hasBonusOfType(BonusType::LOTS_ACT_AGAIN_WHEN_WHIPPED, BonusSubtypeID(ba.spell)))
			{
				setActiveStack(battle, whippedStack, BattleUnitTurnReason::MORALE);
				return;
			}
		}

		// LotS: LOTS_EXTRA_TURN (e.g. the Judge after an execution) - the unit acts again
		if(actedStack->alive() && actedStack->hasBonusOfType(BonusType::LOTS_EXTRA_TURN))
		{
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			std::vector<Bonus> remove;
			for(const auto & bonus : *actedStack->getBonusesOfType(BonusType::LOTS_EXTRA_TURN))
				remove.push_back(*bonus);
			sse.toRemove.emplace_back(actedStack->unitId(), remove);
			gameHandler->sendAndApply(sse);
			setActiveStack(battle, actedStack, BattleUnitTurnReason::MORALE);
			return;
		}

		// LotS: LOTS_ACT_TWICE - a second action each round (after a move, attack, shot or creature spell)
		if(actedStack->alive() && actedStack->hasBonusOfType(BonusType::LOTS_ACT_TWICE) && !actedStack->hasBonusOfType(BonusType::LOTS_ACTED_TWICE)
			&& (ba.actionType == EActionType::WALK || ba.actionType == EActionType::WALK_AND_ATTACK || ba.actionType == EActionType::SHOOT
				|| ba.actionType == EActionType::MONSTER_SPELL))
		{
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			Bonus used(BonusDuration::N_TURNS, BonusType::LOTS_ACTED_TWICE, BonusSource::OTHER, 1, BonusSourceID());
			used.turnsRemain = 1;
			sse.toAdd.emplace_back(actedStack->unitId(), std::vector<Bonus>{used});
			gameHandler->sendAndApply(sse);
			setActiveStack(battle, actedStack, BattleUnitTurnReason::MORALE);
			return;
		}

		if (rollGoodMorale(battle, actedStack))
		{
			// Good morale - same stack makes 2nd turn
			setActiveStack(battle, actedStack, BattleUnitTurnReason::MORALE);
			return;
		}
	}
	else
	{
		if (activeStack && activeStack->alive())
		{
			bool activeStackAffectedBySpell = !activeStack->canMove() ||
				tryActivateBerserkPenalty(battle, battle.battleGetStackByID(battle.getBattle()->getActiveStackID()));

			// this is action made by hero AND unit is neither killed nor affected by reflected spell like blind or berserk
			// keep current active stack for next action
			if (!activeStackAffectedBySpell)
			{
				setActiveStack(battle, activeStack, BattleUnitTurnReason::HERO_SPELLCAST);
				return;
			}
		}
	}

	activateNextStack(battle);
}

void BattleFlowProcessor::makeStackDoNothing(const CBattleInfoCallback & battle, const CStack * next)
{
	BattleAction doNothing;
	doNothing.actionType = EActionType::NO_ACTION;
	doNothing.side = next->unitSide();
	doNothing.stackNumber = next->unitId();

	makeAutomaticAction(battle, next, doNothing);
}

bool BattleFlowProcessor::makeAutomaticAction(const CBattleInfoCallback & battle, const CStack *stack, const BattleAction &ba)
{
	BattleSetActiveStack bsa;
	bsa.battleID = battle.getBattle()->getBattleID();
	bsa.stack = stack->unitId();
	bsa.reason = BattleUnitTurnReason::AUTOMATIC_ACTION;
	gameHandler->sendAndApply(bsa);

	bool ret = owner->makeAutomaticBattleAction(battle, ba);
	return ret;
}

void BattleFlowProcessor::stackEnchantedTrigger(const CBattleInfoCallback & battle, const CStack * st)
{
	auto bl = *(st->getBonusesOfType(BonusType::ENCHANTED));
	for(const auto & b : bl)
	{
		if (!b->subtype.as<SpellID>().hasValue())
			continue;

		const CSpell * sp = b->subtype.as<SpellID>().toSpell();
		const int32_t val = bl.valOfBonuses(Selector::typeSubtype(b->type, b->subtype));
		const int32_t level = ((val > 3) ? (val - 3) : val);

		spells::BattleCast battleCast(&battle, st, spells::Mode::PASSIVE, sp);
		//this makes effect accumulate for at most 50 turns by default, but effect may be permanent and last till the end of battle
		battleCast.setEffectDuration(50);
		battleCast.setSpellLevel(level);
		spells::Target target;

		if(val > 3)
		{
			for(const auto * s : battle.battleGetAllStacks())
				if(battle.battleMatchOwner(st, s, true) && s->isValidTarget()) //all allied
					target.emplace_back(s);
		}
		else
		{
			target.emplace_back(st);
		}
		battleCast.applyEffects(gameHandler->spellcastEnvironment(), target, false, true);
	}
}

void BattleFlowProcessor::removeObstacle(const CBattleInfoCallback & battle, const CObstacleInstance & obstacle)
{
	BattleObstaclesChanged obsRem;
	obsRem.battleID = battle.getBattle()->getBattleID();
	obsRem.changes.emplace_back(obstacle.uniqueID, ObstacleChanges::EOperation::REMOVE);
	gameHandler->sendAndApply(obsRem);
}

void BattleFlowProcessor::stackTurnTrigger(const CBattleInfoCallback & battle, const CStack *st)
{
	BattleTriggerEffect bte;
	bte.battleID = battle.getBattle()->getBattleID();
	bte.stackID = st->unitId();
	bte.effect = BonusType::NONE;
	bte.val = 0;
	bte.additionalInfo = 0;
	if (st->alive())
	{
		//unbind
		if (st->hasBonusOfType(BonusType::BIND_EFFECT))
		{
			bool unbind = true;
			BonusList bl = *(st->getBonusesOfType(BonusType::BIND_EFFECT));
			auto adjacent = battle.battleAdjacentUnits(st);

			for (const auto & b : bl)
			{
				if(b->parameters)
				{
					const CStack * stack = battle.battleGetStackByID(b->parameters->toNumber()); //binding stack must be alive and adjacent
					if(stack && vstd::contains(adjacent, stack)) //binding stack is still present
						unbind = false;
				}
				else
				{
					unbind = false;
				}
			}
			if (unbind)
			{
				BattleSetStackProperty ssp;
				ssp.battleID = battle.getBattle()->getBattleID();
				ssp.which = BattleSetStackProperty::UNBIND;
				ssp.stackID = st->unitId();
				gameHandler->sendAndApply(ssp);
			}
		}

		if (st->hasBonusOfType(BonusType::POISON))
		{
			std::shared_ptr<const Bonus> b = st->getFirstBonus(Selector::source(BonusSource::SPELL_EFFECT, BonusSourceID(SpellID(SpellID::POISON))).And(Selector::type()(BonusType::STACK_HEALTH)));
			if (b) //TODO: what if not?...
			{
				bte.val = std::max (b->val - 10, -(st->valOfBonuses(BonusType::POISON)));
				if (bte.val < b->val) //(negative) poison effect increases - update it
				{
					bte.effect = BonusType::POISON;
					gameHandler->sendAndApply(bte);
				}
			}
		}
		if(st->hasBonusOfType(BonusType::MANA_DRAIN) && !st->drainedMana)
		{
			const CGHeroInstance * opponentHero = battle.battleGetFightingHero(battle.otherSide(st->unitSide()));
			if(opponentHero)
			{
				ui32 manaDrained = st->valOfBonuses(BonusType::MANA_DRAIN);
				vstd::amin(manaDrained, opponentHero->mana);
				if(manaDrained)
				{
					bte.effect = BonusType::MANA_DRAIN;
					bte.val = manaDrained;
					bte.additionalInfo = opponentHero->id.getNum(); //for sanity
					gameHandler->sendAndApply(bte);
				}
			}
		}
		if (st->hasBonusOfType(BonusType::FEARFUL))
		{
			int chance = st->valOfBonuses(BonusType::FEARFUL);
			ObjectInstanceID opponentArmyID = battle.battleGetArmyObject(battle.otherSide(st->unitSide()))->id;

			if (gameHandler->randomizer->rollCombatAbility(opponentArmyID, chance))
			{
				bte.effect = BonusType::FEARFUL;
				gameHandler->sendAndApply(bte);
			}
		}
		BonusList bl = *(st->getBonuses(Selector::type()(BonusType::ENCHANTER)));
		bl.remove_if([](const Bonus * b)
		{
			return b->subtype.as<SpellID>() == SpellID::NONE;
		});

		BattleSide side = battle.playerToSide(st->unitOwner());
		if(st->canCast())
		{
			bool cast = false;
			while(!bl.empty() && !cast)
			{
				auto bonus = *RandomGeneratorUtil::nextItem(bl, gameHandler->getRandomGenerator());
				auto spellID = bonus->subtype.as<SpellID>();
				const CSpell * spell = SpellID(spellID).toSpell();
				bl.remove_if([&bonus](const Bonus * b)
				{
					return b == bonus.get();
				});

				if (battle.battleGetEnchanterCounter(side) != 0 && bonus->parameters && bonus->parameters->toNumber() != 0)
					continue; // cooldown

				spells::BattleCast parameters(&battle, st, spells::Mode::ENCHANTER, spell);
				parameters.setSpellLevel(bonus->val);

				//todo: recheck effect level
				if(parameters.castIfPossible(gameHandler->spellcastEnvironment(), spells::Target(1, parameters.massive ? spells::Destination() : spells::Destination(st))))
				{
					cast = true;

					int cooldown = bonus->parameters ? bonus->parameters->toNumber() : 0;
					if (cooldown != 0)
					{
						BattleSetStackProperty ssp;
						ssp.battleID = battle.getBattle()->getBattleID();
						ssp.which = BattleSetStackProperty::ENCHANTER_COUNTER;
						ssp.absolute = false;
						ssp.val = cooldown;
						ssp.stackID = st->unitId();
						gameHandler->sendAndApply(ssp);
					}
				}
			}
		}
	}
}

void BattleFlowProcessor::setActiveStack(const CBattleInfoCallback & battle, const battle::Unit * stack, BattleUnitTurnReason reason)
{
	assert(stack);

	BattleSetActiveStack sas;
	sas.battleID = battle.getBattle()->getBattleID();
	sas.stack = stack->unitId();
	sas.reason = reason;
	gameHandler->sendAndApply(sas);
}

double BattleFlowProcessor::calculateTowerAttackValue(const CBattleInfoCallback & battle, const CStack * attacker, const CStack * target) const
{
	double unitValue = target->unitType()->getAIValue();
	double singleHpValue = unitValue / static_cast<double>(target->getMaxHealth());
	double fullHp = static_cast<double>(target->getTotalHealth());

	int distance = BattleHex::getDistance(attacker->getPosition(), target->getPosition());
	BattleAttackInfo attackInfo(attacker, target, distance, attacker->isShooter());
	DamageEstimation estimation = battle.calculateDmgRange(attackInfo);

	double avgDmg = (static_cast<double>(estimation.damage.max) + static_cast<double>(estimation.damage.min)) / 2.0;
	double realAvgDmg = std::min(fullHp, avgDmg);
	double avgUnitKilled = (static_cast<double>(estimation.kills.max) + static_cast<double>(estimation.kills.min)) / 2.0;

	return (realAvgDmg * singleHpValue) + (avgUnitKilled * unitValue);
}
