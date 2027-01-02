--- LotS (Atlantis Leviathans): Tsunami - a wave rolls over the battlefield away from the caster's side and pushes
--- every enemy unit `push` hexes; each hex a unit cannot be pushed (a unit, an obstacle or the edge in the way)
--- costs it half of the caster's strike
local Base = require("spells/spellEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

function Script:applicableGeneral(mechanics, problem)
	return Lots.casterUnit(mechanics) ~= nil
end

function Script:applicableTarget(mechanics, problem, target)
	return Lots.casterUnit(mechanics) ~= nil
end

function Script:transformTarget(mechanics, aimPoint, spellTarget)
	return {}
end

local function freeFor(battle, unit, hex)
	if not hex:isValid() or not hex:isAvailable() then return false end
	local other = battle:getUnitByPos(hex, true)
	if other ~= nil and other:unitID() ~= unit:unitID() then return false end
	return #battle:getObstaclesOnPos(hex, true) == 0
end

function Script:apply(mechanics, server, target)
	local battle = mechanics:getBattle()
	local caster = Lots.casterUnit(mechanics)
	if not caster or not caster:isAlive() then return end
	local east = caster:getSide() == ENUM.BattleSide.attacker
	local push = rawget(self, "push") or 1
	-- the wave of ERA Spells (Toxeos, MIT) rolls across the whole battlefield, away from the caster's side
	server:showBattleAnimation(battle, {}, east and "lots/tsunamiWave" or "lots/tsunamiWaveLeft", "lots/tsunami", 1.0)

	local victims = battle:getUnitsIf(function(unit)
		return unit:isAlive() and unit:getSide() ~= caster:getSide() and unit:getCreature():getJsonKey() ~= nil
	end)
	-- the units furthest along the wave go first, so they do not block the ones behind them
	table.sort(victims, function(a, b)
		if east then return a:getPosition():getX() > b:getPosition():getX() end
		return a:getPosition():getX() < b:getPosition():getX()
	end)

	for _, victim in ipairs(victims) do
		local unit = battle:getUnitByID(victim:unitID())
		if unit and unit:isAlive() then
			local pos = unit:getPosition()
			local moved = 0
			for _ = 1, push do
				local nextPos = east and pos:copyToEast() or pos:copyToWest()
				local ok = freeFor(battle, unit, nextPos)
				if ok and unit:getHexes():size() > 1 then
					-- the back hex of a two-hex unit is west of it on the attacker's side, east on the defender's
					local back = unit:getSide() == ENUM.BattleSide.attacker and nextPos:copyToWest() or nextPos:copyToEast()
					ok = freeFor(battle, unit, back)
				end
				if not ok then break end
				pos = nextPos
				moved = moved + 1
			end
			if moved > 0 then
				server:moveUnit(battle, unit, pos, true)
			end
			local blocked = push - moved
			local after = battle:getUnitByID(victim:unitID())
			if blocked > 0 and after and after:isAlive() then
				local damage = math.max(1, math.floor(Lots.rollAttack(server, battle, caster, after, false) * blocked / 2))
				server:showBattleAnimation(battle, { { unit = after } }, "lots/tsunamiSplash", "", 1.0, true)
				server:damageUnit(battle, after, damage)
			end
		end
	end
end

return Script
