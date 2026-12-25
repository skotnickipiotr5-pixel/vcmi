/*
 * LotsSkillRules.cpp, part of VCMI engine (Legacy of the Silence fork)
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "LotsSkillRules.h"

#include "../mapObjects/CGHeroInstance.h"

#include <vstd/RNG.h>

VCMI_LIB_NAMESPACE_BEGIN

namespace
{
	int estatesLevel(const CGHeroInstance * hero)
	{
		return hero ? hero->getSecSkillLevel(SecondarySkill::ESTATES) : 0;
	}

	struct Range
	{
		int min;
		int max;
	};

	// index = VCMI skill level 1..3 (LotS Basic, Expert, Grandmaster)
	const std::array<Range, 3> lootResourceCount = {{ {1, 1}, {1, 3}, {3, 5} }};
	const std::array<Range, 3> lootGold = {{ {0, 300}, {250, 500}, {750, 1000} }};
	constexpr int lootResourceChance = 11;
	constexpr int lootGoldChance = 22;
}

TResources LotsSkillRules::estatesBattleLoot(const CGHeroInstance * hero, vstd::RNG & rand)
{
	TResources loot;
	int level = estatesLevel(hero);
	if(level <= 0)
		return loot;
	level = std::min(level, 3);
	int heroTens = hero->level / 10;

	if(rand.nextInt(1, 100) <= lootResourceChance)
	{
		const auto & r = lootResourceCount[level - 1];
		int count = rand.nextInt(r.min, r.max) + heroTens;
		GameResID res(rand.nextInt(GameResID::WOOD, GameResID::GEMS));
		loot[res] += count;
	}
	if(rand.nextInt(1, 100) <= lootGoldChance)
	{
		const auto & r = lootGold[level - 1];
		int gold = rand.nextInt(r.min, r.max) + 250 * heroTens;
		loot[GameResID(GameResID::GOLD)] += gold;
	}
	return loot;
}

int LotsSkillRules::estatesPileBonus(const CGHeroInstance * hero, GameResID resource)
{
	int level = estatesLevel(hero);
	if(level < 2)
		return 0;
	int heroLevel = hero->level;
	int bonus = 0;
	if(resource == GameResID::GOLD)
		bonus = std::max(100, 100 * (heroLevel / 6)) + (level >= 3 ? 100 : 0);
	else if(resource == GameResID::WOOD || resource == GameResID::ORE)
		bonus = std::max(1, heroLevel / 7) + (level >= 3 ? 1 : 0);
	else
		bonus = std::max(1, heroLevel / 10) + (level >= 3 ? 1 : 0);
	return bonus;
}

VCMI_LIB_NAMESPACE_END
