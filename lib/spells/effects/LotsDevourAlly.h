/*
 * LotsDevourAlly.h, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "UnitEffect.h"

VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

/// LotS Mega Dragon: the caster devours an allied living unit (it vanishes for good, no corpse) and heals itself by
/// the eaten unit's whole health, resurrecting its own fallen (like Sacrifice). With LOTS_APPROACH_CAST the caster
/// first walks up to the ally.
class LotsDevourAlly : public UnitEffect
{
public:
	void apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const override;

protected:
	bool isValidTarget(const Mechanics * m, const battle::Unit * unit) const override;
	void serializeJsonUnitEffect(JsonSerializeFormat & handler) override;
};

}
}

VCMI_LIB_NAMESPACE_END
