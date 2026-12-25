--- LotS: the caster marks the aimed hex (LOTS_MARKED_HEX = hex + 1), replacing its previous mark
local Base = require("spells/spellEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

function Script:applicableGeneral(mechanics, problem)
	return Lots.casterUnit(mechanics) ~= nil
end

function Script:applicableTarget(mechanics, problem, target)
	return Lots.casterUnit(mechanics) ~= nil and #target > 0 and target[1].hex ~= nil and target[1].hex:isValid()
end

function Script:transformTarget(mechanics, aimPoint, spellTarget)
	if #aimPoint == 0 then return {} end
	return { { hex = aimPoint[1].hex } }
end

function Script:apply(mechanics, server, target)
	local battle = mechanics:getBattle()
	local caster = Lots.casterUnit(mechanics)
	if not caster or #target == 0 or not target[1].hex or not target[1].hex:isValid() then return end
	local old = caster:getBonuses({type = "LOTS_MARKED_HEX"})
	if old:size() > 0 then
		server:removeUnitBonuses(battle, caster, old)
	end
	server:addUnitBonus(battle, caster, Lots.marker("LOTS_MARKED_HEX", target[1].hex:getY() * 17 + target[1].hex:getX() + 1), true)
end

return Script
