/*
 * LotsShieldTransfer.h, part of VCMI engine (LotS fork)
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

/// LotS: the casting unit gives all its shield points (LOTS_SHIELD) to the chosen allied unit.
class LotsShieldTransfer : public UnitEffect
{
public:
	void apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const override;

protected:
	void serializeJsonUnitEffect(JsonSerializeFormat & handler) override;
};

}
}

VCMI_LIB_NAMESPACE_END
