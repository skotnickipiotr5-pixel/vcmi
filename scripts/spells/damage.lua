local Base = require("spells/unitEffect")
local BattleLog = require("battleLog")
local Script = setmetatable({}, {__index = Base})
Script.__index = Script

--- LotS: LOTS_SPELL_SCHOOL_HEAL - a damage spell of that school heals (and raises) the unit instead
function Script:lotsSchoolHeals(mechanics, unit)
	local spell = mechanics:getSpell()
	local heals = false
	unit:getBonuses({type = "LOTS_SPELL_SCHOOL_HEAL"}):filter(function(b)
		local sub = b:getSubtype()
		if sub == "any" then heals = true return false end
		for _, school in ipairs(spell:getSchools()) do
			if LIBRARY:getSpellSchoolByName(sub) == school then heals = true end
		end
		return false
	end)
	return heals
end

function Script:isReceptive(mechanics, unit)
	if self:lotsSchoolHeals(mechanics, unit) then return true end
	local spell = mechanics:getSpell()
	if spell:isMagical() then
		if unit:getBonusesValue({type = "SPELL_DAMAGE_REDUCTION", subtype = "any"}) >= 100 then
			return false
		end
	end
	local reductions = unit:getBonuses({type = "SPELL_DAMAGE_REDUCTION"})
	for _, school in ipairs(spell:getSchools()) do
		-- the subtype of each names a school, and telling apart the school it names from the "any"
		-- that covers all of them is not something the filter can ask for
		local matching = reductions:filter(function(b)
			local sub = b:getSubtype()
			if sub == "any" then return false end
			return LIBRARY:getSpellSchoolByName(sub) == school
		end)

		if matching:totalValue() >= 100 then
			return false
		end
	end
	return Base.isReceptive(self, mechanics, unit)
end

function Script:damageForTarget(targetIndex, mechanics, unit)
	local base
	if self.killByPercentage then
		local toKill = math.floor(unit:getCount() * mechanics:getEffectValue() / 100)
		base = toKill * unit:getMaxHealth()
	elseif self.killByCount then
		base = mechanics:getEffectValue() * unit:getMaxHealth()
	elseif (self.lotsShotPercent or 0) > 0 then
		-- LotS: Scattered Shot - a part of the caster's own ranged damage against this target (average roll)
		local shooter = mechanics:getUnitCaster()
		base = 0
		if shooter then
			local estimation = mechanics:getBattle():estimateAttack(shooter, unit, nil, true, false).attack
			base = math.floor((estimation.damage.min + estimation.damage.max) / 2 * self.lotsShotPercent / 100)
		end
	else
		base = mechanics:adjustEffectValue(unit)
	end
	local chainLength = self.chainLength or 0
	if chainLength > 1 and targetIndex > 0 then
		base = math.floor((self.chainFactor ^ targetIndex) * base)
	end
	return base
end

function Script:getHealthChange(mechanics, spellTarget)
	local result = { hpDelta = 0, unitsDelta = 0 }
	for i, dest in ipairs(spellTarget) do
		local unit = dest.unit
		if unit and unit:isAlive() then
			local amount = self:damageForTarget(i - 1, mechanics, unit)
			local copy = unit:copy()
			local hpBefore    = copy:getAvailableHealth()
			local countBefore = copy:getCount()
			copy:damage(amount)
			result.hpDelta    = result.hpDelta    - (hpBefore    - copy:getAvailableHealth())
			result.unitsDelta = result.unitsDelta - (countBefore - copy:getCount())
		end
	end
	return result
end

