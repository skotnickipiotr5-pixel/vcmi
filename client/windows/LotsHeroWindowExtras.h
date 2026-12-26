/*
 * LotsHeroWindowExtras.h, part of VCMI engine (Legacy of the Silence fork)
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "CWindowObject.h"

#include "../../lib/constants/EntityIdentifiers.h"

class CGHeroInstance;

class CLabel;
class CTextBox;
class CButton;
class FilledTexturePlayerColored;
class CSlider;
class CAnimImage;
class CGarrisonInt;
class CPicture;
class LRClickableAreaWText;
class LRClickableArea;

/// Helpers for the Legacy of the Silence hero screen.
/// The LotS layout is used only when a mod supplies the image "lotsHeroWindow/background".
namespace LotsHeroWindow
{
	bool isEnabled();

	/// Class points of the hero in the three pools (Warrior, Mage, Adventurer).
	/// Read from the hidden counters of the LotS "advanced classes" mod; empty if that mod is not active.
	std::vector<int> classPoints(const CGHeroInstance * hero);
	bool classSystemPresent();

	/// Text of the hero's current class (class name, abilities, thresholds) from the LotS class markers.
	std::string classDescription(const CGHeroInstance * hero);
}

/// Window with a summary of the hero's bonuses (second icon of the LotS hero screen)
class LotsBonusTableWindow : public CWindowObject
{
	std::shared_ptr<FilledTexturePlayerColored> background;
	std::shared_ptr<CLabel> title;
	std::vector<std::shared_ptr<CTextBox>> columns;
	std::shared_ptr<CButton> ok;
public:
	LotsBonusTableWindow(const CGHeroInstance * hero, bool popup);
};

/// Window with class points of the hero and of every secondary skill (third icon, right click)
class LotsClassTableWindow : public CWindowObject
{
	struct Entry
	{
		SecondarySkill skill;
		std::string name;
		std::string points;
		bool known;
	};
	static constexpr int visibleRows = 9;

	std::shared_ptr<FilledTexturePlayerColored> background;
	std::shared_ptr<CLabel> title;
	std::vector<std::shared_ptr<CLabel>> headers;
	std::array<std::vector<Entry>, 3> entries;
	std::array<std::vector<std::shared_ptr<CIntObject>>, 3> rows;
	std::array<std::shared_ptr<CSlider>, 3> sliders;
	std::shared_ptr<CLabel> noData;
	std::shared_ptr<CTextBox> footer;
	std::shared_ptr<CButton> ok;

	void showColumn(int column, int firstRow);
public:
	LotsClassTableWindow(const CGHeroInstance * hero, bool popup);
};

/// LotS class screen (Legacy "Advanced Skills"): class picture, class abilities with descriptions, pool levels.
/// Data: config/lots/classWindow.json (advanced-classes mod) and config/lots/classThresholds.json (slots sub-mod).
class LotsClassWindow : public CWindowObject
{
	std::shared_ptr<FilledTexturePlayerColored> background;
	std::vector<std::shared_ptr<CIntObject>> widgets;
	std::shared_ptr<CButton> ok;
public:
	LotsClassWindow(const CGHeroInstance * hero);
	/// Translated name of the hero's current class, empty when the hero has none (or the data is missing)
	static std::string currentClassName(const CGHeroInstance * hero);
};

/// LotS: the hero's troop reserve (units that travel with the hero but do not fight)
class LotsReserveWindow : public CWindowObject, public IGarrisonHolder
{
	const CGHeroInstance * hero;
	std::shared_ptr<FilledTexturePlayerColored> background;
	std::vector<std::shared_ptr<CIntObject>> widgets;
	std::shared_ptr<CGarrisonInt> garrison;
	std::shared_ptr<CButton> split;
	std::shared_ptr<CButton> ok;
public:
	LotsReserveWindow(const CGHeroInstance * hero);
	void updateGarrisons() override;
	bool holdsGarrison(const CArmedInstance * army) override;
};
