--- LotS (Rune Keeper): each cast switches the caster to the next rune - frost (1), fire (2: +30% damage,
--- -5 Defense), stone (3: +50% Defense, -2 Speed) - and back to frost
local Base = require("spells/spellEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

local NAMES = { "frost", "fire", "stone" }

function Script:applicableGeneral(mechanics, problem)
	return Lots.casterUnit(mechanics) ~= nil
end

function Script:applicableTarget(mechanics, problem, target)
	return Lots.casterUnit(mechanics) ~= nil
end

function Script:transformTarget(mechanics, aimPoint, spellTarget)
	local caster = Lots.casterUnit(mechanics)
	if not caster then return {} end
	return { { unit = caster } }
end

function Script:apply(mechanics, server, target)
	local battle = mechanics:getBattle()
	local caster = Lots.casterUnit(mechanics)
	if not caster or not caster:isAlive() then return end
	local spellKey = mechanics:getSpell():getJsonKey()
	local nextRune = caster:getBonusesValue({type = "LOTS_RUNE"}) % 3 + 1

	local old = caster:getBonuses({sourceType = ENUM.BonusSource.spellEffect}):filter(function(b)
		return b:getSourceID() == spellKey
	end)
	if old:size() > 0 then
		server:removeUnitBonuses(battle, caster, old)
	end

	local function rune(type, val, extra)
		local bonus = {
			duration   = ENUM.BonusDuration.oneBattle,
			type       = type,
			sourceType = ENUM.BonusSource.spellEffect,
			sourceID   = spellKey,
			val        = val
		}
		for k, v in pairs(extra or {}) do bonus[k] = v end
		server:addUnitBonus(battle, caster, bonus, true)
	end

	rune("LOTS_RUNE", nextRune, { description = "vcmi.lotsRune." .. NAMES[nextRune] })
	if nextRune == 2 then
		rune("GENERAL_DAMAGE_PREMY", 30)
		rune("PRIMARY_SKILL", -5, { subtype = "primarySkill.defence" })
	elseif nextRune == 3 then
		rune("PRIMARY_SKILL", 50, { subtype = "primarySkill.defence", valueType = ENUM.BonusValueType.percentToAll })
		rune("STACKS_SPEED", -2)
	end

	server:appendLog(battle, {
		append         = { "vcmi.lotsBattle.rune." .. NAMES[nextRune] },
		replaceStrings = { caster:getCreature():getNameTextID(caster:getCount()) }
	})
end

return Script
