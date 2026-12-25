--- LotS (Olgoi-Khorkhoi): the caster burrows to a corpse in its movement range, eats it (the corpse is gone and
--- cannot be raised) and gets `strikes` extra strikes for its next attack
local Base = require("spells/unitEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

function Script:isValidTarget(mechanics, unit)
	if not unit:isDead() or unit:isGhost() or unit:hasBonuses({type = "LOTS_CORPSE_DESTROYED"}) then return false end
	local caster = Lots.casterUnit(mechanics)
	if not caster then return false end
	if Lots.distance(caster:getPosition(), unit:getPosition()) > caster:getMovementRange() then return false end
	local occupant = mechanics:getBattle():getUnitByPos(unit:getPosition(), true)
	return occupant == nil or occupant:unitID() == caster:unitID()
end

function Script:isReceptive(mechanics, unit)
	return true
end

function Script:apply(mechanics, server, target)
	local battle = mechanics:getBattle()
	local caster = Lots.casterUnit(mechanics)
	if not caster or not caster:isAlive() then return end
	for _, dest in ipairs(target) do
		local corpse = dest.unit
		if corpse and corpse:isDead() and not corpse:isGhost() then
			local destination = corpse:getPosition()
			if destination ~= caster:getPosition() and battle:isAccessibleForUnit(caster, destination) then
				server:moveUnit(battle, caster, destination, true)
			end
			server:addUnitBonus(battle, corpse, Lots.marker("LOTS_CORPSE_DESTROYED", 1), true)
			server:removeUnit(battle, corpse)
			server:lotsDevourAnimation(battle, caster)
			server:addUnitBonus(battle, caster, {
				duration   = ENUM.BonusDuration.untilOwnAttack,
				type       = "LOTS_DEVOUR_STRIKES",
				sourceType = ENUM.BonusSource.other,
				val        = self.strikes or 2
			}, true)
			return
		end
	end
end

return Script
