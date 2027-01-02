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
#include "../LotsDuel.h"

#include "BattleProcessor.h"
#include "BattleActionProcessor.h"

#include "../CGameHandler.h"
#include "../TurnTimerHandler.h"

#include "../../lib/CPlayerState.h"
#include "../../lib/CStack.h"
#include "../../lib/IGameSettings.h"
#include "../../lib/battle/CBattleInfoCallback.h"
#include "../../lib/battle/IBattleState.h"
#include "../../lib/battle/actions/AutomaticActions.h"
#include "../../lib/bonuses/BonusCustomTypes.h"
#include "../../lib/bonuses/BonusParameters.h"
#include "../../lib/callback/GameRandomizer.h"
#include "../../lib/callback/IGameInfoCallback.h"
#include "../../lib/entities/building/TownFortifications.h"
#include "../../lib/mapObjects/CGTownInstance.h"
#include "../../lib/networkPacks/PacksForClient.h"
#include "../../lib/entities/building/CBuilding.h"
#include "../../lib/entities/faction/CTown.h"
#include "../../lib/networkPacks/PacksForClientBattle.h"
#include "../../lib/networkPacks/SetStackEffect.h"
#include "../../lib/spells/AbilityCaster.h"
#include "../../lib/spells/BonusCaster.h"
#include "../../lib/spells/ISpellMechanics.h"
#include "../../lib/spells/Problem.h"
#include "../../lib/spells/ObstacleCasterProxy.h"
#include "../../lib/spells/CSpell.h"

#include "../../lib/GameLibrary.h"
#include "../../lib/CCreatureHandler.h"
#include "../../lib/modding/IdentifierStorage.h"
#include "../../lib/modding/ModScope.h"
#include <vstd/RNG.h>

static BonusParametersEnchanter enchanterParameters(const Bonus & bonus)
{
	if(!bonus.parameters)
		return {};
	return bonus.parameters->toCustom<BonusParametersEnchanter>();
}

BattleFlowProcessor::BattleFlowProcessor(BattleProcessor * owner, CGameHandler * newGameHandler)
	: owner(owner)
	, gameHandler(newGameHandler)
{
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
	// before anything acts and before tactics, so that a unit whose stats depend on the battle it
	// finds itself in - an arrow tower reading its town - is right from the first frame the player sees
	for(const CStack * stack : battle.battleGetAllStacks(true))
		owner->processBattleEventTriggers(battle, BattleEventType::BATTLE_SETUP, stack, nullptr);

	tryPlaceMoats(battle);

	if (battle.battleGetTacticDist() == 0)
		onTacticsEnded(battle);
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
			parameters.forceMassive = true;
			parameters.castIfPossible(gameHandler->spellcastEnvironment(), spells::Target());
		}

		// LotS class Concentration: buffs kept from the last battle, cast again for one round on the stacks that had them
		for(const auto & b : *h->getBonusesOfType(BonusType::LOTS_CONCENTRATION_STORED))
		{
			const SpellID kept = b->subtype.as<SpellID>();
			if(!kept.hasValue() || !b->parameters || !b->parameters->isVector())
				continue;
			const auto & slots = b->parameters->toVector();
			for(const auto * unit : battle.battleGetUnitsIf([i, &slots](const battle::Unit * u)
				{
					return u->alive() && u->unitSide() == i && u->unitSlot().validSlot() && vstd::contains(slots, u->unitSlot().getNum());
				}))
			{
				spells::BonusCaster caster(h, b);
				spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, kept.toSpell());
				parameters.setSpellLevel(std::clamp(b->val - 1, 0, 3));
				parameters.setEffectDuration(1);
				spells::Target target;
				target.emplace_back(unit);
				parameters.castIfPossible(gameHandler->spellcastEnvironment(), target);
			}
		}

		// LotS: classes Divine Intervention / Death Call - a few random spells of a pool at the start of the battle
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
		std::map<int, int> picks;
		for(const auto & b : *h->getBonusesOfType(BonusType::LOTS_OPENING_SPELL_PICK))
			picks[param(b, 0, 0)] = std::max(picks[param(b, 0, 0)], b->val);
		for(const auto & [group, count] : picks)
		{
			std::vector<std::shared_ptr<Bonus>> pool;
			for(const auto & b : *h->getBonusesOfType(BonusType::LOTS_OPENING_SPELL_POOL))
				if(param(b, 1, 0) == group && b->subtype.as<SpellID>().hasValue())
					pool.push_back(b);
			RandomGeneratorUtil::randomShuffle(pool, gameHandler->getRandomGenerator());
			for(int n = 0; n < count && n < static_cast<int>(pool.size()); ++n)
			{
				const auto & b = pool[n];
				spells::BonusCaster caster(h, b);
				spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, b->subtype.as<SpellID>().toSpell());
				parameters.setSpellLevel(param(b, 0, 3));
				parameters.setEffectDuration(b->val);
				parameters.forceMassive = true;
				parameters.castIfPossible(gameHandler->spellcastEnvironment(), spells::Target());
			}
		}
	}
}

