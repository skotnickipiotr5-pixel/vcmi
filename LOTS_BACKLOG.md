# Legacy of the Silence fork: wish list

Ideas from the user, with a first estimate: **mod** = can be done in the `legacy-of-the-silence` mod (JSON/graphics),
**engine** = needs a change in this fork. Done items move to `LOTS_CHANGES.md`.

| # | Idea | Estimate | Notes |
|---|---|---|---|
| 1 | LotS hero screen | engine + mod | In progress (see LOTS_CHANGES.md). |
| 2 | Morale and luck from -5 to +5, 5% per point (bad luck too) | mod | Done in sub-mod `game-rules` (`settings.combat`, dice 20, chances 1..5). |
| 3 | First Aid at Expert: First Aid Tent also raises killed creatures permanently (HoMM5 style) | mod, maybe engine | VCMI's tent casts the `firstAid` spell; its Expert level can probably use heal level `resurrect` + `permanent`. To check. |
| 4 | Keep VCMI's pre-game town/hero selection | – | Nothing to change. |
| 5 | LotS "Quick Combat Battle Options" (quick battle with or without magic) | engine | Need the exact LotS options. |
| 6 | Scouting as in LotS (random joiners, found resources, strong random enemies) | engine | Needs exact LotS rules (chances, values). |
| 7 | Estates as in LotS (extra loot after each won battle) | engine | Needs exact LotS rules. |
| 8 | All LotS adventure map buildings (e.g. Palace of Dreams) | mostly mod | VCMI rewardable objects + LotS graphics; some may need engine features. |
| 9 | War banners for creatures with selectable bonuses, expensive | engine (choice UI) or mod (fixed banners) | VCMI already has creature artifacts. |
| 10 | Advanced classes exactly as in LotS | engine, per ability | Stand-ins listed in `work/classes/class_abilities.md` of the mod tools. |
| 11 | Artifacts exactly as in LotS, with set bonuses | mod + engine | Check what VCMI combined artifacts can do for partial sets. |
| 12 | LotS spells missing in VCMI | mostly mod | Some effects may need engine. |
| 13 | All LotS creature abilities; towns mix VCMI and LotS units | engine, per ability | User will give the per-town list later. |
| 14 | 8th-level dwelling in every town, built in a grail-like slot | mod, maybe engine | Same cost everywhere: 50 000 gold, 60 wood, 60 ore, 30 of each rare resource. One creature, no upgrade. Creatures: as in LotS for Castle, Rampart, Inferno, Necropolis, Dungeon, Stronghold, Fortress, Conflux, Cathedral, Preserve (VCMI town kept, LotS 8th level), Sanctuary (Ostoja), Death Valley, Asylum, Haven, Crypt, Abyss, Ruins, Cetatea, Pavilion, Fairy town (Latawica, abilities as in LotS). Tower: Titan (from LotS Tartarus). Inferno: Cages move into the Kennels upgrade chain (after Cerberi) to free a slot. Check VCMI support for creature level 8 in towns. |
| 18 | Every LotS town building ability available in VCMI, so towns can mix LotS and VCMI buildings | mod + engine | Per town list to come from the user. |
| 15 | Resource silo gives the resource needed by the town's level 7 (exceptions like Tower) | mod | Town building config (`town-tweaks`). |
| 16 | Keep VCMI's AI | – | Nothing to change. |
| 17 | Witch Hut teaches a new skill every month | mod | Rewardable object reset period. To check. |
| 19 | Balance tester: automatic duels between creatures of the same level (e.g. all upgraded town creatures of a level), both sides led by BattleAI, many battles per pair, win-rate table | engine tool (headless) | User 26.12. Proposed: armies of equal gold value, no heroes. Start after the town translations. |

## Towns: user's detailed guidelines (2026-12-11)

