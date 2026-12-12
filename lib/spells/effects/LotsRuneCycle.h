/*
 * LotsRuneCycle.h, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include "Effect.h"

VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

/// LotS: the casting unit switches to its next rune: none -> Frost -> Fire -> Stone -> Frost...
/// Frost: its attacks slow the target by 2 (server, lotsAfterAttack); Fire: +30% damage, -5 Defense;
/// Stone: +50% Defense, -2 Speed. The rune lasts until the next switch.
class LotsRuneCycle : public Effect
{
public:
	void adjustTargetTypes(std::vector<TargetType> & types) const override;
	void adjustAffectedHexes(BattleHexArray & hexes, const Mechanics * m, const Target & spellTarget) const override;
	bool applicable(Problem & problem, const Mechanics * m) const override;
	bool applicable(Problem & problem, const Mechanics * m, const EffectTarget & target) const override;
	void apply(ServerCallback * server, const Mechanics * m, const EffectTarget & target) const override;
	EffectTarget filterTarget(const Mechanics * m, const EffectTarget & target) const override;
	EffectTarget transformTarget(const Mechanics * m, const Target & aimPoint, const Target & spellTarget) const override;

protected:
	void serializeJsonEffect(JsonSerializeFormat & handler) override;
};

}
}

VCMI_LIB_NAMESPACE_END
