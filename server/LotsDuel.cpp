/*
 * LotsDuel.cpp, part of VCMI engine (LotS fork)
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "LotsDuel.h"

#include "CGameHandler.h"

#include "../lib/CConfigHandler.h"
#include "../lib/CCreatureHandler.h"
#include "../lib/GameLibrary.h"
#include "../lib/VCMIDirs.h"
#include "../lib/entities/faction/CFaction.h"
#include "../lib/entities/faction/CTown.h"
#include "../lib/entities/faction/CTownHandler.h"
#include "../lib/entities/building/CBuilding.h"
#include "../lib/bonuses/Bonus.h"
#include "../lib/bonuses/BonusParameters.h"
#include "../lib/gameState/CGameState.h"
#include "../lib/mapObjects/CGHeroInstance.h"
#include "../lib/mapping/CMap.h"
#include "../lib/modding/IdentifierStorage.h"
#include "../lib/modding/ModScope.h"
#include "../lib/networkPacks/PacksForClientBattle.h"
#include "../lib/networkPacks/StackLocation.h"
#include "../lib/texts/TextOperations.h"

#include <fstream>
#include <iomanip>

std::string LotsDuel::configPath()
{
	return settings["session"]["lotsDuel"].String();
}

LotsDuel::LotsDuel(CGameHandler * gh, const std::string & path)
	: gh(gh)
{
	std::ifstream file(boost::filesystem::path(path).string(), std::ios::binary);
	if(!file)
		throw std::runtime_error("LotS duel: cannot open config file " + path);
	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	loadConfig(JsonNode(text.data(), text.size(), path));

	for(const auto * hero : gh->gameState().getMap().getObjects<CGHeroInstance>())
	{
		const int index = hero->getOwner().getNum();
		if(index == 0 || index == 1)
			heroes[index] = hero;
	}
	if(!heroes[0] || !heroes[1])
		throw std::runtime_error("LotS duel: the battle map needs one hero of each of the first two players");

	// the heroes only hold the armies - their skills would otherwise reach the stacks through the bonus system
	for(const auto * hero : heroes)
		for(auto skill : {PrimarySkill::ATTACK, PrimarySkill::DEFENSE, PrimarySkill::SPELL_POWER, PrimarySkill::KNOWLEDGE})
			gh->changePrimSkill(hero, skill, 0, ChangeValueMode::ABSOLUTE);

	logGlobal->info("LotS duel: %d battles in %d pairs", totalBattles, static_cast<int>(pairs.size()));
}

void LotsDuel::loadConfig(const JsonNode & config)
{
	if(!config["battlesPerPair"].isNull())
		battlesPerPair = std::max<int>(1, config["battlesPerPair"].Integer());
	if(!config["maxRounds"].isNull())
		roundLimit = std::max<int>(1, config["maxRounds"].Integer());
	if(!config["budget"].isNull())
		budget = std::max(1.0, config["budget"].Float());
	if(!config["output"].isNull())
		outputName = config["output"].String();
	if(!config["weeks"].isNull())
		weeks = std::max<int>(1, config["weeks"].Integer());
	if(!config["castle"].isNull())
		withCastle = config["castle"].Bool();
	const std::string defaultMode = config["mode"].isNull() ? "budget" : config["mode"].String();

	// a group in mode "both" is played twice: once with equal gold, once growth against growth
	std::vector<std::pair<const JsonNode *, bool>> groupConfigs;
	for(const auto & groupConfig : config["groups"].Vector())
	{
		const std::string mode = groupConfig["mode"].isNull() ? defaultMode : groupConfig["mode"].String();
		if(mode != "growth")
			groupConfigs.emplace_back(&groupConfig, false);
		if(mode == "growth" || mode == "both")
			groupConfigs.emplace_back(&groupConfig, true);
	}

	for(const auto & [groupConfigPtr, growthMode] : groupConfigs)
	{
		const JsonNode & groupConfig = *groupConfigPtr;
		Group group;
		group.growthMode = growthMode;
		group.name = groupConfig["name"].String() + (growthMode ? " [przyrost na przyrost]" : " [rowny budzet]");

		std::vector<CreatureID> first = selectCreatures(groupConfig["units"]);
		std::vector<CreatureID> second;
		if(!groupConfig["opponents"].isNull())
			second = selectCreatures(groupConfig["opponents"]);

		auto indexOf = [&group, &config, growthMode, this](const CreatureID & id)
		{
			for(size_t i = 0; i < group.units.size(); ++i)
				if(group.units[i].id == id)
					return i;
			group.units.push_back(makeUnit(id, config, growthMode));
			return group.units.size() - 1;
		};

		std::vector<size_t> a;
		std::vector<size_t> b;
		for(const auto & id : first)
			a.push_back(indexOf(id));
		for(const auto & id : second)
			b.push_back(indexOf(id));

		const size_t groupIndex = groups.size();
		auto addPair = [&](size_t x, size_t y)
		{
			if(x == y)
				return;
			for(size_t existing : group.pairs)
				if((pairs[existing].a == x && pairs[existing].b == y) || (pairs[existing].a == y && pairs[existing].b == x))
					return;
			Pair pair;
			pair.group = groupIndex;
			pair.a = x;
			pair.b = y;
			group.pairs.push_back(pairs.size());
			pairs.push_back(pair);
		};

		if(b.empty())
		{
			for(size_t i = 0; i < a.size(); ++i)
				for(size_t j = i + 1; j < a.size(); ++j)
					addPair(a[i], a[j]);
		}
		else
		{
			for(size_t x : a)
				for(size_t y : b)
					addPair(x, y);
		}

		if(group.pairs.empty())
			logGlobal->warn("LotS duel: group '%s' has no pairs to play", group.name);
		groups.push_back(std::move(group));
	}

	totalBattles = static_cast<int>(pairs.size()) * battlesPerPair;
	if(pairs.empty())
		throw std::runtime_error("LotS duel: the config selects no pairs of creatures");
}

std::vector<CreatureID> LotsDuel::selectCreatures(const JsonNode & spec) const
{
	std::vector<CreatureID> result;
	auto add = [&result](const CreatureID & id)
	{
		if(!vstd::contains(result, id))
			result.push_back(id);
	};

	for(const auto & entry : spec["creatures"].Vector())
	{
		auto id = LIBRARY->identifiers()->getIdentifier(ModScope::scopeGame(), "creature", entry.String(), true);
		if(id)
			add(CreatureID(*id));
		else
			logGlobal->error("LotS duel: unknown creature '%s'", entry.String());
	}

	if(!spec["level"].isNull())
	{
		const int level = spec["level"].Integer();
		const std::string tier = spec["tier"].isNull() ? "upgraded" : spec["tier"].String();
		std::set<FactionID> factions;
		for(const auto & entry : spec["factions"].Vector())
		{
			auto id = LIBRARY->identifiers()->getIdentifier(ModScope::scopeGame(), "faction", entry.String(), true);
			if(id)
				factions.insert(FactionID(*id));
			else
				logGlobal->error("LotS duel: unknown faction '%s'", entry.String());
		}

		for(const auto & faction : LIBRARY->townh->getObjects())
		{
			if(!faction || !faction->getTown() || faction->special)
				continue;
			if(!factions.empty() && !factions.count(faction->getId()))
				continue;
			const auto & lines = faction->getTown()->creatures;
			if(level < 1 || level > static_cast<int>(lines.size()))
				continue;
			const auto & line = lines[level - 1];
			for(size_t i = 0; i < line.size(); ++i)
			{
				const bool upgraded = i > 0;
				if((tier == "base" && upgraded) || (tier == "upgraded" && !upgraded))
					continue;
				add(line[i]);
			}
		}
	}

	std::vector<CreatureID> excluded;
	for(const auto & entry : spec["exclude"].Vector())
		if(auto id = LIBRARY->identifiers()->getIdentifier(ModScope::scopeGame(), "creature", entry.String(), true))
			excluded.emplace_back(*id);
	vstd::erase_if(result, [&excluded](const CreatureID & id)
	{
		return vstd::contains(excluded, id) || id.toCreature()->special;
	});

	return result;
}

int LotsDuel::weeklyGrowth(const CreatureID & id) const
{
	const CCreature * creature = id.toCreature();
	const int base = creature->getGrowth();

	const CTown * town = nullptr;
	int level = -1;
	if(const auto * faction = creature->getFactionID().toFaction(); faction && faction->getTown())
	{
		const auto & lines = faction->getTown()->creatures;
		for(size_t l = 0; l < lines.size() && level < 0; ++l)
			if(vstd::contains(lines[l], id))
			{
				town = faction->getTown();
				level = static_cast<int>(l);
			}
	}
	if(!town) // neutral creature: its basic growth only
		return std::max(1, base);

	const int castleBonus = withCastle ? base : 0;
	int total = base + castleBonus;

	for(int horde = 0; horde < 2; ++horde)
		if(town->hordeLvl.count(horde) && town->hordeLvl.at(horde) == level)
			total += creature->getHorde();

	// growth bonuses of the town's buildings for this line; of a building and its upgrades only the best counts
	std::map<BuildingID, int> perChain;
	for(const auto & [bid, building] : town->buildings)
	{
		if(bid == BuildingID::GRAIL || building->mode == CBuilding::BUILD_GRAIL)
			continue;
		int gain = 0;
		for(const auto & bonus : building->buildingBonuses)
		{
			if(bonus->type == BonusType::CREATURE_GROWTH && bonus->subtype == BonusCustomSubtype::creatureLevel(level + 1))
				gain += bonus->val;
			if(bonus->type == BonusType::CREATURE_GROWTH_PERCENT && bonus->subtype.hasValue()
				&& vstd::contains(town->creatures[level], bonus->subtype.as<CreatureID>()))
			{
				int growth = bonus->val * (base + castleBonus) / 100;
				if(bonus->parameters && bonus->val > 0 && !bonus->parameters->isVector())
				{
					try
					{
						growth = std::max<int>(growth, bonus->parameters->toNumber());
					}
					catch(const std::runtime_error &)
					{
					}
				}
				gain += growth;
			}
		}
		if(!gain)
			continue;
		BuildingID root = bid;
		for(int guard = 0; guard < 16; ++guard)
		{
			auto it = town->buildings.find(root);
			if(it == town->buildings.end() || it->second->upgrade == BuildingID::NONE)
				break;
			root = it->second->upgrade;
		}
		perChain[root] = std::max(perChain[root], gain);
	}
	for(const auto & entry : perChain)
		total += entry.second;

	// LotS: the 8th level grows by one a week at most
	if(creature->getLevel() >= 8)
		total = std::min(total, 1);
	return std::max(1, total);
}

LotsDuel::Unit LotsDuel::makeUnit(const CreatureID & id, const JsonNode & config, bool growthMode) const
{
	static const std::map<std::string, GameResID> resources = {
		{"wood", GameResID::WOOD}, {"mercury", GameResID::MERCURY}, {"ore", GameResID::ORE}, {"sulfur", GameResID::SULFUR},
		{"crystal", GameResID::CRYSTAL}, {"gems", GameResID::GEMS}, {"gold", GameResID::GOLD}};

	Unit unit;
	unit.id = id;
	const auto & cost = id.toCreature()->getFullRecruitCost();
	for(const auto & [name, res] : resources)
	{
		double weight = res == GameResID::GOLD ? 1 : (res == GameResID::WOOD || res == GameResID::ORE ? 250 : 500);
		if(!config["resourceValue"][name].isNull())
			weight = config["resourceValue"][name].Float();
		unit.value += cost[res] * weight;
	}
	unit.value = std::max(1.0, unit.value);
	if(growthMode)
		unit.count = weeklyGrowth(id) * weeks;
	else
		unit.count = std::max(1, static_cast<int>(std::lround(budget / unit.value)));
	return unit;
}

void LotsDuel::setArmy(const CGHeroInstance * hero, const Unit & unit)
{
	std::vector<SlotID> slots;
	for(const auto & slot : hero->Slots())
		slots.push_back(slot.first);
	for(const auto & slot : slots)
		gh->eraseStack(StackLocation(hero->id, slot), true);
	gh->insertNewStack(StackLocation(hero->id, SlotID(0)), unit.id.toCreature(), unit.count);
}

bool LotsDuel::prepareNext()
{
	if(currentPair >= pairs.size())
		return false;

	const Pair & pair = pairs[currentPair];
	const Group & group = groups[pair.group];
	const Unit & first = group.units[pair.a];
	const Unit & second = group.units[pair.b];

	setArmy(heroes[0], firstOnAttackerSide() ? first : second);
	setArmy(heroes[1], firstOnAttackerSide() ? second : first);

	logGlobal->info("LotS duel %d/%d: %d x %s vs %d x %s", playedBattles + 1, totalBattles,
		first.count, first.id.toCreature()->getJsonKey(), second.count, second.id.toCreature()->getJsonKey());
	return true;
}

bool LotsDuel::onBattleResult(const BattleResult & result)
{
	Pair & pair = pairs.at(currentPair);
	const Group & group = groups[pair.group];

	// index 0 is the first unit of the pair
	const BattleSide sideOf[2] = {
		firstOnAttackerSide() ? BattleSide::ATTACKER : BattleSide::DEFENDER,
		firstOnAttackerSide() ? BattleSide::DEFENDER : BattleSide::ATTACKER};
	const Unit * units[2] = {&group.units[pair.a], &group.units[pair.b]};

	if(result.winner == BattleSide::NONE)
		pair.draws++;
	else
	{
		const int winner = result.winner == sideOf[0] ? 0 : 1;
		pair.wins[winner]++;
		const auto & lost = result.casualties[result.winner];
		const int killed = lost.count(units[winner]->id) ? lost.at(units[winner]->id) : 0;
		pair.survivors[winner] += std::max(0.0, 1.0 - static_cast<double>(killed) / units[winner]->count);
	}

	if(const auto * battle = gh->gameState().getBattle(result.battleID))
		pair.rounds += battle->getRound();

	playedBattles++;
	currentBattle++;
	if(currentBattle >= battlesPerPair)
	{
		currentBattle = 0;
		currentPair++;
		writeReport();
	}

	return currentPair < pairs.size();
}

void LotsDuel::writeReport() const
{
	const auto dir = VCMIDirs::get().userLogsPath();
	std::ofstream text((dir / (outputName + ".txt")).string());
	std::ofstream csv((dir / (outputName + ".csv")).string());

	auto name = [](const Unit & unit)
	{
		return unit.id.toCreature()->getNamePluralTranslated();
	};
	auto percent = [](double part, double whole)
	{
		std::ostringstream s;
		s << std::fixed << std::setprecision(0) << (whole > 0 ? 100.0 * part / whole : 0.0) << "%";
		return s.str();
	};

	text << "Symulator pojedynkow LotS - rozegrano " << playedBattles << " z " << totalBattles << " bitew\n";
	text << "Budzet armii: " << budget << " zlota (surowce przeliczone na zloto); przyrost: " << weeks << " tydz., "
		 << (withCastle ? "z zamkiem" : "bez zamku") << ", z budynkami zwiekszajacymi przyrost; " << battlesPerPair
		 << " bitew na pare (polowa jako atakujacy), limit " << roundLimit << " rund = remis\n\n";
	csv << "group;unitA;idA;countA;unitB;idB;countB;battles;winsA;winsB;draws;survivorsA;survivorsB;avgRounds\n";

	for(const auto & group : groups)
	{
		text << "=== " << group.name << " ===\n\n";

		std::vector<double> points(group.units.size(), 0);
		std::vector<int> played(group.units.size(), 0);

		for(size_t index : group.pairs)
		{
			const Pair & pair = pairs[index];
			const int battles = pair.wins[0] + pair.wins[1] + pair.draws;
			if(battles == 0)
				continue;
			const Unit & a = group.units[pair.a];
			const Unit & b = group.units[pair.b];

			points[pair.a] += pair.wins[0] + 0.5 * pair.draws;
			points[pair.b] += pair.wins[1] + 0.5 * pair.draws;
			played[pair.a] += battles;
			played[pair.b] += battles;

			text << a.count << " x " << name(a) << "  vs  " << b.count << " x " << name(b) << ":  "
				 << pair.wins[0] << " : " << pair.wins[1];
			if(pair.draws)
				text << "  (remisy " << pair.draws << ")";
			text << "   zostaje u zwyciezcy: " << percent(pair.survivors[0], std::max(1, pair.wins[0]))
				 << " / " << percent(pair.survivors[1], std::max(1, pair.wins[1]))
				 << "   srednio rund: " << std::fixed << std::setprecision(1) << static_cast<double>(pair.rounds) / battles << "\n";

			csv << group.name << ";" << name(a) << ";" << a.id.toCreature()->getJsonKey() << ";" << a.count << ";"
				<< name(b) << ";" << b.id.toCreature()->getJsonKey() << ";" << b.count << ";" << battles << ";"
				<< pair.wins[0] << ";" << pair.wins[1] << ";" << pair.draws << ";"
				<< std::setprecision(2) << (pair.wins[0] ? pair.survivors[0] / pair.wins[0] : 0) << ";"
				<< (pair.wins[1] ? pair.survivors[1] / pair.wins[1] : 0) << ";"
				<< std::setprecision(1) << static_cast<double>(pair.rounds) / battles << "\n";
		}

		std::vector<size_t> order(group.units.size());
		std::iota(order.begin(), order.end(), 0);
		std::sort(order.begin(), order.end(), [&](size_t x, size_t y)
		{
			const double rx = played[x] ? points[x] / played[x] : -1;
			const double ry = played[y] ? points[y] / played[y] : -1;
			return rx > ry;
		});

		text << "\nRanking (wygrane + pol remisow):\n";
		int place = 1;
		for(size_t index : order)
		{
			if(!played[index])
				continue;
			const Unit & unit = group.units[index];
			text << std::setw(3) << place++ << ". " << name(unit) << " (" << unit.id.toCreature()->getJsonKey() << ", "
				 << unit.count << " szt., " << std::setprecision(0) << unit.value << " zl/szt.): "
				 << percent(points[index], played[index]) << " z " << played[index] << " bitew\n";
		}
		text << "\n";
	}
}
