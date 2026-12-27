/*
 * BattleResultProcessor.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "BattleResultProcessor.h"
#include "../LotsDuel.h"
#include "battle/BattleInfo.h"

#include "../CGameHandler.h"
#include "../TurnTimerHandler.h"
#include "../processors/HeroPoolProcessor.h"
#include "../activities/ActivityProcessor.h"
#include "BattleProcessor.h"
#include "../activities/BattleActivities.h"

#include "../../lib/GameLibrary.h"
#include "../../lib/CStack.h"
#include "../../lib/CPlayerState.h"
#include "../../lib/IGameSettings.h"
#include "../../lib/battle/SideInBattle.h"
#include "../../lib/entities/artifact/ArtifactUtils.h"
#include "../../lib/entities/artifact/CArtifact.h"
#include "../../lib/entities/artifact/CArtifactFittingSet.h"
#include "../../lib/gameState/CGameState.h"
#include "../../lib/mapping/CMap.h"
#include "../../lib/mapObjects/CGTownInstance.h"
#include "../../lib/networkPacks/PacksForClientBattle.h"
#include "../../lib/spells/CSpellHandler.h"
#include "../../lib/lots/LotsSkillRules.h"
#include "../../lib/networkPacks/PacksForClient.h"
#include "../../lib/mapObjects/army/CStackInstance.h"
#include "../../lib/entities/faction/CFaction.h"
#include "../../lib/CCreatureHandler.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/networkPacks/StackLocation.h"
#include "../../lib/bonuses/BonusParameters.h"
#include "../../lib/callback/GameRandomizer.h"
#include "../../lib/entities/artifact/EArtifactClass.h"

#include <vcmi/spells/Spell.h>

BattleResultProcessor::BattleResultProcessor(CGameHandler * gameHandler)
	: gameHandler(gameHandler)
{
}

CasualtiesAfterBattle::CasualtiesAfterBattle(const CBattleInfoCallback & battle, BattleSide sideInBattle):
	army(battle.battleGetArmyObject(sideInBattle))
{
	heroWithDeadCommander = ObjectInstanceID();

	PlayerColor color = battle.sideToPlayer(sideInBattle);

	// LotS: LOTS_RESURRECT_AFTER_BATTLE (Cardinal's Shield) - after a won battle all fallen units come back
	const CGHeroInstance * lotsHero = battle.battleGetFightingHero(sideInBattle);
	const auto lotsWinner = battle.battleIsFinished();
	const bool lotsResurrectAll = lotsHero && lotsHero->hasBonusOfType(BonusType::LOTS_RESURRECT_AFTER_BATTLE)
		&& lotsWinner.has_value() && lotsWinner.value() == sideInBattle;

	if(lotsHero && lotsWinner.has_value() && lotsWinner.value() == sideInBattle && lotsHero->hasBonusOfType(BonusType::LOTS_NATURAL_HEALER))
	{
		lotsNaturalHealer = lotsHero->valOfBonuses(BonusType::LOTS_NATURAL_HEALER);
		lotsHealerLevel = static_cast<int>(lotsHero->level);
	}

	auto allStacks = battle.battleGetStacksIf([color](const CStack * stack){

		if (stack->summoned)//don't take into account temporary summoned stacks
			return false;

		if(stack->unitOwner() != color) //remove only our stacks
			return false;

		if (stack->isTurret())
			return false;

		return true;
	});

	// Hero whose army would consist only of units resurrected for this battle keeps one of them,
	// otherwise a victorious hero would be removed from the map
	const CStack * lastResurrectedStack = nullptr;
	bool hasPermanentUnits = false;
	for(const CStack * st : allStacks)
	{
		if(st->unitSlot() == SlotID::COMMANDER_SLOT_PLACEHOLDER && st->alive())
			hasPermanentUnits = true;

		if(!st->unitSlot().validSlot() || !st->alive())
			continue;

		if(st->health.available() > static_cast<int64_t>(st->health.getResurrected()) * st->getMaxHealth())
			hasPermanentUnits = true;
		else
			lastResurrectedStack = st;
	}

	for(const CStack * stConst : allStacks)
	{
		// Use const cast - in order to call non-const "takeResurrected" for proper calculation of casualties
		// TODO: better solution
		auto * st = const_cast<CStack*>(stConst);

		logGlobal->debug("Calculating casualties for %s", st->nodeName());

		st->health.takeResurrected(!hasPermanentUnits && stConst == lastResurrectedStack);

		if(st->unitSlot() == SlotID::WAR_MACHINES_SLOT)
		{
			auto warMachine = st->unitType()->warMachine;

			if(warMachine == ArtifactID::NONE)
			{
				logGlobal->error("Invalid creature in war machine virtual slot. Stack: %s", st->nodeName());
			}
			//catapult artifact remain even if "creature" killed in siege
			else if(warMachine != ArtifactID::CATAPULT && st->getCount() <= 0)
			{
				logGlobal->debug("War machine has been destroyed");
				auto hero = dynamic_cast<const CGHeroInstance*> (army);
				if (hero)
					removedWarMachines.push_back (ArtifactLocation(hero->id, hero->getArtPos(warMachine, true)));
				else
					logGlobal->error("War machine in army without hero");
			}
		}
		else if(st->unitSlot() == SlotID::SUMMONED_SLOT_PLACEHOLDER)
		{
			if(st->alive() && st->getCount() > 0)
			{
				logGlobal->debug("Permanently summoned %d units.", st->getCount());
				const CreatureID summonedType = st->creatureId();
				summoned[summonedType] += st->getCount();
			}
		}
		else if(st->unitSlot() == SlotID::COMMANDER_SLOT_PLACEHOLDER)
		{
			if (nullptr == st->base)
			{
				logGlobal->error("Stack with no base in commander slot. Stack: %s", st->nodeName());
			}
			else
			{
				auto c = dynamic_cast <const CCommanderInstance *>(st->base);
				if(c)
				{
					auto h = dynamic_cast <const CGHeroInstance *>(army);
					if(h && h->getCommander() == c && (st->getCount() == 0 || !st->alive()))
					{
						logGlobal->debug("Commander is dead.");
						heroWithDeadCommander = army->id; //TODO: unify commander handling
					}
				}
				else
					logGlobal->error("Stack with invalid instance in commander slot. Stack: %s", st->nodeName());
			}
		}
		else if(lotsResurrectAll && st->base && !army->slotEmpty(st->unitSlot()))
		{
			logGlobal->debug("LotS: the stack in slot %d comes back after the battle.", st->unitSlot().getNum());
		}
		else if(st->base && !army->slotEmpty(st->unitSlot()))
		{
			logGlobal->debug("Count: %d; base count: %d", st->getCount(), army->getStackCount(st->unitSlot()));
			if(st->getCount() == 0 || !st->alive())
			{
				logGlobal->debug("Stack has been destroyed.");
				StackLocation sl(army->id, st->unitSlot());
				newStackCounts.push_back(TStackAndItsNewCount(sl, 0));
			}
			else if(st->getCount() != army->getStackCount(st->unitSlot()))
			{
				logGlobal->debug("Stack size changed: %d -> %d units.", army->getStackCount(st->unitSlot()), st->getCount());
				StackLocation sl(army->id, st->unitSlot());
				newStackCounts.push_back(TStackAndItsNewCount(sl, st->getCount()));
			}
		}
		else
		{
			logGlobal->warn("Unable to process stack: %s", st->nodeName());
		}
	}
}

void CasualtiesAfterBattle::updateArmy(CGameHandler *gh)
{
	if (gh->gameInfo().getObjInstance(army->id) == nullptr)
		throw std::runtime_error("Object " + army->getObjectNameTextID() + " is not on the map!");

	// LotS class Natural Healer: (1..25 + 3 x hero level) x val HP bring back fallen units of one stack that survived the battle
	if(lotsNaturalHealer > 0)
	{
		std::vector<size_t> candidates;
		for(size_t i = 0; i < newStackCounts.size(); ++i)
			if(newStackCounts[i].second > 0 && army->getStackCount(newStackCounts[i].first.slot) > newStackCounts[i].second)
				candidates.push_back(i);
		if(!candidates.empty())
		{
			auto & entry = newStackCounts[*RandomGeneratorUtil::nextItem(candidates, gh->getRandomGenerator())];
			const CCreature * creature = army->getCreature(entry.first.slot);
			const int lost = army->getStackCount(entry.first.slot) - entry.second;
			const int64_t hp = static_cast<int64_t>(gh->getRandomGenerator().nextInt(1, 25) + 3 * lotsHealerLevel) * lotsNaturalHealer;
			const int restored = creature ? static_cast<int>(std::min<int64_t>(lost, hp / std::max<int64_t>(1, creature->getMaxHealth()))) : 0;
			if(restored > 0)
			{
				entry.second += restored;
				InfoWindow iw;
				iw.player = army->getOwner();
				iw.text.appendTextID("vcmi.lotsNaturalHealer.restored");
				iw.components.emplace_back(ComponentType::CREATURE, creature->getId(), restored);
				gh->sendAndApply(iw);
			}
		}
	}

	for (const auto & ncount : newStackCounts)
	{
		if (ncount.second > 0)
			gh->changeStackCount(ncount.first, ncount.second, ChangeValueMode::ABSOLUTE);
		else
			gh->eraseStack(ncount.first, true);
	}
	for (auto summoned_iter : summoned)
	{
		SlotID slot = army->getSlotFor(summoned_iter.first);
		if (slot.validSlot())
		{
			StackLocation location(army->id, slot);
			gh->addToSlot(location, summoned_iter.first.toCreature(), summoned_iter.second);
		}
		else
		{
			// troop is lost when the army has no free slot for it
			logGlobal->debug("No free slot to put %d permanently summoned %s", summoned_iter.second, summoned_iter.first.toCreature()->getJsonKey());
		}
	}
	for (auto al : removedWarMachines)
	{
		gh->removeArtifact(al);
	}
	if (heroWithDeadCommander != ObjectInstanceID())
	{
		SetCommanderProperty scp;
		scp.heroid = heroWithDeadCommander;
		scp.which = SetCommanderProperty::ALIVE;
		scp.amount = 0;
		gh->sendAndApply(scp);
	}
}

FinishingBattleHelper::FinishingBattleHelper(const CBattleInfoCallback & info, const BattleResult & result)
{
	const auto attackerHero = info.getBattle()->getSideHero(BattleSide::ATTACKER);
	const auto defenderHero = info.getBattle()->getSideHero(BattleSide::DEFENDER);
	if (result.winner == BattleSide::ATTACKER)
	{
		winnerId = attackerHero ? attackerHero->id : ObjectInstanceID::NONE;
		loserId = defenderHero ? defenderHero->id : ObjectInstanceID::NONE;
		victor = info.getBattle()->getSidePlayer(BattleSide::ATTACKER);
		loser = info.getBattle()->getSidePlayer(BattleSide::DEFENDER);
	}
	else
	{
		winnerId = defenderHero ? defenderHero->id : ObjectInstanceID::NONE;
		loserId = attackerHero ? attackerHero->id : ObjectInstanceID::NONE;
		victor = info.getBattle()->getSidePlayer(BattleSide::DEFENDER);
		loser = info.getBattle()->getSidePlayer(BattleSide::ATTACKER);
	}

	winnerSide = result.winner;
}

void BattleResultProcessor::endBattle(const CBattleInfoCallback & battle)
{
	auto const & giveExp = [&battle](BattleResult &r)
	{
		if (r.winner == BattleSide::NONE)
		{
			// draw
			return;
		}
		r.exp[BattleSide::ATTACKER] = 0;
		r.exp[BattleSide::DEFENDER] = 0;
		for (auto i = r.casualties[battle.otherSide(r.winner)].begin(); i!=r.casualties[battle.otherSide(r.winner)].end(); i++)
		{
			// war machines do not grant experience
			if (i->first.toCreature()->hasBonusOfType(BonusType::SIEGE_WEAPON))
				continue;
			r.exp[r.winner] += i->first.toCreature()->valOfBonuses(BonusType::STACK_HEALTH) * i->second;
		}
	};

	LOG_TRACE(logGlobal);

	auto * battleResult = battleResults.at(battle.getBattle()->getBattleID()).get();
	const auto * heroAttacker = battle.battleGetFightingHero(BattleSide::ATTACKER);
	const auto * heroDefender = battle.battleGetFightingHero(BattleSide::DEFENDER);

	//Fill BattleResult structure with exp info
	giveExp(*battleResult);

	if (battleResult->result == EBattleResult::NORMAL) // give 500 exp for defeating hero, unless he escaped
	{
		if(heroAttacker)
			battleResult->exp[BattleSide::DEFENDER] += 500;
		if(heroDefender)
			battleResult->exp[BattleSide::ATTACKER] += 500;
	}

	// Give 500 exp to winner if a town was conquered during the battle
	const auto * defendedTown = battle.battleGetDefendedTown();
	if (defendedTown && battleResult->winner == BattleSide::ATTACKER)
		battleResult->exp[BattleSide::ATTACKER] += 500;

	if(heroAttacker)
		battleResult->exp[BattleSide::ATTACKER] = heroAttacker->calculateXp(battleResult->exp[BattleSide::ATTACKER]);//scholar skill
	if(heroDefender)
		battleResult->exp[BattleSide::DEFENDER] = heroDefender->calculateXp(battleResult->exp[BattleSide::DEFENDER]);

	const auto * defenderPlayer = gameHandler->gameInfo().tryGetPlayerState(battle.getBattle()->getSidePlayer(BattleSide::DEFENDER));
	bool isDefenderHuman = defenderPlayer && defenderPlayer->isHuman();

	auto & typedBattleActivity = gameHandler->battles->getBattleActivity(battle);
	typedBattleActivity.result = std::make_optional(*battleResult);

	assert(finishingBattles.count(battle.getBattle()->getBattleID()) == 0);
	finishingBattles[battle.getBattle()->getBattleID()] = std::make_unique<FinishingBattleHelper>(battle, *battleResult);

	// in battles against neutrals, 1st player can ask to replay battle manually
	const auto * attackerPlayer = gameHandler->gameInfo().tryGetPlayerState(battle.getBattle()->getSidePlayer(BattleSide::ATTACKER));
	bool isAttackerHuman = attackerPlayer && attackerPlayer->isHuman();
	bool onlyOnePlayerHuman = isAttackerHuman != isDefenderHuman;
	// in battles against neutrals attacker can ask to replay battle manually, additionally in battles against AI player human side can also ask for replay
	if(onlyOnePlayerHuman)
	{
		auto battleDialogActivity = std::make_shared<BattleResultActivity>(gameHandler, battle.getBattle(), typedBattleActivity.result);
		battleResult->questionID = battleDialogActivity->askQuestion();
		gameHandler->activities->addActivity(battleDialogActivity);
	}
	else
		battleResult->questionID = QuestionID::NONE;

	gameHandler->turnTimerHandler->onBattleEnd(battle.getBattle()->getBattleID());
	gameHandler->sendAndApply(*battleResult);

	// LotS fork: the duel tester replaces the battle with the next one instead of applying its results
	if(gameHandler->lotsDuel && gameHandler->lotsDuel->onBattleResult(*battleResult))
	{
		gameHandler->battles->lotsDuelRestart(battle.getBattle()->getBattleID());
		return;
	}

	if (battleResult->questionID == QuestionID::NONE)
		endBattleConfirm(battle);
}

void BattleResultProcessor::endBattleConfirm(const CBattleInfoCallback & battle)
{
	// Searched at any depth, not just on top: a player may have paused the game during the
	// battle, which leaves the pause activity above it.
	auto & typedBattleActivity = gameHandler->battles->getBattleActivity(battle);
	const BattleID battleID = battle.getBattle()->getBattleID();

	const auto * battleResult = battleResults.at(battle.getBattle()->getBattleID()).get();
	const auto * finishingBattle = finishingBattles.at(battle.getBattle()->getBattleID()).get();

	//calculate casualties before deleting battle
	CasualtiesAfterBattle cab1(battle, BattleSide::ATTACKER);
	CasualtiesAfterBattle cab2(battle, BattleSide::DEFENDER);

	// LotS class Reaver: Blood Pact - experience for the health of own units lost in a battle won as the attacker
	int64_t lotsLossExperience = 0;
	const CGHeroInstance * lotsLossHero = finishingBattle->winnerSide == BattleSide::ATTACKER ? battle.battleGetFightingHero(BattleSide::ATTACKER) : nullptr;
	if(lotsLossHero && lotsLossHero->hasBonusOfType(BonusType::LOTS_LOSS_EXPERIENCE))
		for(const auto & [location, count] : cab1.newStackCounts)
			if(const CCreature * creature = cab1.army->getCreature(location.slot))
				lotsLossExperience += static_cast<int64_t>(std::max(0, cab1.army->getStackCount(location.slot) - count)) * creature->getMaxHealth()
					* lotsLossHero->valOfBonuses(BonusType::LOTS_LOSS_EXPERIENCE);

	cab1.updateArmy(gameHandler);
	cab2.updateArmy(gameHandler); //take casualties after battle is deleted

	if(lotsLossExperience > 0)
	{
		gameHandler->giveExperienceWithoutLevelUp(lotsLossHero, lotsLossExperience);
		InfoWindow iw;
		iw.player = lotsLossHero->getOwner();
		iw.text.appendTextID("vcmi.lotsBloodPact.experience");
		iw.text.replaceNumber(lotsLossExperience);
		iw.components.emplace_back(ComponentType::EXPERIENCE, static_cast<int32_t>(std::min<int64_t>(lotsLossExperience, INT32_MAX)));
		gameHandler->sendAndApply(iw);
	}

	// LotS: LOTS_BATTLE_MOVEMENT (Empyrean Boots) - every won battle adds val land movement for good
	if(!finishingBattle->isDraw())
	{
		const auto * moveHero = battle.battleGetFightingHero(finishingBattle->winnerSide);
		if(moveHero && moveHero->hasBonusOfType(BonusType::LOTS_BATTLE_MOVEMENT))
		{
			const int gain = moveHero->valOfBonuses(BonusType::LOTS_BATTLE_MOVEMENT);
			if(gain > 0)
			{
				GiveBonus gb(GiveBonus::ETarget::OBJECT, moveHero->id,
					Bonus(BonusDuration::PERMANENT, BonusType::MOVEMENT, BonusSource::OTHER, gain, BonusSourceID(), BonusCustomSubtype::heroMovementLand));
				gameHandler->sendAndApply(gb);
			}
		}
	}

	// LotS: LOTS_TROGLODYTE_RISE (Statue of the Troglodyte Enthusiast) - destroyed stacks rise as Troglodytes
	if(!finishingBattle->isDraw())
	{
		const auto * riseHero = battle.battleGetFightingHero(finishingBattle->winnerSide);
		if(riseHero && riseHero->hasBonusOfType(BonusType::LOTS_TROGLODYTE_RISE))
		{
			int64_t health = 0;
			for(const auto * st : battle.battleGetStacksIf([](const CStack * s){ return !s->alive() && !s->summoned && !s->isTurret() && !s->isClone() && !s->hasBonusOfType(BonusType::SIEGE_WEAPON); }))
				health += static_cast<int64_t>(st->getKilled()) * st->getMaxHealth();
			const CCreature * trog = CreatureID(CreatureID::TROGLODYTES).toCreature();
			const int count = static_cast<int>(health / std::max<int64_t>(1, trog->getMaxHealth()));
			const SlotID slot = riseHero->getSlotFor(trog->getId());
			if(count > 0 && slot.validSlot())
				gameHandler->addToSlot(StackLocation(riseHero->id, slot), trog, count);
		}
	}

	const auto attackerHero = battle.battleGetFightingHero(BattleSide::ATTACKER);
	const auto defenderHero = battle.battleGetFightingHero(BattleSide::DEFENDER);


	//give exp
	ObjectInstanceID levellingHero;
	if(!finishingBattle->isDraw() && battleResult->exp[finishingBattle->winnerSide])
	{
		const auto winnerHero = battle.battleGetFightingHero(finishingBattle->winnerSide);

		gameHandler->giveStackExperience(battle.battleGetArmyObject(finishingBattle->winnerSide), battleResult->exp[finishingBattle->winnerSide]);
		if (winnerHero)
		{
			gameHandler->giveExperienceWithoutLevelUp(winnerHero, battleResult->exp[finishingBattle->winnerSide]);
			// the game ends right after a battle-only battle, nobody would use the new level
			if(!gameHandler->gameState().getMap().battleOnly)
				levellingHero = winnerHero->id;
		}
	}

	// Add statistics
	if(!finishingBattle->isDraw())
	{
		const CGHeroInstance * loserHero = battle.battleGetFightingHero(CBattleInfoEssentials::otherSide(finishingBattle->winnerSide));
		const CGHeroInstance * strongestHero = nullptr;

		if (loserHero != nullptr)
		{
			for(auto & hero : gameHandler->gameState().getPlayerState(finishingBattle->loser)->getHeroes())
				if(!strongestHero || std::tie(hero->level, hero->exp) > std::tie(strongestHero->level, strongestHero->exp))
					strongestHero = hero;
			if(strongestHero->id == finishingBattle->loserId && strongestHero->level > 5 && finishingBattle->victor.isValidPlayer())
				gameHandler->statistics->getPlayerAccumulator(finishingBattle->victor).lastDefeatedStrongestHeroDay = gameHandler->gameState().getCalendar().getCurrentDay();
		}
	}

	auto attackerPlayer = battle.sideToPlayer(BattleSide::ATTACKER);
	auto defenderPlayer = battle.sideToPlayer(BattleSide::DEFENDER);
	auto isAttackerNeutral = attackerPlayer == PlayerColor::NEUTRAL;
	auto isDefenderNeutral = defenderPlayer == PlayerColor::NEUTRAL;

	if(isAttackerNeutral || isDefenderNeutral)
	{
		if(!isAttackerNeutral)
			gameHandler->statistics->getPlayerAccumulator(attackerPlayer).numBattlesNeutral++;
		if(!isDefenderNeutral)
			gameHandler->statistics->getPlayerAccumulator(defenderPlayer).numBattlesNeutral++;
		if(!finishingBattle->isDraw())
		{
			auto winnerPlayer = battle.sideToPlayer(finishingBattle->winnerSide);
			auto isWinnerNeutral = winnerPlayer == PlayerColor::NEUTRAL;
			if (!isWinnerNeutral)
				gameHandler->statistics->getPlayerAccumulator(winnerPlayer).numWinBattlesNeutral++;
		}
	}
	else
	{
		gameHandler->statistics->getPlayerAccumulator(attackerPlayer).numBattlesPlayer++;
		gameHandler->statistics->getPlayerAccumulator(defenderPlayer).numBattlesPlayer++;
		if(!finishingBattle->isDraw())
		{
			auto winnerPlayer = battle.sideToPlayer(finishingBattle->winnerSide);
			gameHandler->statistics->getPlayerAccumulator(winnerPlayer).numWinBattlesPlayer++;
		}
	}

	// LotS class Concentration: up to val buffs on the winner's troops are kept for the next battle, for the same stacks
	struct LotsKeptBuff
	{
		SpellID spell;
		int level;
		std::vector<int32_t> slots;
	};
	std::vector<LotsKeptBuff> lotsConcentrationKept;
	const CGHeroInstance * lotsConcentrationHero = finishingBattle->isDraw() ? nullptr : battle.battleGetFightingHero(finishingBattle->winnerSide);
	if(lotsConcentrationHero && lotsConcentrationHero->hasBonusOfType(BonusType::LOTS_CONCENTRATION))
	{
		std::vector<LotsKeptBuff> buffs;
		const PlayerColor owner = battle.sideToPlayer(finishingBattle->winnerSide);
		for(const CStack * stack : battle.battleGetStacksIf([owner](const CStack * st){ return st->alive() && st->unitOwner() == owner && !st->isTurret() && st->unitSlot().validSlot(); }))
			for(const auto & active : stack->activeSpells())
			{
				const SpellID sid = active.getSpellID();
				const CSpell * spell = sid.hasValue() ? sid.toSpell() : nullptr;
				if(!spell || !spell->isPositive() || spell->isSpecial() || spell->isCreatureAbility())
					continue;
				const int level = active.getMastery() == MasteryLevel::ANY ? lotsConcentrationHero->getSpellSchoolLevel(spell) : static_cast<int>(active.getMastery());
				auto it = std::find_if(buffs.begin(), buffs.end(), [sid](const LotsKeptBuff & b){ return b.spell == sid; });
				if(it == buffs.end())
				{
					buffs.push_back({sid, std::clamp(level, 0, 3), {}});
					it = std::prev(buffs.end());
				}
				it->slots.push_back(stack->unitSlot().getNum());
			}
		RandomGeneratorUtil::randomShuffle(buffs, gameHandler->getRandomGenerator());
		const int keep = lotsConcentrationHero->valOfBonuses(BonusType::LOTS_CONCENTRATION);
		for(int i = 0; i < keep && i < static_cast<int>(buffs.size()); ++i)
			lotsConcentrationKept.push_back(buffs[i]);
	}

	BattleResultAccepted raccepted;
	raccepted.battleID = battle.getBattle()->getBattleID();
	raccepted.heroResult[BattleSide::ATTACKER].heroID = attackerHero ? attackerHero->id : ObjectInstanceID::NONE;
	raccepted.heroResult[BattleSide::DEFENDER].heroID = defenderHero ? defenderHero->id : ObjectInstanceID::NONE;
	raccepted.heroResult[BattleSide::ATTACKER].armyID = battle.battleGetArmyObject(BattleSide::ATTACKER)->id;
	raccepted.heroResult[BattleSide::DEFENDER].armyID = battle.battleGetArmyObject(BattleSide::DEFENDER)->id;
	raccepted.heroResult[BattleSide::ATTACKER].exp = battleResult->exp[BattleSide::ATTACKER];
	raccepted.heroResult[BattleSide::DEFENDER].exp = battleResult->exp[BattleSide::DEFENDER];
	raccepted.winnerSide = finishingBattle->winnerSide;
	gameHandler->sendAndApply(raccepted);

	// given after the "until next battle" bonuses were removed - they last until the end of the next battle
	for(const auto & kept : lotsConcentrationKept)
	{
		Bonus stored(BonusDuration::ONE_BATTLE, BonusType::LOTS_CONCENTRATION_STORED, BonusSource::OTHER, kept.level + 1, BonusSourceID(), BonusSubtypeID(kept.spell));
		stored.parameters = std::make_shared<BonusParameters>(kept.slots);
		stored.stacking = "ALWAYS";
		GiveBonus give(GiveBonus::ETarget::OBJECT, lotsConcentrationHero->id, stored);
		gameHandler->sendAndApply(give);
	}

	battleFinalize(battleID, *typedBattleActivity.result);

	// Level-ups are asked above the battle, so that the object guarded by the battle is told
	// about the battle once they are over, and not about the experience. Queued before the
	// battle is finished, which removes it right away unless a reply is being processed.
	if(levellingHero.hasValue())
		if(const auto * hero = gameHandler->gameState().getHero(levellingHero))
			gameHandler->expGiven(hero);

	// Removed from each stack once it is on top, which for a player that paused the game
	// is only once the pause is over
	typedBattleActivity.finish();
}

void BattleResultProcessor::battleFinalize(const BattleID & battleID, const BattleResult & result)
{
	LOG_TRACE(logGlobal);

	auto & finishingBattle = finishingBattles.at(battleID);

	const auto battle = std::find_if(gameHandler->gameState().currentBattles.begin(), gameHandler->gameState().currentBattles.end(),
		[battleID](const auto & desiredBattle)
		{
			return desiredBattle->battleID == battleID;
		});
	assert(battle != gameHandler->gameState().currentBattles.end());

	const CGHeroInstance * winnerHero = nullptr;
	const CGHeroInstance * loserHero = nullptr;

	const auto attackerHero = (*battle)->battleGetFightingHero(BattleSide::ATTACKER);
	const auto defenderHero = (*battle)->battleGetFightingHero(BattleSide::DEFENDER);
	const auto attackerSide = (*battle)->getSidePlayer(BattleSide::ATTACKER);
	const auto defenderSide = (*battle)->getSidePlayer(BattleSide::DEFENDER);

	if (!finishingBattle->isDraw())
	{
		winnerHero = (*battle)->battleGetFightingHero(finishingBattle->winnerSide);
		loserHero = (*battle)->battleGetFightingHero(CBattleInfoEssentials::otherSide(finishingBattle->winnerSide));
	}

	BattleResultsApplied resultsApplied;

	std::vector<ArtifactInstanceID> dyingArtifacts;

	const auto addArtifactToDischarging = [&resultsApplied, &dyingArtifacts](const std::map<ArtifactPosition, ArtSlotInfo> & artMap,
			const ObjectInstanceID & id, const std::optional<SlotID> & creature = std::nullopt)
	{
		for(const auto & [slot, slotInfo] : artMap)
		{
			auto artInst = slotInfo.getArt();
			assert(artInst);
			const auto condition = artInst->getType()->getDischargeCondition();
			if (condition == DischargeArtifactCondition::BATTLE)
			{
				if (artInst->getCharges() <= 1 && artInst->getType()->getRemoveOnDepletion())
					dyingArtifacts.push_back(artInst->getId());

				auto & discharging = resultsApplied.dischargingArtifacts.emplace_back(artInst->getId(), 1);
				discharging.artLoc.emplace(id, creature, slot);
			}
		}
	};

	if(winnerHero)
	{
		// Eagle Eye handling
		if(auto eagleEyeLevel = winnerHero->valOfBonuses(BonusType::LEARN_BATTLE_SPELL_LEVEL_LIMIT))
		{
			// hero also needs corresponding level of Wisdom to learn a spell
			const int spellLevelLimit = std::min(eagleEyeLevel, winnerHero->maxSpellLevel());

			resultsApplied.learnedSpells.eagleEyeBonus = true;
			resultsApplied.learnedSpells.learn = 1;
			resultsApplied.learnedSpells.hid = finishingBattle->winnerId;
			for(const auto & spellId : (*battle)->getUsedSpells(CBattleInfoEssentials::otherSide(result.winner)))
			{
				const auto spell = spellId.toEntity(LIBRARY->spells());
				if(spell
					&& spell->isCommonHeroSpell()
					&& spell->getLevel() <= spellLevelLimit
					&& !winnerHero->spellbookContainsSpell(spell->getId())
					&& gameHandler->getRandomGenerator().nextInt(99) < winnerHero->valOfBonuses(BonusType::LEARN_BATTLE_SPELL_CHANCE))
				{
					resultsApplied.learnedSpells.spells.insert(spell->getId());
				}
			}
		}

		// Growing artifacts handling
		const auto addArtifactToGrowing = [&resultsApplied](const std::map<ArtifactPosition, ArtSlotInfo> & artMap)
		{
			for(const auto & [slot, slotInfo] : artMap)
			{
				const auto artInst = slotInfo.getArt();
				assert(artInst);
				if(artInst->getType()->isGrowing())
					resultsApplied.growingArtifacts.emplace_back(artInst->getId());
			}
		};

		if(const auto commander = winnerHero->getCommander(); commander && commander->alive)
			addArtifactToGrowing(commander->artifactsWorn);
		addArtifactToGrowing(winnerHero->artifactsWorn);

		// Charged artifacts handling
		addArtifactToDischarging(winnerHero->artifactsWorn, winnerHero->id);
		if(const auto commander = winnerHero->getCommander())
			addArtifactToDischarging(commander->artifactsWorn, winnerHero->id, winnerHero->findStack(winnerHero->getCommander()));

		// Necromancy handling
		// Give raised units to winner, if any were raised, units will be given after casualties are taken
		resultsApplied.raisedStack = winnerHero->calculateNecromancy(result);
		const SlotID necroSlot = resultsApplied.raisedStack.getCreature() ? winnerHero->getSlotFor(resultsApplied.raisedStack.getCreature()) : SlotID();
		if(necroSlot != SlotID() && !finishingBattle->isDraw())
			gameHandler->addToSlot(StackLocation(finishingBattle->winnerId, necroSlot), resultsApplied.raisedStack.getCreature(), resultsApplied.raisedStack.getCount());

		// LotS class Forced March: a small chance that the hero learns from the battle (+1 to a random primary skill)
		if(!finishingBattle->isDraw() && winnerHero->hasBonusOfType(BonusType::LOTS_FORCED_MARCH)
			&& gameHandler->getRandomGenerator().nextInt(1, 100) <= winnerHero->valOfBonuses(BonusType::LOTS_FORCED_MARCH))
		{
			static const std::array<PrimarySkill, 4> skills = {PrimarySkill::ATTACK, PrimarySkill::DEFENSE, PrimarySkill::SPELL_POWER, PrimarySkill::KNOWLEDGE};
			gameHandler->changePrimSkill(winnerHero, skills[gameHandler->getRandomGenerator().nextInt(0, 3)], 1, ChangeValueMode::RELATIVE);
		}

		// LotS class Field Marshal: gold for a won battle against a hero, val x that hero's level
		if(loserHero && !finishingBattle->isDraw() && winnerHero->hasBonusOfType(BonusType::LOTS_HERO_BOUNTY))
			gameHandler->giveResource(winnerHero->getOwner(), EGameResID::GOLD,
				winnerHero->valOfBonuses(BonusType::LOTS_HERO_BOUNTY) * static_cast<int>(loserHero->level));

		// LotS class Battle Fortune: a chance of a random reward after a battle won as the attacker
		if(!finishingBattle->isDraw() && finishingBattle->winnerSide == BattleSide::ATTACKER
			&& winnerHero->hasBonusOfType(BonusType::LOTS_BATTLE_FORTUNE)
			&& gameHandler->getRandomGenerator().nextInt(1, 100) <= winnerHero->valOfBonuses(BonusType::LOTS_BATTLE_FORTUNE))
			lotsBattleFortune(winnerHero);

		// LotS class Warpath: movement after every won battle, 400 for the first one of the day, 80 less for each next, at least 150
		if(winnerHero->hasBonusOfType(BonusType::LOTS_WARPATH) && !finishingBattle->isDraw())
		{
			int gain = std::max(150, 400 - 80 * winnerHero->valOfBonuses(BonusType::LOTS_WARPATH_USED));
			// Evangelist: stronger for a hero that has Warpath from its class, not only from the artifact
			const bool fromClass = !winnerHero->getBonuses(Selector::type()(BonusType::LOTS_WARPATH).And(Selector::sourceTypeSel(BonusSource::ARTIFACT).Not()))->empty();
			if(fromClass)
				gain = gain * (100 + winnerHero->valOfBonuses(BonusType::LOTS_WARPATH_BOOST)) / 100;
			gameHandler->setMovePoints(finishingBattle->winnerId, winnerHero->movementPointsRemaining() + gain);
			GiveBonus used(GiveBonus::ETarget::OBJECT, finishingBattle->winnerId,
				Bonus(BonusDuration::ONE_DAY, BonusType::LOTS_WARPATH_USED, BonusSource::OTHER, 1, BonusSourceID()));
			gameHandler->sendAndApply(used);
		}
	}

	if(loserHero)
	{
		// Charged artifacts handling
		addArtifactToDischarging(loserHero->artifactsWorn, loserHero->id);
		if(const auto commander = loserHero->getCommander())
			addArtifactToDischarging(commander->artifactsWorn, loserHero->id, loserHero->findStack(loserHero->getCommander()));
	}

	// Moving artifacts handling
	if(result.result == EBattleResult::NORMAL && winnerHero && !gameHandler->gameState().getMap().battleOnly)
	{
		CArtifactFittingSet artFittingSet(*winnerHero);
		const auto addArtifactToTransfer = [this, &artFittingSet, &dyingArtifacts, winnerHero](BulkMoveArtifacts & pack, const ArtifactPosition & srcSlot, const CArtifactInstance * art)
		{
			assert(art);
			if (vstd::contains(dyingArtifacts, art->getId()))
				return; // artifact will be removed soon and can't be transferred to winner hero

			const auto dstSlot = ArtifactUtils::getArtAnyPosition(&artFittingSet, art->getTypeId());
			if(dstSlot != ArtifactPosition::PRE_FIRST)
			{
				// Battle loot prepares the artifact transfer directly, bypassing CGameHandler artifact placement handlers.
				if(ArtifactUtils::checkSpellbookIsNeeded(winnerHero, art->getTypeId(), dstSlot))
					gameHandler->giveHeroNewArtifact(winnerHero, ArtifactID::SPELLBOOK, ArtifactPosition::SPELLBOOK);

				pack.artsPack0.emplace_back(MoveArtifactInfo(srcSlot, dstSlot));
				if(ArtifactUtils::isSlotEquipment(dstSlot))
					pack.artsPack0.back().askAssemble = true;
				artFittingSet.putArtifact(dstSlot, art);
			}
		};

		if (loserHero)
		{
			BulkMoveArtifacts packHero(finishingBattle->victor, finishingBattle->loserId, finishingBattle->winnerId, false);
			packHero.srcArtHolder = finishingBattle->loserId;
			for(const auto & slot : ArtifactUtils::commonWornSlots())
			{
				if(const auto artSlot = loserHero->artifactsWorn.find(slot); artSlot != loserHero->artifactsWorn.end() && ArtifactUtils::isArtRemovable(*artSlot))
				{
					addArtifactToTransfer(packHero, artSlot->first, artSlot->second.getArt());
				}
			}
			for(const auto & artSlot : loserHero->artifactsInBackpack)
			{
				if(const auto art = artSlot.getArt(); art->getTypeId() != ArtifactID::GRAIL)
					addArtifactToTransfer(packHero, loserHero->getArtPos(art), art);
			}
			if(!packHero.artsPack0.empty())
				resultsApplied.movingArtifacts.emplace_back(std::move(packHero));

			if(loserHero->getCommander())
			{
				BulkMoveArtifacts packCommander(finishingBattle->victor, finishingBattle->loserId, finishingBattle->winnerId, false);
				packCommander.srcCreature = loserHero->findStack(loserHero->getCommander());
				for(const auto & artSlot : loserHero->getCommander()->artifactsWorn)
					addArtifactToTransfer(packCommander, artSlot.first, artSlot.second.getArt());

				if(!packCommander.artsPack0.empty())
					resultsApplied.movingArtifacts.emplace_back(std::move(packCommander));
			}

			auto armyObj = dynamic_cast<const CArmedInstance*>(gameHandler->gameInfo().getObj(finishingBattle->loserId));
			for(const auto & armySlot : armyObj->stacks)
			{
				BulkMoveArtifacts packArmy(finishingBattle->victor, finishingBattle->loserId, finishingBattle->winnerId, false);
				packArmy.srcArtHolder = armyObj->id;
				packArmy.srcCreature = armySlot.first;
				for(const auto & artSlot : armySlot.second->artifactsWorn)
					addArtifactToTransfer(packArmy, artSlot.first, armySlot.second->getArt(artSlot.first));

				if(!packArmy.artsPack0.empty())
					resultsApplied.movingArtifacts.emplace_back(std::move(packArmy));
			}
		}
	}

	resultsApplied.battleID = battleID;
	resultsApplied.victor = finishingBattle->victor;
	resultsApplied.loser = finishingBattle->loser;
	//BattleResultsApplied does not end the battle, it only applies most of its consequences
	gameHandler->sendAndApply(resultsApplied);

	const bool winnerHasUnitsLeft = winnerHero && (winnerHero->stacksCount() > 0 || (winnerHero->getCommander() && winnerHero->getCommander()->alive));

	// LotS fork: end of a Scouting encounter (reward, then the monsters disappear)
	for(const ObjectInstanceID & id : {finishingBattle->winnerId, finishingBattle->loserId})
	{
		if(!gameHandler->lotsScoutingMonsters.count(id))
			continue;
		const bool heroWon = winnerHero && winnerHasUnitsLeft && finishingBattle->winnerId != id;
		gameHandler->lotsScoutingFightFinished(heroWon ? winnerHero : nullptr, id);
	}

	// LotS fork: LOTS_PLUNDER - after a won battle the plunderers in the winner's army bring gold
	if(winnerHero && winnerHasUnitsLeft)
	{
		int plunder = 0;
		for(const auto & slot : winnerHero->Slots())
			if(slot.second && slot.second->getCount() > 0)
				plunder += slot.second->valOfBonuses(BonusType::LOTS_PLUNDER) * slot.second->getCount();
		if(plunder > 0)
		{
			TResources loot;
			loot[GameResID::GOLD] = plunder;
			gameHandler->giveResources(winnerHero->getOwner(), loot);
			InfoWindow iw;
			iw.player = winnerHero->getOwner();
			iw.type = EInfoWindowMode::INFO;
			iw.text.appendTextID("vcmi.lotsBattle.plunder");
			iw.components.emplace_back(ComponentType::RESOURCE, GameResID(GameResID::GOLD), plunder);
			gameHandler->sendAndApply(iw);
		}
	}

	// LotS fork: Estates gives extra loot after every won battle
	if(winnerHero && winnerHasUnitsLeft)
	{
		TResources loot = LotsSkillRules::estatesBattleLoot(winnerHero, gameHandler->getRandomGenerator());
		if(loot.nonZero())
		{
			gameHandler->giveResources(winnerHero->getOwner(), loot);
			InfoWindow iw;
			iw.player = winnerHero->getOwner();
			iw.type = EInfoWindowMode::INFO;
			iw.text.appendTextID("vcmi.lotsSkills.estatesLoot");
			for(int res = GameResID::WOOD; res <= GameResID::GOLD; ++res)
				if(loot[res] > 0)
					iw.components.emplace_back(ComponentType::RESOURCE, GameResID(res), loot[res]);
			gameHandler->sendAndApply(iw);
		}
	}

	// Remove beaten hero
	if(loserHero)
	{
		RemoveObject ro(loserHero->id, finishingBattle->victor);
		gameHandler->sendAndApply(ro);
	}

	// For draw case both heroes should be removed
	if(finishingBattle->isDraw())
	{

		if (attackerHero)
		{
			RemoveObject ro(attackerHero->id, defenderSide);
			gameHandler->sendAndApply(ro);
		}

		if (defenderHero)
		{
			RemoveObject ro(defenderHero->id, attackerSide);
			gameHandler->sendAndApply(ro);
		}
	}

	const auto returnToTavern = [this, &result](const PlayerColor & player, const CGHeroInstance * hero)
	{
		if (!hero)
			return;

		if (result.result == EBattleResult::SURRENDER)
		{
			gameHandler->statistics->getPlayerAccumulator(player).numHeroSurrendered++;
			gameHandler->heroPool->onHeroSurrendered(player, hero);
		}

		if (result.result == EBattleResult::ESCAPE)
		{
			gameHandler->statistics->getPlayerAccumulator(player).numHeroEscaped++;
			gameHandler->heroPool->onHeroEscaped(player, hero);
		}
	};

	// fleeing from an army of summoned units alone ends the battle in a draw, and both heroes leave as the fleeing one does
	if(finishingBattle->isDraw())
	{
		returnToTavern(attackerSide, attackerHero);
		returnToTavern(defenderSide, defenderHero);
	}
	else
	{
		returnToTavern(finishingBattle->loser, loserHero);
	}

	//notify all players that battle has ended after all consequences are applied
	BattleEnded ended;
	ended.battleID = battleID;
	ended.victor = finishingBattle->victor;
	ended.loser = finishingBattle->loser;
	gameHandler->sendAndApply(ended);

	//handle victory/loss of engaged players
	gameHandler->checkVictoryLossConditions({finishingBattle->loser, finishingBattle->victor});

	finishingBattles.erase(battleID);
	battleResults.erase(battleID);
}

void BattleResultProcessor::battleCancelled(const BattleID & battleID)
{
	finishingBattles.erase(battleID);
	battleResults.erase(battleID);
}

void BattleResultProcessor::setBattleResult(const CBattleInfoCallback & battle, EBattleResult resultType, BattleSide victoriusSide)
{
	assert(battleResults.count(battle.getBattle()->getBattleID()) == 0);

	battleResults[battle.getBattle()->getBattleID()] = std::make_unique<BattleResult>();

	auto & battleResult = battleResults[battle.getBattle()->getBattleID()];
	battleResult->battleID = battle.getBattle()->getBattleID();
	battleResult->result = resultType;
	// a side left with nothing but summoned units loses them with the battle, so even an enemy that fled does not lose to it
	battleResult->winner = victoriusSide != BattleSide::NONE && battle.battleHasPermanentUnits(victoriusSide) ? victoriusSide : BattleSide::NONE;
	battleResult->attacker = battle.getBattle()->getSidePlayer(BattleSide::ATTACKER);

	auto allStacks = battle.battleGetStacksIf([](const CStack * stack){

		if (stack->summoned)//don't take into account temporary summoned stacks
			return false;

		if (stack->isTurret())
			return false;

		return true;
	});

	for(const auto & st : allStacks) //setting casualties
	{
		si32 killed = st->getKilled();
		if(killed > 0)
			battleResult->casualties[st->unitSide()][st->creatureId()] += killed;
	}
}

bool BattleResultProcessor::battleIsEnding(const CBattleInfoCallback & battle) const
{
	return battleResults.count(battle.getBattle()->getBattleID()) != 0;
}

void BattleResultProcessor::lotsBattleFortune(const CGHeroInstance * hero)
{
	// Legacy AC_Goblin_Support: roll 0..16 picks the reward; better rewards after day 30
	auto & rng = gameHandler->getRandomGenerator();
	const bool late = gameHandler->gameInfo().getCalendar().getCurrentDay() > 30;
	const int level = static_cast<int>(hero->level);
	const PlayerColor owner = hero->getOwner();
	int roll = rng.nextInt(0, 16);

	InfoWindow iw;
	iw.player = owner;
	iw.text.appendTextID("vcmi.lotsBattleFortune.found");

	// creatures: one week of growth (+0..2) of a creature from the hero's army; strong ones only later in the game
	if(roll >= 8 && roll <= 10)
	{
		std::vector<const CCreature *> candidates;
		const int day = gameHandler->gameInfo().getCalendar().getCurrentDay();
		for(const auto & [slot, stack] : hero->Slots())
		{
			const CCreature * c = stack->getCreature();
			if(!c || c->warMachine.hasValue() || c->getGrowth() <= 0)
				continue;
			if((c->getLevel() >= 7 && day < 16) || (c->getLevel() == 6 && day < 8))
				continue;
			candidates.push_back(c);
		}
		if(candidates.empty())
			roll = 0;
		else
		{
			const CCreature * c = *RandomGeneratorUtil::nextItem(candidates, rng);
			const int count = c->getGrowth() + rng.nextInt(0, 2);
			const SlotID slot = hero->getSlotFor(c);
			if(!slot.validSlot())
				roll = 0;
			else
			{
				gameHandler->addToSlot(StackLocation(hero->id, slot), c, count);
				iw.components.emplace_back(ComponentType::CREATURE, c->getId(), count);
			}
		}
	}
	// spell: a random level 1-4 spell (needs a spell book and enough Wisdom for levels 3-4)
	if(roll == 15)
	{
		std::vector<SpellID> pool;
		if(hero->hasSpellbook())
			for(const auto & sp : LIBRARY->spellh->getObjects())
				if(sp && !sp->isSpecial() && !sp->isCreatureAbility() && sp->getLevel() >= 1 && sp->getLevel() <= 4
					&& gameHandler->gameInfo().isAllowed(sp->getId()) && hero->canLearnSpell(sp) && !hero->spellbookContainsSpell(sp->getId()))
					pool.push_back(sp->getId());
		if(pool.empty())
			roll = 11;
		else
		{
			const SpellID spell = *RandomGeneratorUtil::nextItem(pool, rng);
			gameHandler->changeSpells(hero, true, {spell});
			iw.components.emplace_back(ComponentType::SPELL, spell);
		}
	}
	// artifact: treasure (2/3) or minor (1/3)
	if(roll == 14)
	{
		const ArtifactID art = gameHandler->randomizer->rollArtifact(rng.nextInt(0, 2) == 2 ? EArtifactClass::ART_MINOR : EArtifactClass::ART_TREASURE);
		if(art.hasValue() && gameHandler->giveHeroNewArtifact(hero, art, ArtifactPosition::FIRST_AVAILABLE))
			iw.components.emplace_back(ComponentType::ARTIFACT, art);
		else
			roll = 0;
	}
	if(roll <= 3)
	{
		const int gold = level * 300 + 200 + rng.nextInt(0, 3000) + (late ? 1000 : 0);
		gameHandler->giveResource(owner, EGameResID::GOLD, gold);
		iw.components.emplace_back(ComponentType::RESOURCE, GameResID(EGameResID::GOLD), gold);
	}
	else if(roll <= 7)
	{
		static const std::array<EGameResID, 6> res = {EGameResID::WOOD, EGameResID::MERCURY, EGameResID::ORE, EGameResID::SULFUR, EGameResID::CRYSTAL, EGameResID::GEMS};
		const EGameResID which = res[rng.nextInt(0, 5)];
		int amount = rng.nextInt(1, 5) + (late ? 2 : 0);
		if(which == EGameResID::WOOD || which == EGameResID::ORE)
			amount = amount * 3 / 2;
		gameHandler->giveResource(owner, which, amount);
		iw.components.emplace_back(ComponentType::RESOURCE, GameResID(which), amount);
	}
	else if(roll >= 11 && roll <= 13)
	{
		int exp = level * 150 + rng.nextInt(0, late ? 1000 : 500);
		for(int threshold : {15, 20, 40, 50})
			if(level > threshold)
				exp *= 2;
		gameHandler->giveExperienceWithoutLevelUp(hero, exp); // the level-up is asked after the battle, together with the battle experience
		iw.components.emplace_back(ComponentType::EXPERIENCE, exp);
	}
	else if(roll == 16)
	{
		static const std::array<PrimarySkill, 4> skills = {PrimarySkill::ATTACK, PrimarySkill::DEFENSE, PrimarySkill::SPELL_POWER, PrimarySkill::KNOWLEDGE};
		const PrimarySkill skill = skills[rng.nextInt(0, 3)];
		gameHandler->changePrimSkill(hero, skill, 1, ChangeValueMode::RELATIVE);
		iw.components.emplace_back(ComponentType::PRIM_SKILL, skill, 1);
	}

	if(!iw.components.empty())
		gameHandler->sendAndApply(iw);
}
