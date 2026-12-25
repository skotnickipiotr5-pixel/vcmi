--- LotS (Volot): throws an adjacent ally (or one the caster walks up to, LOTS_WHIP_STRIKE) next to an enemy; the
--- ally strikes that enemy at once with `bonus`% more damage. Aimed in two steps: the ally, then the enemy or a free
--- hex next to one.
local Base = require("spells/unitEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

function Script:adjustTargetTypes(mechanics, types)
	if #types == 0 then return types end
	if types[1] ~= ENUM.AimType.creature then return {} end
	if #types == 1 then return { ENUM.AimType.creature, ENUM.AimType.location } end
	if types[2] ~= ENUM.AimType.location then return {} end
	return types
end

local function covers(unit, hex)
	local hexes = unit:getHexes()
	for i = 1, hexes:size() do
		if hexes:at(i) == hex then return true end
	end
	return false
end

local function isNeighbour(a, b)
	return Lots.distance(a, b) == 1
end

--- The ally can be thrown by the caster
function Script:allyThrowable(mechanics, caster, ally)
	if not ally or not ally:isAlive() or ally:unitID() == caster:unitID() or ally:getSide() ~= caster:getSide() then return false end
	if ally:getCreature():isDoubleWide() or ally:hasBonuses({type = "SIEGE_WEAPON"}) or ally:isTurret() then return false end
	local surrounding = caster:getSurroundingHexes()
	if surrounding:contains(ally:getPosition()) then return true end
	return caster:hasBonuses({type = "LOTS_WHIP_STRIKE", subtype = mechanics:getSpell():getJsonKey()})
		and mechanics:getBattle():lotsApproachHex(caster, ally):isValid()
end

--- Enemy the thrown ally strikes and the hex it lands on, or nil
function Script:landing(mechanics, caster, ally, aim)
	local battle = mechanics:getBattle()
	if not aim or not aim:isValid() or not self:allyThrowable(mechanics, caster, ally) then return nil end

	local function free(hex)
		if not hex:isValid() or not hex:isAvailable() then return false end
		local there = battle:getUnitByPos(hex, true)
		if there then return there:unitID() == ally:unitID() end
		return battle:isAccessibleForUnit(ally, hex)
	end

	local enemy = battle:getUnitByPos(aim, true)
	if enemy and enemy:isAlive() and enemy:getSide() ~= caster:getSide() then
		if enemy:getSurroundingHexes():contains(ally:getPosition()) then
			return enemy, ally:getPosition()
		end
		local best, bestDistance = nil, math.huge
		local around = enemy:getSurroundingHexes()
		for i = 1, around:size() do
			local hex = around:at(i)
			if free(hex) then
				local d = Lots.distance(hex, ally:getPosition())
				if d < bestDistance then best, bestDistance = hex, d end
			end
		end
		if best then return enemy, best end
		return nil
	end

	-- a free hex next to an enemy: the ally lands there and strikes that enemy
	if not free(aim) then return nil end
	local near = battle:getUnitsIf(function(unit)
		if not unit:isAlive() or unit:getSide() == caster:getSide() then return false end
		local hexes = unit:getHexes()
		for i = 1, hexes:size() do
			if isNeighbour(hexes:at(i), aim) then return true end
		end
		return false
	end)
	if #near > 0 then return near[1], aim end
	return nil
end

function Script:applicableTarget(mechanics, problem, target)
	local caster = Lots.casterUnit(mechanics)
	local ally = target[1] and target[1].unit
	if not caster or not ally then
		problem:addStandard(mechanics, ENUM.SpellCastProblem.wrongSpellTarget)
		return false
	end
	-- first step of aiming: only the ally is chosen
	if #target == 1 or covers(ally, target[2].hex) then
		if not self:allyThrowable(mechanics, caster, ally) then
			problem:addStandard(mechanics, ENUM.SpellCastProblem.wrongSpellTarget)
			return false
		end
		return true
	end
	if not self:landing(mechanics, caster, ally, target[2].hex) then
		problem:addStandard(mechanics, ENUM.SpellCastProblem.wrongSpellTarget)
		return false
	end
	return true
end

function Script:describeTargetStep(mechanics, partialTarget, hoveredHex)
	if #partialTarget ~= 1 then return nil end
	return {
		cursor      = "combatTeleport",
		text        = { append = { "vcmi.lotsBattle.throwHere" } },
		blockedText = { append = { "core.genrltxt.24" } }
	}
end

function Script:transformTarget(mechanics, aimPoint, spellTarget)
	local filtered = Base.transformTarget(self, mechanics, aimPoint, spellTarget)
	if #filtered == 0 then return {} end
	local result = { filtered[1] }
	if #aimPoint >= 2 then
		result[2] = aimPoint[2]
	end
	return result
end

function Script:apply(mechanics, server, target)
	if #target < 2 then return end
	local battle = mechanics:getBattle()
	local caster = Lots.casterUnit(mechanics)
	local ally = target[1].unit
	if not caster or not ally then return end
	local enemy, destination = self:landing(mechanics, caster, ally, target[2].hex)
	if not enemy then return end

	if destination ~= ally:getPosition() then
		server:moveUnit(battle, ally, destination, true)
	end
	local thrown = battle:getUnitByID(ally:unitID())
	local victim = battle:getUnitByID(enemy:unitID())
	if not thrown or not victim or not thrown:isAlive() or not victim:isAlive() then return end

	local damage = math.floor(Lots.rollAttack(server, battle, thrown, victim, false) * (100 + (self.bonus or 25)) / 100)
	server:lotsAttackAnimation(battle, thrown, victim)
	server:damageUnit(battle, victim, damage)
end

return Script
