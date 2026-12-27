local Script = setmetatable({}, {__index = Base})
Script.__index = Script

--- Legacy of the Silence (LotS) damage rules, ported from the C++ DamageCalculator of the 1.7.5 branch.

--- Living units next to the given one (any side), each once.
local function adjacentUnits(battle, unit)
	local result = {}
	local seen = {}
	local own = unit:unitID()
	local hexes = unit:getSurroundingHexes()

	for i = 1, hexes:size() do
		local other = battle:getUnitByPos(hexes:at(i), true)
		if other and other:isAlive() and other:unitID() ~= own and not seen[other:unitID()] then
			seen[other:unitID()] = true
			table.insert(result, other)
		end
	end

	return result
end

local function sideNumber(unit)
	if unit:getSide() == ENUM.BattleSide.attacker then return 0 end
	return 1
end

--- LOTS_WEAKNESS_AURA: the strongest aura of the enemies next to the unit, taken from its Attack and Defense
local function weaknessAura(battle, unit)
	local aura = 0
	for _, other in ipairs(adjacentUnits(battle, unit)) do
		if other:getSide() ~= unit:getSide() then
			aura = math.max(aura, other:getBonusesValue({type = "LOTS_WEAKNESS_AURA"}))
		end
	end
	return aura
end

--- LOTS_SHIELD_WALL: Defense from an adjacent shield bearer, or per adjacent ally for the bearer itself
local function shieldWall(battle, unit)
	local fromOthers = 0
	local allies = 0
	for _, other in ipairs(adjacentUnits(battle, unit)) do
		if other:getSide() == unit:getSide() then
			allies = allies + 1
			fromOthers = math.max(fromOthers, other:getBonusesValue({type = "LOTS_SHIELD_WALL"}))
		end
	end
	return fromOthers + unit:getBonusesValue({type = "LOTS_SHIELD_WALL"}) * allies
end

--- LOTS_LONE_PREDATOR: more Attack while no allied unit stands next to it
local function lonePredator(battle, unit)
	local value = unit:getBonusesValue({type = "LOTS_LONE_PREDATOR"})
	if value == 0 then return 0 end
	for _, other in ipairs(adjacentUnits(battle, unit)) do
		if other:getSide() == unit:getSide() then return 0 end
	end
	return value
end

--- LOTS_STEADFAST: the target takes no extra damage from critical strikes and the damage abilities of the attacker
local function steadfast(info)
	return info.defender:hasBonuses({type = "LOTS_STEADFAST"})
end

for _, method in ipairs({"getLuckFactor", "getDeathBlowFactor", "getLotsCriticalFactor", "getDoubleDamageFactor",
	"getHateCreatureFactor", "getJoustingFactor"}) do
	Script[method] = function(self, info)
		if steadfast(info) then return 0 end
		return Base[method](self, info)
	end
end

function Script:getAttack(info)
	return Base.getAttack(self, info) + lonePredator(info.battle, info.attacker) - weaknessAura(info.battle, info.attacker)
end

function Script:getDefense(info)
	local defense = Base.getDefense(self, info) - weaknessAura(info.battle, info.defender) + shieldWall(info.battle, info.defender)

	-- share of the Defense the attacker ignores
	local ignored = 0
	if steadfast(info) then return math.max(0, defense) end
	-- LOTS_HORNED_IMPETUS: after moving at least 3 hexes
	if not info.shooting and info.chargeDistance >= 3 then
		ignored = ignored + info.attacker:getBonusesValue({type = "LOTS_HORNED_IMPETUS"}) / 100
	end
	-- LOTS_MOON_NEW: the new moon, 30%
	if info.attacker:hasBonuses({type = "LOTS_MOON_NEW"}) then
		ignored = ignored + 0.3
	end
	-- LOTS_FATE_ARROW: the second shot (marked by LOTS_FATE_ARROW_READY)
	if info.shooting and info.attacker:hasBonuses({type = "LOTS_FATE_ARROW_READY"}) then
		ignored = ignored + info.attacker:getBonusesValue({type = "LOTS_FATE_ARROW"}) / 100
	end
	if ignored > 0 and defense > 0 then
		defense = defense - math.min(math.floor(defense * ignored), defense)
	end

	return math.max(0, defense)
end

--- LOTS_BERSERK_DAMAGE: more damage while berserk (Gynosphinx)
function Script:getLotsBerserkFactor(info)
	if steadfast(info) then return 0 end
	if not info.attacker:hasBonuses({type = "ATTACKS_NEAREST_CREATURE"}) then return 0 end
	return info.attacker:getBonusesValue({type = "LOTS_BERSERK_DAMAGE"}) / 100
end

--- LOTS_BACKSTAB: a melee attack in the target's back
function Script:getLotsBackstabFactor(info)
	if info.shooting or steadfast(info) then return 0 end
	local value = info.attacker:getBonusesValue({type = "LOTS_BACKSTAB"})
	if value == 0 then return 0 end
	if not info.battle:isToReverse(info.attacker, info.defender, info.attackerHex, info.defenderHex) then return 0 end
	return value / 100
