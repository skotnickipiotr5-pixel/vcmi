/*
 * LotsVolley.cpp, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LotsVolley.h"
#include "Registry.h"
#include "../ISpellMechanics.h"

#include "../../CStack.h"
#include "../../battle/BattleAttackInfo.h"
#include "../../battle/CBattleInfoCallback.h"
#include "../../battle/IBattleState.h"
#include "../../networkPacks/PacksForClientBattle.h"
#include "../../serializer/JsonSerializeFormat.h"

#include <vcmi/spells/Caster.h>
#include <vstd/RNG.h>

VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

static const battle::Unit * volleyShooter(const Mechanics * m)
{
	return m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
}

static battle::Units volleyTargets(const Mechanics * m, const battle::Unit * shooter)
{
	return m->battle()->battleGetUnitsIf([shooter](const battle::Unit * unit)
	{
		return unit->alive() && !unit->isGhost() && !unit->isTurret() && unit->unitSide() != shooter->unitSide();
	});
}

bool LotsVolley::applicable(Problem & problem, const Mechanics * m) const
{
	const battle::Unit * shooter = volleyShooter(m);
	if(!shooter || volleyTargets(m, shooter).empty())
		return m->adaptProblem(ESpellCastProblem::NO_APPROPRIATE_TARGET, problem);
	return UnitEffect::applicable(problem, m);
}

void LotsVolley::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	const battle::Unit * shooter = volleyShooter(m);
	if(!shooter)
		return;
	battle::Units enemies = volleyTargets(m, shooter);
	if(enemies.empty())
		return;

	// damage per hit unit; a unit hit several times takes the sum at once
	std::map<uint32_t, int64_t> damage;
	std::vector<uint32_t> order;
	std::vector<const battle::Unit *> victims;
	if(area)
	{
		for(const auto & t : target)
			if(t.unitValue && t.unitValue->alive() && t.unitValue != shooter
				&& (friendlyFire || t.unitValue->unitSide() != shooter->unitSide())
				&& !vstd::contains(victims, t.unitValue))
				victims.push_back(t.unitValue);
	}
	else
	{
		for(int i = 0; i < shots; ++i)
			victims.push_back(enemies[server->getRNG()->nextInt(0, static_cast<int>(enemies.size()) - 1)]);
	}
	for(const battle::Unit * victim : victims)
	{
		BattleAttackInfo bai(shooter, victim, 0, true);
		DamageEstimation estimation = m->battle()->calculateDmgRange(bai);
		int64_t dealt = server->getRNG()->nextInt64(estimation.damage.min, std::max(estimation.damage.min, estimation.damage.max));
		dealt = std::max<int64_t>(1, dealt * damagePercent / 100);
		if(!damage.count(victim->unitId()))
			order.push_back(victim->unitId());
		damage[victim->unitId()] += dealt;
	}

	StacksInjured stacksInjured;
	stacksInjured.battleID = m->battle()->getBattle()->getBattleID();
	for(uint32_t id : order)
	{
		const battle::Unit * victim = m->battle()->battleGetUnitByID(id);
		BattleStackAttacked bsa;
		bsa.damageAmount = damage[id];
		bsa.stackAttacked = id;
		bsa.attackerID = shooter->unitId();
		auto newState = victim->acquireState();
		CStack::prepareAttacked(bsa, *server->getRNG(), newState);
		stacksInjured.stacks.push_back(bsa);
	}
	if(!stacksInjured.stacks.empty())
		server->apply(stacksInjured);
}

EffectTarget LotsVolley::transformTarget(const Mechanics * m, const Target & aimPoint, const Target & spellTarget) const
{
	if(!cross || aimPoint.empty() || !aimPoint.front().hexValue.isValid())
		return UnitEffect::transformTarget(m, aimPoint, spellTarget);

	const BattleHex center = aimPoint.front().hexValue;
	BattleHexArray hexes;
	hexes.insert(center);
	for(auto dir : {BattleHex::TOP_LEFT, BattleHex::TOP_RIGHT, BattleHex::BOTTOM_LEFT, BattleHex::BOTTOM_RIGHT})
	{
		BattleHex hex = center;
		while(true)
		{
			try
			{
				hex = hex.cloneInDirection(dir, true);
			}
			catch(const std::out_of_range &)
			{
				break;
			}
			hexes.insert(hex);
		}
	}
	EffectTarget ret;
	std::set<const battle::Unit *> seen;
	for(const auto & hex : hexes)
	{
		const battle::Unit * unit = m->battle()->battleGetUnitByPos(hex, true);
		if(unit && !seen.count(unit))
		{
			seen.insert(unit);
			ret.emplace_back(unit);
		}
	}
	return ret;
}

void LotsVolley::serializeJsonUnitEffect(JsonSerializeFormat & handler)
{
	handler.serializeInt("shots", shots, 5);
	handler.serializeBool("area", area, false);
	handler.serializeBool("cross", cross, false);
	handler.serializeInt("damagePercent", damagePercent, 100);
	handler.serializeBool("friendlyFire", friendlyFire, false);
}

}
}

VCMI_LIB_NAMESPACE_END
