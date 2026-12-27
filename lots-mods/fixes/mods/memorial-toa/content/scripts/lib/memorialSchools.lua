--- memorialSchools: the Light and Dark spell schools and the demon marker, with or without Tears of Ashan.
---
--- Without Tears of Ashan the memorial uses its own schools (heroes-memorial:lightSchool / darkSchool) and marker (heroes-memorial:MEMORIAL_DEMONIC).
--- With it, the compat-tears-of-ashan submods move the memorial's spells and creatures to the schools and marker of Tears of Ashan.
--- Scripts therefore look at both; an id of a mod that is not loaded is skipped.
---
---   M.ids(school)               subtypes to look up for a school ("lightSchool" / "darkSchool"; other names are returned unchanged)
---   M.has(unit, type, school)   whether the unit has such a bonus for that school
---   M.sum(unit, type, school)   total value of such bonuses for that school
---   M.demonic(unit)             demon marker of either mod

local M = {}
local OWN, TOA = "heroes-memorial:spellSchool.", "tears-of-ashan2:spellSchool."
local TOA_NAME = { lightSchool = "01lightSchool", darkSchool = "02darkSchool" }
local cache = {}
local toa = nil

--- Is Tears of Ashan loaded (one of its spells can be found)
function M.toaLoaded()
	if toa == nil then
		local ok, s = pcall(function() return LIBRARY:getSpellByName("tears-of-ashan2:holyWord") end)
		toa = ok and s ~= nil
	end
	return toa
end

function M.ids(school)
	if cache[school] then return cache[school] end
	local short = string.gsub(string.gsub(tostring(school), "^.*:", ""), "^spellSchool%.", "")
	if short == "01lightSchool" then short = "lightSchool" elseif short == "02darkSchool" then short = "darkSchool" end
	local out
	if TOA_NAME[short] == nil then out = { school }
	else
		out = { OWN .. short }
		if M.toaLoaded() then out[2] = TOA .. TOA_NAME[short] end
	end
	cache[school] = out
	return out
end

function M.has(unit, bonusType, school)
	for _, id in ipairs(M.ids(school)) do
		local ok, r = pcall(function() return unit:hasBonuses({ type = bonusType, subtype = id }) end)
		if ok and r then return true end
	end
	return false
end

function M.sum(unit, bonusType, school)
	local total = 0
	for _, id in ipairs(M.ids(school)) do
		local ok, v = pcall(function() return unit:getBonusesValue({ type = bonusType, subtype = id }) end)
		if ok and v then total = total + v end
	end
	return total
end

function M.demonic(unit)
	local ok, r = pcall(function() return unit:hasBonuses({ type = "heroes-memorial:MEMORIAL_DEMONIC" }) end)
	if ok and r then return true end
	if not M.toaLoaded() then return false end
	ok, r = pcall(function() return unit:hasBonuses({ type = "tears-of-ashan2:DEMONIC" }) end)
	return ok and r == true
end

return M
