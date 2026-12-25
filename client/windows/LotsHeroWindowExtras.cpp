/*
 * LotsHeroWindowExtras.cpp, part of VCMI engine (Legacy of the Silence fork)
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "LotsHeroWindowExtras.h"

#include "../CPlayerInterface.h"
#include "../GameInstance.h"
#include "../gui/Shortcut.h"
#include "../widgets/Buttons.h"
#include "../widgets/CComponentHolder.h"
#include "../widgets/Images.h"
#include "../widgets/Slider.h"
#include "../widgets/TextControls.h"

#include "../../lib/CSkillHandler.h"
#include "../../lib/GameLibrary.h"
#include "../../lib/bonuses/Bonus.h"
#include "../../lib/bonuses/BonusList.h"
#include "../../lib/bonuses/BonusSelector.h"
#include "../../lib/callback/CCallback.h"
#include "../../lib/filesystem/Filesystem.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/pathfinder/TurnInfo.h"
#include "../../lib/spells/CSpellHandler.h"
#include "../../lib/texts/CGeneralTextHandler.h"

namespace
{
	const std::array<std::string, 3> poolKeys = {"Warrior", "Mage", "Adventurer"};

	std::string tr(const std::string & key)
	{
		return LIBRARY->generaltexth->translate("vcmi.lotsHeroWindow." + key);
	}

	/// Spells used by the LotS class mod as counters: "...:lotsClassWarrior" etc.
	std::vector<SpellID> poolCounters()
	{
		std::vector<SpellID> result(3, SpellID::NONE);
		for(const auto & spell : LIBRARY->spellh->getObjects())
		{
			if(!spell)
				continue;
			const std::string & key = spell->getJsonKey();
			for(int i = 0; i < 3; ++i)
				if(boost::algorithm::ends_with(key, "lotsClass" + poolKeys[i]))
					result[i] = spell->getId();
		}
		return result;
	}

	std::string signedValue(int v, const std::string & suffix = "")
	{
		return (v > 0 ? "+" : "") + std::to_string(v) + suffix;
	}

	std::string line(const std::string & key, const std::string & value)
	{
		return tr("bonus." + key) + ": " + value + "\n";
	}

	std::shared_ptr<FilledTexturePlayerColored> makeBackground(const Rect & r)
	{
		auto bg = std::make_shared<FilledTexturePlayerColored>(r);
		if(GAME->interface())
			bg->setPlayerColor(GAME->interface()->playerID);
		return bg;
	}
}

bool LotsHeroWindow::isEnabled()
{
	static const ImagePath image = ImagePath::builtin("lotsHeroWindow/background");
	return CResourceHandler::get()->existsResource(image.addPrefix("DATA/"))
		|| CResourceHandler::get()->existsResource(image.addPrefix("SPRITES/"));
}

bool LotsHeroWindow::classSystemPresent()
{
	auto counters = poolCounters();
	return counters[0] != SpellID::NONE;
}

std::vector<int> LotsHeroWindow::classPoints(const CGHeroInstance * hero)
{
	std::vector<int> result;
	for(const auto & spell : poolCounters())
	{
		if(spell == SpellID::NONE)
			return {};
		result.push_back(hero->valOfBonuses(Selector::typeSubtype(BonusType::SPECIFIC_SPELL_POWER, BonusSubtypeID(spell))));
	}
	return result;
}

std::string LotsHeroWindow::classDescription(const CGHeroInstance * hero)
{
	// The class mod marks the current class with LUCK bonuses that have no effect (INDEPENDENT_MIN 99).
	std::string classText;
	std::string pointsText;
	auto bonuses = hero->getBonuses(Selector::type()(BonusType::LUCK));
	for(const auto & b : *bonuses)
	{
		if(b->valType != BonusValueType::INDEPENDENT_MIN || b->val < 99)
			continue;
		std::string text = b->Description(GAME->interface()->cb.get());
		boost::algorithm::trim(text);
		if(text.empty())
			continue;
		if(boost::algorithm::starts_with(b->stacking, "lotsPts_"))
			pointsText += text + "\n";
		else
			classText += text + "\n\n";
	}
	if(classText.empty())
		classText = tr("noClass") + "\n\n";
	return classText + pointsText;
}

LotsBonusTableWindow::LotsBonusTableWindow(const CGHeroInstance * h, bool popup)
	: CWindowObject(BORDERED | (popup ? RCLICK_POPUP : 0))
{
	OBJECT_CONSTRUCTION;
	pos.w = 580;
	pos.h = popup ? 440 : 480;
	background = makeBackground(Rect(0, 0, pos.w, pos.h));
	title = std::make_shared<CLabel>(pos.w / 2, 22, FONT_BIG, ETextAlignment::CENTER, Colors::YELLOW, tr("bonusTable"));

	auto val = [h](BonusType t) { return h->valOfBonuses(t); };
	auto valSub = [h](BonusType t, BonusSubtypeID s) { return h->valOfBonuses(Selector::typeSubtype(t, s)); };

	std::string left;
	left += "{" + tr("bonus.magic") + "}\n";
	left += line("spellPower", std::to_string(h->getPrimSkillLevel(PrimarySkill::SPELL_POWER)));
	left += line("spellDamage", std::to_string(100 + valSub(BonusType::SPELL_DAMAGE, BonusSubtypeID(SpellSchool::ANY))) + "%");
	left += line("spellDuration", signedValue(val(BonusType::SPELL_DURATION)));
	left += line("mana", std::to_string(h->mana) + "/" + std::to_string(h->manaLimit()));
	left += line("manaRegen", std::to_string(h->manaRegain()));
	left += line("magicResistance", std::to_string(val(BonusType::MAGIC_RESISTANCE)) + "%");
	left += "\n{" + tr("bonus.army") + "}\n";
	left += line("damage", signedValue(val(BonusType::GENERAL_DAMAGE_PREMY), "%"));
	left += line("critChance", std::to_string(val(BonusType::DOUBLE_DAMAGE_CHANCE)) + "%");
	left += line("meleeReduction", std::to_string(valSub(BonusType::GENERAL_DAMAGE_REDUCTION, BonusCustomSubtype::damageTypeMelee) + valSub(BonusType::GENERAL_DAMAGE_REDUCTION, BonusCustomSubtype::damageTypeAll)) + "%");
	left += line("rangedReduction", std::to_string(valSub(BonusType::GENERAL_DAMAGE_REDUCTION, BonusCustomSubtype::damageTypeRanged) + valSub(BonusType::GENERAL_DAMAGE_REDUCTION, BonusCustomSubtype::damageTypeAll)) + "%");
	left += line("speed", signedValue(val(BonusType::STACKS_SPEED)));
	left += line("health", signedValue(val(BonusType::STACK_HEALTH)));
	left += line("growth", signedValue(val(BonusType::CREATURE_GROWTH_PERCENT), "%"));

	std::string right;
	right += "{" + tr("bonus.adventure") + "}\n";
	right += line("moveLand", std::to_string(h->movementPointsLimitCached(EPathfindingLayer::LAND, h->getTurnInfo(0).get())));
	right += line("moveSea", std::to_string(h->movementPointsLimitCached(EPathfindingLayer::SAIL, h->getTurnInfo(0).get())));
	right += line("sight", std::to_string(h->getSightRadius()));
	right += line("necromancy", std::to_string(val(BonusType::UNDEAD_RAISE_PERCENTAGE)) + "%");
	right += line("experience", signedValue(val(BonusType::HERO_EXPERIENCE_GAIN_PERCENT), "%"));
	right += line("gold", signedValue(valSub(BonusType::GENERATE_RESOURCE, BonusSubtypeID(GameResID(GameResID::GOLD)))));
	right += line("learnSpell", std::to_string(val(BonusType::LEARN_BATTLE_SPELL_CHANCE)) + "%");

	auto points = LotsHeroWindow::classPoints(h);
	if(!points.empty())
	{
		right += "\n{" + tr("bonus.classes") + "}\n";
		for(int i = 0; i < 3; ++i)
			right += tr("pool." + poolKeys[i]) + ": " + std::to_string(points[i]) + "\n";
	}

	columns.push_back(std::make_shared<CTextBox>(left, Rect(25, 50, 260, pos.h - 100), CSlider::BLUE, FONT_SMALL));
	columns.push_back(std::make_shared<CTextBox>(right, Rect(300, 50, 260, pos.h - 100), CSlider::BLUE, FONT_SMALL));

	if(!popup)
		ok = std::make_shared<CButton>(Point(pos.w / 2 - 32, pos.h - 45), AnimationPath::builtin("IOKAY.DEF"), CButton::tooltip(), [this](){ close(); }, EShortcut::GLOBAL_ACCEPT);

	center();
}

LotsClassTableWindow::LotsClassTableWindow(const CGHeroInstance * h, bool popup)
	: CWindowObject(BORDERED | (popup ? RCLICK_POPUP : 0))
{
	OBJECT_CONSTRUCTION;
	pos.w = 760;
	pos.h = 540;
	background = makeBackground(Rect(0, 0, pos.w, pos.h));
	title = std::make_shared<CLabel>(pos.w / 2, 22, FONT_BIG, ETextAlignment::CENTER, Colors::YELLOW, tr("classTable"));

	auto counters = poolCounters();
	auto points = LotsHeroWindow::classPoints(h);

	// skill -> points per pool at Basic level, grouped by the dominant pool (ties go to Warrior)
	if(counters[0] != SpellID::NONE)
	{
		for(const auto & skill : LIBRARY->skillh->getObjects())
		{
			if(!skill)
				continue;
			std::array<int, 3> p = {0, 0, 0};
			for(const auto & b : skill->at(1).effects)
			{
				if(b->type != BonusType::SPECIFIC_SPELL_POWER)
					continue;
				for(int i = 0; i < 3; ++i)
					if(b->subtype == BonusSubtypeID(counters[i]))
						p[i] += b->val;
			}
			if(p[0] + p[1] + p[2] == 0)
				continue;
			int dominant = 0;
			for(int i = 1; i < 3; ++i)
				if(p[i] > p[dominant])
					dominant = i;
			std::string values = boost::str(boost::format("%s %d  %s %d  %s %d") % tr("short.Warrior") % p[0] % tr("short.Mage") % p[1] % tr("short.Adventurer") % p[2]);
			entries[dominant].push_back({skill->getId(), skill->getNameTranslated(), values, h->getSecSkillLevel(skill->getId()) > 0});
		}
	}

	for(int i = 0; i < 3; ++i)
	{
		std::sort(entries[i].begin(), entries[i].end(), [](const Entry & a, const Entry & b){ return a.name < b.name; });
		std::string header = tr("pool." + poolKeys[i]);
		if(!points.empty())
			header += ": " + std::to_string(points[i]);
		headers.push_back(std::make_shared<CLabel>(20 + 245 * i + 115, 60, FONT_MEDIUM, ETextAlignment::CENTER, Colors::YELLOW, header));

		int count = static_cast<int>(entries[i].size());
		if(count > visibleRows)
		{
			sliders[i] = std::make_shared<CSlider>(Point(20 + 245 * i + 218, 80), visibleRows * 42, [this, i](int to){ showColumn(i, to); }, visibleRows, count, 0, Orientation::VERTICAL, CSlider::BLUE);
			sliders[i]->setScrollBounds(Rect(-218, 0, 236, visibleRows * 42));
		}
		showColumn(i, 0);
	}
	if(counters[0] == SpellID::NONE)
		noData = std::make_shared<CLabel>(pos.w / 2, 240, FONT_SMALL, ETextAlignment::CENTER, Colors::WHITE, tr("noClassMod"));

	footer = std::make_shared<CTextBox>(tr("classTableFooter"), Rect(20, 465, popup ? 720 : 620, 60), 0, FONT_SMALL, ETextAlignment::CENTER);

	if(!popup)
		ok = std::make_shared<CButton>(Point(pos.w - 90, pos.h - 50), AnimationPath::builtin("IOKAY.DEF"), CButton::tooltip(), [this](){ close(); }, EShortcut::GLOBAL_ACCEPT);

	center();
}

void LotsClassTableWindow::showColumn(int column, int firstRow)
{
	OBJECT_CONSTRUCTION;
	rows[column].clear();
	const auto & list = entries[column];
	for(int r = 0; r < visibleRows && firstRow + r < static_cast<int>(list.size()); ++r)
	{
		const Entry & e = list[firstRow + r];
		int x = 20 + 245 * column;
		int y = 80 + 42 * r;
		rows[column].push_back(std::make_shared<CSecSkillPlace>(Point(x, y + 4), CSecSkillPlace::ImageSize::SMALL, e.skill, 1));
		rows[column].push_back(std::make_shared<CLabel>(x + 38, y + 4, FONT_SMALL, ETextAlignment::TOPLEFT, e.known ? Colors::YELLOW : Colors::WHITE, e.name, 175));
		rows[column].push_back(std::make_shared<CLabel>(x + 38, y + 22, FONT_SMALL, ETextAlignment::TOPLEFT, Colors::WHITE, e.points, 175));
	}
	redraw();
}