- Castle, Rampart: exactly as in VCMI, plus the 8th-level dwelling with the LotS 8th-level creature.
- Tower, Inferno, Necropolis, Dungeon, Stronghold, Fortress, Conflux: identical to the current VCMI version; the only addition is the 8th-level dwelling (plus the tier moves below that free level 8).
- Up to 8 creatures per level (engine change done: `DWELL_LVL_n_UP6/UP7`).
- Stronghold: cyclops (5 versions) and couatls (2) both on level 6, mutually exclusive; level 8 freed for the LotS 8th-level creature.
- Tower: titans and drake golems both on level 7, mutually exclusive; level 8 = LotS Titan (Lord of Titans?) from Tartarus.
- Fortress: level 5 gorgons or trolls (mutually exclusive), level 6 wyverns, level 7 hydras, level 8 LotS creature.
- 8th-level dwelling uses the town's grail graphic. The real Grail can still be built in every town with all its effects; it just adds no second picture (both buildings share the same town-screen image).
- Courtyard (Dwór): level 8 = LotS Tower 8th-level creature, Escaton's Crystal (LotS creature 267).
- Kremlin (Gród): level 8 = Wolot (an existing creature, "already in Alchemia" per the user; find it in the installed mods).
- Cradle (Kolebka): level 8 = Lord of the Stars (existing VCMI creature; find it in the installed mods).
- Glacier (Lodowiec): level 8 = LotS Sea Dragon (Abyss 8th level in LotS, creature 513), renamed Ice Dragon, same stats and abilities, colours shifted to look icy. (Moved here from Tartarus by the user.)
- Abyss (Głębia): level 8 = Deep Worm ("czerwie głębinowe", existing VCMI creature; find it in the installed mods).
- Sanctuary (Ostoja): remove the third versions (second upgrades) of its creatures; keep only base + upgraded. The third versions stay in the game as neutral creatures. Level 8 as in LotS.

## Creatures per tier in other towns (user, 2026-12-11)

Castle, Rampart, Tower, Inferno, Necropolis, Dungeon, Stronghold, Fortress, Conflux and Cove keep their VCMI creatures unchanged (only the level-8 additions and tier moves noted above). Cove: level 8 = LotS Evil Sorceress (creature 509), unchanged from LotS.

