/*
 * LotsShieldTransfer.cpp, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LotsShieldTransfer.h"
#include "Registry.h"
#include "../ISpellMechanics.h"

#include "../../battle/CBattleInfoCallback.h"
#include "../../battle/Unit.h"
#include "../../battle/IBattleState.h"
#include "../../bonuses/BonusList.h"
#include "../../networkPacks/PacksForClientBattle.h"
#include "../../networkPacks/SetStackEffect.h"
#include "../../serializer/JsonSerializeFormat.h"

#include <vcmi/spells/Caster.h>

VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

static void removeShield(ServerCallback * server, const Mechanics * m, const battle::Unit * unit)
{
	std::vector<Bonus> old;
	for(const auto & bonus : *unit->getBonusesOfType(BonusType::LOTS_SHIELD))
		if(bonus->source == BonusSource::OTHER)
			old.push_back(*bonus);
	if(old.empty())
		return;
	SetStackEffect sse;
	sse.battleID = m->battle()->getBattle()->getBattleID();
	sse.toRemove.emplace_back(unit->unitId(), old);
	server->apply(sse);
}

void LotsShieldTransfer::apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const
{
	const battle::Unit * caster = m->battle()->battleGetUnitByID(m->caster->getCasterUnitId());
	if(!caster)
		return;
	int64_t points = caster->valOfBonuses(BonusType::LOTS_SHIELD);
	if(points <= 0)
		return;

	for(const auto & t : target)
	{
		const battle::Unit * receiver = t.unitValue;
		if(!receiver || !receiver->alive() || receiver->unitId() == caster->unitId() || receiver->unitSide() != caster->unitSide())
			continue;

		int64_t total = points + receiver->valOfBonuses(BonusType::LOTS_SHIELD);
		removeShield(server, m, caster);
		removeShield(server, m, receiver);

		SetStackEffect add;
		add.battleID = m->battle()->getBattle()->getBattleID();
		Bonus shield(BonusDuration::ONE_BATTLE, BonusType::LOTS_SHIELD, BonusSource::OTHER, static_cast<si32>(std::min<int64_t>(total, 1000000000)), BonusSourceID());
		add.toAdd.emplace_back(receiver->unitId(), std::vector<Bonus>{shield});
		server->apply(add);

		// battle log line: what was given and to whom (also helps to see whether the transfer happened)
		BattleLogMessage message;
		message.battleID = m->battle()->getBattle()->getBattleID();
		MetaString text;
		text.appendTextID("vcmi.lotsBattle.shieldTransfer");
		caster->addNameReplacement(text);
		text.replaceNumber(points);
		receiver->addNameReplacement(text);
		text.replaceNumber(total);
		message.lines.push_back(text);
		server->apply(message);
		break;
	}
}

void LotsShieldTransfer::serializeJsonUnitEffect(JsonSerializeFormat & handler)
{
}

}
}

VCMI_LIB_NAMESPACE_END
