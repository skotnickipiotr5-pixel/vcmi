/*
 * LotsThrow.h, part of VCMI engine (LotS fork)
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

/// LotS: the caster throws an allied single-hex unit standing next to it at an enemy unit: the ally lands
/// next to the enemy and strikes it with its melee damage (+bonus%), without retaliation.
/// Two aims: the allied unit, then the hex of the enemy (like Teleport).
class LotsThrow : public UnitEffect
{
public:
	void adjustTargetTypes(std::vector<TargetType> & types) const override;
	bool applicable(Problem & problem, const Mechanics * m) const override;
	bool applicable(Problem & problem, const Mechanics * m, const EffectTarget & target) const override;
	void apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const override;
	EffectTarget transformTarget(const Mechanics * m, const Target & aimPoint, const Target & spellTarget) const override;

protected:
	void serializeJsonUnitEffect(JsonSerializeFormat & handler) override;

private:
	int bonus = 25; /// extra damage of the throw, %
	const battle::Unit * landing(const Mechanics * m, const battle::Unit * ally, const battle::Unit * enemy, BattleHex & destination) const;
};

}
}

VCMI_LIB_NAMESPACE_END