- Cathedral (done 2026-12-12, level8 `cathedral` sub, TOWN_LINEUPS in the build script: Couatls/Sextons with LotS stats and abilities, Wrathful Chastener = LotS Chastener as an exclusive alternative upgrade, building dwellingUp2Lvl7): tiers 1-3 as in VCMI; tiers 4-5 as in LotS; tier 6 as in VCMI; tier 7 as in VCMI plus an alternative upgrade that works like the LotS tier 7 (recoloured graphics); level 8 as in LotS.
- Preserve: town 100% as in VCMI; level 8 as in LotS.
- Ruins (done 2026-12-12, level8 `ruins` sub; Gar'kangtua stats to approve; other towns wait until the user has tested the build):
  - tier 1 as in LotS, but its ability can be used only once per battle;
  - tiers 2-3 as in LotS;
  - tiers 4-5 as in VCMI (tier 5 has two creatures to choose from); the Peryton keeps its VCMI place but gets its LotS abilities;
  - tier 6: one creature combining the LotS and VCMI abilities;
  - tier 7: both the LotS and the VCMI version, as alternatives; the second one uses the model of the existing VCMI creature "Kamienni Władcy" (Stone Lords) so the two don't look the same;
  - level 8 as in LotS.
- Abyss (Głębia):
  - tier 1 as in VCMI, but its ability chance drops to 5%;
  - tiers 2-4 as in LotS;
  - tiers 5-6 as in VCMI;
  - tier 7 as in LotS, but the sand fields it creates around itself last only 2 rounds;
  - level 8 = Deep Worm (see above).
- Haven (Przystań, pirate town, not Cove) [done 2026-12-13; Rat Grenadier stats approved, range 8 hexes]:
  - tier 1 as in VCMI (rat model);
  - tier 2: LotS abilities on the rat-man model, plus an alternative upgrade "rat-man bombardier" (model already in VCMI);
  - clarified 2026-12-13: with the "Replace: Haven Alternative T1 and T2" submod of Fixes and Spices (keep it), tier 1 shows as Battle Rats (rats) and tier 2 (havC03 Diver / havC04 Deep One) as Wererat / Wererat Ragers (rat-men). Tier 2 gets the LotS abilities with these models; the Neutral Rats "Rat Grenadier" model becomes an alternative upgrade of the tier-2 Wererat (same cost as the Rager, stats close, table for approval).
  - tiers 3-5 as in VCMI;
  - tier 6: the turtle with LotS abilities, keeping the alternative mage upgrade as in VCMI;
  - tier 7 as in VCMI;
  - level 8 as in LotS.
- Fairy town (Wróżkolandia, LotS "Fairy"):
  - faction-wide ability as in LotS: Cure cast on any Fairy creature also resurrects with the same power;
  - tier 1 as in VCMI, with the dragon icon (not the LotS icon);
  - tier 2 as in VCMI;
  - tier 3: both versions as alternatives - LotS Moon Elk and VCMI Moon/Sun Deer (Księżycowy/Słoneczny Jeleń); one of them uses the deer model from Sanctuary (Ostoja) so they look different;
  - tiers 4-5 as in LotS;
  - tier 6 as in VCMI;
  - tier 7 as in LotS;
  - level 8 = Latawica, working as in LotS.
- Pavilion (done 2026-12-13, level8 `pavilion` sub; Divine Anubis stats to approve):
  - tiers 1-2 as in LotS;
  - tier 3 as in VCMI;
  - tier 4 as in LotS;
  - tier 5 as in LotS, but its "ignores defense" ability is replaced by the ability of the VCMI version;
  - tier 6 as in LotS;
  - tier 7: both the VCMI and the LotS version as alternatives; the alternative upgrade uses the extra VCMI model "Anubiańscy Mistrzowie Ostrzy" (Anubian Blade Masters);
  - level 8 as in LotS.
- Highlands (mod `highlands-town`, Polish "Warownia"; done 2026-12-13, level8 `highlands` sub):
  - tier 1 as in LotS;
  - tier 2 as in VCMI;
  - tier 3 as in LotS;
  - tier 4 as in VCMI;
  - tier 5 as in LotS, plus 100% immunity to fire spells;
  - tier 6 as in VCMI, plus an alternative dwelling (mutually exclusive) that gives the LotS tier 6 creatures with their own LotS model;
  - tier 7 as in VCMI;
  - level 8 as in LotS.
- Tartarus (tiers 1-3 done 2026-12-13, level8 `tartarus` sub; the Uroxes use the Frozen Tower picture):
  - tier 1 as in LotS, abilities and model;
  - tier 2: both versions as alternative dwellings - aurochs ("uroksy") or ice golems;
  - tier 3 as in LotS, but its ability works once per battle and only if the stack has at least 10 creatures;
  - tier 4 as in VCMI;
  - tier 5 as in LotS, abilities and model;
  - tiers 6 and 7 use the models of VCMI's tiers 5 and 6 (moved up one level);
  - level 8 = "lodowi baronowie" (Ice Barons, model of VCMI's tier 7);
  - stats and abilities of tiers 6-8 still to be discussed.
- Death Valley [done 2026-12-13; alternative stats to approve]:
  - tiers 1-3 as in VCMI;
  - tier 4 as in VCMI, plus an alternative upgrade working as in LotS (slightly recoloured);
  - tier 5 as in LotS;
  - tier 6: two alternatives, one as in LotS, one as in VCMI;
  - tier 7: two alternatives, one as in LotS, one as in VCMI;
  - level 8 = the LotS dragon of this town.
- Asylum (Azyl) [done 2026-12-13]:
  - every creature of the faction: morale always neutral and immune to mind spells;
  - tiers 1-2 as in VCMI;
  - tier 3 as in LotS (same model);
  - tier 4 as in LotS, but leaving a clone after moving works at most 2 times per battle;
  - tier 5 as in VCMI;
  - tier 6 as in LotS, plus the spell "Oko grozy" (eye of terror, from the VCMI version); its damage may be lowered later;
  - tier 7 as in LotS;
  - level 8 as in LotS.
- Crypt ("as in VCMI" = as in our current port):
  - tier 1 as now;
  - tier 2 as in LotS;
  - tiers 3-4 as now; Death Mark of the tier-4 upgrade must hit only the attacked unit (fixed 2026-12-12: its spell was mass at Expert level);
  - tier 5 as now;
  - tier 6: the LotS sphinx (retaliation block, as in LotS) plus an alternative version working as now (curse on attack + Tomb Curator), recoloured so the two differ;
  - tier 7 as now;
  - level 8 as in LotS (Dark Lord, creature 512).
- All mods active in the current launcher must work in the fork; inactive ones stay off (the fork uses the same user data folder and mod settings, so this holds automatically; check each new engine change against the preset).
- Heroes-o-pedia: add a full section on the advanced classes (what each class does, how it is reached, its abilities).
- Bleeding: done in the engine by the LotS rules (half the damage of each hit accumulates for 5 rounds, dealt when the unit acts, defending stops it); Cetatea's bleeding creatures use it. Still to do: bleeding creatures of other mods, if any.
- Cetatea (the user calls it "Kasztel") - done 2026-12-12 (level8 `cetatea` sub: Court of Blood with Arbiters/Proxies exclusive with level 7, Infernal Witch on level 8; wolves with LotS stats and abilities in the town-tweaks bleeding part):
  - tier 1 as in LotS;
  - tiers 2-7 as in VCMI;
  - plus an alternative level-7 dwelling (mutually exclusive) with the LotS tier 7 creatures;
  - level 8 as in LotS.
- Grove (Gaj) [done 2026-12-13: Scouts/Assassins on tier 2, VCMI Moon Hunters/Slayers moved to tier 3 as LotS Moon Keepers/Hunters, Dryads out of the town]:
  - tier 1 as in VCMI;
  - tier 2 moved from LotS, with its LotS model;
  - tiers 3-5 as in LotS;
  - tier 6 as in VCMI, with its model;
  - tier 7: the crystal dragon (level 7 in VCMI, level 6 in LotS) stays on level 7 with its VCMI model, but gets its LotS abilities;
  - level 8 as in LotS.
- Sanctuary (Ostoja) creatures [done 2026-12-14]:
  - tiers 1-2 as in VCMI;
  - tiers 3 and 4 swap places to match LotS (LotS: tier 3 "Maid Soldiers" = VCMI's club-wielding bears, tier 4 Martial Artists = VCMI's cultivators): new tier 3 works as in LotS, new tier 4 (cultivators) keeps its own VCMI abilities;
  - tier 5 as in LotS, with the LotS model;
  - tiers 6-7 as in LotS, abilities and models;
  - level 8 as in LotS; third versions become neutral (see above).
- Forge ("Porcz"; the plain Forge, not Forge 2000) [done 2026-12-13]:
  - every creature except tier 1 is non-living;
  - tier 1 as in VCMI plus new ability "Great Shield": the unit and adjacent allies take 30% less ranged damage (adjacent aura: needs a working adjacency limiter, engine);
  - tiers 2-4 as in VCMI; the upgraded Biomutant gets the LotS repair ability;
  - tier 5 as in LotS;
  - tier 6 as in VCMI;
  - tier 7 as in LotS;
  - level 8: left empty for now.
- Farriery (mod `farriery-town`, Polish "Kuźnia"; the user first said "Forge 2000" by mistake - Heavenly Forge 2000 stays disabled):
  - creatures as in VCMI, except tier 5: the Jumpers ("skoczkowie") are removed from the town and replaced by the neutral creature "Daleki" (Daleks?) in its two versions (base + upgrade);
  - level 8: a mechanical dragon named "Hydrauliczny smok" (Hydraulic Dragon); find the existing creature in the installed mods.
  - the Jumpers are removed from the game entirely;
  - the Hydraulic Dragon already exists in one of the installed mods (it was in another town/version before); move it to level 8 of Farriery.
- If a town's hall has no free slot for the 8th-level dwelling, tell the user before changing anything (the user decides what to move, as with Inferno's Cages).
- Nevermore: level 8 = Lord Cieni (Lord of Shadows), an existing VCMI creature; find it in the installed mods.
- Bulwark (HotA, Polish "Warownia" in HotA): level 8 = "Centamuty Łowcy" (Centaur Hunters? centaur-like club wielder, attack/defense 18, damage 36-46, 180 HP, speed 7, ability "Mistrzowski Król"; existing creature, user sent a screenshot); plus an alternative to the Great Shaman's level: Snow Witch and Ice Sorceress (existing VCMI creatures) as an alternative dwelling.
- Factory (HotA): level 8 = "T-Rex" (existing VCMI creature; NOT the similarly named "Tyrannosaurus").

## Alternatives within a level (user, 2026-12-12)

- Two versions of the same creature on one level (e.g. a VCMI and a LotS tier 7) are two alternative upgrades of the same base creature, both from the one upgrade building (the second upgrade's building is an automatic, free building), not exclusive, same cost; stats brought close to each other (table for approval).

## Balance rule

- Level-8 creatures should have roughly balanced stats. Creatures that clearly stand out (e.g. moved up from lower levels) get HP, defense, damage etc. raised to fit their new level. Same for any creature moved between levels in any town. Stats should be similar, not identical: creatures keep their character (one tougher, another faster or harder-hitting). Before applying, show the user a table: creature, old stats, proposed stats, reference values for that level.
- Factory (HotA): couatls and dreadnoughts become mutually exclusive alternatives on level 7 (VCMI currently puts dreadnoughts on level 8); level 8 freed for the T-Rex.

## 8th-level dwellings - status (2026-12-12)
- Done (mod `level8`): Castle, Rampart, Inferno, Necropolis, Dungeon, Conflux (Tears of Ashan 2 layouts), and through the generic engine support: Cathedral, Preserve, Sanctuary (retreat), Grove, Death Valley, Asylum, Pavilion, Cove, Haven, Crypt, Glacier (ark), Ruins, Cetatea, Courtyard, Kremlin (rusVolot), Cradle (cradle_lvl8), Nevermore (shadowLord), Bulwark (centamonthHunter).
- Factory: Couatls / Dreadnoughts are exclusive level-7 alternatives (ids 50/57), T-Rex on level 8. Highlands: Fire Dragons / Amazons-Valkyries exclusive on level 7, Sasquatch on level 8.
- Tartarus: LotS level 5 (Frost/Deadly Spawn), Arachnids level 6, Gelugons level 7, Beelzebub level 8. Building names/pictures of levels 5-7 still the old ones.
- Tower: Cloud Temple (Giants/Titans/Colossi) or Dragon Factory (Drake/Dragon Golems, Dragolems) exclusive on level 7, LotS Titan on level 8. Stronghold: Cyclops Cave or Ziggurat (Couatls) exclusive on level 6, Mega Dragon on level 8. Fortress (Tears of Ashan 2 layout: level 5 Gorgons or Trolls, 6 Wyverns, 7 Hydras): Crypted on level 8. Built on Tears of Ashan 2 without the town-tweaks toa2-tower/-stronghold/-fortress parts (off in the user's launcher).
- Abyss: abKrakken; Fairy: flugel (New Creatures); Farriery: falv7up only. Stats of the VCMI 8th-level creatures still to balance (T-Rex 24/27 250 HP is weak).
- LotS ability animations (user, 2026-12-13): every ability ported from LotS should play its LotS animation where LotS has one (engine: LOTS_ANIMATION + sprites/lotsAbilities/<BONUS>.def). Done for the abilities of 2026-12-13 (Asylum, Death Valley, Forge); still to add for the earlier ones.

- Big list of fixes and new abilities from the user, 2026-12-14: see LOTS_TODO_2026-12-14.md (start on Friday 2026-12-18, together with the remaining towns; one build at the end).

## 25.12.2026 - user's list (do on lots-1.8; mod-only items can also go to 1.7.5)
1. Recruitment screens: some icons still missing - fill in.
2. Cathedral T8 Judges: extra move also when the Judge kills the whole stack outright (now only when the
   enemy drops below 20% HP and is executed).
3. Star Lord (Władca Gwiazd), Zone of Silence: enemies within 2 hexes lose ALL abilities (double attacks,
   no retaliation, everything) except undead / mechanical / plant / non-living status. Remove its extra
   damage when the enemy hero casts.
4. Inferno T8: Mark of Hell (piętno piekieł) does not work - check.
5. Glacier T6 Ice Demons: click an enemy wall in movement range -> the demon walks up (moat neither stops nor
   hurts it) and hits the wall with its claws (melee animation, not a thrown rock).
6. Bulwark T5: Snow Witches as an alternative to the Shamans.
7. Return Ship (summons a hero to town): cost 10000 gold + 5 of each resource.
8. Fairyland T7 Healing Auroras: remove the 2 crystals from the cost.
9. Icons to fix: T-Rexes, new Yeti, new Mammoths (Bulwark) and others.
10. Factory T6 Black Hunters (alt. Bounty Hunters): description shows death stare twice - keep only their
    real ability (the one of the Cove T3 Sea Wolves, works on all units incl. undead).
11. Tartarus T3: the ice barrier should look like in LotS (now Force Field animation).
12. Tartarus: a building gives growth to creatures no longer in that dwelling - fix.
13. Tartarus golems: buff (weak next to the alternative Bismuths) - propose stats first.
14. Ostoja T8: cannot summon the sword - fix. Ostoja T4: first strike only for the upgraded unit.
15. Haven (second pirate town): Battle Rats (T1 upgrade) disease 20%; Veteran Rangers (T2) lose the extra
    retaliation.
16. Grove: remove the duplicated level-3 units (same units, different ids).
17. Death Valley grave beasts: max 5 HP (upgraded too), damage 1-2.
18. Conflux T8 Oracle: weaker summons - one Oracle summons 12 air / 10 water / 8 fire / 6 earth elementals.
19. Dungeon Medusa Warrior: remove the bow from the animation.
20. Necropolis infected zombie: weakness aura (suggested before, missing).

## 25.12.2026 (2) - user's list, continued (all on lots-1.8)
21. Zone of Silence (repeat, precise): every ability of units in range is switched off, except the traits that
    define the unit: mechanical, undead, non-living, plant, dragon (and similar type tags).
22. Castle: Archers' alternative upgrade (Scattered Shot) - remove its ranged retaliation.
23. Castle T3: Assault and Battle Griffins get the extra retaliation like the plain Griffin.
24. Castle: Dragon Slayers 14 Attack / 10 Defense.
25. Castle: Holy Champions 120 HP, damage 15-22, Attack 14, Defense 18.
26. Castle: Justiciars (alt. Cavalier upgrade) speed 8.
27. Rampart T3 Noble Elves: speed 8, damage 4-6, Attack 10, Defense 4.
28. Rampart T5 Ant Shaman: add the plant tag (check).
29. Rampart T8 Forest Queens: damage 35-55.
30. Ruins: the Cave building cannot be clicked on the town screen.
31. Later: a Word document explaining exactly what every unique ability does (e.g. Death Valley T7 Unholy Aura).

## 26.12.2026 - status of the 25.12 list
- Done on lots-1.8: 2, 3/21, 4 (to test), 5 (engine 4ff65d3f4: walk up to the wall + melee animation), 6 (town-tweaks
  bulwark-snow-witch, stats approved for now - abilities to be reworked later), 7, 8, 10, 12-18, 20 (to test), 22-30.
- 9: the icons exist in 1.8; the Fort/hall placeholders are fixed by the engine (lotsHasFrame) - to verify in game.
- 11 done 27.12: the ice barrier uses LotS MTart01-04 (LotS.pac). 19 done 27.12: town-tweaks/toa2-medusa-warrior-no-bow, bow removed frame by frame (lots-mods/toa2-medusa-warrior-no-bow/tools).

## 26.12.2026 - later
- Word document (.docx) with every unit of every town: full stats (attack, defense, damage, health, speed, growth, cost,
  shots) and every ability described exactly - how it works, numbers, triggers, limits. Generate from the mod configs
  (creatures json + bonuses + Lua/script effects), not from the in-game short descriptions.
- Duel balance simulator (row 19 above).
- Polish translation still to do: aom-shenzhou (+aom-relics, started), aom-takamagahara.

## 26.12.2026 - next (before the rest of the list)
- LotS artifacts: go through every ported artifact and make it work exactly as in Legacy, engine changes allowed (e.g. Axe of Dominion summons 2 extra Ballistas). Skip the Dragon Relic (already done its own way).
- (26.12, user order) 1) classes exactly as in Legacy (spec in LOTS_CLASSES_LEGACY.md), 2) Axe of Dominion (+2 Ballistas), 3) LotS artifacts that do not work at all in VCMI (e.g. Beastmaster boots); ask the user when unsure about an artifact; skip Dragon Relic.
- Mystic set (relics): Mark of Dimension Traveler (213, Legacy: summons an extra Commander stack; user chose: at battle start summons a random stack of level 5-7 creatures, count = 2 x hero level, /2 for level 5, /3 for levels 6-7 (approved by the user 26.12)), Mark of the Creator of Space (255: in battle right-click any hex to move the active unit there without using its action - must work as in Legacy), Mark of Time Coordinator (263, effect to read from the user's screenshot); 3 pieces: class becomes Mystic.

## Do wdrożenia po buildzie 57a08d5 (run 51965086913)
- /mnt/user-data/outputs/pending-engine/classes2/ zastępuje classes1 (zawiera też Krytyk/Dodatkowe rzucenie): slots-8/10/12/16 mod.json, content.zip, texts.json, texts-polish.json → advanced-classes.
- Grabież/Łupiestwo/Zdobywca → LOTS_MOVEMENT_PLUNDER 1/2/3; Władca/II/Wielki → LOTS_TOWN_PLUNDER 1/2/3; Siła w liczbie → LOTS_WEEKLY_ARMY_GROWTH 3; Ścieżka wojny → LOTS_WARPATH.
- Uwaga: w Legacy Władca działa tylko dla czystego Poszukiwacza (nie Generał/Kardynał/Feldmarszałek) — w modzie zostawione jak w oknie klas; do decyzji.
- Nie zrobione: Battle Fortune (AC_Goblin_Support, ~21% nagroda po bitwie) — trzeba doczytać ERM.

## Sanktuarium (toa-sanctuary-town, samodzielny mod na ToA2) — 26.12
- mod.json Sanktuarium: depends tears-of-ashan -> tears-of-ashan2, usunięte toa-ashan-menu (kampania może nie być w menu); podmod diplomacy -> tears-of-ashan2.toa-diplomacy-heroes.
- legacy-of-the-silence/mods/sanctuary-compat: kopie podmodów Heroes Memorial (h6, h6 ai-assist, h7) i An's Expansion (transport, warfare, eagle-eye) z id "toa-sanctuary-town:" (oryginały wymagają tears-of-ashan.toa-sanctuary-town).
- Do decyzji: 8. poziom Sanktuarium, polskie tłumaczenie miasta.

## Do wdrożenia po buildzie z LOTS_WALL_BREAKER (be35b57+ / następny)
- /mnt/user-data/outputs/pending-engine/classes3/ (zastępuje classes2): slots mod.json ×4, content.zip, texts ×2, spells/spells.json -> advanced-classes/content/config/lots/classes/spells.json.
- /mnt/user-data/outputs/pending-engine/ballistics/skillTweaks.json -> skill-tweaks/content/config/lots/skillTweaks.json (Ekspert Balistyka: NO_WALL_PENALTY + LOTS_WALL_BREAKER).
- Wioska (Zamek): grafika na ekranie miasta z obrazka użytkownika — ustalić miejsce.
- /mnt/user-data/outputs/pending-engine/artifacts1/content.zip -> artifacts/content.zip (Topór Dominium: 2 balisty; nowy artefakt 213). Wymaga buildu z LOTS_RANDOM_TIER_SUMMON.
- Klasy do zrobienia: Naturalny uzdrowiciel (pierwsza pomoc po bitwie), Koncentracja (przeniesienie wzmocnień), Komunia (przywołania wg terenu), Dewastacja, Instruktor, Marsz forsowny (szansa? — zapytać), Rajd (zionięcie), Zew śmierci: ponowne rzucenie przy ataku na osłabionego; klasy sekretne.
- Artefakt 255 (teleport prawym klikiem w bitwie) — wymaga akcji bitewnej w kliencie i serwerze.

## Tłumaczenia — na potem (user, 26.12)
- Polskie nazwy i opisy umiejętności nowych jednostek Zamku pochodzących z Heroes Memorial (h4/h5/h6/h7), np. Obrońca wiary: Cleave, Enrage, Large Shield są po angielsku. Dodać `texts-polish` / nadpisania opisów bonusów w modzie castle-lineup (generator `lots-mods/castle-lineup-gen.py`). Bez potrzeby nowego buildu.
- Przy okazji sprawdzić pozostałe jednostki Memorial użyte w innych miastach i Sanktuarium (brak polskiego tłumaczenia).

- 27.12: joining/Diplomacy as in HotA done via game settings (see LOTS_CHANGES.md).

## 27.12.2026 - later
- Check: do the Light and Dark Magic skills of the Heroes Memorial mod add new spells? (user question, to answer later)
- Tower: Combat Mage (H5) as an extra upgrade of the Mage, H5 Djinn Vizier as an extra upgrade of the Genie - stats to approve first.
- (27.12) Deploy after the build with lotsHallAlternatives (run 52074995736): /mnt/user-data/outputs/pending-engine/hall-slots/ ->
  castle-peasants content/config/lots/towns/castle-peasants.json and content/data/lotsCastlePeasants/castleHallBg.png
  (Castle hall: Guardhouse/Peasant Huts and Portal of Glory/level-7 alternative share one slot each). Superseded: the engine now arranges every town hall itself (one slot per level); the castle-peasants
  files are optional. Check in game: hall of every town, alternative dwellings on the town screen.
- (27.12) DEPLOY when the PC is back: /mnt/user-data/outputs/pending-deploy/newtowns-level8 -> Mods\legacy-of-the-silence\mods\town-tweaks\mods\newtowns-level8,
  enable "town-tweaks.newtowns-level8" in modSettings (stage it fresh). Generator lots-mods/newtowns8/gen.py (needs /tmp/nt data: re-stage the mods' configs).
  Proposed to the user, not done: stronger abilities for the Bronze Colossus (Atlantis 8th level).

## Dai Viet (the user, 1.01)
- Tier 1 upgraded (Bamboo Villagers): once per battle (min. 30 in the stack) builds a wooden barricade on a chosen hex within its movement range; the barricade has 1 HP per villager, enemies can destroy it by attacking.
- Tier 2 upgraded: Prey Tracking - every hex the chosen enemy moves gives the hunters +3% damage on their next attack, up to +45%.
- Tier 3 upgraded (turtles): Weight of Eternity - anchored: while they do not move, adjacent allies cannot be moved by force and enemies cannot fly over their hex. Deferred Suffering - 40% of the damage taken by adjacent allies is dealt over the next 3 rounds instead.
- Tier 4 (elephants): Breaking the Line - after attacking, the elephant pushes the enemy one hex back and takes its place; if another enemy stack stands behind it, both take extra damage.
- Tier 5 (birds): Sun Trail - while flying the birds leave a shining path; allies moving along it spend no movement, at most 3 hexes per action. Herald of Fate - the birds mark an enemy; if the marked stack is destroyed before the end of the round, the allied unit that killed it may at once move to any free hex within its speed.
- Slots 6 and 7 (Water Spirit, Mountain Spirit, both level 6) become one line: one the upgrade of the other; differentiation proposed by Claude.
- Dragons (slot 8, level-7 stats): Heavenly Edict - once every 3 rounds one law for all units (own army too) until the end of the next round: no retaliation / no flying / no shooting / no moving more than 4 hexes. Lord of the Weather - rain (puddles slow movement), wind (longer flights), fog (shorter effective shooting range).
- DONE (1.01) Heroes-o-pedia: next to the towns a separate entry "Neutral creatures" listing all creatures not assigned to any town (the user, 1.01).
- DONE (1.01) Spell duplicates across all schools — see LOTS_CHANGES.md. Open: AoM Greek "Earthquake" (damage god power) shares its name with the H3 siege Earthquake; rename if the user wants.
- Review levels 5-6 of the other new towns (health and prices against H3), proposal table (the user, 1.01).

## Queue from 1.01 evening (the user)
- Sanctuary (toa-sanctuary-town): Bushi Jinja leaves the 8th level; 8th level = the H7 Kraken (memorial h7NeutralKraken, 8th-level stats). Level 5: Snow Maiden / Yuki-onna hidden; Ocean Guard -> Depth Guard and Prophet Yoseikan -> Saru No (memorial H7) as two alternative dwellings. Level 7: three alternatives - Kirin line, Bushi Jinja -> Umi no Kami (the user: Umi no Kami is Bushi's upgrade), Unagi -> Denki Unagi. Duplicates (Wanizame L1, Kappa Shoya L2): the memorial version as an alternative upgrade of the town base, recoloured; the memorial bases hidden. Every town unit has the SANCTUARY (Ashan Naga) bonus. Stats of the H7 units fitted to the town's levels - table for approval first.
- Preserve (rezerwat): the LotS Preserve units of levels 2-7 as alternative units of those levels.
- 8th levels of the new towns look weak: list their abilities, propose stronger ones (original ones). Unchanged (the user): Wasp Queen, Bronze Colossus, Qiongqi, Citadel T-Rex. Rat King: summons temporary rats (Haven / Neutral Rats model), splitting already there. Proposals for Nidhogg, Mictlantecuhtli, Leviathan, Hydra, Seiryu, Xingtian, Xel Colossus await approval; Devourer: 'dostanie' or 'zostanie'?
- Level 7 of the new towns: gold cost at most 5000 (e.g. Norse Frost Giants 6400 -> 5000), stats a bit lower. Exceptions: the Farriery Juggernauts and one upgrade of the Quartz Dragons (the user's "Gal" town).
- "Drednoty" (recruit window 10000 gold + 5 crystal, two portraits): both versions mechanical - which town? (Farriery L7 = Mechanical/Hydraulic Dragons, already mechanical; Forge Juggernaut/Dreadnought already mechanical + living; HotA Factory ones mechanical in HotA.)
