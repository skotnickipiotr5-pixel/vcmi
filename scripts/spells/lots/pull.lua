--- LotS (Beelzebub): pulls each enemy target to the hex in front of the caster and strikes it
local Base = require("spells/unitEffect")
local Lots = require("spells/lots/common")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

function Script:apply(mechanics, server, target)
	local battle = mechanics:getBattle()
	local caster = Lots.casterUnit(mechanics)
	if not caster or not caster:isAlive() then return end

	for _, dest in ipairs(target) do
		local victim = dest.unit
		if victim and victim:isAlive() and victim:getSide() ~= caster:getSide() then
			-- the hex in front of the caster, towards the enemy side
			local front = caster:getSide() == ENUM.BattleSide.attacker and caster:getPosition():copyToEast() or caster:getPosition():copyToWest()
			if not front:isValid() then front = caster:getPosition() end
			local destination = battle:getAvailableHex(victim:getCreature(), victim:getSide(), front)
			if destination:isValid() and destination ~= victim:getPosition() then
				server:moveUnit(battle, victim, destination, true)
			end
			local moved = battle:getUnitByID(victim:unitID())
			if moved and moved:isAlive() then
				server:lotsAttackAnimation(battle, caster, moved)
				server:damageUnit(battle, moved, Lots.rollAttack(server, battle, caster, moved, false))
			end
		end
	end
end

return Script