function Script:apply(mechanics, server, target)
	local battle   = mechanics:getBattle()
	local describe = server:describeChanges()
	local firstUnit, totalDamage, totalKilled, multiple = nil, 0, 0, false

	local shared = {} -- LotS: LOTS_SHARE_DAMAGE, damage taken over by adjacent guards
	local sharedOrder = {}
	for i, dest in ipairs(target) do
		local unit = dest.unit
		if unit and unit:isAlive() and self:lotsSchoolHeals(mechanics, unit) then
			local healedHP, resurrected = server:healUnit(battle, unit, math.max(0, mechanics:getEffectValue()), ENUM.HealLevel.resurrect, ENUM.HealPower.permanent)
			if healedHP > 0 then
				server:appendLog(battle, {
					append         = { "vcmi.lotsBattle.schoolHeal" },
					replaceStrings = { unit:getCreature():getNameTextID(unit:getCount()) },
					replaceNumbers = { healedHP, resurrected }
				})
			end
		elseif unit and unit:isAlive() then
			local amount = self:damageForTarget(i - 1, mechanics, unit)
			if amount > 0 then
				local Lots = require("spells/lots/common")
				for _, guard in ipairs(Lots.adjacentUnits(battle, unit)) do
					if guard:getSide() == unit:getSide() and guard:hasBonuses({type = "LOTS_SHARE_DAMAGE"}) then
						local part = math.floor(amount * math.min(100, guard:getBonusesValue({type = "LOTS_SHARE_DAMAGE"})) / 100)
						if part > 0 then
							if not shared[guard:unitID()] then
								shared[guard:unitID()] = 0
								table.insert(sharedOrder, guard:unitID())
							end
							shared[guard:unitID()] = shared[guard:unitID()] + part
							amount = amount - part
						end
						break
					end
				end
			end
			local dmg, killed = server:damageUnit(battle, unit, amount)
			-- LotS: LOTS_PROPHECY_MARK (Atlantis Oracles) - the prophecy comes true when the unit has lost 20% of its health
			local doomed = battle:getUnitByID(unit:unitID())
			if doomed and doomed:isAlive() and doomed:hasBonuses({type = "LOTS_PROPHECY_MARK"}) then
				local marked = doomed:getBonusesValue({type = "LOTS_PROPHECY_MARK"})
				if marked > 0 and doomed:getAvailableHealth() * 100 <= marked * 80 then
					server:removeUnitBonuses(battle, doomed, doomed:getBonuses({type = "LOTS_PROPHECY_MARK"}))
					server:damageUnit(battle, doomed, math.max(1, math.floor(marked / 10)))
				end
			end
			-- LotS: LOTS_SPELL_ABSORB (Orichalcum Guards) - part of the spell damage is stored for the next melee attack
			if dmg > 0 and unit:isAlive() and unit:hasBonuses({type = "LOTS_SPELL_ABSORB"}) then
				local stored = math.floor(dmg * math.min(100, unit:getBonusesValue({type = "LOTS_SPELL_ABSORB"})) / 100)
				if stored > 0 then
					server:addUnitBonus(battle, unit, {
						type = "LOTS_SPELL_ABSORB_STORED", val = stored, duration = ENUM.BonusDuration.oneBattle,
						sourceType = ENUM.BonusSource.other,
						stacking = "lotsAbsorb" .. tostring(unit:getBonusesValue({type = "LOTS_SPELL_ABSORB_STORED"})) .. "_" .. tostring(stored)
					}, true)
				end
			end
			if describe then
				if firstUnit then multiple = true else firstUnit = unit end
				totalDamage = totalDamage + dmg
				totalKilled = totalKilled + killed
			end
		end
	end

	for _, id in ipairs(sharedOrder) do
		local guard = battle:getUnitByID(id)
		if guard and guard:isAlive() then
			server:damageUnit(battle, guard, shared[id])
		end
	end

	if describe and firstUnit and totalDamage > 0 then
		self:describeEffect(server, battle, mechanics, firstUnit, totalKilled, totalDamage, multiple)
	end
end

function Script:describeEffect(server, battle, mechanics, firstUnit, kills, damage, multiple)
	local spell    = mechanics:getSpell()
	local spellKey = spell:getJsonKey()

	if spellKey:find("deathStare") and not multiple then
		local casterNameID = mechanics:getCasterNameTextID()
		if kills > 1 then
			server:appendLog(battle, {
				append         = { "core.genrltxt.119" },
				replaceStrings = { firstUnit:getCreature():getNameTextID(0), casterNameID },
				replaceNumbers = { kills }
			})
		else
			server:appendLog(battle, {
				append         = { "core.genrltxt.118" },
				replaceStrings = { firstUnit:getCreature():getNameTextID(1), casterNameID }
			})
		end

	elseif spellKey:find("accurateShot") and not multiple then
		local textID = mechanics:getPluralFormTextID(
			"vcmi.battleWindow.accurateShot.resultDescription", kills)
		server:appendLog(battle, {
			append         = { textID },
			replaceStrings = { firstUnit:getCreature():getNameTextID(kills) },
			replaceNumbers = { kills }
		})

	elseif spellKey:find("thunderbolt") and not multiple then
		server:appendLog(battle, {
			append         = { "core.genrltxt.367" },
			replaceStrings = { firstUnit:getCreature():getNameTextID(0) }
		})
		server:appendLog(battle, {
			append         = { "core.genrltxt.343" },
			replaceNumbers = { damage }
		})

	else
		-- an area spell kills creatures of several stacks, so the log names none of them
		BattleLog.spellDamage(server, battle, spell, not multiple and firstUnit or nil, damage, kills)
	end
end

return Script
