# LotS classes - exact behaviour from "Advanced Classes Skills.erm" (LotS version of ACM)
Source: Documents\My Games\LOTS\Mods\Advanced Classes Mod\Data\s\Advanced Classes Skills.erm (staged copy /mnt/user-data/uploads/LOTS/...)
Flags in ERM: Master_X / Grandmaster_X / Legend_X _Hero (X = Warrior/Mage/Adventurer). Hybrid = combination of flags.
Flag -> class (from KO_ dispatch, line ~13109):
- Reaver: GM Warrior + Master Mage (no GM Mage, no M Adv)
- Field Marshal: M Warrior + GM Adv, no M Mage, no GM Warrior
- Warlord (KO_Warlord2): GM Warrior + M Adv, no GM Adv, no M Mage
- Avenger (secret): GM Warrior + GM Adv
- Beast Lord: GM Mage + M Adv, no GM Adv, no M Warrior
- Guardian (secret?): GM Mage + GM Adv, no M Warrior
- Heretic: GM Mage + M Warrior (y9=1/y13=1 in precast code)

## Pure warrior (lines 10283-10510)
- Hard/Elite Training: at combat start max damage of every stack x1.15 (Master Warrior), x1.20 (GM, Legend); 1.10 Hunter/Battlemage (M Warrior + M Mage/M Adv); 1.20 for GM Warrior hybrids. +5% with 2+ warrior set pieces. Min +1 if rounding gives no change. ==> Master Warrior is +15% (we have 10%).
- Endure Retaliation (Legend Warrior): melee retaliation damage halved (melee and strike-all-around damage types only).
- Critical Strike: chance M Warrior +10, GM Warrior +10 more (=20); hybrids with M Mage/M Adv get -10 unless Legend; +30% with all 4 artifacts 171-174; ladybird 48 / clover 46 +3% each; warrior set (3 pieces) +1% per 3 set-wins. Crit = damage x1.20 (+set bonus), NOT double. Applies to melee and shooting, also to retaliation (attacking stack tracked).
- Commander (GM Warrior pure, no M Adv/M Mage): commander & henchmen A, D, HP, min/max dmg, speed x1.20. (User: apply to all troops instead.)
## Master Mage: 1 extra cast per combat (spellbook re-enabled once after first cast). Not for GM Mage/GM Warrior/GM Adv.
## GM Mage: 1 extra cast per battle round (not for spells <10 or >69 i.e. only real spells). 
## Arcane Prophet (GM Mage pure, Legend Mage): at battle start chance (3/10=30% base, +1 Charm of Mana 73, +2 Talisman 74, +3 Wizard's Well 138 -> out of 0..10 roll) to pick random spell id 15..23 (Magic Arrow..? 15 Magic arrow,16 ice bolt,17 lightning,18 implosion,19 chain,20 frost ring,21 fireball,22 inferno,23 meteor) ; that spell does +50..200% (R150 from 200? VR S200 R150 => 200..350%?) damage... CHECK: y15=S200 R150 -> 200+rand(0..150) => x2.0..x3.5; +40 Mystic Orb 75, +40 Wizard's Well.
## Mage elemental resistance part disabled (FU:E).
## Master Adventurer: Plunder I: picking artifacts(OB5), campfire(12), resources(79), treasure chest(101) restores movement spent on the last step (if <150 lost, full restore; else half). GM Adv: also mines(53), monsters(54, only GM), creature banks(16). Legend Adv: +100 movement on top (Wd100) when restoring.
## Town capture (Lord): Master Adv 5000 gold, GM 10000, Legend 15000 (+1000 movement for Legend with art 184). Creatures added to town dwellings: M 15/10/7/4/3/2/1, GM 30/20/14/8/6/4/2, Legend 60/40/28/16/12/8/4 (to upgraded dwelling if built else basic). Only non-hybrid adventurer (or art 217 holder). Triggered both on visiting a neutral/enemy town and after a won siege.
## Strength in Numbers (GM Adventurer pure): each week +3% growth of every stack in hero's army (+1% per 20 set wins with adventurer set).
## Coordinated attack: art 261 only (skip).
## Battlemage/Reaver post-battle: Battle Fortune (AC_Goblin_Support) 17% chance (y99 R80 <=16 -> 17/81) after won battle.
## Reaver: after battle +40 * creature AI value?? (MA:P = AI value?) per lost creature as hero experience. CHECK MA:P = ? (P = fight value?).
## Field Marshal: enemy hero spellbook blocked in round 1 (Field_Test, BH:M1); enemy hero mana halved at battle start; after winning vs hero: gold = loser level*400.
## Beast Lord (Communion, KO_Beast): at battle start 3 summoned stacks of a random creature by terrain (6 options per terrain, WoG ids), count by level: hero level*2 times (L1 x4, L2 x3, L3 x1.5, L4 x1, L5 /2, L6 /3, L7 /3), placed at fixed hexes.
## Guardian (GM Mage+GM Adv): each round resurrect (spell 38) all damaged stacks...

