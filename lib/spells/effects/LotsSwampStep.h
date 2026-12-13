/*
 * LotsSwampStep.h, part of VCMI engine (LotS fork)
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include "Effect.h"
#include "../../constants/EntityIdentifiers.h"

VCMI_LIB_NAMESPACE_BEGIN

namespace spells
{
namespace effects
{

/// LotS (Wendigo): the casting unit moves to the chosen hex, which must hold a sand swamp (an obstacle of one of the
/// listed spells) and be free.
class LotsSwampStep : public Effect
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

private:
	std::vector<SpellID> swamps;
	bool hasSwamp(const Mechanics * m, const BattleHex & hex) const;
};

}
}

VCMI_LIB_NAMESPACE_END
