/*
 * LotsDialogActivity.h, part of VCMI engine (Legacy of the Silence fork)
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "Activity.h"
#include "../../lib/networkPacks/PacksForClient.h"

/// LotS: yes/no or selection dialog whose answer is handed to a callback once the dialog is closed
class LotsDialogActivity final : public DialogActivity
{
	BlockingDialog dialog;
	std::function<void(std::optional<int32_t>)> callback;

public:
	LotsDialogActivity(CGameHandler * owner, const BlockingDialog & dialog, std::function<void(std::optional<int32_t>)> callback)
		: DialogActivity(owner, ActivityType::BlockingDialog)
		, dialog(dialog)
		, callback(std::move(callback))
	{
		addPlayer(dialog.player);
	}

	bool acceptsAnswer(int32_t value) const override
	{
		const int32_t maxAnswer = dialog.selection() ? static_cast<int32_t>(dialog.components.size()) : 1;
		return value >= 0 && value <= maxAnswer;
	}

	void onRemoval() override
	{
		if(callback)
			callback(answer ? std::optional<int32_t>(static_cast<int32_t>(*answer)) : std::nullopt);
	}
};
