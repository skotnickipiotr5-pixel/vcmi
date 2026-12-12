/*
 * LotsScouting.cpp, part of VCMI engine (Legacy of the Silence fork)
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "CGameHandler.h"

#include "../lib/CCreatureHandler.h"
#include "../lib/GameLibrary.h"
#include "../lib/bonuses/Bonus.h"
#include "../lib/callback/GameRandomizer.h"
#include "../lib/entities/artifact/EArtifactClass.h"
#include "../lib/gameState/CGameState.h"
#include "../lib/mapObjects/CGHeroInstance.h"
#include "../lib/mapping/TerrainTile.h"
#include "../lib/networkPacks/PacksForClient.h"
#include "../lib/networkPacks/StackLocation.h"
#include "../lib/spells/CSpellHandler.h"

#include <vstd/RNG.h>

// Scouting as in Legacy of the Silence (Advanced Classes Mod, FU(Improved_Scouting_Bonus)).
// Every step of a hero with Scouting may trigger a random event.
// LotS has 5 skill levels, VCMI 3: Basic = LotS Basic, Advanced = LotS Expert, Expert = LotS Grandmaster.
// Not ported: monster fights (events 11-13) and mithril (event 14); those rolls give nothing.

namespace
{
	enum LotsScoutingEvent
	{
		SPELL_POINTS = 1, GOLD, SMALL_RESOURCES, LARGE_RESOURCES, CREATURES, MORALE, LUCK, EXPERIENCE,
		MOVEMENT, REVEAL, FIGHT_1, FIGHT_2, FIGHT_3, MITHRIL, ARTIFACT, SPELL, CREATURES_2, PRIMARY_SKILL
	};

	constexpr std::array<int, 3> rollSize = {925, 825, 750}; // event happens on a roll of 1..17 (18 with a spyglass)
	constexpr std::array<int, 3> lotsLevel = {1, 3, 5};

	std::string textID(const std::string & name)
	{
		return "vcmi.lotsSkills.scouting." + name;
	}
}

void CGameHandler::lotsScoutingStep(const CGHeroInstance * h)
{
	if(!h)
		return;
	int level = h->getSecSkillLevel(SecondarySkill::SCOUTING);
	if(level <= 0)
		return;
	level = std::min(level, 3);

	// no events while flying or walking on water over water, mountains or other obstacles:
	// a dialog there would stop the hero on a tile it cannot stand on
	const TerrainTile * tile = gameInfo().getTile(h->visitablePos());
	if(!tile || tile->blocked() || (tile->isWater() ? !h->inBoat() : !tile->entrableTerrain(true, false)))
		return;

	auto & rand = getRandomGenerator();
	int maxEvent = 17;
	if(h->hasArt(ArtifactID(52), true) || h->hasArt(ArtifactID(53), true)) // Speculum, Spyglass
		maxEvent = 18;

	int event = rand.nextInt(1, rollSize[level - 1]);
	if(event > maxEvent)
		return;

	// artifact and spell events happen only half of the time, otherwise creatures join
	if((event == ARTIFACT || event == SPELL) && rand.nextInt(0, 1) == 0)
		event = CREATURES;

	const PlayerColor owner = h->getOwner();
	const int heroLevel = static_cast<int>(h->level);
	InfoWindow iw;
	iw.player = owner;
	iw.type = EInfoWindowMode::AUTO;

	switch(event)
	{
		case SPELL_POINTS:
		{
			int mana = rand.nextInt(10, 20);
			setManaPoints(h->id, h->mana + mana);
			iw.text.appendTextID(textID("spellPoints"));
			iw.components.emplace_back(ComponentType::MANA, mana);
			break;
		}
		case GOLD:
		{
			int gold = rand.nextInt(1, std::max(1, heroLevel * 200)) + 500 + rand.nextInt(0, 1000);
			giveResource(owner, GameResID(GameResID::GOLD), gold);
			iw.text.appendTextID(textID("gold"));
			iw.components.emplace_back(ComponentType::RESOURCE, GameResID(GameResID::GOLD), gold);
			break;
		}
		case SMALL_RESOURCES:
		case LARGE_RESOURCES:
		{
			GameResID res(rand.nextInt(GameResID::WOOD, GameResID::GEMS));
			int count = event == SMALL_RESOURCES ? rand.nextInt(1, 3) : rand.nextInt(3, 5);
			if(res == GameResID::WOOD || res == GameResID::ORE)
				count = count * 3 / 2;
			giveResource(owner, res, count);
			iw.text.appendTextID(textID("resources"));
			iw.components.emplace_back(ComponentType::RESOURCE, res, count);
			break;
		}
		case CREATURES:
		case CREATURES_2:
		{
			const int day = gameInfo().getDate(Date::DAY);
			const CCreature * creature = nullptr;
			// one third: more creatures of a stack the hero already has
			if(rand.nextInt(0, 2) == 0 && h->stacksCount() > 0)
			{
				std::vector<const CCreature *> own;
				for(const auto & stack : h->Slots())
					if(stack.second->getCreature() && !stack.second->getCreature()->special)
						own.push_back(stack.second->getCreature());
				if(!own.empty())
					creature = *RandomGeneratorUtil::nextItem(own, rand);
			}
			if(!creature)
			{
				std::vector<const CCreature *> pool;
				for(const auto & c : LIBRARY->creh->objects)
				{
					if(!c || c->special || c->getLevel() < 1 || c->getLevel() > 7 || c->getGrowth() <= 0)
						continue;
					pool.push_back(c.get());
				}
				if(pool.empty())
					return;
				creature = *RandomGeneratorUtil::nextItem(pool, rand);
			}
			// strong creatures do not join early
			if((creature->getLevel() >= 7 && day < 15) || (creature->getLevel() >= 6 && day < 8))
				return;
			int count = std::max(1, creature->getGrowth() + rand.nextInt(0, 2));
			SlotID slot = h->getSlotFor(creature);
			if(!slot.validSlot())
				return; // no room in the army: the creatures leave
			addToSlot(StackLocation(h->id, slot), creature, count);
			iw.text.appendTextID(textID("creatures"));
			iw.components.emplace_back(ComponentType::CREATURE, creature->getId(), count);
			break;
		}
		case MORALE:
		case LUCK:
		{
			BonusType type = event == MORALE ? BonusType::MORALE : BonusType::LUCK;
			Bonus bonus(BonusDuration::ONE_BATTLE, type, BonusSource::SECONDARY_SKILL, 1, BonusSourceID(SecondarySkill(SecondarySkill::SCOUTING)));
			bonus.description.appendTextID(textID(event == MORALE ? "morale" : "luck"));
			GiveBonus gb(GiveBonus::ETarget::OBJECT, h->id, bonus);
			giveHeroBonus(&gb);
			iw.text.appendTextID(textID(event == MORALE ? "morale" : "luck"));
			iw.components.emplace_back(event == MORALE ? ComponentType::MORALE : ComponentType::LUCK, 1);
			break;
		}
		case EXPERIENCE:
		{
			int exp = heroLevel * 150 + rand.nextInt(0, 500);
			for(int threshold : {15, 22, 42, 50})
				if(heroLevel > threshold)
					exp *= 2;
			giveExperience(h, exp);
			iw.text.appendTextID(textID("experience"));
			iw.components.emplace_back(ComponentType::EXPERIENCE, exp);
			break;
		}
		case MOVEMENT:
		{
			setMovePoints(h->id, h->movementPointsRemaining() + 400);
			iw.text.appendTextID(textID("movement"));
			break;
		}
		case REVEAL:
		{
			int radius = 3 * lotsLevel[level - 1] + 10;
			changeFogOfWar(h->visitablePos(), radius, owner, ETileVisibility::REVEALED);
			iw.text.appendTextID(textID("reveal"));
			break;
		}
		case ARTIFACT:
		{
			auto artClass = rand.nextInt(0, 2) < 2 ? EArtifactClass::ART_TREASURE : EArtifactClass::ART_MINOR;
			ArtifactID art = randomizer->rollArtifact(artClass);
			if(art == ArtifactID::NONE)
				return;
			if(!giveHeroNewArtifact(h, art, ArtifactPosition::FIRST_AVAILABLE))
				return;
			iw.text.appendTextID(textID("artifact"));
			iw.components.emplace_back(ComponentType::ARTIFACT, art);
			break;
		}
		case SPELL:
		{
			if(!h->hasSpellbook())
				return;
			std::vector<SpellID> pool;
			for(const auto & spell : LIBRARY->spellh->objects)
			{
				if(!spell || spell->isSpecial() || spell->isCreatureAbility() || spell->getLevel() < 1 || spell->getLevel() > 4)
					continue;
				if(!gameInfo().isAllowed(spell->getId()) || h->spellbookContainsSpell(spell->getId()))
					continue;
				pool.push_back(spell->getId());
			}
			if(pool.empty())
				return;
			SpellID spell = *RandomGeneratorUtil::nextItem(pool, rand);
			changeSpells(h, true, {spell});
			iw.text.appendTextID(textID("spell"));
			iw.components.emplace_back(ComponentType::SPELL, spell);
			break;
		}
		case PRIMARY_SKILL:
		{
			PrimarySkill skill(rand.nextInt(0, GameConstants::PRIMARY_SKILLS - 1));
			changePrimSkill(h, skill, 1, ChangeValueMode::RELATIVE);
			iw.text.appendTextID(textID("primarySkill"));
			iw.components.emplace_back(ComponentType::PRIM_SKILL, skill, 1);
			break;
		}
		default:
			return; // fights and mithril are not ported
	}

	sendAndApply(iw);
}
