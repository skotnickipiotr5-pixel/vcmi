/*
 * LotsDevourAlly.cpp, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LotsDevourAlly.h"
#include "Registry.h"
#include "../ISpellMechanics.h"

#include "../../CStack.h"
#include "../../battle/CBattleInfoCallback.h"
#include "../../battle/IBattleState.h"
#include "../../bonuses/Bonus.h"
#include "../../networkPacks/PacksForClientBattle.h"
#include "../../networkPacks/SetStackEffect.h"
#include "../../serializer/JsonSerializeFormat.h"

#include <vcmi/spells/Caster.h>

VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

bool LotsDevourAlly::isValidTarget(const Mechanics * m, const battle::Unit * unit) const
{
	if(!unit->alive() || unit->isGhost() || unit->isTurret() || unit->hasBonusOfType(BonusType::SIEGE_WEAPON))
		return false;
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	return caster && unit->unitId() != caster->unitId() && unit->unitSide() == caster->unitSide();
}

void LotsDevourAlly::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster || !caster->alive())
		return;
	const auto battleID = m->battle()->getBattle()->getBattleID();

	for(const auto & t : target)
	{
		const battle::Unit * eaten = t.unitValue;
		if(!eaten || !eaten->alive() || eaten->unitId() == caster->unitId() || eaten->unitSide() != caster->unitSide())
			continue;
		int64_t health = eaten->getAvailableHealth();

		// the ally is eaten: no corpse, it cannot be raised
		SetStackEffect destroyed;
		destroyed.battleID = battleID;
		destroyed.toAdd.emplace_back(eaten->unitId(), std::vector<Bonus>{
			Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_CORPSE_DESTROYED, BonusSource::OTHER, 1, BonusSourceID())});
		server->apply(destroyed);
		BattleUnitsChanged remove;
		remove.battleID = battleID;
		remove.changedStacks.emplace_back(eaten->unitId(), UnitChanges::EOperation::REMOVE);
		server->apply(remove);

		// the caster heals by the eaten health and raises its own fallen
		auto state = caster->acquireState();
		state->heal(health, EHealLevel::RESURRECT, EHealPower::PERMANENT);
		BattleUnitsChanged healed;
		healed.battleID = battleID;
		healed.changedStacks.emplace_back(state->unitId(), UnitChanges::EOperation::RESET_STATE);
		state->save(healed.changedStacks.back().data);
		server->apply(healed);

		break;
	}
}

void LotsDevourAlly::serializeJsonUnitEffect(JsonSerializeFormat & handler)
{
}

}
}

VCMI_LIB_NAMESPACE_END
