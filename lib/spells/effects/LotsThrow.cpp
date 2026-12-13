/*
 * LotsThrow.cpp, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LotsThrow.h"
#include "Registry.h"
#include "../ISpellMechanics.h"

#include "../../CStack.h"
#include "../../battle/AccessibilityInfo.h"
#include "../../battle/BattleAttackInfo.h"
#include "../../battle/CBattleInfoCallback.h"
#include "../../battle/IBattleState.h"
#include "../../battle/Unit.h"
#include "../../networkPacks/PacksForClientBattle.h"
#include "../../serializer/JsonSerializeFormat.h"

#include <vcmi/spells/Caster.h>
#include <vstd/RNG.h>

VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

void LotsThrow::adjustTargetTypes(std::vector<TargetType> & types) const
{
	if(types.empty())
		return;
	if(types[0] != AimType::CREATURE)
	{
		types.clear();
		return;
	}
	if(types.size() == 1)
		types.push_back(AimType::LOCATION);
	else if(types[1] != AimType::LOCATION)
		types.clear();
}

EffectTarget LotsThrow::transformTarget(const Mechanics * m, const Target & aimPoint, const Target & spellTarget) const
{
	EffectTarget transformed = UnitEffect::transformTarget(m, aimPoint, spellTarget);
	EffectTarget ret;
	if(!transformed.empty())
		ret.push_back(transformed.front());
	if(aimPoint.size() == 2)
		ret.push_back(aimPoint.back());
	return ret;
}

bool LotsThrow::applicable(Problem & problem, const Mechanics * m) const
{
	return UnitEffect::applicable(problem, m);
}

// the hex where the thrown ally lands (next to the enemy), or nullptr if the throw is not possible
const battle::Unit * LotsThrow::landing(const Mechanics * m, const battle::Unit * ally, const battle::Unit * enemy, BattleHex & destination) const
{
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster || !ally || !enemy || !ally->alive() || !enemy->alive())
		return nullptr;
	if(ally->unitId() == caster->unitId() || ally->unitSide() != caster->unitSide() || enemy->unitSide() == caster->unitSide())
		return nullptr;
	if(ally->doubleWide() || ally->hasBonusOfType(BonusType::SIEGE_WEAPON) || ally->isTurret())
		return nullptr;
	if(!caster->getSurroundingHexes().contains(ally->getPosition()))
		return nullptr; // only a unit standing next to the caster

	if(enemy->getSurroundingHexes().contains(ally->getPosition()))
	{
		destination = ally->getPosition();
		return ally;
	}
	for(const auto & hex : enemy->getSurroundingHexes())
	{
		if(hex.isValid() && hex.isAvailable() && !m->battle()->battleGetUnitByPos(hex) && m->battle()->getAccessibility().accessible(hex, ally))
		{
			destination = hex;
			return ally;
		}
	}
	return nullptr;
}

bool LotsThrow::applicable(Problem & problem, const Mechanics * m, const EffectTarget & target) const
{
	if(target.empty() || !target[0].unitValue)
		return m->adaptProblem(ESpellCastProblem::WRONG_SPELL_TARGET, problem);

	// first step of aiming (only the ally chosen, its own hex as the second point): check the ally only
	const battle::Unit * ally = target[0].unitValue;
	if(target.size() == 1 || ally->coversPos(target[1].hexValue))
	{
		const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
		if(!caster || !ally->alive() || ally->unitId() == caster->unitId() || ally->unitSide() != caster->unitSide()
			|| ally->doubleWide() || ally->hasBonusOfType(BonusType::SIEGE_WEAPON) || ally->isTurret()
			|| (!caster->getSurroundingHexes().contains(ally->getPosition())
				// LotS: with LOTS_WHIP_STRIKE the Volot first walks up to the ally (it must reach it this turn)
				&& !(caster->hasBonusOfType(BonusType::LOTS_WHIP_STRIKE, BonusSubtypeID(m->getSpellId()))
					&& m->battle()->lotsApproachHex(caster, ally).isValid())))
			return m->adaptProblem(ESpellCastProblem::WRONG_SPELL_TARGET, problem);
		return true;
	}

	const battle::Unit * enemy = m->battle()->battleGetUnitByPos(target[1].hexValue);
	BattleHex destination;
	if(!landing(m, target[0].unitValue, enemy, destination))
		return m->adaptProblem(ESpellCastProblem::WRONG_SPELL_TARGET, problem);
	return true;
}

void LotsThrow::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	if(target.size() < 2)
		return;
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	const battle::Unit * ally = target[0].unitValue;
	const battle::Unit * enemy = m->battle()->battleGetUnitByPos(target[1].hexValue);
	BattleHex destination;
	if(!caster || !landing(m, ally, enemy, destination))
		return;

	const auto battleID = m->battle()->getBattle()->getBattleID();
	if(destination != ally->getPosition())
	{
		BattleStackMoved move;
		move.battleID = battleID;
		move.stack = ally->unitId();
		move.tilesToMove.insert(destination);
		move.teleporting = true;
		server->apply(move);
	}

	const battle::Unit * thrown = m->battle()->battleGetUnitByID(ally->unitId());
	const battle::Unit * victim = m->battle()->battleGetUnitByID(enemy->unitId());
	if(!thrown || !victim || !thrown->alive() || !victim->alive())
		return;

	BattleAttackInfo bai(thrown, victim, 0, false);
	DamageEstimation estimation = m->battle()->calculateDmgRange(bai);
	int64_t damage = server->getRNG()->nextInt64(estimation.damage.min, std::max(estimation.damage.min, estimation.damage.max));
	damage = damage * (100 + bonus) / 100;

	StacksInjured injured;
	injured.battleID = battleID;
	BattleStackAttacked bsa;
	bsa.damageAmount = damage;
	bsa.stackAttacked = victim->unitId();
	bsa.attackerID = thrown->unitId();
	auto newState = victim->acquireState();
	CStack::prepareAttacked(bsa, *server->getRNG(), newState);
	injured.stacks.push_back(bsa);
	server->apply(injured);
}

void LotsThrow::serializeJsonUnitEffect(JsonSerializeFormat & handler)
{
	handler.serializeInt("bonus", bonus, 25);
}

}
}

VCMI_LIB_NAMESPACE_END
