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

// the ally must stand next to the caster, or (LOTS_WHIP_STRIKE) be reachable by the caster this turn
bool LotsThrow::allyInReach(const Mechanics * m, const battle::Unit * caster, const battle::Unit * ally) const
{
	if(caster->getSurroundingHexes().contains(ally->getPosition()))
		return true;
	return caster->hasBonusOfType(BonusType::LOTS_WHIP_STRIKE, BonusSubtypeID(m->getSpellId()))
		&& m->battle()->lotsApproachHex(caster, ally).isValid();
}

const battle::Unit * LotsThrow::landing(const Mechanics * m, const battle::Unit * ally, const BattleHex & aim, BattleHex & destination) const
{
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster || !ally || !ally->alive() || !aim.isValid())
		return nullptr;
	if(ally->unitId() == caster->unitId() || ally->unitSide() != caster->unitSide())
		return nullptr;
	if(ally->doubleWide() || ally->hasBonusOfType(BonusType::SIEGE_WEAPON) || ally->isTurret())
		return nullptr;
	if(!allyInReach(m, caster, ally))
		return nullptr;

	auto freeFor = [m, ally](const BattleHex & hex)
	{
		const battle::Unit * there = m->battle()->battleGetUnitByPos(hex);
		return hex.isValid() && hex.isAvailable() && (!there || there->unitId() == ally->unitId())
			&& (there || m->battle()->getAccessibility().accessible(hex, ally));
	};

	const battle::Unit * enemy = m->battle()->battleGetUnitByPos(aim);
	if(enemy && enemy->alive() && enemy->unitSide() != caster->unitSide())
	{
		// an enemy clicked: land on the free hex next to it nearest to the ally
		if(enemy->getSurroundingHexes().contains(ally->getPosition()))
		{
			destination = ally->getPosition();
			return enemy;
		}
		int best = std::numeric_limits<int>::max();
		for(const auto & hex : enemy->getSurroundingHexes())
		{
			if(!freeFor(hex))
				continue;
			int distance = BattleHex::getDistance(hex, ally->getPosition());
			if(distance < best)
			{
				best = distance;
				destination = hex;
			}
		}
		return best == std::numeric_limits<int>::max() ? nullptr : enemy;
	}

	// a free hex next to an enemy clicked: the ally lands there (the direction of the attack) and strikes that enemy
	if(!freeFor(aim))
		return nullptr;
	for(const auto & hex : aim.getNeighbouringTiles())
	{
		const battle::Unit * near = m->battle()->battleGetUnitByPos(hex);
		if(near && near->alive() && near->unitSide() != caster->unitSide())
		{
			destination = aim;
			return near;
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
			|| !allyInReach(m, caster, ally))
			return m->adaptProblem(ESpellCastProblem::WRONG_SPELL_TARGET, problem);
		return true;
	}

	BattleHex destination;
	if(!landing(m, ally, target[1].hexValue, destination))
		return m->adaptProblem(ESpellCastProblem::WRONG_SPELL_TARGET, problem);
	return true;
}

void LotsThrow::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	if(target.size() < 2)
		return;
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	const battle::Unit * ally = target[0].unitValue;
	BattleHex destination;
	const battle::Unit * enemy = caster ? landing(m, ally, target[1].hexValue, destination) : nullptr;
	if(!enemy)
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

	// the thrown unit's own attack animation at the enemy (LOTS_ANIMATION, played by the LotS client)
	BattleTriggerEffect strike;
	strike.battleID = battleID;
	strike.stackID = thrown->unitId();
	strike.effect = BonusType::LOTS_ANIMATION;
	strike.val = static_cast<int>(BonusType::LOTS_ATTACK_ANIMATION);
	strike.additionalInfo = victim->unitId() + 1;
	server->apply(strike);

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
