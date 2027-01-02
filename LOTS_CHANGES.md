# Legacy of the Silence fork: list of changes

This fork of VCMI adds Legacy of the Silence (LotS) features that a mod cannot add on its own.
Every change is a separate commit, so it can be moved onto a new VCMI release one at a time.
Content (graphics, creatures, texts of the LotS mod) stays in the `legacy-of-the-silence` mod, not here.

| Change | Files | Used by | Notes for updating |
|---|---|---|---|
| CI builds only Windows x64 on `lots-*` branches | `.github/workflows/github.yml` | – | Re-apply by hand if the workflow changes. |
| LotS hero screen layout | `client/windows/CHeroWindow.*`, `client/windows/LotsHeroWindowExtras.*`, `client/widgets/MiscWidgets.*` (flag `showValueLabel`), `Mods/vcmi/Content/config/translations/lots/*`, `Mods/vcmi/mod.json` | `legacy-of-the-silence` mod, sub-mod `interface` (supplies `lotsHeroWindow/background`, `bonusTable`, `classTable`) | Active only when the image `lotsHeroWindow/background` exists, otherwise the stock window is shown. Reads class points from the hidden `lotsClassWarrior/Mage/Adventurer` counters and class texts from the class luck markers of the advanced-classes mod. |
| Up to 8 creatures per town level (was 6) | `lib/constants/EntityIdentifiers.h` | `town-tweaks` (Stronghold cyclops + couatls on level 6, Tower titan + drake golem on level 7) | New dwelling building ids: `DWELL_LVL_n_UP6` = 999+n, `DWELL_LVL_n_UP7` = 1009+n (n = 1..8). A town must define every dwelling id of a level up to the last one used. |
| Estates and Scouting as in LotS (3 levels: Basic/Advanced/Expert = LotS Basic/Expert/Grandmaster) | `lib/lots/LotsSkillRules.*`, `lib/mapObjects/CGResource.*` (pile bonus), `server/battles/BattleResultProcessor.cpp` (battle loot), `server/LotsScouting.cpp`, `server/CGameHandler.*` (step hook), translations | always on; daily Estates gold is set by the mod (`game-rules`) | Estates: 11% resources / 22% gold after every won battle, bigger resource piles from Advanced. Scouting: random event on plain steps (spell points, gold, resources, creatures, morale, luck, experience, movement, reveal, artifact, spell, primary skill with a spyglass). Scouting fights (human players): yes/no dialog, monsters placed next to the hero, LotS strength formula, 3/4 chance of +1 primary skill on victory, monsters removed after the battle. Specialist / Pendant of Second Sight raise the chance; Wisdom needed for level 3-4 spells. Not ported: mithril, Adventurer class set. |

## LotS hero screen

- Specialty icon right of the name; no specialty/experience boxes.
- Row of six boxes: attack, defense, power, knowledge, morale, luck (value under each).
- Spell points with the orb icon.
- Three icons: experience and level (click), bonus table (left click: window, right click: popup),
  class (left click: current class, right click: class points table).
- Ten secondary skill slots, scroll bar when the hero knows more.
- No commander button; the five misc artifact slots are placed in the LotS grid.

## 8th-level growth limit
- Creatures of level 8 and above grow by at most 1 per week in towns, whatever buildings the town has (citadel, castle, grail, external dwellings, Statue of Legion). The town growth tooltip shows the limit as its own line.
- The weekly growth bonuses ("week of …", double growth) also cannot raise it above 1. Creatures not recruited stay in the dwelling as usual.
- Code: `LOTS_TOP_LEVEL` / `LOTS_TOP_LEVEL_GROWTH` in `lib/mapObjects/CGTownInstance.h`, `CGTownInstance::getGrowthInfo`, `NewTurnProcessor::generateTownGrowth`.

## Missing creature animation times
- A creature with no `animationTime` in its mod got a walk time of 0, so its flying movement never ended and the battle hung (found with an 8th-level creature). Missing or zero times now fall back to walk 1.0, attack 1.0, idle 10.0 (`CCreatureHandler::loadJsonAnimation`).

## 8th-level dwellings in any town
- A building can have `"lotsRequiresAllDwellings": true`. It then requires the castle and, for every lower creature level, any dwelling of that level, so alternative dwellings added by any mod count too. The requirement is generated after loading (`CTownHandler::lotsFinalizeTopLevelDwellings`).
- A town that has an 8th-level dwelling (`dwellingLvl8`) but no slot for it in the hall layout gets one: at the end of the last row if it has room, otherwise of the third row, otherwise of any row with room.
- A town that has no town-screen picture for that dwelling draws it in place of the grail, one layer above it.
- A town whose hall icons have no frame for that dwelling shows the grail icon with the creature's small portrait (hall, build window, fort window).
- Together these let a mod add an 8th-level dwelling to any town with only the creature, the building's name and cost, and the flag.
- Hall backgrounds with frames painted for the original layout: when the hall gets one more slot for the 8th-level dwelling, the window draws the frames of the nearest row with the same number of slots of the same background over that row. The row and its source row are stored as `lotsHallRowFixed` / `lotsHallRowSource` in the town's client info.

## Broken rewardable town buildings do not stop a map from loading
- A rewardable town building whose config cannot be loaded (seen: `hota.bulwark:special2` patched by Tears of Ashan 2 with a skill of the inactive mod Tears of Ashan) used to stop every map with that town from loading. Now the error is logged and the building only gives no reward (`CGTownInstance::initializeConfigurableBuildings`).

## Spell effect `core:lotsVolley` (LotS)

- New files `lib/spells/effects/LotsVolley.{h,cpp}`, registered in `Registry.cpp`, listed in `lib/CMakeLists.txt`.
- The casting unit fires `shots` (default 5) ranged attacks at random enemy units; one unit can be hit several times. Each shot deals the damage of a normal shot of the caster at that unit (luck and retaliation do not apply); hits on one unit are summed.
- It is a unit effect, so the player aims it at an enemy like any creature spell; the chosen unit only confirms the cast.
- `config/schemas/spell.json` accepts the effect and its `shots` field.
- Used by the Rampart 8th-level Queen of the Forest as her second firing mode.

## Aura descriptions (LotS)

- `lib/CBonusTypeHandler.cpp` `bonusToString`: a bonus with a propagator (an aura) that has its own `description` shows that text in the creature window instead of the generic text of its bonus type ("PLACEHOLDER" is ignored). Used for the Thunderlord's "allies are immune to Chain Lightning".

## Ignored hits: LOTS_HIT_SHIELD (LotS)

- New bonus types at the end of `BonusEnum.h` (and in `config/bonuses.json`): `LOTS_HIT_SHIELD` (val: hits per battle that deal no damage), `LOTS_HIT_SHIELD_DEFEND` (val: charges given back when the unit defends), `LOTS_HIT_SHIELD_USED` (hidden, internal: used charges; negative values give charges back).
- `server/battles/BattleActionProcessor.cpp`: `lotsAbsorbHit` (called in `applyBattleEffects`) sets the damage of an attack to 0 while charges are left, adds one used charge (SetStackEffect) and writes a battle log line (`vcmi.lotsBattle.hitShield`); `doDefendAction` gives back charges.
- Texts in `Mods/vcmi/Content/config/translations/lots/{english,polish}.json`.
- Used by the Fortress 8th-level Crypted (3 hits, 2 charges back per defend).

## Negative damage reduction (LotS)

- `lib/battle/DamageCalculator.cpp`: a negative defence factor (e.g. `GENERAL_DAMAGE_REDUCTION` -25) is allowed and means extra damage taken. Used by the Inferno 8th-level Lord of Hell's Mark of Hell (+25% damage taken for 3 turns).

## core:lotsVolley area mode

- `"area": true`: every enemy unit in the area of the spell takes one shot of the caster (allies are never hit). Used by the Conflux 8th-level Oracle (any hex, radius 3).

## Clone when hit: LOTS_HIT_CLONE (LotS)

- New bonus types `LOTS_HIT_CLONE` and `LOTS_HIT_CLONE_USED` (hidden) at the end of `BonusEnum.h` and in `config/bonuses.json`.
- `BattleActionProcessor::lotsHitClone`, called at the end of `doAttackAction` and `doShootAction` for the attacked unit: once per turn (tag bonus for 1 turn), if the unit survived, it teleports to a random free hex and a clone (dies from any damage, summoned) appears where it stood. Battle log line `vcmi.lotsBattle.hitClone`.
- Used by the Cove 8th-level Evil Sorceress.

## Spell surge: LOTS_SPELL_EMPOWER (LotS)

- New bonus type `LOTS_SPELL_EMPOWER` (end of `BonusEnum.h`, `config/bonuses.json`).
- `BattleActionProcessor::lotsSpellEmpower`, called after every hero spell (`doHeroSpellAction`): every living unit with the bonus regenerates (top creature back to full health, `BattleTriggerEffect` HP_REGENERATION) and gets `GENERAL_DAMAGE_PREMY` val% until its next own attack (not cumulative).
- Used by the Farriery 8th-level Hydraulic Dragon (abilities of the LotS Naga Tank).

## After-attack abilities (LotS)

- New bonus types (end of `BonusEnum.h`, `config/bonuses.json`, texts in `translations/lots`): `LOTS_EXECUTE`, `LOTS_EXTRA_TURN` (hidden), `LOTS_ALLIED_VOLLEY`, `LOTS_RAISE_KILLED`, `LOTS_RANDOM_EXTRA_TARGETS`, `LOTS_NO_RETALIATION_AFTER_HIT`, `LOTS_IGNORES_RETALIATION_BLOCK`.
- `BattleActionProcessor::lotsAfterAttack`, called after the attack sequence of `doAttackAction` and `doShootAction`:
  - allied volley (Moon Slayer): all allied shooters shoot the target;
  - random extra targets (Chaos Blader): attacks val other random enemy stacks, no retaliation;
  - execution (Judge): a target left with val% or less of its starting count dies, the attacker gets `LOTS_EXTRA_TURN`;
  - raise killed (Spectral Dragon): a target annihilated by the attack rises on the attacker's side with its count before the attack (summoned);
  - no retaliation after hit (Sasquatch): the target gets `NO_RETALIATION` for 1 turn.
- `BattleFlowProcessor::onActionMade`: a unit with `LOTS_EXTRA_TURN` loses the tag and acts again.
- `LOTS_IGNORES_RETALIATION_BLOCK` (Sasquatch): the defender retaliates even against `BLOCKS_RETALIATION` (server and damage estimation).
- A unit with `RANGED_RETALIATION` that is not a shooter (Chaos Blader) answers a shot with a melee-type strike from afar (`doShootAction`).

## Summons and nature magic (LotS)

- `core:summon` gets `"atTarget": true`: the creatures appear next to the chosen hex (`Summon.{h,cpp}`, `config/schemas/spell.json`).
- `LOTS_SUMMONS_JOIN_ATTACK` (subtype creature): in `lotsAfterAttack`, all allied stacks of that creature strike the target too (Sword Saint and its Spirit Swords).
- `LOTS_RANDOM_SPELL_AFTER_SHOT` (subtype spell, val level): `lotsRandomSpellAfterShot` (end of `doShootAction`) casts one of these spells, chosen at random, at the target (Druid Lord).

## Berserk fury, charm, self-cast timed effects (LotS)

