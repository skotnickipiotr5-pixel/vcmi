local Base = require("spells/spellEffect")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

function Script:summonedEffectValue(mechanics)
	local effectPower = mechanics:getEffectPower()
	local rawEffectPower = mechanics:calculateRawEffectValue(0, effectPower)
	local finalEffectPower = mechanics:applySpecificSpellBonus(rawEffectPower)

	-- LotS: LOTS_SUMMON_EXTRA (Summoning Scarab) - the hero's summoning spells bring more creatures
	local hero = mechanics:getHeroCaster()
	if hero ~= nil and not self.summonByHealth then
		finalEffectPower = finalEffectPower + math.max(0, hero:getBonusesValue({type = "LOTS_SUMMON_EXTRA"}))
	end

	return finalEffectPower
end

function Script:summonedCreatureHealth(mechanics)
	local valueWithBonus = self:summonedEffectValue(mechanics)
	local creature = LIBRARY:getCreatureByName(self.id)
	if self.summonByHealth then
		return valueWithBonus
	else
		return valueWithBonus * creature:getMaxHealth()
	end
end

function Script:summonedCreatureAmount(mechanics)
	local valueWithBonus = self:summonedEffectValue(mechanics)
	local creature = LIBRARY:getCreatureByName(self.id)
	if self.summonByHealth then
		return math.floor(valueWithBonus / creature:getMaxHealth())
	else
		return valueWithBonus
	end
end

--- Returns true if spell can be casted in general
--- if no valid targets exist, script needs to call `problem:add`
--- to explain the reason to the player
function Script:applicableGeneral(mechanics, problem)
	local creature = LIBRARY:getCreatureByName(self.id)

	if creature == nil then
		print("Summon: creature '" .. tostring(self.id) .. "' does not exist or is ambiguous")
		problem:addGeneric(mechanics)
		return false
	end

	if self:summonedCreatureAmount(mechanics) == 0 then
		problem:addGeneric(mechanics)
		return false
	end

	-- check if there are summoned creatures of other type
	if self.exclusive ~= false then
		local elementals = mechanics:getBattle():getUnitsIf(function(unit)
			return (unit:getOwner() == mechanics:getCasterColor())
				and (unit:isAddedInBattle())
				and (not unit:isClone())
				and (unit:getCreature():getJsonKey() ~= creature:getJsonKey())
		end)
		local elemental = elementals[1]

		if elemental ~= nil then
			local hero = mechanics:getHeroCaster()
			local himHer = "core.genrltxt.539"
			if hero ~= nil and hero:isFemale() then
				himHer = "core.genrltxt.540"
			end

			if hero ~= nil then
				problem:addCustom({
					append         = { "core.genrltxt.538" },
					replaceStrings = {
						hero:getNameTextID(),
						elemental:getCreature():getNameTextID(0),
						himHer
					}
				})
			else
				problem:addCustom({
					append = { "core.genrltxt.538" }
				})
			end
			return false
		end
	end
	return true
end

--- Actually casts the spells and applies all changes caused by spell
--- use `server` parameter to apply changes on specified target(s)
function Script:apply(mechanics, server, target)
	local creature = LIBRARY:getCreatureByName(self.id)
	local battle   = mechanics:getBattle()

	for _, dest in ipairs(target) do
		if dest.unit ~= nil then
			server:healUnit(
				battle,
				dest.unit,
				self:summonedCreatureHealth(mechanics),
				ENUM.HealLevel.overheal,
				self.permanent and ENUM.HealPower.permanent or ENUM.HealPower.oneBattle
			)
		else
			assert(dest.hex ~= nil)
			server:addUnit(
				battle,
				{
					count = self:summonedCreatureAmount(mechanics),
					type = creature,
					side = mechanics:getCasterSide(),
					position = dest.hex,
					summoned = not self.permanent
				}
			)
		end
	end
end

--- converts specified range into actual list of affected targets
--- for example, area damage spells should locate all units on affected hexes
--- and return list of affected units
local NEIGHBOURS = { "copyToNorthWest", "copyToNorthEast", "copyToEast", "copyToSouthEast", "copyToSouthWest", "copyToWest" }