void BattleFlowProcessor::onTacticsEnded(const CBattleInfoCallback & battle)
{
	//initial stacks appearance triggers, e.g. built-in bonus spells
	auto initialStacks = battle.battleGetAllStacks(true);

	for (const CStack * stack : initialStacks)
	{
		owner->processBattleEventTriggers(battle, BattleEventType::BATTLE_START, stack, nullptr);
	}

	// LotS: artifacts acting when the battle starts (summons, shields, spells)
	lotsArtifactEffects(battle, true);

	// LotS class Slayer: Dark Ritual - the Pact of Balance bonuses grow, and the strongest enemy stack is marked
	for(auto side : {BattleSide::ATTACKER, BattleSide::DEFENDER})
	{
		const auto * slayer = battle.battleGetFightingHero(side);
		if(!slayer || !slayer->hasBonusOfType(BonusType::LOTS_DARK_RITUAL))
			continue;
		const int extra = slayer->valOfBonuses(BonusType::LOTS_DARK_RITUAL);
		auto pactBonuses = [slayer](BonusType type)
		{
			int count = 0;
			for(const auto & b : *slayer->getBonuses(Selector::type()(type).And(Selector::sourceTypeSel(BonusSource::SECONDARY_SKILL))))
				if(b->hidden && b->val == 3)
					++count;
			return count;
		};
		const int physical = pactBonuses(BonusType::GENERAL_DAMAGE_PREMY);
		const int magical = pactBonuses(BonusType::SPELL_DAMAGE);
		if(physical > 0)
		{
			GiveBonus gb(GiveBonus::ETarget::OBJECT, slayer->id, Bonus(BonusDuration::ONE_BATTLE, BonusType::GENERAL_DAMAGE_PREMY, BonusSource::OTHER, extra * physical, BonusSourceID()));
			gameHandler->sendAndApply(gb);
		}
		if(magical > 0)
		{
			GiveBonus gb(GiveBonus::ETarget::OBJECT, slayer->id, Bonus(BonusDuration::ONE_BATTLE, BonusType::SPELL_DAMAGE, BonusSource::OTHER, extra * magical, BonusSourceID(), BonusSubtypeID(SpellSchool::ANY)));
			gameHandler->sendAndApply(gb);
		}
		const CStack * strongest = nullptr;
		int64_t best = -1;
		for(const CStack * stack : initialStacks)
		{
			if(!stack->alive() || stack->unitSide() == side || stack->isTurret() || stack->unitType()->warMachine.hasValue())
				continue;
			const int64_t value = static_cast<int64_t>(stack->getCount()) * stack->unitType()->getAIValue();
			if(value > best)
			{
				best = value;
				strongest = stack;
			}
		}
		if(strongest)
		{
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			sse.toAdd.emplace_back(strongest->unitId(), std::vector<Bonus>{Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_RITUAL_MARK, BonusSource::OTHER, 1, BonusSourceID())});
			gameHandler->sendAndApply(sse);
			BattleLogMessage blm;
			blm.battleID = battle.getBattle()->getBattleID();
			MetaString text;
			text.appendTextID("vcmi.lotsBattle.darkRitualMark");
			strongest->addNameReplacement(text);
			blm.lines.push_back(text);
			gameHandler->sendAndApply(blm);
		}
	}

	// LotS class Mystic: Mystic Protection - every own unit withstands the first attack
	for (const CStack * stack : initialStacks)
	{
		const auto * mystic = battle.battleGetFightingHero(stack->unitSide());
		if(!stack->alive() || !mystic || !mystic->hasBonusOfType(BonusType::LOTS_MYSTIC_PROTECTION) || stack->hasBonusOfType(BonusType::LOTS_BLOCK_NEXT_ATTACK))
			continue;
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		Bonus block(BonusDuration::ONE_BATTLE, BonusType::LOTS_BLOCK_NEXT_ATTACK, BonusSource::OTHER, 1, BonusSourceID());
		sse.toAdd.emplace_back(stack->unitId(), std::vector<Bonus>{block});
		gameHandler->sendAndApply(sse);
	}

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
		owner->actionsProcessor->lotsCastAround(battle, stack, stack, swampSpell, -1);
	}

	castOpeningSpells(battle);
	owner->flushPendingEvents(battle);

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

	// LotS: LOTS_FIELD_AROUND_ROUND_END (Lava Dragon) - at the end of every round (start of the next one, after expired
	// obstacles are removed) the unit casts its spell on the free hexes around itself
	if(!isFirstRound)
	{
		for(const auto * stack : battle.battleGetAllStacks(false))
		{
			if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_FIELD_AROUND_ROUND_END))
				continue;
			const auto fieldBonus = stack->getBonus(Selector::type()(BonusType::LOTS_FIELD_AROUND_ROUND_END));
			const SpellID fieldSpell = fieldBonus->subtype.as<SpellID>();
			if(!fieldSpell.hasValue() || !fieldSpell.toSpell())
				continue;
			for(const auto & hex : stack->getSurroundingHexes())
			{
				if(!stack->alive())
					break;
				if(!hex.isAvailable() || battle.battleGetUnitByPos(hex, true) || !battle.battleGetAllObstaclesOnPos(hex, false).empty())
					continue;
				spells::AbilityCaster caster(stack, std::max(1, fieldBonus->val));
				spells::Target spellTarget;
				spellTarget.emplace_back(hex);
				spells::BattleCast parameters(&battle, &caster, spells::Mode::PASSIVE, fieldSpell.toSpell());
				parameters.cast(gameHandler->spellcastEnvironment(), spellTarget);
			}
		}
	}

	// LotS: LOTS_WHIRLPOOL_DRAIN (Sea Monster) - at the end of every round each whirlpool drains every enemy stack next
	// to it; the damage is fixed when the whirlpool opens (its effect power: val HP per creature of the caster, set by
	// CREATURE_SPELL_POWER), so it lasts after the casters die (the user, 1.01)
	if(!isFirstRound)
	{
		std::set<std::pair<int32_t, BattleSide>> drainSpells;
		for(const auto * holder : battle.battleGetAllStacks(false))
		{
			for(const auto & b : *holder->getBonuses(Selector::type()(BonusType::LOTS_WHIRLPOOL_DRAIN)))
			{
				const SpellID sid = b->subtype.as<SpellID>();
				if(sid.hasValue())
					drainSpells.insert({sid.getNum(), holder->unitSide()});
			}
		}
		StacksInjured injured;
		injured.battleID = battle.getBattle()->getBattleID();
		for(const auto & obstPtr : battle.battleGetAllObstacles())
		{
			const auto * sco = dynamic_cast<const SpellCreatedObstacle *>(obstPtr.get());
			if(!sco || !drainSpells.count({sco->ID, sco->casterSide}) || sco->casterSpellPower <= 0)
				continue;
			const BattleHexArray area = sco->getAffectedTiles();
			for(const auto * victim : battle.battleGetAllStacks(false))
			{
				if(!victim->alive() || victim->unitSide() == sco->casterSide || victim->isInvincible())
					continue;
				// only the enemies next to the whirlpool, its own hexes are blocked
				bool touches = false;
				for(const auto & hex : victim->getSurroundingHexes())
				{
					if(area.contains(hex))
						touches = true;
				}
				if(!touches)
					continue;
				BattleStackAttacked bsa;
				bsa.damageAmount = sco->casterSpellPower;
				bsa.stackAttacked = victim->unitId();
				bsa.attackerID = -1;
				CStack::prepareAttacked(bsa, gameHandler->getRandomGenerator(), victim->acquireState());
				injured.stacks.push_back(bsa);
			}
		}
		if(!injured.stacks.empty())
		{
			logGlobal->info("LotS: whirlpools drain %d stacks", static_cast<int>(injured.stacks.size()));
			gameHandler->sendAndApply(injured);
		}
	}

	// LotS: LOTS_DEEP_PRESSURE (Ancient Leviathan) - enemies within 2 hexes of it lose val% of their maximum health
	// each round (up to 3*val%); the loss is gone as soon as they start a round out of its reach
	{
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		const auto stacks = battle.battleGetAllStacks(false);
		for(const auto * victim : stacks)
		{
			if(!victim->alive())
				continue;
			int step = 0;
			for(const auto * leviathan : stacks)
				if(leviathan->alive() && leviathan->unitSide() != victim->unitSide()
					&& leviathan->hasBonusOfType(BonusType::LOTS_DEEP_PRESSURE))
				{
					int distance = 100;
					for(const auto & a : leviathan->getHexes())
						for(const auto & b : victim->getHexes())
							vstd::amin(distance, static_cast<int>(BattleHex::getDistance(a, b)));
					if(distance <= 2)
						vstd::amax(step, leviathan->valOfBonuses(BonusType::LOTS_DEEP_PRESSURE));
				}
			std::vector<Bonus> old;
			int now = 0;
			for(const auto & b : *victim->getBonuses(Selector::type()(BonusType::STACK_HEALTH).And(Selector::sourceTypeSel(BonusSource::OTHER))))
				if(b->stacking.rfind("lotsPressure", 0) == 0)
				{
					old.push_back(*b);
					vstd::amin(now, b->val);
				}
			if(!old.empty())
				sse.toRemove.emplace_back(victim->unitId(), old);
			if(step > 0)
			{
				const int loss = std::max(-3 * step, now - step);
				Bonus pressure(BonusDuration::ONE_BATTLE, BonusType::STACK_HEALTH, BonusSource::OTHER, loss, BonusSourceID());
				pressure.valType = BonusValueType::PERCENT_TO_ALL;
				pressure.stacking = "lotsPressure" + std::to_string(-loss);
				sse.toAdd.emplace_back(victim->unitId(), std::vector<Bonus>{pressure});
			}
		}
		if(!sse.toAdd.empty() || !sse.toRemove.empty())
			gameHandler->sendAndApply(sse);
	}

	// LotS: LOTS_DEFERRED_SUFFERING (Dai Viet turtles) - the deferred part of the blows is dealt, one third per round
	{
		StacksInjured injured;
		injured.battleID = battle.getBattle()->getBattleID();
		SetStackEffect sse;
		sse.battleID = battle.getBattle()->getBattleID();
		for(const auto * victim : battle.battleGetAllStacks(false))
		{
			if(!victim->alive() || !victim->hasBonusOfType(BonusType::LOTS_DEFERRED_DAMAGE))
				continue;
			int64_t total = 0;
			std::vector<Bonus> old, renewed;
			for(const auto & b : *victim->getBonusesOfType(BonusType::LOTS_DEFERRED_DAMAGE))
			{
				total += b->val;
				old.push_back(*b);
				const auto cut = b->stacking.rfind("_r");
				const int left = cut == std::string::npos ? 1 : std::atoi(b->stacking.c_str() + cut + 2);
				if(left > 1)
				{
					Bonus next = *b;
					next.stacking = b->stacking.substr(0, cut) + "_r" + std::to_string(left - 1);
					renewed.push_back(next);
				}
			}
			sse.toRemove.emplace_back(victim->unitId(), old);
			if(!renewed.empty())
				sse.toAdd.emplace_back(victim->unitId(), renewed);
			if(total <= 0)
				continue;
			BattleStackAttacked bsa;
			bsa.damageAmount = total;
			bsa.stackAttacked = victim->unitId();
			bsa.attackerID = -1;
			CStack::prepareAttacked(bsa, gameHandler->getRandomGenerator(), victim->acquireState());
			injured.stacks.push_back(bsa);
		}
		if(!sse.toRemove.empty() || !sse.toAdd.empty())
			gameHandler->sendAndApply(sse);
		if(!injured.stacks.empty())
			gameHandler->sendAndApply(injured);
	}

	// LotS: LOTS_SUMMON_PACK (Rat King) - every round val/100 creatures (subtype) per own creature join its summoned stack
	for(const auto * stack : battle.battleGetAllStacks(false))
	{
		if(!stack->alive() || stack->isClone() || !stack->hasBonusOfType(BonusType::LOTS_SUMMON_PACK))
			continue;
		auto pack = stack->getBonus(Selector::type()(BonusType::LOTS_SUMMON_PACK));
		const CreatureID creature = pack->subtype.as<CreatureID>();
		if(!creature.hasValue())
			continue;
		const int count = std::max(1, stack->getCount() * pack->val / 100);
		const CStack * existing = nullptr;
		for(const auto * other : battle.battleGetAllStacks(false))
			if(other->alive() && other->unitSide() == stack->unitSide() && other->summoned && other->creatureId() == creature)
				existing = other;
		if(existing)
		{
			lotsHealUnit(battle, existing, static_cast<int64_t>(count) * existing->getMaxHealth());
			continue;
		}
		const bool big = creature.toCreature()->isDoubleWide();
		auto accessibility = battle.getAccessibility();
		for(const auto & hex : stack->getSurroundingHexes())
		{
			if(!accessibility.accessible(hex, big, stack->unitSide(), stack->unitSide() == BattleSide::DEFENDER))
				continue;
			battle::UnitInfo info;
			info.id = battle.battleNextUnitId();
			info.count = count;
			info.type = creature;
			info.side = stack->unitSide();
			info.position = hex;
			info.summoned = true;
			BattleUnitsChanged added;
			added.battleID = battle.getBattle()->getBattleID();
			added.changedStacks.emplace_back(info.id, UnitChanges::EOperation::ADD);
			info.save(added.changedStacks.back().data);
			gameHandler->sendAndApply(added);
			StacksInjured fakeEvent; // forces the client to play the pending animations
			fakeEvent.battleID = battle.getBattle()->getBattleID();
			gameHandler->sendAndApply(fakeEvent);
			break;
		}
	}

	// LotS: LOTS_DRAGON_RAIN (Seiryu) - while it rains, own units heal addInfo% of their full health every round
	for(const auto side : {BattleSide::ATTACKER, BattleSide::DEFENDER})
	{
		int heal = 0;
		for(const auto * u : battle.battleGetUnitsIf([side](const battle::Unit * x)
			{ return x->alive() && x->unitSide() == side && x->hasBonusOfType(BonusType::LOTS_DRAGON_RAIN); }))
		{
			auto rain = u->getBonus(Selector::type()(BonusType::LOTS_DRAGON_RAIN));
			int pct = 10;
			if(rain && rain->parameters)
			{
				try { pct = rain->parameters->toNumber(); } catch(...) {}
			}
			heal = std::max(heal, pct);
		}
		if(heal <= 0)
			continue;
		for(const auto * u : battle.battleGetUnitsIf([side](const battle::Unit * x)
			{ return x->alive() && !x->isGhost() && x->unitSide() == side && !x->isTurret(); }))
			lotsHealUnit(battle, u, static_cast<int64_t>(u->getMaxHealth()) * u->unitBaseAmount() * heal / 100);
	}

	lotsDreadAura(battle);

	// LotS: LOTS_MARTYR (spell Martyr) - the martyr heals and revives val x the Power of its side's hero every round
	for(const auto * stack : battle.battleGetAllStacks(true))
	{
		if(!stack->alive() || !stack->hasBonusOfType(BonusType::LOTS_MARTYR))
			continue;
		const auto * martyrHero = battle.battleGetFightingHero(stack->unitSide());
		int64_t toHeal = static_cast<int64_t>(stack->valOfBonuses(BonusType::LOTS_MARTYR)) * (martyrHero ? std::max(1, martyrHero->getPrimSkillLevel(PrimarySkill::SPELL_POWER)) : 1);
		auto state = stack->acquireState();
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

	// first round is covered by the battle start triggers, which ran just before this
	if(!isFirstRound)
	{
		for(const auto * stack : battle.battleGetAllStacks(true))
			if(stack->alive())
				owner->processBattleEventTriggers(battle, BattleEventType::ROUND_START, stack, nullptr);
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
			if(!accessibility.accessible(hex, big, stack->unitSide(), stack->unitSide() == BattleSide::DEFENDER))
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
			for(const auto * unit : battle.battleGetUnitsIf([](const battle::Unit * u){ return u->alive() && u->unitSide() == BattleSide::ATTACKER && !u->hasBonusOfType(BonusType::SIEGE_WEAPON) && !u->hasBonusOfType(BonusType::LOTS_UNSTOPPABLE); }))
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

	// LotS: class Arcane Prophet - the gods favour one damage spell in this battle
	if(isFirstRound)
	{
		static const std::vector<std::string> favoured = {"magicArrow", "iceBolt", "lightningBolt", "implosion", "chainLightning",
			"frostRing", "fireball", "inferno", "meteorShower"};
		auto & rng = gameHandler->getRandomGenerator();
		for(auto side : {BattleSide::ATTACKER, BattleSide::DEFENDER})
		{
			const auto * hero = battle.battleGetFightingHero(side);
			if(!hero || !hero->hasBonusOfType(BonusType::LOTS_ARCANE_PROPHET))
				continue;
			if(rng.nextInt(1, 100) > hero->valOfBonuses(BonusType::LOTS_ARCANE_PROPHET))
				continue;
			const auto id = LIBRARY->identifiers()->getIdentifier(ModScope::scopeBuiltin(), "spell", *RandomGeneratorUtil::nextItem(favoured, rng), true);
			if(!id)
				continue;
			const SpellID spell(*id);
			const int percent = rng.nextInt(100, 250); // the spell deals 200-350% damage
			GiveBonus gb(GiveBonus::ETarget::OBJECT, hero->id,
				Bonus(BonusDuration::ONE_BATTLE, BonusType::SPECIFIC_SPELL_DAMAGE, BonusSource::OTHER, percent, BonusSourceID(), BonusSubtypeID(spell)));
			gameHandler->sendAndApply(gb);
			BattleLogMessage blm;
			blm.battleID = battle.getBattle()->getBattleID();
			MetaString text;
			text.appendTextID("vcmi.lotsBattle.arcaneProphet");
			text.replaceTextID(hero->getNameTextID());
			text.replaceName(spell);
			text.replaceNumber(percent + 100);
			blm.lines.push_back(text);
			gameHandler->sendAndApply(blm);
		}
	}

	// LotS: class Oppression - the enemy hero loses half of its mana at the start of the battle
	if(isFirstRound)
	{
		for(auto side : {BattleSide::ATTACKER, BattleSide::DEFENDER})
		{
			const auto * hero = battle.battleGetFightingHero(side);
			const auto * enemy = battle.battleGetFightingHero(battle.otherSide(side));
			if(hero && enemy && hero->hasBonusOfType(BonusType::LOTS_ENEMY_MANA_HALVED) && enemy->mana > 0)
				gameHandler->setManaPoints(enemy->id, enemy->mana / 2);
		}
	}

	// LotS secret classes Avenger (Perfect Blitz, Alert) and Guardian (Immortal, Bless of Life)
	{
		const int round = battle.battleGetRound();
		for(auto side : {BattleSide::ATTACKER, BattleSide::DEFENDER})
		{
			const auto * hero = battle.battleGetFightingHero(side);
			if(!hero)
				continue;
			auto units = [&battle](BattleSide s){ return battle.battleGetUnitsIf([s](const battle::Unit * u){ return u->alive() && !u->isGhost() && u->unitSide() == s && !u->isTurret(); }); };
			auto timed = [](BonusType type, int val, const std::string & stacking)
			{
				Bonus b(BonusDuration::N_TURNS, type, BonusSource::OTHER, val, BonusSourceID());
				b.turnsRemain = 1;
				b.stacking = stacking;
				return b;
			};
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			if(isFirstRound && hero->hasBonusOfType(BonusType::LOTS_PERFECT_BLITZ))
			{
				for(const auto * unit : units(battle.otherSide(side)))
					sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{timed(BonusType::NOT_ACTIVE, 0, "lotsPerfectBlitz")});
				for(const auto * unit : units(side))
					sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{
						timed(BonusType::STACKS_SPEED, hero->valOfBonuses(BonusType::LOTS_PERFECT_BLITZ), "lotsPerfectBlitz"),
						timed(BonusType::FLYING, 0, "lotsPerfectBlitzFly")});
			}
			if(hero->hasBonusOfType(BonusType::LOTS_ALERT) && round == hero->valOfBonuses(BonusType::LOTS_ALERT))
				for(const auto * unit : units(side))
					sse.toAdd.emplace_back(unit->unitId(), std::vector<Bonus>{timed(BonusType::NOT_ACTIVE, 0, "lotsAlert")});
			if(hero->hasBonusOfType(BonusType::LOTS_LIFE_BLESS) && !isFirstRound)
			{
				const int loss = hero->valOfBonuses(BonusType::LOTS_LIFE_BLESS);
				for(const auto * unit : units(side))
				{
					std::vector<Bonus> lower;
					for(auto skill : {PrimarySkill::ATTACK, PrimarySkill::DEFENSE})
					{
						const int current = skill == PrimarySkill::ATTACK ? unit->getAttack(false) : unit->getDefense(false);
						if(current <= 0)
							continue;
						Bonus b(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, -std::min(loss, current), BonusSourceID(), BonusSubtypeID(skill));
						b.stacking = "ALWAYS";
						lower.push_back(b);
					}
					if(!lower.empty())
						sse.toAdd.emplace_back(unit->unitId(), lower);
				}
			}
			if(!sse.toAdd.empty())
				gameHandler->sendAndApply(sse);

			if(hero->hasBonusOfType(BonusType::LOTS_IMMORTAL))
			{
				const CSpell * resurrection = SpellID(SpellID::RESURRECTION).toSpell();
				for(const auto * unit : battle.battleGetUnitsIf([side](const battle::Unit * u){ return u->unitSide() == side && !u->isGhost() && !u->isTurret() && u->unitSlot().validSlot(); }))
				{
					if(unit->alive() && unit->getFirstHPleft() >= unit->getMaxHealth() && unit->getCount() >= unit->unitBaseAmount())
						continue;
					spells::BattleCast parameters(&battle, hero, spells::Mode::PASSIVE, resurrection);
					parameters.setSpellLevel(3);
					spells::Target target;
					target.emplace_back(unit);
					auto mechanics = resurrection->battleMechanics(&parameters);
					spells::detail::ProblemImpl problem;
					if(mechanics->canBeCastAt(target, problem))
						parameters.cast(gameHandler->spellcastEnvironment(), target);
				}
			}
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
						if(hex.isAvailable() && accessibility.accessible(hex, big, BattleSide::DEFENDER, true))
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
			std::vector<std::pair<CreatureID, int>> summons;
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
				summons.emplace_back(creature, count);
			}
			// LOTS_RANDOM_TIER_SUMMON (Mark of the Dimension Traveler) - a random creature of level 5-7:
			// 2 x hero level of them, halved for level 5, a third for levels 6 and 7
			if(hero->hasBonusOfType(BonusType::LOTS_RANDOM_TIER_SUMMON))
			{
				std::vector<CreatureID> pool;
				for(const auto & c : LIBRARY->creh->getObjects())
					if(c && !c->special && c->getLevel() >= 5 && c->getLevel() <= 7 && !c->warMachine.hasValue() && c->getGrowth() > 0)
						pool.push_back(c->getId());
				if(!pool.empty())
				{
					const CreatureID creature = *RandomGeneratorUtil::nextItem(pool, rng);
					const int count = 2 * static_cast<int>(hero->level) / (creature.toCreature()->getLevel() == 5 ? 2 : 3);
					summons.emplace_back(creature, std::max(1, count));
				}
			}
			// LotS class Communion (Beast Lord): val stacks of random creatures living on the battlefield's terrain,
			// 2 x hero level of them: x4 for level 1, x3 for 2, x1.5 for 3, x1 for 4, /2 for 5, /3 for 6 and 7
			if(hero->hasBonusOfType(BonusType::LOTS_COMMUNION))
			{
				static const std::map<TerrainId, std::vector<int>> natives = {
					{TerrainId::DIRT, {137, 140, 144, 136, 138}},
					{TerrainId::SAND, {142, 143, 116, 144}},
					{TerrainId::GRASS, {5, 23, 25, 119}},
					{TerrainId::SNOW, {117, 123, 136, 37}},
					{TerrainId::SWAMP, {105, 107, 109, 144, 101}},
					{TerrainId::ROUGH, {93, 85, 138, 140}},
					{TerrainId::SUBTERRANEAN, {71, 73, 125, 75}},
					{TerrainId::LAVA, {37, 129, 53}},
					{TerrainId::WATER, {115, 123, 136, 138, 37}},
				};
				// Boots of the Beast Lord: creatures of level 7 instead
				static const std::map<TerrainId, std::vector<int>> natives7 = {
					{TerrainId::DIRT, {68, 69}},
					{TerrainId::SAND, {130, 131, 96, 97}},
					{TerrainId::GRASS, {12, 13, 26, 27, 130, 131}},
					{TerrainId::SNOW, {40, 41}},
					{TerrainId::SWAMP, {110, 111}},
					{TerrainId::ROUGH, {96, 97}},
					{TerrainId::SUBTERRANEAN, {82, 83}},
					{TerrainId::LAVA, {54, 55}},
					{TerrainId::WATER, {110, 111, 69}},
				};
				const TerrainId terrain = battle.battleTerrainType();
				const auto & table = hero->hasBonusOfType(BonusType::LOTS_COMMUNION_UPGRADE) ? natives7 : natives;
				const auto & list = table.count(terrain) ? table.at(terrain) : table.at(TerrainId::DIRT);
				const int stacks = hero->valOfBonuses(BonusType::LOTS_COMMUNION);
				for(int n = 0; n < stacks; ++n)
				{
					const CreatureID creature(*RandomGeneratorUtil::nextItem(list, rng));
					if(!creature.toCreature())
						continue;
					const int base = 2 * static_cast<int>(hero->level);
					int count = base;
					switch(creature.toCreature()->getLevel())
					{
						case 1: count = base * 4; break;
						case 2: count = base * 3; break;
						case 3: count = base * 3 / 2; break;
						case 4: count = base; break;
						case 5: count = base / 2; break;
						default: count = base / 3; break;
					}
					summons.emplace_back(creature, std::max(1, count));
				}
			}
			for(const auto & [creature, count] : summons)
			{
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
						if(hex.isAvailable() && accessibility.accessible(hex, big, side, side == BattleSide::DEFENDER))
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
				// the BATTLE_SETUP triggers of the battle start, e.g. the hero-attack damage of a summoned Ballista
				if(const CStack * added = battle.battleGetStackByID(info.id, false))
					owner->processBattleEventTriggers(battle, BattleEventType::BATTLE_SETUP, added, nullptr);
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

bool BattleFlowProcessor::endBattleIfRoundLimitReached(const CBattleInfoCallback & battle)
{
	const auto & gameInfo = gameHandler->gameInfo();
	if(gameHandler->lotsDuel)
	{
		if(battle.battleGetRound() < gameHandler->lotsDuel->maxRounds())
			return false;
		owner->setBattleResult(battle, EBattleResult::NORMAL, BattleSide::NONE);
		return true;
	}

	const auto maxRounds = gameInfo.getSettings().getInteger(EGameSettings::COMBAT_MAX_ROUNDS);
	if(maxRounds <= 0 || battle.battleGetRound() < maxRounds)
		return false;

	logGlobal->warn("Battle reached its round limit of %d rounds", maxRounds);

	const bool canRetreat = battle.battleCanFlee(battle.sideToPlayer(BattleSide::ATTACKER));
	for(const auto side : {BattleSide::ATTACKER, BattleSide::DEFENDER})
	{
		const auto player = battle.sideToPlayer(side);
		const auto * playerState = gameInfo.tryGetPlayerState(player);
		if(!playerState || !playerState->isHuman())
			continue;

		InfoWindow notification;
		notification.player = player;
		notification.text.appendTextID(canRetreat ? "vcmi.battle.roundLimit.retreat" : "vcmi.battle.roundLimit.defeat");
		notification.text.replaceNumber(maxRounds);
		gameHandler->showInfoDialog(&notification);
	}

	owner->setBattleResult(battle, canRetreat ? EBattleResult::ESCAPE : EBattleResult::NORMAL, BattleSide::DEFENDER);
	return true;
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
	if(stack && stack->alive() && !stack->waited())
	{
		BattleTriggerEffect bte;
		bte.battleID = battle.getBattle()->getBattleID();
		bte.stackID = stack->unitId();
		bte.effect = BonusType::HP_REGENERATION;

		// STACK_HEALTH bonus can be reduced after stack was created - e.g. by battle-wide debuff of creature
		// summoned after battle start. In this case stack health is higher than its current max health,
		// so lost health has to be clamped to 0 instead of producing negative regeneration value
		const int32_t lostHealth = static_cast<int32_t>(stack->getMaxHealth()) - stack->getFirstHPleft();
		if(stack->hasBonusOfType(BonusType::HP_REGENERATION) && lostHealth > 0)
			bte.val = std::min(lostHealth, stack->valOfBonuses(BonusType::HP_REGENERATION));

		// LotS: LOTS_REGEN_RESURRECT - the regeneration beyond the first unit's health brings units back
		if(stack->hasBonusOfType(BonusType::HP_REGENERATION) && stack->hasBonusOfType(BonusType::LOTS_REGEN_RESURRECT))
		{
			auto state = stack->acquireState();
			int64_t toHeal = stack->valOfBonuses(BonusType::HP_REGENERATION);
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
			bte.val = 0;
		}

		if(bte.val > 0) // anything to heal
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

		// No stacks to move - start next round.
		// Every unit can be unable to act for several rounds in a row, e.g. when both sides are paralyzed
		// or frozen - keep starting new rounds, as H3 does, until an effect expires and some unit can act
		while (!next)
		{
			if(endBattleIfRoundLimitReached(battle))
				return;

			startNextRound(battle, false);

			// round start triggers (e.g. damage-over-time battle event scripts) may have killed the last
			// units of a side - end the battle now instead of giving a turn to a surviving stack
			if (owner->checkBattleStateChanges(battle))
				return;

			next = getNextStack(battle);
			if (!next)
				logGlobal->warn("No valid stack to act during round! Skipping to next round!");
		}

		removeGhosts(battle);

		gameHandler->turnTimerHandler->onBattleNextStack(battle.getBattle()->getBattleID(), *next);

		// activation removes the bonuses that last until the unit gets its turn, so an automatic action
		// is chosen from the same state that it is validated and applied in
		setActiveStack(battle, next, BattleUnitTurnReason::AUTOMATIC_ACTION);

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
	if(const auto action = AutomaticActions::chooseAction(battle, *next, *gameHandler->randomizer))
	{
		makeAutomaticAction(battle, next, *action);
		return true;
	}

	stackTurnTrigger(battle, next); //various effects

	if(next->fear)
	{
		makeStackDoNothing(battle, next); //end immediately if stack was affected by fear
		return true;
	}

	return false;
}

bool BattleFlowProcessor::tryActivateBerserkPenalty(const CBattleInfoCallback & battle, const CStack * next)
{
	// LotS: LOTS_ENEMY_RAGE - out of control, attacks a random reachable enemy
	if (next->hasBonusOfType(BonusType::LOTS_ENEMY_RAGE) && !next->hasBonusOfType(BonusType::ATTACKS_NEAREST_CREATURE))
	{
		makeAutomaticAction(battle, next, AutomaticActions::chooseEnemyRageAction(battle, *next, gameHandler->getRandomGenerator()));
		return true;
	}

	if (!next->hasBonusOfType(BonusType::ATTACKS_NEAREST_CREATURE))
		return false;

	makeAutomaticAction(battle, next, AutomaticActions::chooseBerserkAction(battle, *next));
	return true;
}

bool BattleFlowProcessor::rollGoodMorale(const CBattleInfoCallback & battle, const CStack * next)
{
	//check for good morale
	auto nextStackMorale = next->moraleVal();
	if(    !next->hadMorale
		&& !next->defended()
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

void BattleFlowProcessor::onActionMade(const CBattleInfoCallback & battle, const BattleAction &ba, bool valid)
{
	const auto * actedStack = battle.battleGetStackByID(ba.stackNumber, false);
	const auto * activeStack = battle.battleActiveUnit();

	//we're after action, all results applied

	lotsSoulHarvest(battle); // LotS
	lotsDreadAura(battle); // LotS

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

	// LotS: LOTS_INNER_EMBER (Rift Phantasms) - an enemy that ends its turn next to them gets burnt
	if(valid && actedStack && actedStack->alive() && ba.isUnitAction()
		&& ba.actionType != BattleActionID::WAIT && ba.actionType != BattleActionID::LOTS_FREE_STEP)
	{
		int64_t damage = 0;
		for(const auto * unit : battle.battleAdjacentUnits(actedStack))
			if(unit->alive() && !unit->isGhost() && unit->unitSide() != actedStack->unitSide() && unit->hasBonusOfType(BonusType::LOTS_INNER_EMBER))
				damage += static_cast<int64_t>(unit->valOfBonuses(BonusType::LOTS_INNER_EMBER)) * unit->getCount();
		if(damage > 0)
		{
			StacksInjured injured;
			injured.battleID = battle.getBattle()->getBattleID();
			BattleStackAttacked bsa;
			bsa.damageAmount = damage;
			bsa.stackAttacked = actedStack->unitId();
			bsa.attackerID = -1;
			CStack::prepareAttacked(bsa, gameHandler->getRandomGenerator(), actedStack->acquireState());
			injured.stacks.push_back(bsa);
			gameHandler->sendAndApply(injured);

			BattleLogMessage blm;
			blm.battleID = battle.getBattle()->getBattleID();
			MetaString text;
			text.appendTextID("vcmi.lotsBattle.innerEmber");
			actedStack->addNameReplacement(text);
			text.replaceNumber(damage);
			blm.lines.push_back(text);
			gameHandler->sendAndApply(blm);
		}
	}

	// check whether action has ended the battle
	if(owner->checkBattleStateChanges(battle))
		return;

	removeBrokenBindings(battle);
	// the acting unit may keep its turn, e.g. after a hero spell, but corpses that leave no remains must go now
	removeGhosts(battle);

	// tactics - next stack will be selected by player
	if(battle.battleGetTacticDist() != 0)
		return;

	// LotS: the free step of the Mark of the Creator of Space keeps the turn of the unit
	if(valid && ba.actionType == BattleActionID::LOTS_FREE_STEP && actedStack && actedStack->alive())
	{
		setActiveStack(battle, actedStack, BattleUnitTurnReason::UNIT_SPELLCAST);
		return;
	}

	// creature will not skip the turn after casting a spell if spell uses canCastWithoutSkip
	if(valid && ba.actionType == BattleActionID::UNIT_SPELL)
	{
		assert(activeStack != nullptr);
		assert(actedStack != nullptr);

		if(ba.spell.toSpell()->canCastWithoutSkip())
		{
			setActiveStack(battle, actedStack, BattleUnitTurnReason::UNIT_SPELLCAST);
			// LotS: a unit that put itself into berserk or rage this way acts at once on its own
			if(actedStack->alive() && (actedStack->hasBonusOfType(BonusType::ATTACKS_NEAREST_CREATURE) || actedStack->hasBonusOfType(BonusType::LOTS_ENEMY_RAGE)))
				tryActivateBerserkPenalty(battle, actedStack);
			return;
		}
	}

	if (ba.isUnitAction())
	{
		assert(activeStack != nullptr);
		assert(actedStack != nullptr);

		// LotS: LOTS_ACT_AGAIN_WHEN_WHIPPED - the unit an ally cast the whip spell on acts at once (Ammut)
		if(ba.actionType == BattleActionID::UNIT_SPELL && ba.spell.hasValue())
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
			&& (ba.actionType == BattleActionID::MOVE || (ba.actionType == BattleActionID::MELEE_ATTACK || ba.actionType == BattleActionID::MELEE_ATTACK_AND_RETURN || ba.actionType == BattleActionID::LONG_WEAPON_ATTACK) || ba.actionType == BattleActionID::RANGED_ATTACK
				|| ba.actionType == BattleActionID::UNIT_SPELL))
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
	makeAutomaticAction(battle, next, BattleAction::makeSkipTurn(next));
}

bool BattleFlowProcessor::makeAutomaticAction(const CBattleInfoCallback & battle, const CStack *stack, const BattleAction &ba)
{
	assert(battle.battleActiveUnit() == stack);
	return owner->makeAutomaticBattleAction(battle, ba);
}

void BattleFlowProcessor::removeObstacle(const CBattleInfoCallback & battle, const CObstacleInstance & obstacle)
{
	BattleObstaclesChanged obsRem;
	obsRem.battleID = battle.getBattle()->getBattleID();
	obsRem.change = ObstacleChanges(obstacle.uniqueID, ObstacleChanges::EOperation::REMOVE);
	gameHandler->sendAndApply(obsRem);
}

void BattleFlowProcessor::tryUnbindStack(const CBattleInfoCallback & battle, const CStack * st)
{
	if (!st->alive() || !st->hasBonusOfType(BonusType::BIND_EFFECT))
		return;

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

void BattleFlowProcessor::removeGhosts(const CBattleInfoCallback & battle)
{
	BattleUnitsChanged removeGhosts;
	removeGhosts.battleID = battle.getBattle()->getBattleID();

	auto pendingGhosts = battle.battleGetStacksIf([](const CStack * stack){
		return stack->ghostPending;
	});

	for(const auto * stack : pendingGhosts)
		removeGhosts.changedStacks.emplace_back(stack->unitId(), UnitChanges::EOperation::REMOVE);

	if(!removeGhosts.changedStacks.empty())
		gameHandler->sendAndApply(removeGhosts);
}

void BattleFlowProcessor::removeBrokenBindings(const CBattleInfoCallback & battle)
{
	// binding unit could have been killed or moved away during last action
	for (const CStack * stack : battle.battleGetAllStacks())
		tryUnbindStack(battle, stack);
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
		tryUnbindStack(battle, st);

		// LotS: LOTS_REGROW (Hydra) - regains val% of the health lost since its previous turn
		if(st->hasBonusOfType(BonusType::LOTS_REGROW))
		{
			const int64_t before = st->valOfBonuses(BonusType::LOTS_REGROW_MARK);
			if(st->hasBonusOfType(BonusType::LOTS_REGROW_MARK) && st->getAvailableHealth() < before)
				lotsHealUnit(battle, st, (before - st->getAvailableHealth()) * st->valOfBonuses(BonusType::LOTS_REGROW) / 100);
			std::vector<Bonus> old;
			for(const auto & b : *st->getBonusesOfType(BonusType::LOTS_REGROW_MARK))
				old.push_back(*b);
			if(!old.empty())
			{
				SetStackEffect removed;
				removed.battleID = battle.getBattle()->getBattleID();
				removed.toRemove.emplace_back(st->unitId(), old);
				gameHandler->sendAndApply(removed);
			}
			SetStackEffect mark;
			mark.battleID = battle.getBattle()->getBattleID();
			mark.toAdd.emplace_back(st->unitId(), std::vector<Bonus>{Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_REGROW_MARK,
				BonusSource::OTHER, static_cast<int32_t>(std::min<int64_t>(st->getAvailableHealth(), INT32_MAX)), BonusSourceID())});
			gameHandler->sendAndApply(mark);
		}

		if (st->hasBonusOfType(BonusType::POISON) && !st->waited())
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
			// a hypnotized wraith drains the opponent of the player controlling it
			const CGHeroInstance * opponentHero = battle.battleGetFightingHero(battle.otherSide(battle.playerToSide(battle.battleGetOwner(st))));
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

		// a hypnotized enchanter does not wait for the cooldown of its owner
		BattleSide side = st->controllingSide();
		if(st->canCast())
		{
			bool cast = false;
			while(!bl.empty() && !cast)
			{
				// H3: spell is selected randomly using weights, among spells that can be cast
				std::vector<int> weights;
				for(const auto & candidate : bl)
					weights.push_back(enchanterParameters(*candidate).weight);

				int64_t selectedIndex = RandomGeneratorUtil::nextItemWeighted(weights, gameHandler->getRandomGenerator());
				if(selectedIndex < 0)
					break;

				auto bonus = bl[selectedIndex];
				auto spellID = bonus->subtype.as<SpellID>();
				const CSpell * spell = SpellID(spellID).toSpell();
				bl.remove_if([&bonus](const Bonus * b)
				{
					return b == bonus.get();
				});

				if (battle.battleGetEnchanterCounter(side) != 0 && enchanterParameters(*bonus).cooldown != 0)
					continue; // cooldown

				spells::BattleCast parameters(&battle, st, spells::Mode::ENCHANTER, spell);
				parameters.setSpellLevel(bonus->val);

				//todo: recheck effect level
				if(parameters.castIfPossible(gameHandler->spellcastEnvironment(), spells::Target(1, parameters.forceMassive ? spells::Destination() : spells::Destination(st))))
				{
					cast = true;

					int cooldown = enchanterParameters(*bonus).cooldown;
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


// LotS: heals and resurrects a unit by amount
void BattleFlowProcessor::lotsHealUnit(const CBattleInfoCallback & battle, const battle::Unit * unit, int64_t amount)
{
	if(!unit || !unit->alive() || amount <= 0)
		return;
	auto state = unit->acquireState();
	auto healed = state->heal(amount, EHealLevel::RESURRECT, EHealPower::PERMANENT);
	if(healed.healedHealthPoints <= 0)
		return;
	BattleUnitsChanged pack;
	pack.battleID = battle.getBattle()->getBattleID();
	UnitChanges info(state->unitId(), UnitChanges::EOperation::UPDATE);
	info.healthDelta = healed.healedHealthPoints;
	info.data = state->save();
	pack.changedStacks.push_back(info);
	gameHandler->sendAndApply(pack);
}

// LotS: LOTS_SOUL_HARVEST (Mictlantecuhtli) - every destroyed enemy stack: +val Attack and Defense (no limit unless addInfo)
void BattleFlowProcessor::lotsSoulHarvest(const CBattleInfoCallback & battle)
{
	auto dead = battle.battleGetUnitsIf([](const battle::Unit * u)
	{
		return !u->alive() && !u->isGhost() && !u->hasBonusOfType(BonusType::LOTS_DEATH_COUNTED);
	});
	for(const auto * corpse : dead)
	{
		SetStackEffect mark;
		mark.battleID = battle.getBattle()->getBattleID();
		mark.toAdd.emplace_back(corpse->unitId(), std::vector<Bonus>{
			Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_DEATH_COUNTED, BonusSource::OTHER, 1, BonusSourceID())});
		gameHandler->sendAndApply(mark);
		for(const auto * reaper : battle.battleGetUnitsIf([corpse](const battle::Unit * u)
			{
				return u->alive() && !u->isGhost() && u->unitSide() != corpse->unitSide() && u->hasBonusOfType(BonusType::LOTS_SOUL_HARVEST);
			}))
		{
			auto harvest = reaper->getBonus(Selector::type()(BonusType::LOTS_SOUL_HARVEST));
			int add = reaper->valOfBonuses(BonusType::LOTS_SOUL_HARVEST);
			if(harvest && harvest->parameters)
			{
				try { add = std::min(add, harvest->parameters->toNumber() - reaper->valOfBonuses(BonusType::LOTS_SOUL_HARVEST_STACKS)); } catch(...) {}
			}
			if(add <= 0)
				continue;
			SetStackEffect sse;
			sse.battleID = battle.getBattle()->getBattleID();
			sse.toAdd.emplace_back(reaper->unitId(), std::vector<Bonus>{
				Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_SOUL_HARVEST_STACKS, BonusSource::OTHER, add, BonusSourceID()),
				Bonus(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, add, BonusSourceID(), BonusSubtypeID(PrimarySkill::ATTACK)),
				Bonus(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::OTHER, add, BonusSourceID(), BonusSubtypeID(PrimarySkill::DEFENSE))});
			gameHandler->sendAndApply(sse);
		}
	}
}

// LotS: LOTS_DREAD_AURA (Mictlantecuhtli) - enemies within 2 hexes: -val morale and -addInfo luck until their turn ends
void BattleFlowProcessor::lotsDreadAura(const CBattleInfoCallback & battle)
{
	auto holders = battle.battleGetUnitsIf([](const battle::Unit * u)
	{
		return u->alive() && !u->isGhost() && (u->hasBonusOfType(BonusType::LOTS_DREAD_AURA) || u->hasBonusOfType(BonusType::LOTS_DREAD_HEALTH));
	});
	if(holders.empty())
		return;
	SetStackEffect sse;
	sse.battleID = battle.getBattle()->getBattleID();
	for(const auto * enemy : battle.battleGetUnitsIf([](const battle::Unit * u) { return u->alive() && !u->isGhost(); }))
	{
		if(enemy->hasBonusOfType(BonusType::LOTS_DREADED))
			continue;
		int morale = 0;
		int luck = 0;
		int health = 0;
		for(const auto * holder : holders)
		{
			if(holder->unitSide() == enemy->unitSide())
				continue;
			int distance = 100;
			for(const auto & a : holder->getHexes())
				for(const auto & b : enemy->getHexes())
					distance = std::min(distance, static_cast<int>(BattleHex::getDistance(a, b)));
			if(distance > 2)
				continue;
			health = std::max(health, holder->valOfBonuses(BonusType::LOTS_DREAD_HEALTH));
			if(!holder->hasBonusOfType(BonusType::LOTS_DREAD_AURA))
				continue;
			auto aura = holder->getBonus(Selector::type()(BonusType::LOTS_DREAD_AURA));
			int auraLuck = 1;
			if(aura && aura->parameters)
			{
				try { auraLuck = aura->parameters->toNumber(); } catch(...) {}
			}
			morale = std::max(morale, holder->valOfBonuses(BonusType::LOTS_DREAD_AURA));
			luck = std::max(luck, auraLuck);
		}
		if(morale <= 0 && luck <= 0 && health <= 0)
			continue;
		std::vector<Bonus> dread;
		Bonus mark(BonusDuration::N_TURNS, BonusType::LOTS_DREADED, BonusSource::OTHER, 1, BonusSourceID());
		mark.turnsRemain = 1;
		dread.push_back(mark);
		if(morale > 0)
		{
			Bonus m(BonusDuration::N_TURNS, BonusType::MORALE, BonusSource::OTHER, -morale, BonusSourceID());
			m.turnsRemain = 1;
			dread.push_back(m);
		}
		if(luck > 0)
		{
			Bonus l(BonusDuration::N_TURNS, BonusType::LUCK, BonusSource::OTHER, -luck, BonusSourceID());
			l.turnsRemain = 1;
			dread.push_back(l);
		}
		if(health > 0)
		{
			Bonus h(BonusDuration::N_TURNS, BonusType::STACK_HEALTH, BonusSource::OTHER, -std::min(90, health), BonusSourceID());
			h.valType = BonusValueType::PERCENT_TO_ALL;
			h.turnsRemain = 1;
			dread.push_back(h);
		}
		sse.toAdd.emplace_back(enemy->unitId(), dread);
	}
	if(!sse.toAdd.empty())
		gameHandler->sendAndApply(sse);
}