- `LOTS_BERSERK_DAMAGE` (`DamageCalculator::getAttackLotsBerserkFactor`): +val% damage while the unit has `ATTACKS_NEAREST_CREATURE` (Gynosphinx).
- `core:timed` gets `"self": true`: the effect works on the casting unit (`Timed::transformTarget`), used for the Gynosphinx's own berserk.
- `LOTS_CHARM` (val %, addInfo flat): in `lotsAfterAttack`, an attacked enemy with total health up to own total health * val% + addInfo is hypnotized for 2 turns (Arcana's charm, on the Fairy 8th level).

## Spell effect `core:lotsPull` (LotS)

- New files `lib/spells/effects/LotsPull.{h,cpp}` (registered, in `lib/CMakeLists.txt` and the spell schema): the chosen enemy unit is teleported to the free hex nearest to the hex in front of the casting unit, which then deals it the damage of its melee attack (no retaliation). Used by the Tartarus 8th-level Beelzebub.

## Per-battle spell limit, guardian shield (LotS)

- `LOTS_SPELL_CASTS_LIMIT` (subtype spell, val) and hidden `LOTS_SPELL_CASTS_USED`: `BattleSpellMechanics::canBeCast` refuses a creature cast of that spell once used val times; `doUnitSpellAction` counts the casts. Lets one creature have an unlimited ability and a once-per-battle spell (Beelzebub: Pull unlimited, Summon Gelugon once).
- `LOTS_SHIELD_FROM_DAMAGE` (val %) and `LOTS_SHIELD` (shield points, one bonus kept by `lotsSetShield`): the damage the unit's attacks deal is added to its shield (`applyBattleEffects`); `lotsAbsorbHit` takes attack damage off the shield first, with a battle log line `vcmi.lotsBattle.shieldAbsorb`.
- New spell effect `core:lotsShieldTransfer` (`lib/spells/effects/LotsShieldTransfer.{h,cpp}`): the caster gives all its shield points to the chosen allied unit (Thetis, cast without losing the turn).

## Spell effect `core:lotsThrow` (LotS)

- New files `lib/spells/effects/LotsThrow.{h,cpp}` (registered, `lib/CMakeLists.txt`, spell schema): two aims like Teleport (an allied single-hex unit next to the caster, then the hex of an enemy unit); the ally lands next to the enemy and deals it its melee damage + `bonus`% (default 25), without retaliation. Siege weapons and two-hex units cannot be thrown.
- `client/battle/BattleActionsController.cpp`: a creature spell whose identifier ends with `lotsThrowAlly` is aimed in two steps like Teleport.
- Used by the Kremlin 8th-level Volot.

## Star absorber: LOTS_STAR_ABSORB (LotS)

- `BattleActionProcessor::lotsStarAbsorb` (after every hero spell, `doHeroSpellAction`): each living unit of the other side with the bonus gets back one spell cast (not above its normal number; `CAmmo::use(-1)` + RESET_STATE) and `GENERAL_DAMAGE_PREMY` +val% for the battle; battle log line `vcmi.lotsBattle.starAbsorb`. Used by the Cradle 8th-level Lord of the Stars.

## Trample and runes (LotS)

- `LOTS_TRAMPLE` (val %): `doAttackAction` remembers the path of the charge; `lotsTrample` deals val% of the attacker's damage to every enemy stack next to that path (not the target), battle log `vcmi.lotsBattle.trample`.
- `LOTS_RUNE` + new spell effect `core:lotsRuneCycle` (`lib/spells/effects/LotsRuneCycle.{h,cpp}`): each cast switches the caster to the next rune (Frost -> Fire -> Stone -> Frost), with its bonuses as spell effects until the next switch: Frost - attacks slow the target by 2 for 2 turns (`lotsAfterAttack`); Fire - +30% damage, -5 Defense; Stone - +50% Defense, -2 Speed. `bonusToString` shows the rune's own description.
- Used by the Bulwark 8th-level Centamonth Hunter.

## T-Rex and Deep Worm abilities (LotS)

- New bonus types `LOTS_SWALLOW`, `LOTS_TAIL_SWIPE`, `LOTS_HUNGER` (addInfo = cap), `LOTS_BURROW_EMERGE`, `LOTS_ACID_BLOOD` (addInfo = Defense lost), `LOTS_SPAWN_ON_DEATH` (subtype creature, val %); `BonusCustomSource::lotsHunger` (-10).
- Burrow: adjacent enemies take val% of the damage, each with addInfo% chance of no retaliation for a turn; the spell of the bonus subtype is shown as the animation (BattleSpellCast, not an active cast).
- `BattleActionProcessor`: helpers `lotsPartialDamage`, `lotsInjure`, `lotsLog`; `lotsMeleeAfterAttack` (end of `doAttackAction`: swallow, tail swipe, acid blood); `lotsBurrowEmerge` (after the move in `doWalkAction` and `doAttackAction`); `lotsHunger` (an attacked unit, `applyBattleEffects`); spawn on death in `lotsAfterAttack`.
- `core:timed` gets `"aroundCaster": N`: all enemy units within N hexes of the caster (T-Rex's Roar).

## Precision shot, blizzard, resonance (LotS)

- `LOTS_PRECISION_KILL` (val %): `lotsPrecisionShot` (end of `doShootAction`) kills count*val/100 more target creatures (remainder by chance) - Master Hunter (Ruins).
- New spell effect `core:lotsMarkHex` (`lib/spells/effects/LotsMarkHex.{h,cpp}`): the caster remembers the chosen hex in hidden `LOTS_MARKED_HEX`. `LOTS_STORM_ON_ACTION` (subtype spell, val level): `lotsStormOnAction` (in `makeBattleActionImpl`, after walk, attack, shot or defence) casts the spell at the marked hex - Ice Dragon (Glacier).
- `LOTS_JOINS_ALLY_ATTACKS`: in `lotsAfterAttack`, allied units with it shoot the target of any attacking ally - Philosopher's Stone (Courtyard).

## Shadow dodge: LOTS_EVADE (LotS)

- `LOTS_EVADE` (val %): in `lotsAbsorbHit`, an attack on the unit deals no damage with val% chance (battle log `vcmi.lotsBattle.evade`). Used by the Nevermore 8th-level Shadow Lord.

## Bleeding by the LotS rules (LotS)

- New built-in bonus types `LOTS_BLEEDING` (val = accumulated bleeding), `LOTS_BLOODLESS`, `LOTS_FLESH_MARK` (the Cetatea town-tweaks part used to define these three itself; now it only configures them), `LOTS_INFLICT_BLEED` (val %), `LOTS_DOUBLE_ATTACK_BLEEDING`, `LOTS_STRIKE_ALL_BLEEDING` (val %), `LOTS_CHAIN_ATTACK` (val jumps), `LOTS_BLEED_FIRE`; `BonusCustomSource::lotsBleed` (-11).
- `lotsAddBleed` / `lotsClearBleed`: every hit of a unit with `LOTS_INFLICT_BLEED` adds val% of the damage to the target's bleeding (living units or units with `LOTS_FLESH_MARK`, never `LOTS_BLOODLESS`), refreshed to 5 turns, with -1 morale.
- `makeBattleActionImpl`: when a bleeding unit moves, attacks, shoots or casts, it takes the whole accumulated bleeding and the bleeding ends; defending ends it without damage (LotS).
- `doAttackAction`: `LOTS_DOUBLE_ATTACK_BLEEDING` - one more attack against a bleeding target (Dire Wolf). `lotsAfterAttack`: chain attack, burning blood, strike all bleeding (Infernal Witch, Demon Rider, Arbiter, Proxy).

## Rewardable: forget a secondary skill (`lotsForgetSkill`)

`lib/rewardable/Info.cpp`, `config/schemas/rewardable.json`: a rewardable object or town building can have
`"lotsForgetSkill": { "message": ... }`. It adds one reward per secondary skill in the game (from every mod):
the hero must have the skill, and gets it removed. With `"selectMode": "selectPlayer"` the player picks which
skill to forget. Used by the LotS Torture Room in Cetatea (level8 `cetatea` sub-mod), in place of
Zamolxes' Treasure.

## Cathedral and Ruins creature abilities (2026-12-12)

`server/battles/BattleActionProcessor.cpp`, `lib/bonuses/BonusEnum.h`, `config/bonuses.json`:
- `LOTS_STORE_DAMAGE` (val%): part of the damage taken is stored (`LOTS_STORED_DAMAGE`) and added to the next melee strike (Bloody Couatl).
- `LOTS_DISPEL_ON_SHOT` (subtype spell): shots remove that spell's effects from the target (Cantor: Anti-Magic).
- `LOTS_CHASTEN` (subtype = mark spell) / `LOTS_CHASTENED`: the marked enemy also takes this unit's damage after its melee attacks; casting the mark again moves it (one marked enemy).
- `LOTS_POINT_BLANK` (val%): extra damage when shooting within 4 hexes (Tracker Hunter).
- `LOTS_STONE_SKIN` (val% on defend) / `LOTS_STONE_STORED`: physical damage is stored and taken after the unit's next walk, attack, shot or creature spell, val% of it after defending (Walking Stones, Gar'kangtua).
- `LOTS_GROUNDS_TARGET` / `LOTS_GROUNDED`: melee hits take the flying ability for the battle; grounded units walk (`ReachabilityInfo`, `CBattleInfoCallback`, server move, client cursor).
- `LOTS_SWAMP_ON_HIT` (val, subtype spell): after its melee attack the spell (a sand swamp obstacle) is cast on val random free hexes next to the target (Peryton).
- Spell effect `core:lotsSwampStep` (`lib/spells/effects/LotsSwampStep.*`): the caster moves to a chosen free hex holding an obstacle of one of the `swamps` spells (Wendigo).

## Abyss creature abilities (2026-12-13)

- `LOTS_ABSORB_ADJACENT`: physical damage dealt to an adjacent ally is taken by this unit instead (Crabs).
- `LOTS_ACT_TWICE` / `LOTS_ACTED_TWICE`: a second action each round after a move, attack, shot or creature spell (Hippocampus; `BattleFlowProcessor::onActionMade`).
- `LOTS_JOIN_ADJACENT_SHOT`: when an adjacent ally shoots, this unit shoots the same target (Aurelias).
- `LOTS_SHOOT_ON_MOVE` (subtype = designate spell) / `LOTS_DESIGNATED`: after a move without attack, shoots the designated or a random enemy (Storm Aurelia).
- `LOTS_SWAMP_AROUND_START` / `LOTS_SWAMP_AROUND_MOVE` (subtype spell): a swamp spell on the free hexes around the unit at battle start (`BattleFlowProcessor::onTacticsEnded`) or after its move/attack (Sea Snake, Aphroditois). `lotsCastAround` is shared with `LOTS_SWAMP_ON_HIT`.

## Building: random resources each day (`lotsRandomResource`)

`CBuilding::lotsRandomResource` (town building JSON `"lotsRandomResource": N`, schema `townBuilding.json`): the town's owner
gets N random resources (wood, mercury, ore, sulfur, crystal or gems) each day (`NewTurnProcessor::generatePlayerIncome`).
Used by the LotS Seashell Pile of the Abyss.

## Building: summon a hero (`lotsSummonHero`)
- `lib/entities/building/CBuilding.h`, `CTownHandler.cpp`, `config/schemas/townBuilding.json`: building flag `"lotsSummonHero": true`.
- `client/windows/CCastleInterface.cpp`: clicking such a building opens a list of the player's heroes (not on a boat, not garrisoned, not already in the town); the chosen one is teleported into the town. The town must have no visiting hero.
- `lib/callback/CCallback.*`: `teleportHero` takes an optional `source`; source 2 = LotS summon.
- `server/CGameHandler.cpp` (`teleportHero`): checks for source 2 (owner, building, empty visiting slot, no boat, no garrison) and moves the hero like the Castle Gate.

## Bonus: `LOTS_MIN_LUCK`
- `lib/BasicTypes.cpp` (`luckValAndBonusList`): luck is never lower than `val`, also where luck is disabled (cursed ground). Used for the Leprechauns (Fairy).

## Fix: subtypes of LotS bonuses
- `lib/json/JsonBonus.cpp` (`loadBonusSubtype`): the LotS bonuses that take a spell (LOTS_BURROW_EMERGE, LOTS_CHASTEN, LOTS_DISPEL_ON_SHOT, LOTS_SHOOT_ON_MOVE, LOTS_SPELL_CASTS_LIMIT/USED, LOTS_STORM_ON_ACTION, LOTS_SWAMP_AROUND_MOVE/START, LOTS_SWAMP_ON_HIT, LOTS_RANDOM_SPELL_AFTER_SHOT) or a creature (LOTS_SPAWN_ON_DEATH, LOTS_SUMMONS_JOIN_ATTACK) as subtype read it now; before, the subtype was dropped ("does not supports subtypes") and the server crashed on spell -1 (Deep Worm).
- `server/battles/BattleActionProcessor.cpp`, `BattleFlowProcessor.cpp`: an invalid spell or creature subtype is skipped instead of being used.

## Fix: Torture Room options on every rewardable object
- `lib/rewardable/Info.cpp`: `lotsForgetSkill` was read with `operator[]`, which added the key to every rewardable object, so each of them (map objects and town buildings, e.g. the Magic Coral) offered "forget a skill" options. It is now read only when the object has it.

## Pavilion, Highlands, Tartarus abilities (2026-12-13)
- `lib/bonuses/BonusEnum.h`, `config/bonuses.json`, `lib/json/JsonBonus.cpp` (subtypes), translations: new bonuses
  - `LOTS_RUNE_OF_FLAME` / `LOTS_FLAME_RUNE_MARK` (Einherjar): its attack marks the target for 2 rounds (val per creature); an enemy hitting the marked unit damages the units around it.
  - `LOTS_RUNE_OF_LIGHTNING` / `LOTS_LIGHTNING_RUNE_MARK` (Rune Priests): the same, the extra damage goes to the marked unit.
  - `LOTS_ANUBIS_MARK` / `LOTS_ANUBIS_MARKED` (Divine Anubis, creature subtype): a marked stack annihilated by its enemies rises as that creature (by health) on their side.
  - `LOTS_ALLY_SPELL_ON_SHOT` (Priestesses, spell subtype): after a shot, val% chance to cast the spell on every ally.
  - `LOTS_BLOCK_ROW_SHOOTING` (Sphinxes): enemies within val rows cannot shoot (`CBattleInfoCallback::battleCanShoot`).
  - `LOTS_GUARD_STANCE` (Mountain Guard): +val defense from the start of combat (`BattleFlowProcessor::onTacticsEnded`, custom source `lotsGuard` -14) until the unit attacks.
  - `LOTS_DEFEND_BLOCK` / `LOTS_BLOCK_NEXT_ATTACK` (Bizmoth): after defending, the next attack deals no damage (`doDefendAction`, `lotsAbsorbHit`).
  - `LOTS_SPELL_WHEN_HIT` (Owls, spell subtype): when hit, casts the spell on itself.
  - `LOTS_TELEPORT_TO_SHOOTER` (Silence): when shot, moves next to the shooter.
  - `LOTS_ACT_AGAIN_WHEN_WHIPPED` (Ammuts, spell subtype): when an ally casts that spell on it (Whip), it acts at once (`BattleFlowProcessor::onActionMade`).
  - `LOTS_SPELL_MIN_COUNT` (Ice Furies, spell subtype): the spell needs a stack of at least val creatures (`BattleSpellMechanics`).
- Town hall: `"lotsHallRowFrames": {"row": sourceRow}` (0-based) draws more rows with the frames of another background row (`CTown::ClientInfo::lotsHallRowCopies`, `CHallInterface`, schema `faction.json`).
- `LOTS_WHIP_STRIKE` (Whipper, Overseer; spell subtype): casting the spell (Whip), the unit first walks up to the allied target (`CBattleInfoCallback::lotsApproachHex`: a hex next to it reachable this turn; the spell can't be cast at an ally it can't reach, `BattleSpellMechanics::canBeCastAt`) and strikes it without damage (`BattleAttack` with 0 damage, `doUnitSpellAction`), then the spell works.
- `lib/spells/effects/LotsThrow.cpp`: with `LOTS_WHIP_STRIKE` for the throw spell, the Volot doesn't need the ally next to it: it walks up to it (reachable this turn), swings at it without damage, then throws it.
- `LOTS_HARDEN` (val %) / internal `LOTS_HARDENED`: in `lotsAbsorbHit`, every hit taken cuts the damage of further hits in the same round by val% more (up to 100%); battle log `vcmi.lotsBattle.harden` / `hardenCut`. Grove crystal dragons (LotS Sapphire / Emerald Dragon ability).

## Asylum (LotS): LOTS_LONG_SHOT, LOTS_MOVE_CLONE, LOTS_REVENGE, LOTS_RESISTANCE_DRAIN, LOTS_ECHO_HERO_SPELL

- `LOTS_LONG_SHOT` (val %): shots deal +val% damage per hex of distance (Phantom Hunters, 5%).
- `LOTS_MOVE_CLONE` (val = limit per battle, 0 none) / internal `LOTS_MOVE_CLONE_USED`: after a walk or walk-and-attack, `lotsMoveClone` puts a clone (dies from any damage) on the hex the unit left (Apparitions, 2 per battle).
- `LOTS_REVENGE` (val %) / internal `LOTS_REVENGE_TARGET` (unit id + 1): the unit remembers the last enemy that hit it and deals +val% damage to it (Nightmares, 100%).
- `LOTS_RESISTANCE_DRAIN` (val points): `CStack::magicResistance` subtracts the strongest adjacent enemy drain (Night / Shadow Mages, 40 / 80).
- `LOTS_ECHO_HERO_SPELL`: after a hero spell, `lotsEchoHeroSpell` casts it again from every such allied unit (expert, `AbilityCaster`, power from `CREATURE_SPELL_POWER`); not Teleport or Clone.

## Death Valley (LotS): LOTS_DEATH_MARK, LOTS_CORPSE_EXPLOSION, LOTS_SUMMON_WHEN_HIT

- `LOTS_DEATH_MARK` (val rounds) / `LOTS_DEATH_MARKED` (val %): its shots mark the target; melee attackers from the other side heal (resurrecting) 50% of the damage they deal to it (Necromancers on the Death Valley witch models).
- `LOTS_CORPSE_EXPLOSION` (val %): in `lotsAfterAttack`, an enemy stack annihilated by the unit's attack deals val% of its health (count before the attack x max HP) to the units of its side next to it (Blood Reaper, alternative upgrade of the Reapers).
- `LOTS_SUMMON_WHEN_HIT` (creature subtype, val = summoned per 100 own creatures): when hit, one random bonus of the type summons its creatures on the nearest free hex (Spectral Golem, alternative upgrade of the Bone Golems). Creature subtype parsed in `JsonBonus`.
- `LOTS_DESTROY_CORPSES` / internal `LOTS_CORPSE_DESTROYED`: an enemy stack annihilated by the unit's attack gets the mark; `Heal::isValidTarget` refuses marked dead units (no resurrection or Animate Dead). Blood Reaper (explosion lowered to 25% by the user).

## Forge (LotS): LOTS_ARROW_SHIELD_AURA, LOTS_BOMBARD, LOTS_ROW_BOMBARD

- `LOTS_ARROW_SHIELD_AURA` (val %): shots at the unit or at an ally next to it deal val% less damage (Forge tier 1 Great Shield, 30%).
- `LOTS_BOMBARD` (val per creature): after a shot, `lotsBombard` deals val x count to enemies within 2 hexes of the target (Stingers / Demolishers, 10).
- `LOTS_ROW_BOMBARD` (val per creature, addInfo rows above/below): after a melee attack, val x count to enemies in the target's row(s) (Dreadnought line / Juggernaut three lines, 30).

## LotS ability animations: LOTS_ANIMATION

- `lotsAnimation(battle, unit, ability, hex)` sends a `BattleTriggerEffect` with effect `LOTS_ANIMATION` (val = the ability's bonus type, additionalInfo = hex + 1); the game state ignores it, the client (`BattleEffectsController`) plays `sprites/lotsAbilities/<BONUS_TYPE>.def` (and the sound of the same name, if any) when a mod provides it.
- Used for LOTS_EVADE, LOTS_REVENGE, LOTS_CORPSE_EXPLOSION, LOTS_SUMMON_WHEN_HIT, LOTS_ECHO_HERO_SPELL, LOTS_BOMBARD, LOTS_ROW_BOMBARD; the level8 mod ships the LotS effect defs under these names.

## Haven (LotS): LOTS_DOUBLE_RETALIATION

- `LOTS_DOUBLE_RETALIATION`: after its retaliation (also a first-strike one) the unit strikes the attacker a second time (`lotsDoubleRetaliation`, as a counter: no retaliation back). Dragon Turtle, together with UNLIMITED_RETALIATIONS; Giant Turtle gets ADDITIONAL_RETALIATION 1. Divers / Deep Ones: speed doubled in a swamp (STACKS_SPEED 100% with a terrain limiter). Rat Grenadier (Neutral Rats Demo graphics, copied) is an alternative upgrade of the Diver.

## Sanctuary / Ostoja (LotS): LOTS_SUNDER, LOTS_ROUND_SPELL_ALLIES, LOTS_ATTACK_SPELL_ENEMIES

- `LOTS_SUNDER` (val): in `lotsAfterAttack` the target loses val Defense until the end of the battle, cumulative (one PRIMARY_SKILL bonus with the custom source `lotsSunder` (-15), replaced by the sum). Mace Soldiers (Dhuta, now tier 3): 2 / 4.
- `LOTS_ROUND_SPELL_ALLIES` (spell subtype, val = level): at the start of every round (`BattleFlowProcessor::startNextRound`) the unit casts each such spell on every adjacent ally (Blue / White Dragons: Anti-Magic, Prayer, Haste).
- `LOTS_ATTACK_SPELL_ENEMIES` (spell subtype, val = level): after its attack, the spells on every enemy next to it (White Dragon: Curse, Weakness, Slow). Both parsed as spell subtypes in `JsonBonus`, both with LotS animations (`LOTS_ANIMATION`).

## Batch 2026-12-18: enemy spells, invisible units, bug fixes
- AI: on the user's machine `combatEnemyAI` changed StupidAI -> BattleAI (StupidAI never casts spells).
- `client/battle/BattleInterface.cpp` (`waitForAnimations`): staged animations that never got their event are run instead of dropped (units added by abilities stayed invisible).
- Server: an empty `StacksInjured` after units are added by LotS abilities (clones, golem summons, corpse removal), as VCMI's Transmutation does, so the client fades them in.
- Clones: Evil Sorceress clone lasts 5 turns, Mrzonka (move) clone lasts until damaged (CLONE marker bonus).
- LOTS_SUMMON_WHEN_HIT: the summons appear on a free hex next to the golem.
- LOTS_DESTROY_CORPSES: the destroyed corpse is removed from the battlefield.
- `LotsThrow`: two-click throw also with a non-adjacent ally (whip walk-up); clicking a hex next to an enemy throws from that side.
- LOTS_BURROW_EMERGE: each stunned unit gets an animation and its own log line.
- LOTS_SWAMP_AROUND_MOVE: not in the tactics phase.
- `LotsShieldTransfer`: battle log line with the points given (diagnosis of the Thetis transfer).
- Mod: Blood Reaper 2-hex and retaliated; Ocean Worm retaliated; Colossus immune to its own lightning; Leprechauns +1 LUCK (Leprechaun min. luck 2); Divine Anubis marks by hand (free ability "Mark of Anubis").

## Batch 2026-12-18 (2): unit changes from the list
- New bonus LOTS_SPELL_SCHOOL_HEAL (subtype spell school): damage spells of that school heal and resurrect the unit by their unreduced damage instead (`lib/spells/effects/Damage.cpp`, also counted as a valid target). Shiny Salamander.
- New bonus LOTS_PLANT: marker of plant units (the fire/water modifiers are hidden SPELL_DAMAGE_REDUCTION bonuses).
- Mod: Salamander only immune to fire damage; plants (Dendroids, Mandrakes, Vines, Treebeard, Kremlin trees, Cetatea evil trees); Elder Dragon no spell damage; Wererat Rager disease 20%; Storm Aurelia without the storm volley; Phantom Hunter without full-range shot; Shade/Banshee 20% evade; Spectral Golem 200 HP; Grave Beast without Rotting Bite; Kremlin upgraded Leshiy/Baba Yaga +10 HP; Cradle tier 2 upgrade renamed.
- LOTS_ATTACK_ANIMATION (internal value of a LOTS_ANIMATION trigger): the client plays the unit's melee attack at another unit. Used by the thrown ally (`LotsThrow`) and the Beelzebub pull (`LotsPull`); their prayer animation removed from the mod.
- LOTS_SUMMON_WHEN_HIT: the summoning animation plays first, on the hex where the units appear.
- Mod: ability spells get icons (frames of the original SpellInt by a similar spell); Spectral Golem 2-hex.
- LOTS_MOVE_CLONE: no clone in the tactics phase.
- ENCHANTED also triggers in the first round (an effect cast at the battle start with 1 turn has expired by then): Preserve wolves' Pack from round 1.

## Batch 2026-12-19: new abilities (engine)
- LOTS_BACKSTAB (DamageCalculator, as VULNERABLE_FROM_BACK sees "from back"): Grove Scout / Assassin +50%.
- LOTS_GIANT_SLAYER (vs 2-hex), LOTS_HUNT_MOVED (vs units with LOTS_MOVED_THIS_ROUND, given after a move that changed the hex), LOTS_HORNED_IMPETUS (charge >= 3 hexes: +val% damage and ignores val% Defense), LOTS_AVENGER (vs units with LOTS_ATTACKED_SIDE of the attacker's side), LOTS_LONE_PREDATOR (+val Attack without adjacent allies): `DamageCalculator`.
- `lotsAfterAttackMore` (after melee and shots): LOTS_ATTACKED_SIDE marks, LOTS_SPEED_WHEN_SHOT (+Speed 2 turns, custom source lotsBurst), LOTS_RAGE_WHEN_ATTACKED (+Speed for the battle, once), LOTS_STEAL_SPEED (melee, -val/+val Speed for the battle, custom source lotsSpeedTheft), LOTS_KNOCKBACK (shot, val% chance, 1-hex target teleported to the free neighbour farthest from the shooter).
- LOTS_RANDOM_MODULE (BattleFlowProcessor::startNextRound): every round +3*val Attack, +3*val Defense or +2*val Speed for the round (custom source lotsModule), with a battle log line.
- Mod: Grand Elf knockback 10%; Orc Berserker giant slayer 100% + fury 2; Assault Griffin avenger 20% + burst 2 (retaliated); Black Gorgon impetus 20 (no jousting); ToA2 Fire Hound hunt 50%; Frost / Deadly Spawn steal 2 Speed; White Tiger lone predator 3; Daleks random module (x1 / x2, no life drain); Giant Crab binds the attacked unit (spell Bind).
- LOTS_MOAT_WALKER (19.12, item 72): the moat does not stop the unit (ReachabilityInfo::Parameters::ignoreMoat -> getStoppers, canAttackFrom, handleObstacleTriggersForUnit; the moat hurts it once per walk). Mod: town-tweaks/ark-ice-demons (Ark Ice Demons: moat walker, immune to moat triggers and Water, +50% Fire). The melee wall attack of item 72 is still to do.
- (19.12) Wild Mammoth (item 107): LOTS_DEFEND_GROWTH (doDefendAction: +val Defense for the battle per Defend, bonuses of source OTHER add up), LOTS_GUARDIAN_STRIKE (lotsGuardianStrike after a melee action attack: every ally next to both the target and the attacker strikes the attacker, as a retaliation-type attack, no limit), LOTS_SHARE_DAMAGE (applyBattleEffects and spell Damage: the first adjacent ally with it takes val% of the damage). Mod: town-tweaks/bulwark-wild-mammoth (dwellingUp2Lvl6, Ark Mammoth model, 1100 g, 15/16, 140 HP, 15-21, speed 6, 2 hexes).
- (19.12) LOTS_HATE_EVIL (DamageCalculator: +val% against creatures whose faction is EVIL; Cathedral Evil Hunter 50%, town-tweaks/cathedral-evil-hunter, item 56) and LOTS_PLUNDER (BattleResultProcessor: after a won battle val gold per unit of the stack in the winner's army; ToA2 Swashbuckler 10, item 80).
- (19.12) Batch: LOTS_WEAKNESS_AURA (Zombie, item 20: adjacent enemies -2 Att/Def, DamageCalculator), LOTS_SHIELD_WALL (Druzhinnik, item 47: adjacent allies +5 Def, itself +5 per adjacent ally), LOTS_EMPATHY (Empaths, item 75: +20% vs living, not mind-immune), LOTS_SHELL_HARDEN (Xuanwu, item 78: +5 Def per attack taken until its next turn), LOTS_DANCE + LOTS_DANCE_HEXES (Elf Wardancer, item 113: per hex moved -5% melee / -10% ranged damage taken until its next turn, max 90%; triple attack). Crypted: defending restores 1 charge (item 29). Ancient Yeti (item 108, config only: town-tweaks/bulwark-ancient-yeti, HotA runes).
- (19.12) LOTS_PINCERS (Giant Crab: after its melee hit, the crab and the target get BIND_EFFECT naming each other, source lotsPincers; the existing unbind check frees a unit when the other is dead or not adjacent). LOTS_REGEN_RESURRECT (Trolls, item 27: HP_REGENERATION heals with RESURRECT, BattleFlowProcessor::getNextStack). Mega Dragon breath 3 hexes (MULTIHEX_UNIT_ATTACK FF, FFF; item 23). Elf Wardancer: THREE_HEADED_ATTACK instead of extra attacks. Neutral Enormous Crab hidden.
- (19.12) T-Rex swallow removes the corpse (item 44).
- (19.12) LOTS_CURE_RESURRECT (Heal effect: Cure on a unit with it heals with RESURRECT/PERMANENT): all Fairy creatures and the Latawica (backlog: Fairy faction ability).
- (19.12) Fairy town per the plan: tier 3 VCMI Moon/Sun Deer or (exclusive dwelling lotsDwellingLvl3E) LotS Moon/Sun Elks with the Sanctuary deer models; tiers 4/5/7 LotS Nymphs, Sybils, Irises. New: LOTS_ROUND_SUMMON (BattleFlowProcessor::startNextRound, every addInfo rounds summons subtype creatures, val% of count), LOTS_STEAL_BUFFS (lotsAfterAttackMore: positive spell effects of the target move to the attacker), LOTS_RETALIATE_SHOOTERS (shot within its movement range: strikes back with a retaliation-type attack).
- (19.12) Return Ship (lotsSummonHero): once per day for each town (LOTS_SUMMONED_TODAY, ONE_DAY player bonus with the town id); a lotsSummonHero Shipyard needs no water. Fairy: tier 3 Moon Elk as an alternative upgrade (Sun Elk abilities), tier 7 Iris -> Aurora (LotS) / Healing Aurora (VCMI, expert Cure), all three summon deer.
- (19.12) core:lotsDevour (spell effect, LotsDevour.cpp): Olgoi-Khorkhoi goes (teleport) to a corpse within its movement range, the corpse disappears, LOTS_DEVOUR_STRIKES (UNTIL_OWN_ATTACK, val 2) adds strikes to its next attack; client plays its SPECIAL_UP group (no cast animation for this spell). Item 45.
- (19.12) LOTS_FATE_ARROW (+ internal LOTS_FATE_ARROW_READY): every second shot ignores val% of the target's Defense (Noble Elf, item 10). LOTS_CHAMPION_CHARGE (Justiciar, item 8: with TWO_HEX_ATTACK_BREATH the units behind take val% damage; a 2-hex target attacked head-on is hit a second time at val%). LOTS_EXECUTIONER (+val% against units below half of their starting count) and LOTS_FIRST_HIT_GUARD (+ internal LOTS_FIRST_HIT_TAKEN, N_TURNS 1: the first attack on the unit each round deals val% less) for Horus (item 115). LOTS_DRAGON_MORALE (Dragonslayer, item 6: +val morale for the battle when the enemy has a DRAGON_NATURE unit, given at battle start). Fix: LOTS_REGEN_RESURRECT heal() takes an lvalue (MSVC C2664).
- (19.12) Mod (town-tweaks subs, hand-built): castle-alternatives (Dragonslayer lvl 4 alt, The Lost Tales model, dwellingUp4Lvl4; Holy Champion lvl 6 alt, Wrath of the Creators model, jousting 5, Healing Hands = spell lotsHealingHands heal 100/unit + dispel negative, 3 casts, dwellingUp3Lvl6; Marksman with the WotC Crossbowman model; Justiciar: no attack reduction, Champion Charge 50), rampart-noble-elf (Noble Elf lvl 3 alt, WotC model, 12/6, 5-8, one shot, Arrow of Fate 50, dwellingUp3Lvl3), tower-battle-mage (Battle Mage with The Lost Tales Great Enchanter model). Items 3, 4, 6, 7, 8, 10 done (need the new build).
- (19.12) Pavilion tier 6 (item 115): the New Monsters Pack Horus / Divine Horus (Pavilion Pharaoh) patched to level 6 (stats approved), flying, only Executioner 50/100 and Vigilance 25/50 (old abilities removed, the user); exclusive Shrine of Falcons (lotsDwellingLvl6H / UpLvl6H, Sphinx Barracks costs) in the Sphinx Barracks' place on the town screen (the map dwelling sprite enlarged), hall: 4th place of row 3. Olgoi-Khorkhoi no longer summons Larvae.
- (19.12) core:damage "lotsShotPercent": the damage is that % of the casting unit's own (average) shot at each target; spell lotsScatterShot (toa2-fixes) for the ToA2 Bowman: Fireball area, 50% (item 5).
- (19.12) courtyard-pacifism (town-tweaks, item 13): Pacifism keeps no attacks / no shooting, drops no-retaliation and the forced movement, adds GENERAL_ATTACK_REDUCTION 50 (its retaliations deal half).
- (19.12) LOTS_APPROACH_CAST (spell subtype): before casting, the unit walks up to the target like LOTS_WHIP_STRIKE, without the strike (Holy Champion's Healing Hands, the user).
- (20.12) LOTS_CAST_USES_SHOT (spell subtype): the creature spell needs a shot and a free shooter (not blocked) and uses one shot (Bowman's Scattered Shot, the user).
- (20.12) LOTS_SHIP_SPEED: +val% speed (STACKS_SPEED from the unit's speed, ONE_BATTLE) at battle start on the ship / ship_to_ship battlefields; Seaman and Swashbuckler 100 (item 79). fortress-damsel-fly-model (town-tweaks, item 25): Damsel Fly with the WotC Chaotic Dragon Fly model.
- (20.12) Obstacle effect "lotsBehindTarget": the obstacle goes on the hex behind the target in the direction from the casting unit next to it (diagonal attacks too; past a 2-hex target); Suzaku's fire wall (toa2-suzaku-firewall) uses it, optional (item 30).
- (20.12) core:lotsVolley "cross": the area is an X (the 4 diagonal lines) from the chosen hex to the battlefield edges; the Oracle's Strike uses it (item 31, part 1). Fix: the Suzaku hex-behind stops at the battlefield edge (cloneInDirection without validation wraps to the next row).
- (20.12) core:lotsVolley "damagePercent" (Scattered Shot 50: the shot's damage with distance, walls and the target's Defense, halved). LOTS_SPELL_CASTS_LIMIT with an addInfo group: casting one spell of the group counts as a cast of every spell of that group (Oracle: 4 summons, 2 per battle in all). Scattered Shot and Designate Target are nonMagical + ignoreImmunity (nobody resists or is immune: a mechanic, not a spell; the user).
- (20.12) LOTS_DEVOUR_ON_ATTACK (Olgoi-Khorkhoi, val 2): a melee attack from a hex with a corpse eats it at once (corpse destroyed, devour animation) and adds val strikes to that attack; the lotsDevour spell stays for eating without an enemy (takes the turn). LOTS_FLEE_WHEN_SHOT (Pacifism): after a ranged attack the target moves to the reachable hex farthest from the shooter.
- (20.12) core:lotsVolley "friendlyFire" (area mode hits allies too, not the shooter): Scattered Shot. Designate Target: the Bombardier's crosshair (LotS meffect271) as the spell animation and its frame as the icon (assets/spellIcons).
- (20.12) LOTS_PIERCING_SHOT: a shot also hits the hex right behind the target on the line of the shot (the neighbour with the largest step along the shooter->target direction, past a 2-hex target), any unit there (friendlyCreaturePositions of getPotentiallyShootableHexes); melee unchanged. Musketeer (Courtyard tier 4) and the new Factory tier 6 alternative.
- (20.12) town-tweaks factory-black-hunter: Black Hunter (lotsBlackHunter), alternative upgrade of the Gunslinger, model of the black Bounty Hunter of the Unofficial Factory (factory-creatures stel.def), 1100 g, 18/14, 45 HP, 13-22, speed 8; one ranged retaliation per round (no UNLIMITED_RETALIATIONS), first strike ranged, Piercing Shot, Accurate Shot (Sea Dog DEATH_STARE 3/2, hota.cove:spell.accurateShot); dwellingUp2Lvl6 Black Saloon (auto). courtyard-musketeer: Piercing Shot.
- (20.12) core:lotsDevourAlly (Mega Dragon, with LOTS_APPROACH_CAST): walks up to a living ally (not a war machine), the ally vanishes for good (LOTS_CORPSE_DESTROYED + REMOVE) and the caster heals by its whole health, RESURRECT/PERMANENT (like Sacrifice).
- (20.12) LOTS_CAST_ADJACENT (spell subtype): a location creature spell only at a hex next to the caster; Ice Demons (ark-ice-demons) strike the enemy walls in melee with spell lotsWallStrike (core:catapult, 1 hit) (item 72). LOTS_STEAL_FLIGHT (Deadly Spawn): grounds the target for the battle and the attacker gains FLYING (item 93). Row bombard animation = the Forge SP_INJURY burst (item 63, 140; tools/assets/abilityAnims). Heroes-o-pedia: nameless spells hidden (item 12). Retreat tier 4: Cultivator first strike; Sword Cultivator no shooting, Disarm (-30% Attack 2 turns, spell after attack).
- (20.12) LOTS_SILENCE_ZONE (Lord of the Stars, 2): enemies within val hexes cast no spells before/after attack, no death stare / acid breath, and no creature spells (CBattleInfoCallback::lotsIsSilenced).
- (20.12) Cradle: LOTS_ILL_OMEN (Ancient Harbinger, 2): attacked enemies LOTS_OMENED for val turns - morale and luck capped at 0 (AFactionMember). LOTS_LAMENT (Dark Mourner, 10, addInfo 50): a whole unit dying within 3 hexes: +val% GENERAL_DAMAGE_PREMY for the battle up to addInfo, adjacent enemies -1 morale for 1 turn (processed after every action, LOTS_LAMENTED marks). LOTS_MOON_PHASES (Moon Reaper): marker per round (round % 4): NEW ignores 30% Defense, CRESCENT drains 20% of damage (resurrecting), FULL +30% damage, WANING adjacent enemies deal 20% less.
- (20.12) LOTS_BARRAGE (Farriery soldiers): once per round a free shot at an enemy that ended its move (walk, or the approach of an attack - before it strikes) next to an ally within 2 hexes of the soldiers. LOTS_HEAT_UP (Forge Pyros, 10, addInfo 30/50): LOTS_HEAT grows by val after every turn with an attack (walk+attack, shot), reset by walk/defend/spell; +LOTS_HEAT% damage (not in retaliation). LOTS_PURGE (Farriery Incinerator 0 / Purifier 1, addInfo 50): attacks remove one random / all positive spells, +addInfo% against undead, non-living and plants.
- (20.12) LOTS_ADAPTATION (Cyber Dead 5 / Cyber Zombie 10, addInfo 50): every attack of a given enemy unit gives val% resistance to its next attacks, up to 50% (LOTS_ADAPTED markers with the attacker's id). FIX: JsonBonus addInfo of LOTS_* types (a number / a list of numbers) was not being read - toNumber() returned 0 (affected among others: Heating Up limit, Lament, Purification, Oracle limit groups, Hunger, Emergence).
- (20.12) Courtyard: Alchemy secondary skill (town-tweaks sub courtyard-alchemy, files also in lots-mods/). Potion level = Alchemy level (First Aid no longer affects potions). 11 potions: none - Regeneration, Poison, Transmutation (enemy -10..25% att/def); basic - +Dragon, Fury (+2..4 speed, unlimited retaliations), Blood (life drain 15..30%); advanced - +Toughness, Stoneskin (level spell immunity 1-3/4, +3..6 def), Precision (shooters: no distance/wall penalty, +10..20% ranged); expert - +Ethereal, Clear Mind (dispel negative, mind/petrify immunity, morale). Advanced/expert: +1 round of potion duration, cart +50% HP. Expert: LOTS_EXTRA_POTION - +1 cast per round for potions only (non-potion spells keep the normal limit, counted from usedSpellsHistory of the round). Stronger: Poison 20-50%, Toughness 25-50% HP / 15-30% dmg, Ethereal 20-35%, Dragon +10% dmg from advanced.
- (20.12) Alchemy: "special" (not in witch huts/universities/random rewards), CGHeroInstance::canLearnSkill lets special skills through when the class has a chance for them; Courtyard classes 10, others 0.
- (20.12) Philosopher's Stone (level8, Courtyard tier 8): own icons on the Courtyard background (tools/assets/creatureIcons, the tool copies them over the LotS icons).
- (20.12) Potion mana costs: Regeneration/Poison 2, Transmutation 3, Dragon/Fury 5, Blood 6, Toughness/Precision 8, Stoneskin 9, Ethereal/Clear Mind 12.
- (20.12) Ability icons (item 50): sub legacy-of-the-silence.ability-icons (content.zip) - 146 LOTS_* abilities get icons (graphics.icon) from The Lost Tales / TOA2 / Courtyard / Tartarus / Abyss / VCMI extras icons; mapping in lots-mods/ability-icons-gen.py. Alchemy class points (Warrior 1, Mage 2, Adventurer 8/8/10) in advanced-classes.compat-courtyard-alchemy.
- (20.12) Item 97: artillery-retreat-golden-lion, artillery-abyss-harpoon (full Ballista package), artillery-farriery-mortar (manual control, extra shots, damage cap, no distance penalty; double damage from Farriery itself).
- (20.12) Item 99, LotS artifacts batch 1 (engine): LOTS_ART_SPELL (spells at battle start / every round, own/enemy, all/random N/first-acting enemy), LOTS_ART_SUMMON (summons at battle start: base + mult x hero power/level / div), LOTS_ART_SHIELD (shield = val% of health), LOTS_NO_HERO_SPELLS, LOTS_SPELL_COST, LOTS_POWER_FROM_KNOWLEDGE, LOTS_ADJACENT_SMALL, LOTS_UNDEAD_SLAYER, LOTS_RETALIATION_DAMAGE, LOTS_BALLISTA_FOLLOWUP, LOTS_EXTRA_OFFENSIVE_CAST (with potions: greedy counting of the round's casts), LOTS_IGNORE_RESISTANCE (spell), LOTS_IGNORE_MAGIC_BLOCK (artifact Orb/Recanter), LOTS_SPELL_EXTRA_TARGETS (spell, N/all more targets, uses per battle), LOTS_ICE_SLOW. Mod (build_artifacts_mod.py): 179, 180, 182, 193, 194, 197, 203, 206/207/210/260/264/266 (sets), 226/235 (Dragon Strength), 233, 243, 253, 258, 259, 268, 278, 279, 280, 218 (Ghosts from TOA2, sub artifacts.compat-toa2); sets: Barbarian (Frenzy+Berserk on the first enemy), Sealed (mana -50%/free, Power + Knowledge/2), Anduran (2 pieces), Harvest (Aging), Doom (Implosion +2), Death (mass Animate Dead), Forgotten King (Dragon Strength x3). Fix: Obstacle.cpp includes (Unit.h, Caster.h) - the build of 20.12 failed.
- (20.12) Item 19: polish-translation (core H3 texts) was turned off - turned on in modSettings. New sub legacy-of-the-silence.polish-texts: 2787 keys (1784 unique texts) translated from the translationMissing export (names, spell/building/artifact/creature descriptions, objects). Left out: mod descriptions, hero biographies, heroes-o-pedia.
- (20.12) Artifacts batch 2: LOTS_RANDOM_POSITIONS (240, BattleStackMoved teleport to random free hexes), LOTS_SWAP_HEROES (181: 50% - troops get the other hero's Attack/Defense difference, mana swapped), LOTS_ROUND_GROWTH (183 Warlord +3 A/D every round), LOTS_ART_SPELL targets -2 = middle hex (212 Field Marshal: Force Field 3 rounds), LOTS_SPELL_ANY_TARGET (UnitEffect::isSmartTarget; 267 Frenzy/Teleport, 221 Clone on enemies), LOTS_CLONE_EXTRA (221: 2 copies), LOTS_SUMMON_EXTRA (215), LOTS_RESURRECT_AFTER_BATTLE (190 Cardinal, CasualtiesAfterBattle skips losses after a won battle). Mod: Emissary of Peace creature (WoG graphics, LOTS_SHARE_DAMAGE 50 = Devotion, +100 HP per hero level), Guardian set x3 HP; 224 own spell Dwarven Mines (summons Dwarves).
- (20.12) Artifacts batch 3: LOTS_CONSUME_ON_EQUIP (CGameHandler::moveArtifact; 191 Mana Potion = mana up to 2x max, 270 Insufferable Eye = reveals Dragon Utopias), LOTS_ADVENTURE_EXPERT (239, getSpellSchoolLevel), LOTS_ACTS_FIRST (263, CMP_stack: slot 0 first), LOTS_DAILY_UPGRADE (NewTurnProcessor::onPlayerTurnStarted; 223 Magi/Monks -> Liches, 257 Peasants/Halflings -> Troglodytes), LOTS_DAILY_CREATURES (261: hero level Peasants a day). 215, 221 now built (they were still on the not-ported list). Not ported (15): 213, 222, 247, 250, 255, 262, 269, 271-275, 282, 283, 285.
- (20.12) Artifacts batch 4: LOTS_CONSUME_ON_EQUIP 3 (273 Taa Vaa's Crystal: all stacks of the player's heroes to top rank) and 4 (272 Fountain of Youth: -5 levels; CGHeroInstance::setExperience ABSOLUTE now lowers the level too), LOTS_TROGLODYTE_RISE (247, endBattleConfirm: killed HP -> Troglodytes, + NO_LUCK), LOTS_FOREIGN_UPGRADE (283, CGHeroInstance::fillUpgradeInfo), LOTS_EXP_REGRESSION (282, giveExperience), LOTS_DIG_HAMMER (269, half movement + resources), LOTS_ART_SPELL targets -3 = no-target spell (222 Land Mine). 257 also Angels -> Devils, Archangels -> Arch Devils. 250 left out on purpose. Not ported (8): 213, 250, 255, 262, 271, 274, 275, 285.
- (20.12) Fairy Return Ship: the client selects the hero and erases its path before asking the server to move it (same order as the Castle Gate). Fairy: Miracle Flowers and Rainbow Flower removed (the user), the Return Ship stays alone in its hall slot.
- (20.12) 250 Dragon Fury -> Dragon Relic (the user): LOTS_WEEKLY_CREATURE, one of Faerie/Rust/Crystal/Azure Dragon on the first day of each week. 213/275 left out on purpose (Commanders). Mod not deployed yet (needs the new exe).
- (20.12) Return Ship crash fixed: CastleTeleportHero did not serialize 'source', so the server took the summon for a Castle Gate and read a null town. source is now serialized; the Castle Gate branch also checks for a missing town.
- (20.12) 273 Taa Vaa's Crystal -> Crystal of Time (the user): LOTS_FIRST_ROUND_HASTE val 2, first round +2 speed and the army acts first (unit marker LOTS_FIRST_ROUND_MARK, CMP_stack).
- (20.12) Mark of Time Coordinator fixed: the battle queue picks units with takeOneUnit (initiative), not only CMP_stack; the priority (slot 0 + LOTS_ACTS_FIRST, or LOTS_FIRST_ROUND_MARK) now also counts there.
- (20.12) Partial artifacts: 192 Parrot of Wind LOTS_EXTRA_ADVENTURE_CAST (+1 Dimension Door a day), 202 Deyja's Hallow LOTS_SPELL_DURATION_PERCENT (toa2 Vampirism x2, compat-toa2), 261 Peasants +1 damage, 281 Empyrean Boots LOTS_BATTLE_MOVEMENT (0-100 permanent land movement per won battle).
- (20.12) Spells (the user): Martyr (level 3 Air, LOTS_MARTYR: takes all allied attack damage, heals/revives val x hero Power each round) and Awakening (level 5 Air, LOTS_AWAKENED: an ally that acted this round acts again, BattleActionProcessor::lotsAwaken). New submod legacy-of-the-silence/spells (tools/build_spells_mod.py, icons from Advanced Class Mod.pac frames 52/57).
- (20.12) War Banner (the user): stack artifact lotsWarBanner; put on a troop -> two selection dialogs (CGenericQuery) of 8 options (hidden artifacts with LOTS_WAR_BANNER_OPTION), then replaced by the pair variant lotsWarBanner<a><b> (LOTS_WAR_BANNER 100+10a+b). LOTS_PARTIAL_BLOCK: 25% chance to halve the damage. Graphics from WoG stackArtifacts (zart156, HrArt156).
- (20.12) Preserve Rainbow: Polish text fixed (weekly +1 luck for visiting heroes).
- (20.12) Town buildings (the user): new CBuilding flags lotsSiegeSummon {creature,count,perHeroLevels}, lotsSiegeFear, lotsSiegeNoCatapult, lotsKeepMovement, lotsRandomTeleport (CastleTeleportHero source 3). Grove: Mark of Fear / Lunar Haven / Dimensional Communicator on special1-3; Asylum: Dimensional Ship (dock), Mana Crystal (special2); Death Valley: Monument of Sorrow (special1), Death Knight Statue = Black Knights in sieges (special2); Ostoja (retreat): Lake Pavilion +1 all primary, new upgrade Pavilion (Sword Saint in sieges, id 61). Grove tier 3 (Moon Keeper / Hunter) damage 3-4.
- (20.12) Castle Gate (Inferno, Forge...): any own town of any faction, no gate needed in the destination.
- (20.12) Pavilion: the Horus shrine smaller (55%) on the sand under the castle (100,148). Haven: Wererat Ragers (havC04) also cast Bloodlust on themselves when hit.
- (20.12) Deployed with build 50625763875: level8 grove/asylum/deathvalley/sanctuary/pavilion/haven, spells submod (enabled), artifacts with the War Banner; town-tweaks.grove-tier3-damage disabled (level8 grove sets 3-4).
- (20.12) Pavilion: the Horus shrines use the Sphinx building picture on the town screen (exclusive dwellings, separate hall slot).
- (20.12) Tartarus: the Teleport Zone (special2) is no longer a Castle Gate; lotsRandomTeleport like the Asylum's Dimensional Ship.
- (20.12) Ostoja: the Sword Saint Pavilion is a separate building (own hall slot, requires the fort), drawn with the Lake Pavilion picture.
- (20.12) Asylum Dimensional Ship costs 8000 gold + 5 crystal, as the Tartarus Teleport Zone.
- (20.12) Farriery tier 5: Daleks / Ground Daleks (extra-creature-pack, faction farriery, level 5, own stats) instead of the Jumpers; LOTS_RANDOM_MODULE x1 / x2 instead of the life drain; Jumpers special (off the maps). Polish names Dalek / Naziemny Dalek.

## 2026-12-20 – hall frames and dwelling icons
- Hall audit of all 34 towns (frames vs hallSlots): fixed Highlands and Cetatea (row 3 had 4 frames left over
  from the dropped 8th level), Pavilion (row 3 now 4 slots: lotsHallRowFrames 2←0), Ruins (row 3 had 2 frames
  for 3 slots: new background `data/ruins/town/hall.png` in the level8 ruins sub).
- Engine: lotsBuildingIconFrame – a dwelling with no frame in the town's hall-icon animation (extra upgrades,
  alternative dwellings from mods) shows the picture of the same level's lower dwelling (hall, build window,
  Fort); 8th level keeps the grail + portrait fallback. CAnimation::lotsHasFrame.
- Farriery tier 5 Daleks weakened (approved): Dalek 12/12, 55 HP, 12-16, spd 6, 12 shots, growth 3, 600 gold; Ground Dalek 13/14, 60 HP, 13-18, spd 7, 16 shots, growth 3, 750 gold.
- (26.12) Skill tag "lotsRemoved" (LotS skill-tweaks: Ballistics, merged into Artillery): never learned again, not even on level-up by classes that list a chance for it, and not offered for upgrade to heroes that still have it.
- (26.12) Troop reserve window: the reserve and army rows are drawn on the town screen's garrison panel (TOWNSCRN cut: leather slots, gold rope between the rows).
- (26.12) LOTS_CRITICAL_STRIKE (class Critical Strike, Legacy ACM): val% chance per attack, shot and retaliation (separate roll, flag BattleAttack::LOTS_CRITICAL) to deal +20% damage (damage script factor getLotsCriticalFactor). Replaces DOUBLE_DAMAGE_CHANCE in the class mod.
- (26.12) LOTS_EXTRA_CAST_PER_BATTLE (class Extra Cast): val hero casts per battle beyond the per-round limit; each such cast gives the hero a ONE_BATTLE LOTS_EXTRA_CAST_USED +1.

## Klasy, partia 2 (mapa przygody) — jak w Legacy
- LOTS_MOVEMENT_PLUNDER (Grabież): podniesienie artefaktu, surowca, skrzyni, ogniska zwraca ruch z ostatniego kroku (całość gdy < 150, inaczej połowę); val 2: także kopalnie, banki stworzeń, potwory; val 3: +100 przy podnoszeniu.
- LOTS_TOWN_PLUNDER (Pan / Pan II / Wielki Pan): zdobycie miasta daje 5000/10000/15000 złota i dodaje 15/10/7/4/3/2/1 (x2, x4) jednostek do zbudowanych siedlisk.
- LOTS_WEEKLY_ARMY_GROWTH (Siła w liczbach): pierwszego dnia tygodnia każdy oddział bohatera rośnie o val%.
- LOTS_WARPATH (Ścieżka wojny): po każdej wygranej bitwie +ruch, 400 za pierwszą bitwę dnia, potem o 80 mniej, min. 150.

## Wybór siedliska startowego (lotsStartAlternativeTo)
- Nowe pole budynku "lotsStartAlternativeTo": "<budynek>": pierwszego dnia, gdy miasto gracza ma ten budynek (zbudowany na start), a nie ma alternatywy, gracz wybiera jedno z dwóch (okno z dwiema istotami); komputer losuje. Wybór alternatywy burzy oryginał (z jego istotami) i stawia alternatywę.
- Użyte w Zamku: Wartownia albo Chłopskie Chaty (town-tweaks/castle-peasants).

## Klasy, partia 3
- LOTS_MAGIC_BLOCK (Blokada magii, Ucisk): wrogi bohater nie rzuca zaklęć w 1. rundzie.
- LOTS_ENEMY_MANA_HALVED (Ucisk): na starcie bitwy wrogi bohater traci połowę many.
- LOTS_HERO_BOUNTY (Feldmarszałek): po wygranej z bohaterem val × jego poziom złota.
- LOTS_FLAT_DAMAGE_REDUCTION (Naturalna ochrona / Strażnik): każdy atak na oddziały bohatera zadaje o val × poziom bohatera mniej (min. 1).
- Mod: Pierwszy strzał +50 szybkości; Cień Zagłady dodaje LOTS_GROUNDED (bez latania) w 1. rundzie.

## Klasy, partia 4 i artefakty
- LOTS_OPENING_SPELL_POOL / LOTS_OPENING_SPELL_PICK: Boska interwencja (3 losowe wzmocnienia na sojuszników) i Zew śmierci (3 losowe klątwy na wrogów) na początku bitwy.
- LOTS_ARCANE_PROPHET: 30% szansy, że jedno losowe zaklęcie ofensywne zadaje w bitwie 200-350% obrażeń (+ komunikat w dzienniku bitwy).
- LOTS_RANDOM_TIER_SUMMON: Znak Podróżnika Między Wymiarami (213) przyzywa losową istotę 5.-7. poziomu (2 × poziom bohatera; /2 dla 5., /3 dla 6.-7.).
- Topór Dominium: dwie dodatkowe balisty (LOTS_ART_SUMMON) zamiast trzech strzałów balisty.

## 26.12 — klasy, partia 5
- LOTS_NATURAL_HEALER (Druid, Władca Bestii): po wygranej (1..25 + 3×poziom)×val HP wskrzeszonych w jednym ocalałym oddziale (CasualtiesAfterBattle::updateArmy).
- LOTS_CONCENTRATION (Druid): do val wzmocnień własnych oddziałów na koniec wygranej bitwy → LOTS_CONCENTRATION_STORED (ONE_BATTLE, nadany po BattleResultAccepted), rzucane masowo na 1 rundę w castOpeningSpells następnej bitwy.
- LOTS_COMMUNION (Władca Bestii): val oddziałów losowych stworzeń terenu (tabela z KO_Beast, tylko id ≤ 144), 2×poziom ×4/×3/×1.5/×1/÷2/÷3.
- LOTS_RAID (Watażka): zionięcie (WIDE/TWO_HEX/PRISM) trafia tylko wrogów; w modzie dodatkowo TWO_HEX_ATTACK_BREATH dla armii.
- LOTS_BATTLE_FORTUNE (Mag bitewny, Grabieżca, Heretyk): 21% po wygranej jako atakujący, nagrody jak AC_Goblin_Support.
- Pliki moda: /mnt/user-data/outputs/pending-engine/classes4 (zastępuje classes3).
- LOTS_DEVASTATION (Legendarny Mag): po każdym zaklęciu bohatera (bez Uleczenia/Wskrzeszenia/Ożywienia/Poświęcenia) darmowe losowe zaklęcie obrażeń (ekspert) w losowego wroga; obszarowe tylko gdy sojusznicy dalej niż 2–3 pola (Legacy: własne oddziały odporne).
- Klasy ukryte (classes5): Pogromca (W GM + M GM, A < M): Pakt równowagi 3%, Ścieżka wojny, Fortuna bitewna; Mściciel (W GM + A GM, M < M): LOTS_PERFECT_BLITZ (1. runda: wrogowie NOT_ACTIVE, własne +20 szybkości i latanie), LOTS_ALERT 3 (własne NOT_ACTIVE w 3. rundzie); Strażnik (M GM + A GM, W < M): LOTS_IMMORTAL (co rundę ekspercke Wskrzeszenie na zranione oddziały), LOTS_LIFE_BLESS (−1 atak/obrona co rundę). Łupieżca, Watażka i Władca Bestii wyłączone dla tych kombinacji (noneOf w limiterach wszystkich zdolności).
- Brak: znacznik celu Mrocznego rytuału, „żywe istoty” Strażnika, Mistyk.
- LOTS_INSTRUCTOR 150 (Legendarny Poszukiwacz przygód): ulepszenie nieulepszonych jednostek w dowolnym miejscu (okno jednostki w armii bohatera), +50% kosztu. LOTS_DEATH_CALL_RECAST 20 (Heretyk).
- Mistyk (classes5 + artifacts2): LOTS_MYSTIC_PIECE na 3 Znakach (213, 255 nowy: Teleportacja ekspercka, 263); klasa przy 3 częściach nadpisuje inne. LOTS_ILLUSION_ARMY (+1 atak wręcz), LOTS_MYSTIC_PROTECTION 10 (blok pierwszego ataku, odnawiany Obroną; pęknięcie: 10×Moc w atakującego, odnowienie: w sąsiednich wrogów).
- Pogromca: LOTS_DARK_RITUAL 2 (Pakt 3%→5%, znacznik LOTS_RITUAL_MARK na najsilniejszym wrogu, echo obrażeń z ataków). Strażnik: LIVING + NEGATE_ALL_NATURAL_IMMUNITIES (immunityEnemyHero). Armia iluzji także dla strzelców (drugi strzał bez amunicji).
- Znak Stwórcy Przestrzeni (255): nowa akcja BattleActionID::LOTS_FREE_STEP (18, typ LotsFreeStepAction): prawy klik na wolne pole → ekspercka Teleportacja aktywnej jednostki, tura zachowana (onActionMade), raz na rundę (LOTS_FREE_STEP_USED N_TURNS 1).
- Marsz forsowny 20%. Koncentracja: wzmocnienia na te same oddziały (parametry z numerami slotów). Pakt krwi Łupieżcy: LOTS_REAVER_SPELL 25 (zaklęcie przy trafieniu, ulepszone z Tarczą Łupieżcy LOTS_REAVER_SPELL_UPGRADE), LOTS_LOSS_EXPERIENCE 40 × HP poległych po wygranej jako atakujący.
- LOTS_INNER_EMBER 10 (Fantazmat Rift, zamiast tarczy ognia). Koszmary/Terrory: zdolności z 1.2.0. Do wdrożenia po buildzie: /mnt/user-data/outputs/pending-engine/nevermore/creatures.json → town-tweaks/mods/nevermore-classic/content/config/lots/nevermoreClassic/creatures.json

## Diplomacy / joining as in HotA (27.12.2026)
- No engine change: game-rules mod sets creatures.allowJoiningForFree = false and joiningPercentage = 50 (HotA defaults: join only for gold, half the stack for the price of the whole). Diplomacy surrender discount 20/35/50% (the user: 50% at expert). The skill itself still adds +1/+2/+3 to the creatures' disposition.

## 27.12.2026 - duel balance tester
- `VCMI_client --lots-duel <config.json>`: headless battle-only game; server/LotsDuel.cpp plays single-stack duels of equal value
  (BattleAI on both sides, no fighting heroes), restarting the battle in place for every next duel; report in logs/LotS_duels.txt/.csv.
- Config: battlesPerPair, budget, maxRounds (draw), resourceValue, output, terrain, groups[{name, units, opponents}],
  unit spec: creatures[], level, tier (base/upgraded/all), factions[], exclude[].
- Town hall: "lotsHallAlternatives" (faction town config, list of buildings) - each listed building starts an alternative chain
  inside its hall slot. Until one chain has a built building the slot shows the first chain and a click opens a list to pick
  the dwelling; afterwards the slot shows the built chain only. Lets exclusive alternative dwellings share one slot.
- Town hall layout (all towns, CTownHandler::lotsArrangeDwellings): the last two rows hold one slot per creature level
  (levels 1-4, 5-8); alternative dwellings of a level join that slot as alternative chains (a click lists them, a chain
  excluded by a built alternative is not offered). Other buildings of those rows move to the first free place of rows 1-3.
  The hall draws its own frames on a strip of the background (lotsHallRedraw), so painted frames no longer matter.
  Town screen: an alternative dwelling without a structure uses the standard dwelling's structure of the same depth.
- (27.12) Duel tester: "mode" budget / growth / both (also per group). Growth mode: the weekly growth of the creature in its town (with Castle when "castle", the horde buildings, CREATURE_GROWTH of its level and LotS creature-limited CREATURE_GROWTH_PERCENT from buildings; best of an upgrade chain; level 8 at most 1), times "weeks".
- (27.12) Bronze Colossus (Atlantis level 8) abilities: LOTS_MOMENTUM (melee attack after >= 3 hexes: +val% damage, lots.lua), LOTS_UNSTOPPABLE (no knockback, speed theft, Ice Slow, Frost Rune, Mark of Fear; slow/bind/paralyze immunity as SPELL_IMMUNITY), LOTS_STEADFAST (attacks on it get no luck, death blow, LotS critical, double damage, hate, jousting, berserk, backstab, hunter factors, Defense ignoring), LOTS_MIGHTY_BLOW (enemies next to the target take val% of the attack, 2 hexes away val/2%; lotsMeleeAfterAttack).
- (27.12) Artifacts: LOTS_DEVASTATION_UPGRADE (185 Legend Mage's Robe: Devastation casts Implosion / Meteor Shower / Frost Ring / Chain Lightning), LOTS_WARPATH_BOOST (232 Evangelist: gives Warpath, +50% with Warpath from the class), 188 Heretic pendant: Death Call pool + Berserk, 8 picks, recast 40%; 281 Empyrean Boots +200 movement, +10 per won battle (LOTS_BATTLE_MOVEMENT fixed gain). Summoned units (LOTS_ART_SUMMON etc.) get BATTLE_SETUP triggers (Ballista hero-attack damage). Free step: client debug log of right clicks / refusals.
- (27.12) Free step (255) moved to the unit action panel: LotsFreeStepAction offers an option (Teleport icon, order 7), one click on the destination hex; the right-click path is removed. LOTS_COMMUNION_UPGRADE (186 Boots of the Beast Lord): Communion summons level-7 creatures native to the terrain.
- (27.12) Start dwelling choice (lotsStartAlternatives): the starting armies of the player's heroes follow the choice - creatures of the other line (base and first upgrade) become creatures of the kept line, count x growth(kept) / growth(other), rounded up (Castle: 1 Pikeman = 2 Peasants). Gród 0.6.2 is the mod "grod-town" (newtowns-level8 updated).
- (27.12) Speed: the per-hero bonuses (settings bonuses.perHero, ~460 bonuses / 700 KB of the advanced classes) are parsed once (CGHeroInstance lotsParsedHeroBonuses cache) instead of for every one of ~1170 hero types at game start. User settings: file log level debug (network/bonus/animation info) instead of trace.
- (27.12) newtowns-level8: Factory level 6 keeps the Black Hunter (index 2, dwellingUp2Lvl6); Induction Works ids 56/63.
- (27.12) LOTS_ATTACK_SPELL_RANDOM_ENEMY: after attacking the unit casts the spell (subtype, val = level) on a random enemy the spell can affect (BattleActionProcessor, next to LOTS_ATTACK_SPELL_ENEMIES).
- (27.12) newtowns-level8: Atlantis (atlantis-town-new) level 8 = Sea Monster (heroes-memorial h4, no swallow; 25% blind after attack, attacks all adjacent, water immunity, -50% fire spell damage, once per battle the "Whirlpool" spell lotsWhirlpool: permanent impassable 7-hex obstacle, AoM spVortex graphics re-anchored at the lower-left hex). Hive Armada level 8 = lotsWaspQueen (copy of the Wasps mod's boss: flying, venom, stings, mind and poison immunity, basic Wasp Swarm on a random enemy after every attack, 50 damage per queen via SPECIFIC_SPELL_POWER). Both dwellings drawn in place of the grail (no own picture), mercury / sulfur.
- (27.12) Game start / new day / save speed: the per-hero bonuses (advanced classes, ~460) are the same Bonus objects on every hero (only PRIMARY_SKILL ones, changed in place by setPrimarySkill, stay copies, sid = hero). The serializer writes a shared pointer once, so the game state (sent to the client, replay snapshot every day on both sides, saves) no longer holds a copy for each of the ~1000 pool heroes (was 136 MB). User settings: logging global info, bonus warn (the default trace wrote 300 MB logs).
- (27.12) fixes/memorial-toa: Heroes IV-VII Memorial Light/Dark magic merged into the Tears of Ashan schools and skills (the memorial's compat-tears-of-ashan submods target "tears-of-ashan", here "tears-of-ashan2": their school parts rescoped, memorial skills hidden, its bookmarks hidden, academies rewritten with the ToA skills; memorial spells repeating H3 / ToA / New Old Spells / LotS spells are not taught, of repeats between generations the newest stays; memorialSchools.lua and h7ImmuneLib.lua with the tears-of-ashan2 scope). Generator lots-mods/memorial-toa/gen.py.
- (27.12) courtyard-alchemy: spell school "Alchemy" (alchemySchool) for all potions, bookmark/header with a flask.
- (28.12) Loading speed, part 2: the replay snapshot is now 4.3 MB (was 136 MB), but creating ~1300 pool heroes still took 32 s on the server, in getAllBonuses: every hero has ~460 class bonuses whose limiters are trees of HAS_ANOTHER_BONUS_LIMITER, each built a composed std::function selector and scanned the accepted / undecided lists. HasAnotherBonusLimiter now matches with a plain loop, and limitBonuses passes per-type bonus counts, so a limiter looking for a type the node has no bonus of decides without scanning. Default file logging level global info (was trace; the launcher rewrites settings.json, so a user override was lost).
- (28.12) Loading speed, part 3: per-hero bonuses with limiters (the advanced-classes class bonuses) are not added to the heroes of the tavern pool (CGameState::initHeroes -> initHeroForPool); CGHeroInstance::attachToBonusSystem (recruitment, GiveHero, ...) adds them when the hero comes to the map, if it does not have them yet (also recognised in saves made before, by type/subtype/value/limiter). Map heroes at game start get them in initHero as before. Pool heroes in the tavern window show stats without the class bonuses.
- (28.12) town-tweaks/crownwork (lots-mods/crownwork-gen.py): Highlands Modern renamed Crownwork; Heroes V dwarves of Heroes Memorial as alternative upgrades (levels 1-3, 6, 7) and alternative dwellings (1: Kobold Burrows with the day-1 choice, 4: Bear Den, 5: Hall of Runes); Brute without double attack; Mountain Guard: charge and Disrupting Ray immunity, -50% ranged, Shield Wall; Harpooner: ignores 25% defence. Stats agreed with the user.

## Crownwork dragons, Lava Ring and Burning Trail (28.12)
- New bonuses `LOTS_FIELD_AROUND_ROUND_END` (at the end of every round casts the spell on the free hexes around the unit) and `LOTS_FIELD_TRAIL` (after moving casts the spell on the free hexes it walked through).
- Obstacle triggers: a smart negative trigger spell no longer affects units of the obstacle caster's side (enemy-only fields).
- Fix: `LOTS_ATTACK_SPELL_RANDOM_ENEMY` subtype was not parsed as a spell (Wasp Queen swarm did nothing); broken `\n` in its description.
- Crownwork: Nidhogg loses the fire shield (keeps breath, Liquid Flame, disintegration); Magma Dragon +1 retaliation, -25% ranged damage; Lava Dragon gets breath, attacks all around, Lava Ring and Burning Trail (20 fire damage per dragon, enemies only), loses H5 Liquid Flame. Base Thane uses the Heroes V Thane model; gladiators speed 5/7.
- Later the same day: the Lava Dragon loses the Lava Ring (only the Burning Trail stays) and gets Magma Blood - new bonus `LOTS_MAGMA_BLOOD`: whenever an attack wounds the unit, enemies within 2 hexes take val (10) damage per creature of it.
- Berserker's Own Berserk (`lotsSelfBerserk`, also Gynosphinx) no longer costs the turn: `canCastWithoutSkip`, and a unit that put itself into berserk/rage this way acts at once automatically.
- New bonus `LOTS_ENEMY_RAGE` (out of control: attacks a random enemy it can reach, else walks to the nearest enemy). Dwarven Berserker (Crownwork): +1 retaliation, retaliations +50%, once per battle Defender's Rage (3 turns: LOTS_ENEMY_RAGE + FIRST_STRIKE), does not cost the turn.
- Slayer (ability and spell) now reaches every unit of level 7 and 8, whatever its KING rank (scripts/damage/damageCalculator.lua).
- Crownwork, later: Berserker attacks twice only while berserk (ADDITIONAL_ATTACK with a HAS_ANOTHER_BONUS_LIMITER on ATTACKS_NEAREST_CREATURE), no +100% damage. Dwarven Berserker: Defender's Rage lasts 2 turns and the +50% retaliation damage is part of it. Alternative dwellings cost differently (Burrows 400 g + 10 wood / 800 g + 5 wood; Bear Den 2200 g + 15 wood + 5 gems / 2200 g + 5 wood + 5 gems; Hall of Runes 3200 g + 10 ore + 5 crystal / 3000 g + 5 ore + 5 mercury).
- Crownwork level 1: Mountain Guard loses Shield Wall and the guard stance, gets LOTS_HIT_SHIELD 1 (the first hit in a battle does nothing) and -15% melee damage; Stone Defender +3 Defense when defending (DEFENSIVE_STANCE 3); Defender Veteran -25% spell damage instead of -25% melee damage (keeps charge immunity).
- Lava Dragon no longer attacks all around (breath, Burning Trail, Magma Blood stay).
- Fix: Crownwork depends on legacy-of-the-silence.level8 (lotsSelfBerserk was not resolved); Thane sounds use empty strings instead of null.
- Crownwork: Dwarven Harpooner has no melee penalty (the Skirmisher had it already).
- Heroes-o-pedia (wiki) town page: under the town's creatures a second table lists the other creatures of the faction that the town cannot recruit (vcmi.wiki.town.factionCreatures).
- Fix: the Factory level 8 Devourer never devoured - the Lost Factory strike.lua accepts only the Dreadnought and the Juggernaut by key; newtowns-level8 registers its own copy (scripts/lotsDevourer/strike.lua, knowing lotsDevourer too) as the core:meleeAttackAction patch, because patch layers are read from the patching mod itself.
- Level 8 Devourer: its own ability text shows the real 30% chance.
- (28.12) New bonus LOTS_ENEMY_SPELL_REGEN: an enemy hero spell heals val HP per creature with resurrection; lotsSpellEmpower gets the caster side and units with the new bonus skip its own regeneration. Great Hydraulic Dragon (Farriery level 8): LOTS_ENEMY_SPELL_REGEN 50, no breath, +50% damage after any hero spell unchanged.
- (28.12) Natures: Farriery tiers 2, 5 (Daleks), 6, 7 and 8 get MECHANICAL; Forge tiers 2, 3 alt (Biomutants, Cyborgs), 4, 5, 6, 7 are living again (LotS NON_LIVING removed); Biomutants, Cyborgs and Dreadnoughts are MECHANICAL + LIVING.
- (1.01) Abyss Sea Snake / Aphroditois: no attack and return. Forge: Pyromaniacs living too; Juggernaut MECHANICAL + LIVING like the Dreadnought. Farriery Robo / Assault Griffons MECHANICAL. Info log lines for LOTS_SWAMP_AROUND_START and lotsCastAround (diagnosis: swamps not seen around the Sea Snake).
- (1.01) AoM towns: the 8th slot (native level-7 line) is again level 7, an alternative to the 7th slot (one hall box, noneOf each other, lotsHallAlternatives; requirements on either accept both); no 8th level for now. Levels 5 and 6 get H3 health and prices (T56 in newtowns8/gen.py; shield bearers Chiwen / Umibozu a bit more health).
- (1.01) New submod town-tweaks.daiviet (lots-mods/daiviet-gen.py): Dai Viet creatures lose their own abilities (shooting, flying, dragon nature stay). Grod renamed Bagno; its 8th level is the Rat King (grod-town 0.44) instead of the Kraken, for now.
- (1.01) AoM towns: the native level-7 line sits in the 7th slot as an alternative dwelling (lotsDwellingLvl7B / Up / Up2, ids of upgrades 3-5 of level 7, one hall box, noneOf each other); the 8th slot is a pantheon neutral at 8th-level stats: Norse Nidhogg, Aztec Mictlantecuhtli, Egyptian Leviathan, Greek Hydra, Chinese Qiongqi, Japanese Qinglong (Seiryu), dwelling without a picture.
- Dai Viet (town-tweaks.daiviet): level 6 = Sage (AoM Sage model; shooter, Shield, 20% magic resistance) with the Water Spirit (Rushing Current, Flood once, Ice Bolt 15/spirit) and the Mountain Spirit (Raise Mountains once, weak Implosion 15/spirit, Prepared Position +4) as alternative upgrades; dragons on level 7; level 8 Kim Quy (AoM Black Tortoise). Fixes of the mod files: level-2 sounds, Son Tinh's army, General animation, missile of the Stone Slinger (arrow towers).
- Reinforcements skill: movement cost 1000 / 750 / 500 (basic / advanced / expert).
- Spell duplicates (1.01): memorial-toa now checks memorial spells of all schools (not only Light/Dark) against H3, Tears of Ashan, New Old Spells, New Summon Spells, AoM, Grod and LotS; repeats and older generations are no longer taught by the Magic Academies (140 of 345 memorial hero spells; creature abilities and triggers untouched). New submod fixes.spell-duplicates hides New Summon Spells' Psychic Elemental (Tears of Ashan has it) and Tears of Ashan's Vampirism (New Old Spells has it).
- (1.01) Sea Monster Whirlpool (Atlantis 8): the spell failed when any unit or obstacle stood in its fireball-sized area. New obstacle option lotsPartial (scripts/spells/obstacle.lua, config/scriptsSpells.json): the whirlpool covers only the free hexes and can be cast while at least one is free.
- (1.01) Sea Monster: new bonus LOTS_WHIRLPOOL_DRAIN (server BattleFlowProcessor::startNextRound) - at the end of every round each whirlpool of its side drains 50 HP per living Sea Monster from every enemy stack next to it (its hexes are blocked). The drain is fixed when the whirlpool opens (50 x Sea Monsters then, CREATURE_SPELL_POWER 5000) and goes on after they die; Remove Obstacle does not remove it (scripts/spells/removeObstacle.lua PERMANENT).
- (1.01) Heroes-o-pedia: the last entry of the towns, "Stwory neutralne", lists by level every creature no town recruits and no town faction owns (special creatures and war machines left out).
- (2.01) 8th levels stronger (approved table; unchanged: Wasp Queen, Bronze Colossus, Qiongqi, T-Rex, Devourer). New bonuses: LOTS_WOUNDED_PREY, LOTS_HEAL_BLOCK_ON_HIT / LOTS_HEAL_BLOCKED (CUnitState::heal refuses), LOTS_SOUL_HARVEST, LOTS_DREAD_AURA, LOTS_TIDAL_WAVE, LOTS_REGROW, LOTS_DRAGON_RAIN, LOTS_HIT_GROWTH, LOTS_SPELL_RESONANCE, LOTS_SUMMON_PACK.
  Nidhogg: dispels good spells on hit, no healing 2 rounds, +50% vs wounded stacks. Mictlantecuhtli: -2 morale / -1 luck and -20% maximum health (LOTS_DREAD_HEALTH) within 2 hexes, +2 Att/Def per destroyed enemy stack without limit. Leviathan: -30% from shots, water immunity, first melee attack rolls 3 hexes on (40 per Leviathan) and pushes back. Hydra: regains 25% of health lost since its last turn, no healing 2 rounds. Seiryu: Dragon Rain once (2 rounds: enemy shots -50%, own units heal 10%). Xingtian: +2 Attack per blow taken (up to +10), Eternal Defiance (LOTS_DEFIANCE: +1% damage per 1% missing health, up to +50%), mind and blind immunity. Xel Colossus: +2 Att/Def/Speed per spell cast (up to +10). Rat King: 3 Swamp Rats (new, Neutral Rats model) per Rat King every round, joining one stack.
- (2.01) Sanctuary: the 8th level is the H7 Kraken (Bushi Jinja off the 8th level).
- (2.01) Farriery Juggernauts and Dreadnoughts (town-tweaks.farriery-juggernauts): mechanical instead of non-living. The submod files are now kept in lots-mods/farriery-juggernauts (config only).
- (2.01) Sanctuary rework: level 5 Ocean Guard -> Depth Guard or (alternative dwelling lotsDwellingLvl5B, ids 48/55) Prophet Yoseikan -> Saru No, Snow Maidens hidden; level 7 three choices: Kirin line, Bushi Jinja -> Umi no Kami (lotsDwellingLvl7B, 57/64), Unagi -> Denki Unagi (lotsDwellingLvl7C, 71/1006); the H7 Wanizame (Wanizame Krwiopijca) and the recoloured H7 Kappa Shoya (Kappa Shoya Skoczek, lotsKappaShoyaLeaper, purple; sprites in newtowns-level8 Content.zip, made by newtowns8/recolor_kappa.py) as alternative upgrades of levels 1 and 2 (auto dwellingUp2Lvl1/2); H7 Shark Warrior, Kappa and Kappa Shoya hidden. All of them and the Kraken have the Ashan Naga set (SANCTUARY, -50% water, +25% from lightning spells). Stats as in the approved table.
- (2.01) Preserve: new submod town-tweaks.preserve-classic (lots-mods/preserve-classic-gen.py): the old LotS Preserve units (Classic Woodlands generation: Tree Lurker/Cave Leaper, Wasp/Hornet, Fox/High Druid, Hippogryph/Grim Hippogryph, Furbolg/Mystical Furbolg, Treant/Ancient Treant; classic stats and graphics under lots/preserveClassic in its Content.zip) as alternative dwellings lotsDwellingLvl{2..7}B (upgrade numbers 2 and 3) of the Forest Reborn town; own copies of Symbiosis and Wolverine Heart.

- Sanctuary: Naga Ryoshi (L3, 20 HP 12/8 4-6 sp6 275 g), Mizu-Onna (L4, 36 HP 11/10 8-11 sp8 400 g) i Daimyo (L6, 115 HP 15/17 20-24 sp9 1400 g, przekolorowany na karmazyn) jako alternatywne ulepszenia Kapłanki Koralu / Źródlanego Ducha / Kenshi; wszystkie z tagiem Ashan Naga; bazowe Naga Yokujin, Sawa-onna i Ronin ukryte.
- (2.01) Swamps cast by units (Ocean Worm / Sea Snake start and after moves, Peryton on hit): when the passive cast left no obstacle (the user: no sands around the Ocean Worm; log: obstacle count unchanged), `lotsPlaceSpellObstacle` places the obstacle of the spell's obstacle effect directly (animation, sound, trap, passable, turns from the spell JSON). The battle-start loop now uses `lotsCastAround`. Log line "placed directly on hex" marks the fallback.
- (2.01) Town hall: automatic alternative upgrades (`dwellingUp2LvlN`, mode auto) are left out of the dwelling chains of `lotsArrangeDwellings`: Fairyland showed an empty "Sacred Garden" box instead of the upgraded level-7 dwelling.
- (2.01) Fairyland: Polish names of the patched buildings also under the edition scope (`fairy-town.04modern`, deployed polish.json) and under this sub-mod's scope (Return Ship was shown in English).
- (2.01) Sea Monster Whirlpool: spell level 0 (a creature ability - no spell level limit can block it); the user could not place it.
- (2.01) New submod `fixes.alt-t1-graphics`: the Fixes and Spices mods Replace: Fairy Alternative T1 / Haven Alternative T1 and T2 patch `fairy-town:` / `haven-town:` objects, but in the LotS collections they belong to the editions (`fairy-town.04modern`, `haven-town.modern`) - the log said "no such object exist" and nothing changed. The same patches (graphics, sounds, names, building texts, heroes; the Haven heroes file of the original has a stray brace) for the Modern editions, with Polish names.
- (2.01) Haven upgraded T1 (havC02, Battle Rats / Wererat Ragers): only Disease after attack (20%); the Bloodlust when hit removed (the user).
- (2.01) Dai Viet, first batch of the new abilities: LOTS_PREY_TRACKING (tier 2 upgraded: the attacked enemy is the prey, +3% per hex it moves, up to +45%, spent on the next attack at it; `lotsAfterMove` after every move), LOTS_ANCHOR (tier 3 upgraded: while it has not moved this round adjacent allies cannot be pushed - `lotsImmovable`, used by the knockbacks; "enemies cannot fly over" not done yet), LOTS_DEFERRED_SUFFERING 40 (tier 3 upgraded: 40% of the damage of adjacent allies is dealt over the next 3 rounds, LOTS_DEFERRED_DAMAGE counted down at round start), LOTS_LINE_BREAK 30 (tier 4: push back and take the place; an enemy stack behind the target: both take 30% of the attack again).
- (2.01) obstacle.lua: the parameter check `self.lotsBehindTarget` found the method of the same name (self falls back to the script table), so every obstacle cast by a unit looked for a target behind a unit and a free hex got nothing: the Sea Monster whirlpool could not be placed anywhere, the Ocean Worm / Sea Snake / Peryton swamps never appeared. Method renamed lotsHexesBehindTarget, parameter read with rawget.
- (2.01) Heroes-o-pedia: new category "Map objects" (lotsMapObjects): every visitable building of the adventure map (handlers configurable without picked-up treasures, flaggable, market, hill fort, shipyard, mine, border gates/guards, den of thieves, garrison, keymaster, magi, obelisk, prison, quest guard, seer hut, sign, sirens, monoliths, gates, whirlpools), no dwellings; description = the object's own description, else its visit message, plus a general text per handler (vcmi.wiki.mapObject.handler.*).
- (2.01) Pavilion: Venomous Wadjet - 20% chance of basic Poison after attack instead of the preemptive retaliation (the user).
- (2.01) Dai Viet tier 1 upgraded: Barricade (spell lotsDvBarricade, core:summon atTarget) once per battle, at least 30 villagers: the new creature lotsDvBarricade (1 HP, one per villager, NOT_ACTIVE, no retaliation, non-living; the user's model, the flag emblem removed) on the chosen hex. Not yet: the limit "within its movement range".
- (2.01) summon.lua: parameter lotsAdjacentHex - the creature appears on the aimed hex only when it is free and next to the casting unit (the Dai Viet barricade, the user: only next to the villagers' own hex).
- (2.01) Preserve classic alternatives (town-tweaks.preserve-classic): the abilities of the LotS Preserve units (the user's LotS creature windows): Cave Leaper retaliates twice; Fox / High Druid shoot; Hippogryph flies, Grim Hippogryph also acts again after annihilating a stack (new LOTS_KILL_EXTRA_TURN, the extra move of LOTS_EXECUTE); Furbolg / Mystical Furbolg +5 / +10 Defense per Defend (LOTS_DEFEND_GROWTH) and unlimited retaliation; Treant shoots (8, the Cyclops rock) and casts Slow on attack, Ancient Treant 16 shots, Slow, area shot (SHOOTS_ALL_ADJACENT). Level 3 (Magic Eyes) has no LotS counterpart and keeps its classic abilities; the High Druid's "Clone on shot" of the LotS text is not done.
- (2.01) Preserve classic: level 7 keeps its classic abilities (the user); upgraded level 3 (Misfortune Eye) also 15% chance of Paralysis after attack.
- (2.01) Preserve classic level 6: Furbolg / Mystical Furbolg keep their classic abilities without ignoring the target's Defense, ignore 15% / 30% of the enemy's Attack (ENEMY_ATTACK_REDUCTION); new second upgrade Ancient Furbolg (lotsPcAncientbear, automatic building lotsDwellingUp2Lvl6B id 63) with the LotS abilities (+10 Defense per Defend, unlimited retaliation) and 30% of the enemy's Attack ignored.
- (2.01) Haven: Polish town name Zatoka Piratów (level8 haven polish.json).

- (2.01) Atlantis (atlantis-town-new), new abilities dictated by the user; the earlier abilities are gone (shooting and flying stay):
  - T1 Triton / Legionary: Spear Wall (LOTS_SPEAR_WALL 25/40) - an enemy that moved 3+ hexes before attacking them in melee first takes 25/40% of their normal damage.
  - T2 Harpooner / Leviathan Hunter: Hooked Harpoon (pull 1/2 hexes); Hunter: Breaking the Bonds (2 damage per Hunter per hex moved away).
  - T3 Hippocampus / War Hippocampus: Sea Current (LOTS_SEA_CURRENT, obstacle lotsSeaCurrent for 2 rounds): allies pay half a point per hex (makeBFS in half points); War Hippocampus current costs enemies 2.
  - T4 Orichalcum Guard / Praetorian: Magic Absorption 25/40% of spell damage stored, released by the next melee attack; Praetorian: Metal Memory (-10% per further hit of the same enemy unit, up to 30%).
  - T5 Oracle / Great Oracle: Doom Prophecy (mark for the round; 20% health lost -> 10% of the marked health as extra damage); Great Oracle: Fate Change once per battle (3 rounds, enemy attacks roll twice, the lower counts).
  - T6 Kraken / Deep Kraken: Living Tentacles (summon on a free hex up to 3 hexes away, 25 HP per Kraken, 1 / 3 alive at once; summon lotsMaxDistance, lotsMaxAlive).
  - T7 Leviathan / Ancient: Tsunami once per battle (push every enemy 1/2 hexes away, half a strike per hex not pushed); Ancient: Deep Pressure (enemies within 2 hexes -10% max health per round, up to 30%, back when they leave).
