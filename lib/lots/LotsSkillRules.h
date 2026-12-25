/*
 * LotsSkillRules.h, part of VCMI engine (Legacy of the Silence fork)
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../ResourceSet.h"

namespace vstd
{
class RNG;
}

VCMI_LIB_NAMESPACE_BEGIN

class CGHeroInstance;

/// Secondary skill rules taken from Legacy of the Silence (Advanced Classes Mod).
/// LotS has 5 skill levels, VCMI 3: VCMI Basic = LotS Basic, Advanced = LotS Expert, Expert = LotS Grandmaster.
namespace LotsSkillRules
{
	/// Estates: extra loot after every won battle (11% resources, 22% gold).
	DLL_LINKAGE TResources estatesBattleLoot(const CGHeroInstance * hero, vstd::RNG & rand);

	/// Estates (Advanced and Expert): extra amount when the hero picks up a resource pile.
	DLL_LINKAGE int estatesPileBonus(const CGHeroInstance * hero, GameResID resource);
}

VCMI_LIB_NAMESPACE_END
