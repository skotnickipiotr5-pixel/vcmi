/*
 * LotsSwampStep.cpp, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LotsSwampStep.h"
#include "Registry.h"
#include "../ISpellMechanics.h"

#include "../../battle/CBattleInfoCallback.h"
#include "../../battle/CObstacleInstance.h"
#include "../../battle/IBattleState.h"
#include "../../battle/Unit.h"
#include "../../networkPacks/PacksForClientBattle.h"
#include "../../serializer/JsonSerializeFormat.h"
#include "../../modding/IdentifierStorage.h"
#include "../../GameLibrary.h"

#include <vcmi/spells/Caster.h>

VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

void LotsSwampStep::adjustTargetTypes(std::vector<TargetType> & types) const
{
}

void LotsSwampStep::adjustAffectedHexes(BattleHexArray & hexes, const Mechanics * m, const Target & spellTarget) const
{
}

bool LotsSwampStep::hasSwamp(const Mechanics * m, const BattleHex & hex) const
{
	for(const auto & obstacle : m->battle()->battleGetAllObstaclesOnPos(hex, false))
	{
		if(obstacle->obstacleType != CObstacleInstance::SPELL_CREATED)
			continue;
		for(const auto & spell : swamps)
			if(obstacle->ID == spell.getNum())
				return true;
	}
	return false;
}

bool LotsSwampStep::applicable(Problem & problem, const Mechanics * m) const
{
	return m->battle()->battleGetUnitByID(m->caster->getCasterUnitId()) != nullptr;
}

bool LotsSwampStep::applicable(Problem & problem, const Mechanics * m, const EffectTarget & target) const
{
	if(!applicable(problem, m) || target.empty() || !target.front().hexValue.isValid())
		return false;
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	const BattleHex & hex = target.front().hexValue;
	if(!hasSwamp(m, hex))
		return false;
	for(const auto & h : battle::Unit::getHexes(hex, caster->doubleWide(), caster->unitSide()))
	{
		if(!h.isAvailable())
			return false;
		const auto * other = m->battle()->battleGetUnitByPos(h, true);
		if(other && other != caster)
			return false;
	}
	return true;
}

EffectTarget LotsSwampStep::filterTarget(const Mechanics * m, const EffectTarget & target) const
{
	return target;
}

EffectTarget LotsSwampStep::transformTarget(const Mechanics * m, const Target & aimPoint, const Target & spellTarget) const
{
	EffectTarget result;
	if(!aimPoint.empty())
		result.emplace_back(aimPoint.front().hexValue);
	return result;
}

void LotsSwampStep::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster || target.empty() || !target.front().hexValue.isValid())
		return;
	BattleStackMoved pack;
	pack.battleID = m->battle()->getBattle()->getBattleID();
	pack.distance = 0;
	pack.stack = caster->unitId();
	BattleHexArray tiles;
	tiles.insert(target.front().hexValue);
	pack.tilesToMove = tiles;
	pack.teleporting = true;
	server->apply(pack);
}

void LotsSwampStep::serializeJsonEffect(JsonSerializeFormat & handler)
{
	handler.serializeIdArray("swamps", swamps);
}

}
}

VCMI_LIB_NAMESPACE_END
