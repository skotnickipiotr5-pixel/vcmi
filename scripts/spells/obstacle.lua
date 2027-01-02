local Base = require("spells/spellEffect")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

local DIRECTION_METHOD =
{
	TL = "copyToNorthWest",
	TR = "copyToNorthEast",
	R  = "copyToEast",
	BR = "copyToSouthEast",
	BL = "copyToSouthWest",
	L  = "copyToWest",
}

local function applyShape(hex, shape)
	local result = hex
	if shape == nil then return result end
	for _, dir in ipairs(shape) do
		local method = DIRECTION_METHOD[dir]
		if method then
			result = result[method](result)
		end
	end
	return result
end

local function sideOptions(self, side)
	if side == ENUM.BattleSide.attacker then
		return self.attacker or {}
	end
	return self.defender or {}
end

local function otherSide(side)
	if side == ENUM.BattleSide.attacker then return ENUM.BattleSide.defender end
	return ENUM.BattleSide.attacker
end

local function shapesFor(opts)
	local shapes = opts.shape
	if shapes == nil or #shapes == 0 then return { {} } end
	return shapes
end

local function rangesFor(opts)
	local ranges = opts.range
	if ranges == nil or #ranges == 0 then return { {} } end
	return ranges
end

local function isHexAvailable(battle, hex, mustBeClear)
	if not hex:isAvailable() then return false end
	if not mustBeClear then return true end

	if battle:getUnitByPos(hex, true) ~= nil then return false end

	for _, o in ipairs(battle:getObstaclesOnPos(hex, false)) do
		if o:getObstacleType() ~= ENUM.ObstacleType.moat then
			return false
		end
	end

	if battle:hasFortifications() then
		local part = battle:hexToWallPart(hex)
		if part == ENUM.WallPart.invalid then return true end
		if part == ENUM.WallPart.indestructibleGate then return true end
		if part == ENUM.WallPart.indestructiblePart then return false end
		if part == ENUM.WallPart.bottomTower or part == ENUM.WallPart.upperTower then return false end
		if battle:getWallState(part) ~= nil and battle:getWallState(part) > 0 then return false end
	end
	return true
end

function Script:applicableGeneral(mechanics, problem)
	if self.hidden and not self.hideNative then
		local battle = mechanics:getBattle()
		if battle:hasNativeStack(otherSide(mechanics:getCasterSide())) then
			problem:addStandard(mechanics, ENUM.SpellCastProblem.noAppropriateTarget)
			return false
		end
	end
	return true
end

local function noRoomToPlace(mechanics, problem)
	problem:addStandard(mechanics, ENUM.SpellCastProblem.noAppropriateTarget)
	return false
end

function Script:applicableTarget(mechanics, problem, target)
	if mechanics:isMassive() then return true end

	if #target == 0 then return noRoomToPlace(mechanics, problem) end

	local battle = mechanics:getBattle()
	local opts   = sideOptions(self, mechanics:getCasterSide())
	local shapes = shapesFor(opts)

	for _, dest in ipairs(target) do
		local anyFree = false
		for _, shape in ipairs(shapes) do
			local hex = applyShape(dest.hex, shape)
			if isHexAvailable(battle, hex, true) then
				anyFree = true
			elseif not self.lotsPartial then
				return noRoomToPlace(mechanics, problem)
			end
		end
		-- LotS: an area obstacle with lotsPartial (Sea Monster whirlpool) covers only the free hexes of its area
		if not anyFree then
			return noRoomToPlace(mechanics, problem)
		end
	end
	return true
end

local DIRECTIONS = { "copyToNorthWest", "copyToNorthEast", "copyToEast", "copyToSouthEast", "copyToSouthWest", "copyToWest" }

--- Next hex in the direction, nil past the battlefield edge (no wrapping to the next row)
local function step(hex, direction)
	local nextHex = hex[direction](hex)
	if not nextHex:isValid() or math.abs(nextHex:getX() - hex:getX()) > 1 or math.abs(nextHex:getY() - hex:getY()) > 1 then return nil end
	return nextHex
end

--- LotS: lotsBehindTarget - the hex behind the target, as seen from the casting unit standing next to it
function Script:lotsHexesBehindTarget(mechanics, spellTarget)
	local battle = mechanics:getBattle()
	local caster = mechanics:getUnitCaster()
	local result = {}
	for _, dest in ipairs(spellTarget) do
		local victim = dest.hex and battle:getUnitByPos(dest.hex, true)
		local direction, from = nil, nil
		if victim then
			local victimHexes, casterHexes = victim:getHexes(), caster:getHexes()
			for i = 1, victimHexes:size() do
				for j = 1, casterHexes:size() do
					for _, d in ipairs(DIRECTIONS) do
						if direction == nil then
							local n = step(casterHexes:at(j), d)
							if n ~= nil and n == victimHexes:at(i) then
								direction, from = d, victimHexes:at(i)
							end
						end
					end
				end
			end
		end
		if direction then
			local behind = step(from, direction)
			while behind ~= nil and victim:coversPos(behind) do
				behind = step(behind, direction)
			end
			if behind ~= nil and behind:isAvailable() then
				table.insert(result, { hex = behind })
			end
		end
	end
	return result