--- LotS: lotsAdjacentHex - the aimed hex itself, only when it is free and at most lotsMaxDistance hexes (default 1,
--- next to it) from the casting unit (Dai Viet barricade, Atlantis kraken tentacles)
function Script:lotsAdjacentTarget(mechanics, aimPoint)
	local battle = mechanics:getBattle()
	local caster = mechanics:getUnitCaster()
	if caster == nil or #aimPoint == 0 or aimPoint[1].hex == nil or not aimPoint[1].hex:isAvailable() then
		return {}
	end
	local aim = aimPoint[1].hex
	if battle:getUnitByPos(aim, true) ~= nil or #battle:getObstaclesOnPos(aim, false) > 0 then
		return {}
	end
	-- LotS: lotsMaxAlive - at most that many of the creature alive on the caster's side at once
	local maxAlive = rawget(self, "lotsMaxAlive")
	if maxAlive ~= nil then
		local alive = battle:getUnitsIf(function(unit)
			return unit:getSide() == mechanics:getCasterSide() and unit:isAlive() and not unit:isClone()
				and unit:getCreature():getJsonKey() == LIBRARY:getCreatureByName(self.id):getJsonKey()
		end)
		if #alive >= maxAlive then
			return {}
		end
	end
	local maxDistance = rawget(self, "lotsMaxDistance") or 1
	local frontier = {}
	local hexes = caster:getHexes()
	for i = 1, hexes:size() do
		table.insert(frontier, hexes:at(i))
	end
	for _ = 1, maxDistance do
		local nextFrontier = {}
		for _, own in ipairs(frontier) do
			for _, d in ipairs(NEIGHBOURS) do
				local n = own[d](own)
				if n:isValid() then
					if n == aim then
						return { { hex = aim, unit = nil } }
					end
					table.insert(nextFrontier, n)
				end
			end
		end
		frontier = nextFrontier
	end
	return {}
end

function Script:applicableTarget(mechanics, problem, target)
	if rawget(self, "lotsAdjacentHex") == true and #target == 0 then
		problem:addStandard(mechanics, ENUM.SpellCastProblem.noAppropriateTarget)
		return false
	end
	return true
end

function Script:transformTarget(mechanics, aimPoint, spellTarget)
	if rawget(self, "lotsAdjacentHex") == true then
		return self:lotsAdjacentTarget(mechanics, aimPoint)
	end
	local creature = LIBRARY:getCreatureByName(self.id)
	local battle = mechanics:getBattle()
	-- own summoned unit that is hypnotized fights for the enemy, so it is not reinforced
	local sameSummoned = battle:getUnitsIf(function(unit)
		return (unit:getOwner() == mechanics:getCasterColor())
			and (battle:getUnitController(unit) == mechanics:getCasterColor())
			and (unit:isAddedInBattle())
			and (not unit:isClone())
			and (unit:getCreature():getJsonKey() == creature:getJsonKey())
			and (unit:isAlive())
	end)[1]

	if sameSummoned == nil or not self.summonSameUnit then
		local hex
		-- LotS: atTarget - the creatures appear next to the aimed hex
		local casterUnit = self.nearCaster and mechanics:getUnitCaster() or nil
		if self.atTarget and #aimPoint > 0 and aimPoint[1].hex ~= nil and aimPoint[1].hex:isValid() then
			hex = battle:getAvailableHex(creature, mechanics:getCasterSide(), aimPoint[1].hex)
		-- LotS: nearCaster - the creatures appear on the free hex closest to the casting unit
		elseif casterUnit ~= nil then
			hex = battle:getAvailableHex(creature, mechanics:getCasterSide(), casterUnit:getPosition())
		else
			hex = battle:getAvailableHex(creature, mechanics:getCasterSide())
		end
		if not hex:isValid() then
			return {} -- no free space. FIXME: should be in isApplicable
		else
			return {
				{
					hex = hex,
					unit = nil
				}
			}
		end
	else
		return {
			{
				hex = sameSummoned:getPosition(),
				unit = sameSummoned
			}
		}
	end
end

return Script
