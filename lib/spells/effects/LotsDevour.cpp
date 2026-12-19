/*
 * LotsDevour.cpp, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LotsDevour.h"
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

bool LotsDevour::isValidTarget(const Mechanics * m, const battle::Unit * unit) const
{
	if(!unit->isDead() || unit->isGhost() || unit->hasBonusOfType(BonusType::LOTS_CORPSE_DESTROYED))
		return false;
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster)
		return false;
	// the corpse must lie within the caster's movement range and its hex must be free (or the caster's own)
	if(BattleHex::getDistance(caster->getPosition(), unit->getPosition()) > static_cast<int>(caster->getMovementRange()))
		return false;
	for(const auto * other : m->battle()->battleGetUnitsIf([](const battle::Unit * u) { return u->alive(); }))
		if(other->unitId() != caster->unitId() && other->coversPos(unit->getPosition()))
			return false;
	return true;
}

void LotsDevour::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster || !caster->alive())
		return;
	const auto battleID = m->battle()->getBattle()->getBattleID();

	for(const auto & t : target)
	{
		const battle::Unit * corpse = t.unitValue;
		if(!corpse || !corpse->isDead() || corpse->isGhost())
			continue;

		// the caster goes to the corpse (it burrows: a teleport)
		const BattleHex destination = corpse->getPosition();
		if(destination != caster->getPosition()
			&& m->battle()->getAccessibility(caster).accessible(destination, caster))
		{
			BattleStackMoved move;
			move.battleID = battleID;
			move.stack = caster->unitId();
			move.tilesToMove.insert(destination);
			move.teleporting = true;
			server->apply(move);
		}

		// the corpse is eaten: it disappears and cannot be raised
		SetStackEffect destroyed;
		destroyed.battleID = battleID;
		destroyed.toAdd.emplace_back(corpse->unitId(), std::vector<Bonus>{
			Bonus(BonusDuration::ONE_BATTLE, BonusType::LOTS_CORPSE_DESTROYED, BonusSource::OTHER, 1, BonusSourceID())});
		server->apply(destroyed);
		BattleUnitsChanged remove;
		remove.battleID = battleID;
		remove.changedStacks.emplace_back(corpse->unitId(), UnitChanges::EOperation::REMOVE);
		server->apply(remove);

		// the devouring animation (the HotA special group of the creature), played by the LotS client
		BattleTriggerEffect anim;
		anim.battleID = battleID;
		anim.stackID = caster->unitId();
		anim.effect = BonusType::LOTS_ANIMATION;
		anim.val = static_cast<int>(BonusType::LOTS_DEVOUR_STRIKES);
		server->apply(anim);

		// extra strikes for the next own attack
		SetStackEffect sse;
		sse.battleID = battleID;
		sse.toAdd.emplace_back(caster->unitId(), std::vector<Bonus>{
			Bonus(BonusDuration::UNTIL_OWN_ATTACK, BonusType::LOTS_DEVOUR_STRIKES, BonusSource::OTHER, strikes, BonusSourceID())});
		server->apply(sse);
		break;
	}
}

void LotsDevour::serializeJsonUnitEffect(JsonSerializeFormat & handler)
{
	handler.serializeInt("strikes", strikes, 2);
}

}
}

VCMI_LIB_NAMESPACE_END
