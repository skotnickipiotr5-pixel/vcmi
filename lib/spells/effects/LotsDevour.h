/*
 * LotsDevour.h, part of VCMI engine (LotS fork)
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

/// LotS / HotA Olgoi-Khorkhoi: the caster goes to a corpse within its movement range and devours it. The corpse
/// disappears and the caster's next own attack gets "strikes" extra strikes (LOTS_DEVOUR_STRIKES).
class LotsDevour : public UnitEffect
{
public:
	void apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const override;

protected:
	bool isValidTarget(const Mechanics * m, const battle::Unit * unit) const override;
	void serializeJsonUnitEffect(JsonSerializeFormat & handler) override;

private:
	int32_t strikes = 2;
};

}
}

VCMI_LIB_NAMESPACE_END
