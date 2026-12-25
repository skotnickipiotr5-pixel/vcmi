--- LotS: the caster steps onto a free hex covered by one of the `swamps` spell obstacles
local Base = require("spells/spellEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

local function nameOf(key)
	return key:match("[^:]+$") or key
end

function Script:hasSwamp(battle, hex)
	for _, obstacle in ipairs(battle:getObstaclesOnPos(hex, false)) do
		local spell = obstacle:getSpell()
		if obstacle:getObstacleType() == ENUM.ObstacleType.spellCreated and spell then
			for _, swamp in ipairs(self.swamps or {}) do
				if nameOf(spell:getJsonKey()) == nameOf(swamp) then return true end
			end
		end
	end
	return false
end

function Script:applicableGeneral(mechanics, problem)
	return Lots.casterUnit(mechanics) ~= nil
end

function Script:applicableTarget(mechanics, problem, target)
	local caster = Lots.casterUnit(mechanics)
	if not caster or #target == 0 or not target[1].hex or not target[1].hex:isValid() then return false end
	local battle = mechanics:getBattle()
	local hex = target[1].hex
	if not self:hasSwamp(battle, hex) then return false end
	return battle:isAccessibleForUnit(caster, hex)
end

function Script:transformTarget(mechanics, aimPoint, spellTarget)
	if #aimPoint == 0 then return {} end
	return { { hex = aimPoint[1].hex } }
end

function Script:apply(mechanics, server, target)
	local caster = Lots.casterUnit(mechanics)
	if not caster or #target == 0 or not target[1].hex or not target[1].hex:isValid() then return end
	server:moveUnit(mechanics:getBattle(), caster, target[1].hex, true)
end

return Script
