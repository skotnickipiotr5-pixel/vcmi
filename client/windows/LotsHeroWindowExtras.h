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

VCMI_LIB_NAMESPACE_BEGIN
class CGHeroInstance;
VCMI_LIB_NAMESPACE_END

class CLabel;
class CTextBox;
class CButton;
class FilledTexturePlayerColored;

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
	std::shared_ptr<FilledTexturePlayerColored> background;
	std::shared_ptr<CLabel> title;
	std::vector<std::shared_ptr<CLabel>> headers;
	std::vector<std::shared_ptr<CTextBox>> columns;
	std::shared_ptr<CTextBox> footer;
	std::shared_ptr<CButton> ok;
public:
	LotsClassTableWindow(const CGHeroInstance * hero, bool popup);
};
