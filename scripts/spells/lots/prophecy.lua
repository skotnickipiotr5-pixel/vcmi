--- LotS (Atlantis Oracles): Doom Prophecy - marks the enemy unit with the health it has now (LOTS_PROPHECY_MARK) for
--- the rest of the round; the engine fulfils the prophecy when the unit has lost 20% of it
local Base = require("spells/unitEffect")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

function Script:apply(mechanics, server, target)
	local battle = mechanics:getBattle()
	for _, dest in ipairs(target) do
		local unit = dest.unit
		if unit and unit:isAlive() then
			local old = unit:getBonuses({type = "LOTS_PROPHECY_MARK"})
			if old:size() > 0 then
				server:removeUnitBonuses(battle, unit, old)
			end
			server:addUnitBonus(battle, unit, {
				type       = "LOTS_PROPHECY_MARK",
				val        = unit:getAvailableHealth(),
				duration   = ENUM.BonusDuration.nTurns,
				turns      = 1,
				sourceType = ENUM.BonusSource.other
			}, false)
		end
	end
end

return Script
