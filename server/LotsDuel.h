/*
 * LotsDuel.h, part of VCMI engine (LotS fork)
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../lib/constants/EntityIdentifiers.h"
#include "../lib/json/JsonNode.h"

struct BattleResult;
class CGHeroInstance;

class CGameHandler;

/// LotS fork: duel balance tester. Started by the client option --lots-duel <config.json> on a
/// battle-only map. Plays many battles between single stacks of creatures of equal gold value,
/// both sides led by the battle AI and without heroes, and writes win-rate tables to the logs folder.
class LotsDuel
{
public:
	/// Config path given to the client, empty when the tester is not running
	static std::string configPath();

	LotsDuel(CGameHandler * gh, const std::string & path);

	/// Puts the armies of the next battle into the two heroes. False when every battle was played
	bool prepareNext();
	/// Records a finished battle. True when another battle follows; its armies are set by prepareNext once this one is removed
	bool onBattleResult(const BattleResult & result);

	const CGHeroInstance * attackerArmy() const { return heroes[0]; }
	const CGHeroInstance * defenderArmy() const { return heroes[1]; }
	int maxRounds() const { return roundLimit; }
	/// True until the last battle has a result
	bool running() const { return currentPair < pairs.size(); }

private:
	struct Unit
	{
		CreatureID id;
		int count = 0;
		double value = 0;
	};

	struct Pair
	{
		size_t group = 0;
		size_t a = 0;
		size_t b = 0;
		int wins[2] = {0, 0};
		int draws = 0;
		double survivors[2] = {0, 0};
		int rounds = 0;
	};

	struct Group
	{
		std::string name;
		std::vector<Unit> units;
		std::vector<size_t> pairs;
		bool growthMode = false; ///< armies of one (or more) weeks of growth instead of equal gold value
	};

	CGameHandler * gh;
	const CGHeroInstance * heroes[2] = {nullptr, nullptr};

	std::vector<Group> groups;
	std::vector<Pair> pairs;
	size_t currentPair = 0;
	int currentBattle = 0;
	int battlesPerPair = 10;
	int roundLimit = 100;
	double budget = 20000;
	int weeks = 1;
	bool withCastle = true;
	int totalBattles = 0;
	int playedBattles = 0;
	std::string outputName = "LotS_duels";

	void loadConfig(const JsonNode & config);
	std::vector<CreatureID> selectCreatures(const JsonNode & spec) const;
	Unit makeUnit(const CreatureID & id, const JsonNode & config, bool growthMode) const;
	/// Weekly growth of the creature in its town, with the horde buildings and other buildings that raise it
	int weeklyGrowth(const CreatureID & id) const;
	void setArmy(const CGHeroInstance * hero, const Unit & unit);
	/// Unit of the pair that stands on the attacker side in the current battle
	bool firstOnAttackerSide() const { return currentBattle % 2 == 0; }
	void writeReport() const;
};
