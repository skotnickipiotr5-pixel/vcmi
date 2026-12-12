/*
 * LotsMarkHex.cpp, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LotsMarkHex.h"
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

void LotsMarkHex::adjustTargetTypes(std::vector<TargetType> & types) const
{
}

void LotsMarkHex::adjustAffectedHexes(BattleHexArray & hexes, const Mechanics * m, const Target & spellTarget) const
{
}

bool LotsMarkHex::applicable(Problem & problem, const Mechanics * m) const
{
	return m->battle()->battleGetUnitByID(m->caster->getCasterUnitId()) != nullptr;
}

bool LotsMarkHex::applicable(Problem & problem, const Mechanics * m, const EffectTarget & target) const
{
	return applicable(problem, m) && !target.empty() && target.front().hexValue.isValid();
}

EffectTarget LotsMarkHex::filterTarget(const Mechanics * m, const EffectTarget & target) const
{
	return target;
}

EffectTarget LotsMarkHex::transformTarget(const Mechanics * m, const Target & aimPoint, const Target & spellTarget) const
{
	EffectTarget result;
	if(!aimPoint.empty())
		result.emplace_back(aimPoint.front().hexValue);
	return result;
}

void LotsMarkHex::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster || target.empty() || !target.front().hexValue.isValid())
		return;
	const auto battleID = m->battle()->getBattle()->getBattleID();

	std::vector<Bonus> old;
	for(const auto & bonus : *caster->getBonusesOfType(BonusType::LOTS_MARKED_HEX))
		old.push_back(*bonus);
	if(!old.empty())
	{
		SetStackEffect remove;
		remove.battleID = battleID;
		remove.toRemove.emplace_back(caster->unitId(), old);
		server->apply(remove);
	}

	SetStackEffect add;
	add.battleID = battleID;
	Bonus marker(BonusDuration::ONE_BATTLE, BonusType::LOTS_MARKED_HEX, BonusSource::OTHER, target.front().hexValue.toInt() + 1, BonusSourceID());
	add.toAdd.emplace_back(caster->unitId(), std::vector<Bonus>{marker});
	server->apply(add);
}

void LotsMarkHex::serializeJsonEffect(JsonSerializeFormat & handler)
{
}

}
}

VCMI_LIB_NAMESPACE_END
