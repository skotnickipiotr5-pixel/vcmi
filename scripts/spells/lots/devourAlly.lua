--- LotS: the caster eats an allied unit (no corpse is left) and heals, raising its own fallen, by the eaten health
local Base = require("spells/unitEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

function Script:isValidTarget(mechanics, unit)
	if not unit:isAlive() or unit:isGhost() or unit:isTurret() or unit:hasBonuses({type = "SIEGE_WEAPON"}) then return false end
	local caster = Lots.casterUnit(mechanics)
	return caster ~= nil and unit:unitID() ~= caster:unitID() and unit:getSide() == caster:getSide()
end

function Script:isReceptive(mechanics, unit)
	return true
end

function Script:apply(mechanics, server, target)
	local battle = mechanics:getBattle()
	local caster = Lots.casterUnit(mechanics)
	if not caster or not caster:isAlive() then return end
	for _, dest in ipairs(target) do
		local eaten = dest.unit
		if eaten and eaten:isAlive() and eaten:unitID() ~= caster:unitID() and eaten:getSide() == caster:getSide() then
			local health = eaten:getAvailableHealth()
			server:addUnitBonus(battle, eaten, Lots.marker("LOTS_CORPSE_DESTROYED", 1), true)
			server:removeUnit(battle, eaten)
			server:healUnit(battle, caster, health, ENUM.HealLevel.resurrect, ENUM.HealPower.permanent)
			return
		end
	end
end

return Script
