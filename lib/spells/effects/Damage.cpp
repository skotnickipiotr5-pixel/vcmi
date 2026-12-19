/*
 * Damage.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "Damage.h"
#include "Registry.h"
#include "../CSpellHandler.h"
#include "../ISpellMechanics.h"

#include "../../CStack.h"
#include "../../battle/IBattleState.h"
#include "../../battle/CUnitState.h"
#include "../../battle/CBattleInfoCallback.h"
#include "../../networkPacks/PacksForClientBattle.h"
#include "../../texts/CGeneralTextHandler.h"
#include "../../texts/Languages.h"
#include "../../serializer/JsonSerializeFormat.h"
#include "../lib/CRandomGenerator.h"

#include <vcmi/spells/Spell.h>


VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

void Damage::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	StacksInjured stacksInjured;
	BattleLogMessage blm;
	stacksInjured.battleID = m->battle()->getBattle()->getBattleID();
	blm.battleID = m->battle()->getBattle()->getBattleID();

	size_t targetIndex = 0;
	const battle::Unit * firstTarget = nullptr;
	const bool describe = server->describeChanges();

	int64_t damageToDisplay = 0;
	std::map<uint32_t, int64_t> lotsShared; // LotS: LOTS_SHARE_DAMAGE, damage taken over by guards
	uint32_t killed = 0;
	bool multiple = false;

	for(const auto & t : target)
	{
		const battle::Unit * unit = t.unitValue;
		// LotS: LOTS_SPELL_SCHOOL_HEAL - a damage spell of that school heals (and resurrects) the unit by its damage
		if(unit && unit->alive() && lotsSchoolHeal(server, m, unit))
		{
			targetIndex++;
			continue;
		}
		if(unit && unit->alive())
		{
			BattleStackAttacked bsa;
			bsa.damageAmount = damageForTarget(targetIndex, m, unit);
			// LotS: LOTS_SHARE_DAMAGE - an adjacent ally with it takes a part of the spell damage
			if(bsa.damageAmount > 0)
			{
				for(const auto * guard : m->battle()->battleAdjacentUnits(unit))
				{
					if(!guard->alive() || guard->unitSide() != unit->unitSide() || guard->unitId() == unit->unitId() || !guard->hasBonusOfType(BonusType::LOTS_SHARE_DAMAGE))
						continue;
					int64_t part = bsa.damageAmount * std::min(100, guard->valOfBonuses(BonusType::LOTS_SHARE_DAMAGE)) / 100;
					if(part > 0)
					{
						lotsShared[guard->unitId()] += part;
						bsa.damageAmount -= part;
					}
					break;
				}
			}
			bsa.stackAttacked = unit->unitId();
			bsa.attackerID = -1;
			auto newState = unit->acquireState();
			CStack::prepareAttacked(bsa, *server->getRNG(), newState);

			if(describe)
			{
				if(!firstTarget)
					firstTarget = unit;
				else
					multiple = true;
				damageToDisplay += bsa.damageAmount;
				killed += bsa.killedAmount;
			}
			stacksInjured.stacks.push_back(bsa);
		}
		targetIndex++;
	}

	for(const auto & [guardId, part] : lotsShared)
	{
		const battle::Unit * guard = m->battle()->battleGetUnitByID(guardId);
		if(!guard || !guard->alive())
			continue;
		BattleStackAttacked bsa;
		bsa.damageAmount = part;
		bsa.stackAttacked = guardId;
		bsa.attackerID = -1;
		auto newState = guard->acquireState();
		CStack::prepareAttacked(bsa, *server->getRNG(), newState);
		stacksInjured.stacks.push_back(bsa);
	}

	if(describe && firstTarget && damageToDisplay > 0)
	{
		describeEffect(blm.lines, m, firstTarget, killed, damageToDisplay, multiple);
	}

	if(!stacksInjured.stacks.empty())
		server->apply(stacksInjured);

	if(!blm.lines.empty())
		server->apply(blm);
}

bool Damage::lotsSchoolHeal(ServerCallback * server, const Mechanics * m, const battle::Unit * unit) const
{
	if(!unit->hasBonusOfType(BonusType::LOTS_SPELL_SCHOOL_HEAL))
		return false;
	bool matches = false;
	for(const auto & bonus : *unit->getBonusesOfType(BonusType::LOTS_SPELL_SCHOOL_HEAL))
	{
		auto school = bonus->subtype.as<SpellSchool>();
		if(school == SpellSchool::ANY || m->getSpell()->hasSchool(school))
			matches = true;
	}
	if(!matches)
		return false;

	// the damage the spell would deal without any reduction
	int64_t amount = std::max<int64_t>(0, m->getEffectValue());
	if(amount <= 0)
		return true;
	auto state = unit->acquire();
	auto healed = state->heal(amount, EHealLevel::RESURRECT, EHealPower::PERMANENT);
	if(healed.healedHealthPoints > 0)
	{
		BattleUnitsChanged pack;
		pack.battleID = m->battle()->getBattle()->getBattleID();
		UnitChanges info(state->unitId(), UnitChanges::EOperation::RESET_STATE);
		info.healthDelta = healed.healedHealthPoints;
		state->save(info.data);
		pack.changedStacks.push_back(info);
		server->apply(pack);

		BattleLogMessage blm;
		blm.battleID = m->battle()->getBattle()->getBattleID();
		MetaString text;
		text.appendTextID("vcmi.lotsBattle.schoolHeal");
		unit->addNameReplacement(text);
		text.replaceNumber(healed.healedHealthPoints);
		text.replaceNumber(healed.resurrectedCount);
		blm.lines.push_back(text);
		server->apply(blm);
	}
	return true;
}

SpellEffectValue Damage::getHealthChange(const Mechanics * m, const EffectTarget & spellTarget) const
{
	SpellEffectValue result {};

	size_t targetIndex = 0;
	CRandomGenerator fakeRng;

	for(auto const & t : spellTarget)
	{
		const battle::Unit * unit = t.unitValue;
		if(unit && unit->alive())
		{
			BattleStackAttacked bsa;
			bsa.damageAmount = damageForTarget(targetIndex, m, unit);
			bsa.stackAttacked = unit->unitId();
			bsa.attackerID = -1;
			auto state = unit->acquireState();
			int64_t before = state->getAvailableHealth();
			CStack::prepareAttacked(bsa, fakeRng, state);
			int64_t after  = state->getAvailableHealth();
			int64_t applied = before - after;

			result.hpDelta -= applied;
			result.unitsDelta -= static_cast<int32_t>(bsa.killedAmount);
		}

		targetIndex++;
	}

	return result;
}

bool Damage::isReceptive(const Mechanics * m, const battle::Unit * unit) const
{
	if(!UnitEffect::isReceptive(m, unit))
		return false;

	// LotS: such a spell heals the unit, so it is a valid target (LOTS_SPELL_SCHOOL_HEAL)
	for(const auto & bonus : *unit->getBonusBearer()->getBonusesOfType(BonusType::LOTS_SPELL_SCHOOL_HEAL))
	{
		auto school = bonus->subtype.as<SpellSchool>();
		if(school == SpellSchool::ANY || m->getSpell()->hasSchool(school))
			return true;
	}

	bool isImmune = m->getSpell()->isMagical() && (unit->getBonusBearer()->valOfBonuses(BonusType::SPELL_DAMAGE_REDUCTION, BonusSubtypeID(SpellSchool::ANY)) >= 100); //General spell damage immunity
	//elemental immunity for damage
	m->getSpell()->forEachSchool([&](const SpellSchool & cnf, bool & stop)
	{
		isImmune |= (unit->getBonusBearer()->valOfBonuses(BonusType::SPELL_DAMAGE_REDUCTION, BonusSubtypeID(cnf)) >= 100); //100% reduction is immunity
	});

	return !isImmune;
}

void Damage::serializeJsonUnitEffect(JsonSerializeFormat & handler)
{
	handler.serializeBool("killByPercentage", killByPercentage);
	handler.serializeBool("killByCount", killByCount);
	handler.serializeInt("lotsShotPercent", lotsShotPercent);
}

int64_t Damage::damageForTarget(size_t targetIndex, const Mechanics * m, const battle::Unit * target) const
{
	int64_t baseDamage;

	if(killByPercentage)
	{
		int64_t amountToKill = target->getCount() * m->getEffectValue() / 100;
		baseDamage = amountToKill * target->getMaxHealth();
	}
	else if(killByCount)
	{
		baseDamage = m->getEffectValue() * target->getMaxHealth();
	}
	else if(lotsShotPercent > 0)
	{
		// LotS: Scattered Shot - a part of the caster's own ranged damage against this target (average roll)
		const battle::Unit * shooter = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
		baseDamage = 0;
		if(shooter)
		{
			BattleAttackInfo bai(shooter, target, 0, true);
			const auto range = m->battle()->calculateDmgRange(bai);
			baseDamage = (range.damage.min + range.damage.max) / 2 * lotsShotPercent / 100;
		}
	}
	else
	{
		baseDamage = m->adjustEffectValue(target);
	}

	if(chainLength > 1 && targetIndex > 0)
	{
		double indexedFactor = std::pow(chainFactor, static_cast<double>(targetIndex));
		return static_cast<int64_t>(indexedFactor * baseDamage);
	}

	return baseDamage;
}

void Damage::describeEffect(std::vector<MetaString> & log, const Mechanics * m, const battle::Unit * firstTarget, uint32_t kills, int64_t damage, bool multiple) const
{
	if(m->getSpellIndex() == SpellID::DEATH_STARE && !multiple)
	{
		MetaString line;
		if(kills > 1)
		{
			line.appendLocalString(EMetaText::GENERAL_TXT, 119); //%d %s die under the terrible gaze of the %s.
			line.replaceNumber(kills);
			firstTarget->addNameReplacement(line, true);
		}
		else
		{
			line.appendLocalString(EMetaText::GENERAL_TXT, 118); //One %s dies under the terrible gaze of the %s.
			firstTarget->addNameReplacement(line, false);
		}
		m->caster->getCasterName(line);
		log.push_back(line);
	}
	else if(m->getSpell()->getJsonKey().find("accurateShot") != std::string::npos && !multiple)
	{
		MetaString line;
		std::string preferredLanguage = LIBRARY->generaltexth->getPreferredLanguage();
		std::string textID = "vcmi.battleWindow.accurateShot.resultDescription";
		line.appendTextID(Languages::getPluralFormTextID( preferredLanguage, kills, textID));
		line.replaceNumber(kills);
		firstTarget->addNameReplacement(line, kills != 1);
		log.push_back(line);
	}
	else if(m->getSpellIndex() == SpellID::THUNDERBOLT && !multiple)
	{
		{
			MetaString line;
			firstTarget->addText(line, EMetaText::GENERAL_TXT, -367, true);
			firstTarget->addNameReplacement(line, true);
			log.push_back(line);
		}

		{
			MetaString line;
			//todo: handle newlines in metastring
			std::string text = LIBRARY->generaltexth->allTexts[343]; //Does %d points of damage.
			boost::algorithm::trim(text);
			line.appendRawString(text);
			line.replaceNumber(static_cast<int>(damage)); //no more text afterwards
			log.push_back(line);
		}
	}
	else
	{
		{
			MetaString line;
			line.appendLocalString(EMetaText::GENERAL_TXT, 376); // Spell %s does %d damage
			line.replaceName(m->getSpellId());
			line.replaceNumber(static_cast<int>(damage));

			log.push_back(line);
		}

		if (kills > 0)
		{
			MetaString line;

			if(kills > 1)
			{
				line.appendLocalString(EMetaText::GENERAL_TXT, 379); // %d %s perishes
				line.replaceNumber(kills);

				if(multiple)
					line.replaceLocalString(EMetaText::GENERAL_TXT, 43); // creatures
				else
					firstTarget->addNameReplacement(line, true);
			}
			else // single creature killed
			{
				line.appendLocalString(EMetaText::GENERAL_TXT, 378); // one %s perishes
				if(multiple)
					line.replaceLocalString(EMetaText::GENERAL_TXT, 42); // creature
				else
					firstTarget->addNameReplacement(line, false);
			}

			log.push_back(line);
		}
	}
}

}
}

VCMI_LIB_NAMESPACE_END
