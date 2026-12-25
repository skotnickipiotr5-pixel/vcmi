--- LotS: the caster gives its whole LOTS_SHIELD to an allied unit (added to the shield the ally has)
local Base = require("spells/unitEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

local function removeShield(server, battle, unit)
	local old = unit:getBonuses({type = "LOTS_SHIELD"}):filter(function(b) return b:getSource() == ENUM.BonusSource.other end)
	if old:size() > 0 then
		server:removeUnitBonuses(battle, unit, old)
	end
end

function Script:apply(mechanics, server, target)
	local battle = mechanics:getBattle()
	local caster = Lots.casterUnit(mechanics)
	if not caster then return end
	local points = caster:getBonusesValue({type = "LOTS_SHIELD"})
	if points <= 0 then return end

	for _, dest in ipairs(target) do
		local receiver = dest.unit
		if receiver and receiver:isAlive() and receiver:unitID() ~= caster:unitID() and receiver:getSide() == caster:getSide() then
			local total = math.min(points + receiver:getBonusesValue({type = "LOTS_SHIELD"}), 1000000000)
			removeShield(server, battle, caster)
			removeShield(server, battle, receiver)
			server:addUnitBonus(battle, receiver, Lots.marker("LOTS_SHIELD", total), true)
			server:appendLog(battle, {
				append         = { "vcmi.lotsBattle.shieldTransfer" },
				replaceStrings = { caster:getCreature():getNameTextID(caster:getCount()), receiver:getCreature():getNameTextID(receiver:getCount()) },
				replaceNumbers = { points, total }
			})
			return
		end
	end
end

return Script
