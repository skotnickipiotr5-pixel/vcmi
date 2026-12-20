/*
 * LotsVolley.h, part of VCMI engine (LotS fork)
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

/// LotS: the casting unit fires "shots" ranged attacks at random enemy units (one unit can be hit several times).
/// The chosen target only lets the player aim the ability; the shots ignore it.
/// With "area": true, every enemy unit in the area of the spell (its range around the chosen hex) takes one shot.
/// Each shot deals the damage of a normal shot of the caster at that unit (no retaliation).
class LotsVolley : public UnitEffect
{
public:
	bool applicable(Problem & problem, const Mechanics * m) const override;
	void apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const override;
	EffectTarget transformTarget(const Mechanics * m, const Target & aimPoint, const Target & spellTarget) const override;

protected:
	void serializeJsonUnitEffect(JsonSerializeFormat & handler) override;

private:
	int shots = 5;
	/// area mode: every enemy unit in the area of the spell takes one shot instead
	bool area = false;
	/// with "cross": true the area is an X from the chosen hex to the battlefield edges (the 4 diagonal lines)
	bool cross = false;
	/// % of the shot's damage dealt (Scattered Shot: 50)
	int32_t damagePercent = 100;
	/// area mode: allied units in the area are hit too (Scattered Shot)
	bool friendlyFire = false;
};

}
}

VCMI_LIB_NAMESPACE_END
