/*
 * LotsPull.cpp, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LotsPull.h"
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

void LotsPull::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster || !caster->alive())
		return;

	for(const auto & t : target)
	{
		const battle::Unit * victim = t.unitValue;
		if(!victim || !victim->alive() || victim->unitSide() == caster->unitSide())
			continue;

		// the hex in front of the caster (towards the enemy side)
		auto direction = caster->unitSide() == BattleSide::ATTACKER ? BattleHex::RIGHT : BattleHex::LEFT;
		BattleHex front = caster->getPosition().cloneInDirection(direction, false);
		if(!front.isValid())
			front = caster->getPosition();
		BattleHex destination = m->battle()->getAvailableHex(victim->creatureId(), victim->unitSide(), front.toInt());

		if(destination.isValid() && destination != victim->getPosition())
		{
			BattleStackMoved move;
			move.battleID = m->battle()->getBattle()->getBattleID();
			move.stack = victim->unitId();
			move.tilesToMove.insert(destination);
			move.teleporting = true;
			server->apply(move);
		}

		const battle::Unit * moved = m->battle()->battleGetUnitByID(victim->unitId());
		if(!moved || !moved->alive())
			continue;

		BattleAttackInfo bai(caster, moved, 0, false);
		DamageEstimation estimation = m->battle()->calculateDmgRange(bai);
		// the Beelzebub's own attack animation at the pulled enemy (LOTS_ANIMATION, played by the LotS client)
		BattleTriggerEffect strike;
		strike.battleID = m->battle()->getBattle()->getBattleID();
		strike.stackID = caster->unitId();
		strike.effect = BonusType::LOTS_ANIMATION;
		strike.val = static_cast<int>(BonusType::LOTS_ATTACK_ANIMATION);
		strike.additionalInfo = moved->unitId() + 1;
		server->apply(strike);

		StacksInjured injured;
		injured.battleID = m->battle()->getBattle()->getBattleID();
		BattleStackAttacked bsa;
		bsa.damageAmount = server->getRNG()->nextInt64(estimation.damage.min, std::max(estimation.damage.min, estimation.damage.max));
		bsa.stackAttacked = moved->unitId();
		bsa.attackerID = caster->unitId();
		auto newState = moved->acquireState();
		CStack::prepareAttacked(bsa, *server->getRNG(), newState);
		injured.stacks.push_back(bsa);
		server->apply(injured);
	}
}

void LotsPull::serializeJsonUnitEffect(JsonSerializeFormat & handler)
{
}

}
}

VCMI_LIB_NAMESPACE_END
