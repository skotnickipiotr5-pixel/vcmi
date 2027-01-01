/*
 * BattleFlowProcessor.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../../lib/battle/BattleSide.h"
#include "../../lib/battle/BattleUnitTurnReason.h"

class CStack;
class BattleHex;
class BattleHexArray;
class BattleAction;
class CBattleInfoCallback;
struct CObstacleInstance;
namespace battle
{
class Unit;
}

class CGameHandler;
class BattleProcessor;

/// Controls flow of battles - battle startup actions and switching to next stack or next round after actions
class BattleFlowProcessor : boost::noncopyable
{
	BattleProcessor * owner;
	CGameHandler * gameHandler;

	const CStack * getNextStack(const CBattleInfoCallback & battle);

	bool rollGoodMorale(const CBattleInfoCallback & battle, const CStack * stack);
	bool tryMakeAutomaticAction(const CBattleInfoCallback & battle, const CStack * stack);
	bool tryActivateBerserkPenalty(const CBattleInfoCallback & battle, const CStack * stack);

	void lotsArtifactEffects(const CBattleInfoCallback & battle, bool battleStart); // LotS artifacts: spells, summons, shields
	void tryPlaceMoats(const CBattleInfoCallback & battle);
	void castOpeningSpells(const CBattleInfoCallback & battle);
	void activateNextStack(const CBattleInfoCallback & battle);
	void startNextRound(const CBattleInfoCallback & battle, bool isFirstRound);
	bool endBattleIfRoundLimitReached(const CBattleInfoCallback & battle);

	void removeObstacle(const CBattleInfoCallback & battle, const CObstacleInstance & obstacle);
	void stackTurnTrigger(const CBattleInfoCallback & battle, const CStack * stack);
	void lotsHealUnit(const CBattleInfoCallback & battle, const battle::Unit * unit, int64_t amount); // LotS: heal and resurrect
	void lotsSoulHarvest(const CBattleInfoCallback & battle); // LotS: LOTS_SOUL_HARVEST
	void lotsDreadAura(const CBattleInfoCallback & battle); // LotS: LOTS_DREAD_AURA
	void tryUnbindStack(const CBattleInfoCallback & battle, const CStack * stack);
	void removeBrokenBindings(const CBattleInfoCallback & battle);
	void removeGhosts(const CBattleInfoCallback & battle);
	void setActiveStack(const CBattleInfoCallback & battle, const battle::Unit * stack, BattleUnitTurnReason reason);

	void makeStackDoNothing(const CBattleInfoCallback & battle, const CStack * next);
	bool makeAutomaticAction(const CBattleInfoCallback & battle, const CStack * stack, const BattleAction & ba); //used when action is taken by the active stack without volition of player (eg. unguided catapult attack)

public:
	explicit BattleFlowProcessor(BattleProcessor * owner, CGameHandler * newGameHandler);

	void onBattleStarted(const CBattleInfoCallback & battle);
	void onTacticsEnded(const CBattleInfoCallback & battle);
	/// Activates the next unit. Valid is false for an action that the server refused and replaced with a turn skip
	void onActionMade(const CBattleInfoCallback & battle, const BattleAction & ba, bool valid);
};