end

--- Other damage bonuses of single units
function Script:getLotsHuntersFactor(info)
	local attacker = info.attacker
	local defender = info.defender
	local factor = 0
	if steadfast(info) then return 0 end

	-- LOTS_GIANT_SLAYER: against 2-hex units
	if defender:getCreature():isDoubleWide() then
		factor = factor + attacker:getBonusesValue({type = "LOTS_GIANT_SLAYER"}) / 100
	end
	-- LOTS_HUNT_MOVED: against units that moved to another hex this round
	if defender:hasBonuses({type = "LOTS_MOVED_THIS_ROUND"}) then
		factor = factor + attacker:getBonusesValue({type = "LOTS_HUNT_MOVED"}) / 100
	end
	-- LOTS_HORNED_IMPETUS: a melee attack after moving at least 3 hexes
	if not info.shooting and info.chargeDistance >= 3 then
		factor = factor + attacker:getBonusesValue({type = "LOTS_HORNED_IMPETUS"}) / 100
	end
	-- LOTS_MOMENTUM: a melee attack after moving at least 3 hexes
	if not info.shooting and info.chargeDistance >= 3 then
		factor = factor + attacker:getBonusesValue({type = "LOTS_MOMENTUM"}) / 100
	end
	-- LOTS_EMPATHY: against living units not immune to mind spells
	local empathy = attacker:getBonusesValue({type = "LOTS_EMPATHY"})
	if empathy ~= 0 and not defender:hasBonuses({type = "UNDEAD"}) and not defender:hasBonuses({type = "NON_LIVING"})
		and not defender:hasBonuses({type = "SIEGE_WEAPON"}) and not defender:hasBonuses({type = "MIND_IMMUNITY"}) then
		factor = factor + empathy / 100
	end
	-- LOTS_HATE_EVIL: against creatures of evil towns
	local hate = attacker:getBonusesValue({type = "LOTS_HATE_EVIL"})
	if hate ~= 0 and defender:getCreature():lotsIsEvil() then
		factor = factor + hate / 100
	end
	-- LOTS_AVENGER: against units that attacked one of its allies in this battle
	local avenger = attacker:getBonusesValue({type = "LOTS_AVENGER"})
	if avenger ~= 0 then
		local side = sideNumber(attacker)
		local marks = defender:getBonuses({type = "LOTS_ATTACKED_SIDE"})
		for i = 1, marks:size() do
			if marks:getBonus(i):getVal() == side then
				factor = factor + avenger / 100
				break
			end
		end
	end

	return factor
end

--- LOTS_DANCE: less damage for every hex the unit moved in its last turn (double against shots)
function Script:getLotsDanceFactor(info)
	local hexes = info.defender:getBonusesValue({type = "LOTS_DANCE_HEXES"})
	local perHex = info.defender:getBonusesValue({type = "LOTS_DANCE"})
	if hexes <= 0 or perHex <= 0 then return 0 end
	local multiplier = info.shooting and 2 or 1
	return -math.min(0.9, hexes * perHex * multiplier / 100)
end

--- Fire Resistance from a secondary skill (fire school SPELL_DAMAGE_REDUCTION) also lessens attacks of fire creatures:
--- dragons and units immune to fire (fire elementals, efreets, phoenixes...)
local function isFireSchool(subtype)
	if subtype == nil or subtype == "any" then return false end
	return LIBRARY:getSpellSchoolByName(subtype) == LIBRARY:getSpellSchoolByName("fire")
end

local function isFireCreature(unit)
	if unit:hasBonuses({type = "DRAGON_NATURE"}) then return true end
	local immunities = unit:getBonuses({type = "SPELL_SCHOOL_IMMUNITY"})
	for i = 1, immunities:size() do
		if isFireSchool(immunities:getBonus(i):getSubtype()) then return true end
	end
	return false
end

function Script:getLotsFireResistanceFactor(info)
	local reductions = info.defender:getBonuses({type = "SPELL_DAMAGE_REDUCTION"})
	if reductions:size() == 0 then return 0 end
	local value = 0
	for i = 1, reductions:size() do
		local bonus = reductions:getBonus(i)
		if bonus:getSource() == ENUM.BonusSource.secondarySkill and isFireSchool(bonus:getSubtype()) then
			value = value + bonus:getVal()
		end
	end
	if value <= 0 or not isFireCreature(info.attacker) then return 0 end
	return -math.min(0.9, value / 100)
end

Script:addDamageFactor("getLotsBerserkFactor")
Script:addDamageFactor("getLotsBackstabFactor")
Script:addDamageFactor("getLotsHuntersFactor")
Script:addDamageFactor("getLotsDanceFactor")
Script:addDamageFactor("getLotsFireResistanceFactor")

return Script
