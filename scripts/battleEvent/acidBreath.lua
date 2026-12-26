local Base = require("battleEvent/battleEvent")
local BattleLog = require("battleLog")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

--- Spits acid on the attacked stack after an attack, dealing damage per creature of the attacker.
--- Scripted equivalent of the ACID_BREATH bonus removed in 1.8 (LotS: kept for older mods).
---
--- Parameters:
---  val    - damage per creature of the attacking stack
---  chance - percentage chance to trigger on each attack

local ANIMATION = "C0ACID"
local SOUND = "ACID"
local SPELL = "core:acidBreathDamage"

function Script:onAfterAttack(server, battle, unit, other)
	if not unit:isAlive() then return end
	if not other or not other:isAlive() then return end
	if unit:isClone() then return end
	if not server:rollAbility(battle, unit, self.chance or 100) then return end

	local spell = LIBRARY:getSpellByName(SPELL)
	local damage = spell:adjustDamage(battle, unit, other, (self.val or 0) * unit:getCount())

	if damage <= 0 then return end

	server:showBattleAnimation(battle, { { unit = other } }, ANIMATION, SOUND, 1.0, true)

	local dealt, killed = server:damageUnit(battle, other, damage)

	BattleLog.spellDamage(server, battle, spell, other, dealt, killed)
end

return Script