end

function Script:transformTarget(mechanics, aimPoint, spellTarget)
	if mechanics:isMassive() then return {} end
	-- the parameter, not the method: self falls back to the script table for missing parameters (a method with the
	-- same name made every obstacle cast by a unit look for a target behind a unit, so a free hex got none)
	if rawget(self, "lotsBehindTarget") == true and mechanics:getUnitCaster() ~= nil then
		return self:lotsHexesBehindTarget(mechanics, spellTarget)
	end

	local opts   = sideOptions(self, mechanics:getCasterSide())
	local ranges = rangesFor(opts)

	local result = {}
	for _, dest in ipairs(spellTarget) do
		for _, range in ipairs(ranges) do
			local hex = applyShape(dest.hex, range)
			result[#result+1] = { hex = hex }
		end
	end
	return result
end

function Script:adjustAffectedHexes(mechanics, hexes, spellTarget)
	local transformed = self:transformTarget(mechanics, spellTarget, spellTarget)
	local opts   = sideOptions(self, mechanics:getCasterSide())
	local shapes = shapesFor(opts)
	for _, dest in ipairs(transformed) do
		for _, shape in ipairs(shapes) do
			local hex = applyShape(dest.hex, shape)
			if hex:isValid() then
				hexes:insert(hex)
			end
		end
	end
	return hexes
end

local function buildDescriptor(self, mechanics, side, hex, customSize)
	local spell = mechanics:getSpell()
	local opts  = sideOptions(self, side)
	return {
		pos              = hex,
		obstacleType     = ENUM.ObstacleType.spellCreated,
		spell            = spell,
		casterSpellPower = mechanics:getEffectPower(),
		spellLevel       = mechanics:getEffectLevel(),
		casterSide       = side,
		turnsRemaining   = self.turnsRemaining or -1,
		hidden           = self.hidden or false,
		passable         = self.passable or false,
		nativeVisible    = not (self.hideNative or false),
		trap             = self.trap or false,
		removeOnTrigger  = self.removeOnTrigger or false,
		trigger          = self.triggerAbility or "",
		appearSound      = opts.appearSound or "",
		appearAnimation  = opts.appearAnimation or "",
		animation        = opts.animation or "",
		removalAnimation = opts.removalAnimation or "",
		customSize       = customSize,
	}
end

-- Hexes for randomly placed patches (land mine, quicksand): H3 does not place them on hexes with dead units
local function collectAvailable(battle, hexes)
	local out = {}
	for _, hex in ipairs(hexes) do
		if isHexAvailable(battle, hex, true) and battle:getUnitByPos(hex, false) == nil then
			out[#out+1] = hex
		end
	end
	return out
end

local function hexesFromArray(arr)
	local list = {}
	for i = 1, arr:size() do
		list[#list+1] = arr:at(i)
	end
	return list
end

function Script:apply(mechanics, server, target)
	local battle    = mechanics:getBattle()
	local side      = mechanics:getCasterSide()
	local opts      = sideOptions(self, side)
	local shapes    = shapesFor(opts)
	local patchCount = self.patchCount or 0

	local destinations = {}

	if patchCount > 0 then
		local candidates
		if mechanics:isMassive() then
			candidates = hexesFromArray(battle:getAllPossibleHexes())
		else
			candidates = {}
			for _, dest in ipairs(target) do
				candidates[#candidates+1] = dest.hex
			end
		end

		local available = collectAvailable(battle, candidates)

		for i = #available, 2, -1 do
			local j = server:rngInt(1, i)
			available[i], available[j] = available[j], available[i]
		end

		local toPlace = math.min(patchCount, #available)
		for i = 1, toPlace do
			destinations[#destinations+1] = available[i]
		end
	else
		for _, dest in ipairs(target) do
			destinations[#destinations+1] = dest.hex
		end
	end

	for _, hex in ipairs(destinations) do
		local customSize = {}
		for _, shape in ipairs(shapes) do
			local shaped = applyShape(hex, shape)
			if not self.lotsPartial or isHexAvailable(battle, shaped, true) then
				customSize[#customSize+1] = shaped
			end
		end
		if #customSize > 0 then
			-- the picture is anchored at the aimed hex; past the battlefield edge at the first covered hex
			local anchor = hex
			if not anchor:isValid() then anchor = customSize[1] end
			local descriptor = buildDescriptor(self, mechanics, side, anchor, customSize)
			server:addObstacle(battle, descriptor)
		end
	end
end

return Script
