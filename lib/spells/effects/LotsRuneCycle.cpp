/*
 * LotsRuneCycle.cpp, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LotsRuneCycle.h"
#include "Registry.h"
#include "../ISpellMechanics.h"

#include "../../battle/CBattleInfoCallback.h"
#include "../../battle/IBattleState.h"
#include "../../battle/Unit.h"
#include "../../bonuses/BonusList.h"
#include "../../bonuses/BonusSelector.h"
#include "../../networkPacks/PacksForClientBattle.h"
#include "../../networkPacks/SetStackEffect.h"
#include "../../serializer/JsonSerializeFormat.h"
#include "../../texts/MetaString.h"

#include <vcmi/spells/Caster.h>

VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

void LotsRuneCycle::adjustTargetTypes(std::vector<TargetType> & types) const
{
}

void LotsRuneCycle::adjustAffectedHexes(BattleHexArray & hexes, const Mechanics * m, const Target & spellTarget) const
{
}

bool LotsRuneCycle::applicable(Problem & problem, const Mechanics * m) const
{
	return m->battle()->battleGetUnitByID(m->caster->getCasterUnitId()) != nullptr;
}

bool LotsRuneCycle::applicable(Problem & problem, const Mechanics * m, const EffectTarget & target) const
{
	return applicable(problem, m);
}

EffectTarget LotsRuneCycle::filterTarget(const Mechanics * m, const EffectTarget & target) const
{
	return target;
}

EffectTarget LotsRuneCycle::transformTarget(const Mechanics * m, const Target & aimPoint, const Target & spellTarget) const
{
	EffectTarget result;
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(caster)
		result.emplace_back(caster);
	return result;
}

void LotsRuneCycle::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster || !caster->alive())
		return;
	const auto battleID = m->battle()->getBattle()->getBattleID();
	const BonusSourceID source(m->getSpellId());

	int current = caster->valOfBonuses(BonusType::LOTS_RUNE);
	int next = current % 3 + 1;

	// remove the old rune
	std::vector<Bonus> old;
	for(const auto & bonus : *caster->getBonuses(Selector::source(BonusSource::SPELL_EFFECT, source)))
		old.push_back(*bonus);
	if(!old.empty())
	{
		SetStackEffect remove;
		remove.battleID = battleID;
		remove.toRemove.emplace_back(caster->unitId(), old);
		server->apply(remove);
	}

	static const std::array<std::string, 3> names = {"frost", "fire", "stone"};
	std::vector<Bonus> rune;
	Bonus marker(BonusDuration::ONE_BATTLE, BonusType::LOTS_RUNE, BonusSource::SPELL_EFFECT, next, source);
	marker.description = MetaString::createFromTextID("vcmi.lotsRune." + names[next - 1]);
	rune.push_back(marker);
	if(next == 2)
	{
		rune.emplace_back(BonusDuration::ONE_BATTLE, BonusType::GENERAL_DAMAGE_PREMY, BonusSource::SPELL_EFFECT, 30, source);
		rune.emplace_back(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::SPELL_EFFECT, -5, source, BonusSubtypeID(PrimarySkill::DEFENSE));
	}
	else if(next == 3)
	{
		rune.emplace_back(BonusDuration::ONE_BATTLE, BonusType::PRIMARY_SKILL, BonusSource::SPELL_EFFECT, 50, source, BonusSubtypeID(PrimarySkill::DEFENSE), BonusValueType::PERCENT_TO_ALL);
		rune.emplace_back(BonusDuration::ONE_BATTLE, BonusType::STACKS_SPEED, BonusSource::SPELL_EFFECT, -2, source);
	}
	SetStackEffect add;
	add.battleID = battleID;
	add.toAdd.emplace_back(caster->unitId(), rune);
	server->apply(add);

	BattleLogMessage message;
	message.battleID = battleID;
	MetaString text;
	text.appendTextID("vcmi.lotsBattle.rune." + names[next - 1]);
	caster->addNameReplacement(text);
	message.lines.push_back(text);
	server->apply(message);
}

void LotsRuneCycle::serializeJsonEffect(JsonSerializeFormat & handler)
{
}

}
}

VCMI_LIB_NAMESPACE_END
