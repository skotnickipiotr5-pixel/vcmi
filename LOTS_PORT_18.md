# Porting LotS from VCMI 1.7.5 to 1.8.0 (branch lots-1.8)

Reference: branch `lots-1.7.5` (all LotS work up to 20.12.2026), tag `1.8.0`.

1.8 moved battle mechanics to Lua (`scripts/`): damage calculation (`scripts/damage`), battle spell effects
(`scripts/spells`, the C++ effects and their Registry are gone), battle actions (`scripts/battleAction`) and
battle events (`scripts/battleEvent`). VCMI_LIB_NAMESPACE macros and the legacy text vectors
(heroscrn[], allTexts[], arraytxt[], jktexts[] ...) are gone too (use translate("core.heroscrn.N") etc.).

## Status
- [x] Merge of lots-1.7.5 into 1.8.0, conflicts resolved (towns, hall, castle gate, bonuses, subtypes,
      hero window, battle UI, adventure casts, hero skills, new turn, experience)
- [x] server/battles/BattleActionProcessor: took 1.8; re-added the lots* helpers (from lots-1.7.5) and their
      call sites in the new structure (makeAttack / performAttackSequence / makeRangedAttack / moveStack /
      applyBattleEffects / makeBattleActionImpl / hero & unit spell casting) - see /tmp funcdiff notes:
      doHeroSpellAction, doWalkAction, doDefendAction, doAttackAction, doShootAction, doUnitSpellAction,
      makeBattleActionImpl, moveStack (LOTS_GROUNDED), makeAttack, attackCasting, handleAfterAttackCasting,
      applyBattleEffects, processBattleEventTriggers
- [x] DamageCalculator LotS modifiers -> scripts/damage/lots.lua (patch registered in config/scriptsBattleEvents.json; Creature:lotsIsEvil Lua binding)
- [x] Spell effects -> Lua (scripts/spells/lots/*.lua, registered in config/scriptsSpells.json; LotS changes made in the core scripts damage/heal/summon/timed/clone/obstacle/unitEffect): lotsVolley, lotsPull, lotsShieldTransfer, lotsThrow, lotsRuneCycle, lotsMarkHex,
      lotsSwampStep, lotsDevour, lotsDevourAlly; and the LotS changes of damage/heal/summon/timed/obstacle/
      clone/unitEffect
- [x] Compile locally (Linux build in /home/claude/build18): all targets build; CI Windows next
- [ ] Mods: check against 1.8 schemas (spell effect types "core:lots*" -> scripts)
- [x] Own data folder for the LotS build: config/dirs.json -> Documents\My Games\vcmi-lots; launcher
      updateOnStartup off by default (the official release keeps %LOCALAPPDATA%\vcmi)
- Known gaps: LOTS_SILENCE_ZONE does not stop death stare / acid breath any more (now Lua battle events);
  the Volot throw two-step aiming (client) must use describeTargetStep of the Lua effect.
