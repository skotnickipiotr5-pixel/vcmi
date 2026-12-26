--- LotS: a volley - `shots` shots at random enemies, or (`area`) one shot at every unit of the area, each dealing
--- `damagePercent`% of the caster's own shot. `cross` makes the area an X through the aimed hex.
local Base = require("spells/unitEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

local function enemiesOf(battle, shooter)
	return battle:getUnitsIf(function(unit)
		return unit:isAlive() and not unit:isGhost() and not unit:isTurret() and unit:getSide() ~= shooter:getSide()
	end)
end

function Script:applicableGeneral(mechanics, problem)
	local shooter = Lots.casterUnit(mechanics)
	if not shooter or #enemiesOf(mechanics:getBattle(), shooter) == 0 then
		problem:addStandard(mechanics, ENUM.SpellCastProblem.noAppropriateTarget)
		return false
	end
	return true
end

function Script:applicableTarget(mechanics, problem, target)
	return Lots.casterUnit(mechanics) ~= nil
end

function Script:filterTarget(mechanics, target)
	return target
end

function Script:transformTarget(mechanics, aimPoint, spellTarget)
	if not self.cross or #aimPoint == 0 or not aimPoint[1].hex or not aimPoint[1].hex:isValid() then
		return Base.transformTarget(self, mechanics, aimPoint, spellTarget)
	end
	local battle = mechanics:getBattle()
	local result, seen = {}, {}
	local function addAt(hex)
		local unit = battle:getUnitByPos(hex, true)
		if unit and not seen[unit:unitID()] then
			seen[unit:unitID()] = true
			table.insert(result, { unit = unit, hex = hex })
		end
	end
	local center = aimPoint[1].hex
	addAt(center)
	for _, step in ipairs({ "copyToNorthWest", "copyToNorthEast", "copyToSouthWest", "copyToSouthEast" }) do
		local hex = center
		while true do
			local nextHex = hex[step](hex)
			if not nextHex:isValid() or math.abs(nextHex:getX() - hex:getX()) > 1 or math.abs(nextHex:getY() - hex:getY()) ~= 1 then break end
			hex = nextHex
			addAt(hex)
		end
	end
	return result
end

function Script:apply(mechanics, server, target)
	local battle = mechanics:getBattle()
	local shooter = Lots.casterUnit(mechanics)
	if not shooter then return end
	local enemies = enemiesOf(battle, shooter)
	if #enemies == 0 then return end

	local percent = self.damagePercent or 100
	local victims = {}
	if self.area then
		local seen = {}
		for _, dest in ipairs(target) do
			local unit = dest.unit
			if unit and unit:isAlive() and unit:unitID() ~= shooter:unitID() and not seen[unit:unitID()]
				and (self.friendlyFire or unit:getSide() ~= shooter:getSide()) then
				seen[unit:unitID()] = true
				table.insert(victims, unit)
			end
		end
	else
		for _ = 1, (self.shots or 5) do
			table.insert(victims, enemies[server:rngInt(1, #enemies)])
		end
	end

	-- a unit hit several times takes the sum at once
	local order, damage = {}, {}
	for _, victim in ipairs(victims) do
		-- every shot is shown: the shooter fires at this victim
		server:lotsAttackAnimation(battle, shooter, victim)
		local dealt = math.max(1, math.floor(Lots.rollAttack(server, battle, shooter, victim, true) * percent / 100))
		if not damage[victim:unitID()] then
			table.insert(order, victim)
			damage[victim:unitID()] = 0
		end
		damage[victim:unitID()] = damage[victim:unitID()] + dealt
	end
	for _, victim in ipairs(order) do
		local current = battle:getUnitByID(victim:unitID())
		if current and current:isAlive() then
			server:damageUnit(battle, current, damage[victim:unitID()])
		end
	end
end

return Script
