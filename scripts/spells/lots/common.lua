--- Helpers shared by the Legacy of the Silence (LotS) spell effects
local Lots = {}

--- Unit casting the ability, or nil when a hero casts
function Lots.casterUnit(mechanics)
	return mechanics:getUnitCaster()
end

--- Damage roll of a strike of `attacker` at `victim`, as an attack of the unit would deal it
function Lots.rollAttack(server, battle, attacker, victim, ranged)
	local estimation = battle:estimateAttack(attacker, victim, nil, ranged, false).attack
	local low = estimation.damage.min
	local high = math.max(low, estimation.damage.max)
	return server:rngInt(low, high)
end

--- Living units adjacent to `unit`, each once
function Lots.adjacentUnits(battle, unit)
	local result, seen = {}, {}
	local hexes = unit:getSurroundingHexes()
	for i = 1, hexes:size() do
		local other = battle:getUnitByPos(hexes:at(i), true)
		if other and other:isAlive() and other:unitID() ~= unit:unitID() and not seen[other:unitID()] then
			seen[other:unitID()] = true
			table.insert(result, other)
		end
	end
	return result
end

--- Bonus that only marks a unit, added for the rest of the battle
function Lots.marker(type, val)
	return {
		duration   = ENUM.BonusDuration.oneBattle,
		type       = type,
		sourceType = ENUM.BonusSource.other,
		val        = val or 0
	}
end

--- Distance between two hexes, as BattleHex::getDistance computes it
function Lots.distance(a, b)
	local y1, y2 = a:getY(), b:getY()
	local x1 = a:getX() + math.floor(y1 / 2)
	local x2 = b:getX() + math.floor(y2 / 2)
	local dx, dy = x2 - x1, y2 - y1
	if (dx >= 0 and dy >= 0) or (dx < 0 and dy < 0) then
		return math.max(math.abs(dx), math.abs(dy))
	end
	return math.abs(dx) + math.abs(dy)
end

return Lots