## Already corrected (26.12)
- GM Warrior Commander -> all troops +20% A/D/HP/damage/speed (user's choice: troops instead of commander).
- Master Warrior Hard Training 15% (extra hidden +5% bonus lots_hardTrainingMW).
## Still to read in the ERM: lines 15800-16473 (Cardinal special, legend reduce, Warlord special, Avenger penalty), Natural Healer (First Aid section ~8273-8934), Warpath/Battle Fortune (AC_Goblin_Support), Death Call / Divine Intervention precasts (12500-13040), Instructor (Hillfort), Devastation (Ignition), Strength in Numbers weekly troops.

## Secret classes (class choice code ~line 3830): Legend > Slayer/Avenger/Guardian > hybrids; General (all three >= Master) overrides Legend; Mystic (Illusionist) = wearing arts 213+255+263 overrides all; art 285 lets the player pick the class (key X).
- Slayer: W>=GM, M>=GM, A<Master. Avenger: W>=GM, A>=GM, M<Master. Guardian: M>=GM, A>=GM, W<Master.
- Avenger (confirmed by user screenshots, Legacy: Grandmaster Warrior 63 / Expert Mage 23 / Grandmaster Adventurer 65):
  - Perfect Blitz: at battle start every enemy stack is flagged "already acted" (bit 0x4000000) -> enemies do not act in round 1; own stacks (not war machines/commanders) +66 speed in round 1 (removed in round 2) -> can reach any hex.
  - Alert: at the start of round 3 every own stack gets Blind (2 rounds, power 3), Weakness (3 rounds, expert) and Slow (3 rounds, expert).
- Guardian: every round each own damaged stack is resurrected/healed (Resurrection spell 38 cast by hero, hero mana preserved) + own stacks become living (alive flag), lose mind/other immunities (bits 1024/131072/262144 cleared); KO_Avenger_Penalty actually targets Guardian: -1 Attack and -1 Defense to own stacks every round (not below 0).
- Slayer: Dark Ritual (+5% physical dmg per Mage skill, +5% spell dmg per Warrior skill; right-click marks an enemy target which also takes damage whenever another enemy takes damage), awakening spell 57 handling (~12030-12100).
- Slayer (confirmed by screenshots: GM Warrior 61 / GM Mage 60 / Expert Adventurer 30): abilities Dark Ritual + Warpath.
  - Dark Ritual: +5% physical damage per learned Mage-class skill, +5% spell damage per learned Warrior-class skill; right-click (CM4 subtype 14) on an enemy marks it as target (stored per battle); whenever another enemy stack takes physical or spell damage from the Slayer's side, the marked target takes the same damage (AI: random enemy target, not war machines). Lines ~11960-12100.
  - Warpath (also Reaver, Heretic): per day starts at 400 (OnEveryDay Heretic_Value=400); after each won battle the hero gets that many movement points, then the value drops by 80 (+30 back with art 232), never below 150 (200 with art 232). Battle Fortune: AC_Goblin_Support after the battle, chance 17/81 (~21%) (reduced if the hero has Adventurer-class skills - check the function), better rewards after day 30.
- Mystic (user screenshots): class points shown as 0 while active (real points in parentheses). Abilities: Illusion Army ("when attacking, an illusion identical to the unit is summoned and attacks together") and Mystic Protection ("all allies ignore the first attack of each battle; the shield regenerates on Defend; when the shield breaks or regenerates it deals damage proportional to hero spell power"). The mechanics are NOT in Advanced Classes Skills.erm (only names/texts) - probably in a LotS plugin; implement from the description + user's tests. Requires arts 213+255+263 worn together (names to be confirmed by the user).
