"""NOTE (27.12): the deployed artifacts mod (lots-mods/artifacts/content.zip) was later edited directly; it is the reference.

Build the 'artifacts' sub-mod of legacy-of-the-silence: Legacy of the Silence artifacts (ERA ids 171-285).

  python -I build_artifacts_mod.py <EmeraldArtifacts extract dir> <Polish description txt> <root out dir>

Inputs:
  - artraits.txt, artifact.def and AVA0nnn.def extracted from LotS Data/EmeraldArtifacts.pac (tools/lod.py)
  - Artefakty_LotS_opis.txt: Polish names and descriptions (made in chat, one entry per ERA id)

Output (under <root>/mods/artifacts):
  - content/config/lots/artifacts/artifacts.json   the artifacts
  - content/config/lots/artifacts/spells.json      hidden helper spells (set counters, battle-start effects)
  - content/sprites/lots/artifacts/...             icons (44x44) and map DEFs
  - mods/classes/                                  class-dependent parts (needs the advanced-classes sub-mod)
  - NOT_PORTED / PARTIAL lists are printed and written to artifacts_report.txt

Effects follow LotS descriptions where VCMI 1.7 JSON can express them. Set bonuses: every piece of a set gives
a hidden counter (SPECIFIC_SPELL_POWER of a set spell, val 1); set effects sit on every piece, gated by
HAS_ANOTHER_BONUS_LIMITER (counter >= pieces) and a shared "stacking" key so they count once.
"""
import csv
import io
import json
import os
import re
import shutil
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from h3def import Def  # noqa: E402
from build_classes_mod import (AUTHOR, AC_ID, COUNTER, ROOT_ID, VERSION, class_flag, write,  # noqa: E402
                               write_root)

MOD = "artifacts"
SCOPE = f"{ROOT_ID}.{MOD}"
S = lambda name: f"{SCOPE}:{name}"  # noqa: E731
SA = lambda name: f"{AC_ID}:{name}"  # noqa: E731
ROUNDS = 5  # duration of battle-start spells (LotS casts them with the hero's power; VCMI needs a number)

CLASS_MAP = {"T": "TREASURE", "N": "MINOR", "J": "MAJOR", "R": "RELIC", "S": "SPECIAL"}
SLOT_MAP = {"Head": "HEAD", "Shoulders": "SHOULDERS", "Neck": "NECK", "Right Hand": "RIGHT_HAND",
            "Left Hand": "LEFT_HAND", "Torso": "TORSO", "Feet": "FEET", "Left Ring": "RING", "Right Ring": "RING",
            "Misc 1": "MISC", "Misc 2": "MISC", "Misc 3": "MISC", "Misc 4": "MISC", "Misc 5": "MISC",
            "War Machine 4": "MISC", "Spell Book": "MISC"}

UNDEAD = ["skeleton", "skeletonWarrior", "walkingDead", "zombieLord", "wight", "wraith", "vampire", "vampireLord",
          "lich", "powerLich", "blackKnight", "dreadKnight", "boneDragon", "ghostDragon"]
WAR_MACHINES = ["ballista", "firstAidTent", "ammoCart", "catapult"]


# ---------------------------------------------------------------- bonus helpers
def prim(**kw):
    names = {"a": "attack", "d": "defence", "p": "spellpower", "k": "knowledge"}
    return [{"type": "PRIMARY_SKILL", "subtype": names[k], "val": v, "valueType": "BASE_NUMBER"}
            for k, v in kw.items() if v]


def allp(v):
    return prim(a=v, d=v, p=v, k=v)


def ob(spell, rounds=ROUNDS, mastery=3):
    return {"type": "OPENING_BATTLE_SPELL", "subtype": spell if ":" in spell else "spell." + spell,
            "val": rounds, "addInfo": mastery}


def spell(name, mastery=0):
    return {"type": "SPELL", "subtype": "spell." + name, "val": mastery}


def immune(name):
    return {"type": "SPELL_IMMUNITY", "subtype": "spell." + name}


def after_attack(name, chance, mastery=1, kind=0):
    return {"type": "SPELL_AFTER_ATTACK", "subtype": "spell." + name, "val": chance, "addInfo": [mastery, kind]}


def creatures(*ids):
    lims = [{"type": "CREATURE_TYPE_LIMITER", "creature": c, "includeUpgrades": False} for c in ids]
    return lims[0] if len(lims) == 1 else ["anyOf"] + lims


def limited(bonuses, lim):
    out = []
    for b in bonuses:
        b = dict(b)
        b["limiters"] = [lim] if isinstance(lim, dict) else lim
        out.append(b)
    return out


def art_spell(name, mastery=3, when=0, side=0, targets=0, rounds=0):
    """LOTS_ART_SPELL: when 0 battle start / 1 every round; side 0 own / 1 enemy; targets 0 all, N random, -1 first enemy"""
    return {"type": "LOTS_ART_SPELL", "subtype": name if ":" in name else "spell." + name, "val": mastery,
            "addInfo": [when, side, targets, rounds]}


def art_summon(creature, base=0, mode=0, mult=0, div=1):
    """LOTS_ART_SUMMON: base + mult * (mode 1 hero power, 2 hero level) / div creatures at battle start"""
    return {"type": "LOTS_ART_SUMMON", "subtype": creature if ":" in creature else "creature." + creature,
            "val": base, "addInfo": [mode, mult, div]}


def has(subtype, minimum):
    return {"type": "HAS_ANOTHER_BONUS_LIMITER", "bonusType": "SPECIFIC_SPELL_POWER", "bonusSubtype": subtype,
            "bonusMinValue": minimum}


# ---------------------------------------------------------------- sets
# name: (piece ids, {pieces: [bonus...]}, how much of the LotS effect is in)
SETS = {
    "lotsSetDespair": ([171, 172, 173, 174], {
        3: prim(a=5, d=5, p=4, k=4) + [{"type": "DOUBLE_DAMAGE_CHANCE", "val": 30}],
        4: prim(a=4, d=4, p=5, k=5) + [ob(S("lotsArtWither"), 99)]}),
    "lotsSetBarbarian": ([179, 207, 216], {3: [art_spell(S("lotsArtFrenzyEnemy"), 3, 0, 1, -1),
                                               art_spell("berserk", 3, 0, 1, -1)]}),
    "lotsSetSealed": ([180, 233, 243, 248], {3: prim(p=3, k=3) + [{"type": "LOTS_SPELL_COST", "val": 50}],
                                             4: prim(p=5, k=5) + [{"type": "LOTS_SPELL_COST", "val": 50},
                                                                  {"type": "LOTS_POWER_FROM_KNOWLEDGE", "val": 50}]}),
    "lotsSetAnduran": ([182, 205], {2: [{"type": "ATTACKS_ALL_ADJACENT"}]}),
    "lotsSetHarvest": ([193, 223, 241, 251], {3: prim(a=5) + [art_spell("age", 3, 1, 1, 1, 1)], 4: prim(a=5, p=8)}),
    "lotsSetDoom": ([206, 260, 264], {3: prim(p=10) + [{"type": "LOTS_SPELL_EXTRA_TARGETS", "subtype": "spell.implosion",
                                                        "val": 2}]}),
    "lotsSetDeath": ([210, 266, 267], {3: [{"type": "LOTS_SPELL_EXTRA_TARGETS", "subtype": "spell.animateDead",
                                            "val": 0}]}),
    "lotsSetForgottenKing": ([226, 235, 237], {3: prim(k=10) + [art_spell(S("lotsArtDragonStrength"), 3, 1, 0, 3, 1)]}),
    "lotsSetGuardian": ([242, 246, 265], {3: [{"type": "STACK_HEALTH", "val": 200, "valueType": "PERCENT_TO_ALL",
                                               "limiters": [{"type": "CREATURE_TYPE_LIMITER", "creature": S("lotsEmissaryOfPeace")}]}]}),
}
SET_OF = {i: s for s, (ids, _) in SETS.items() for i in ids}

# ---------------------------------------------------------------- effects per ERA id
# id: (bonuses, class-only bonuses {class: [bonus...]}, status, note EN, note PL)
#   status: "ok" (as in LotS), "part" (something missing), "alt" (stand-in effect)
E = {}


def eff(i, bonuses, status="ok", en="", pl="", classes=None):
    E[i] = (bonuses, classes or {}, status, en, pl)


eff(171, prim(a=16, d=-5) + [{"type": "MORALE", "val": 1}])
eff(172, prim(d=16, a=-5) + [{"type": "MORALE", "val": 1}])
eff(173, prim(k=14, p=-4) + [{"type": "MORALE", "val": 1}])
eff(174, prim(p=14, k=-4) + [{"type": "MORALE", "val": 1}])
eff(179, prim(a=20) + [{"type": "MORALE", "val": 3}, {"type": "LUCK", "val": 3}, {"type": "LOTS_NO_HERO_SPELLS"}])
eff(180, prim(p=5, d=-2) + [{"type": "LOTS_ICE_SLOW", "val": 2}])
eff(181, prim(a=5, d=5) + [{"type": "LOTS_SWAP_HEROES", "val": 50}], "alt",
    "The swap changes the Attack and Defense the troops fight with, and the Spell Points; the heroes keep their Power.",
    "Zamiana dotyczy Ataku i Obrony, z którymi walczą oddziały, oraz many; bohaterowie zachowują swoją Moc.")
eff(182, allp(5) + [{"type": "LOTS_ADJACENT_SMALL"}])
eff(183, prim(a=4, d=4), classes={"warlord": [{"type": "LOTS_ROUND_GROWTH", "val": 3}]})
eff(184, [{"type": "MOVEMENT", "subtype": "heroMovementLand", "val": 200}], "alt",
    "Legend Adventurer: +300 movement more (LotS: movement back when capturing a town).",
    "+200 ruchu; Legendarny Poszukiwacz Przygód: kolejne +300 ruchu (LotS: ruch przy zdobyciu miasta).",
    {"adventurerL": [{"type": "MOVEMENT", "subtype": "heroMovementLand", "val": 300}]})
eff(185, prim(p=3, k=3), "part", "The Legend Mage effect (Devastation) is not in VCMI.",
    "Brak efektu dla Legendarnego Maga (Dewastacja).")
eff(186, prim(p=3, k=3), "part", "The Beast Lord effect (Communion) is not in VCMI.",
    "Brak efektu dla Władcy Bestii (Komunia).")
eff(187, prim(p=3, a=3), "part", "The Reaver effect is not in VCMI.", "Brak efektu dla Łupieżcy.")
eff(188, prim(p=3), "alt", "Heretic: Slow, Sorrow and Forgetfulness on all enemies at battle start (no Berserk).",
    "Heretyk: na początku bitwy dodatkowo Spowolnienie, Smutek i Zapomnienie na wrogach (bez Berserka).",
    {"heretic": [ob("slow", 3), ob("sorrow", 3), ob("forgetfulness", 3)]})
eff(189, [{"type": "CHANGES_SPELL_COST_FOR_ALLY", "val": 3}, {"type": "CASTS", "val": 2}])
eff(190, prim(d=6), classes={"cardinal": [{"type": "LOTS_RESURRECT_AFTER_BATTLE"}]})
eff(192, [{"type": "STACKS_SPEED", "val": 1},
           {"type": "LOTS_EXTRA_ADVENTURE_CAST", "subtype": "spell.dimensionDoor", "val": 1}])
eff(193, prim(d=3) + [art_summon("skeletonWarrior", 10, 2, 3), art_summon("lich", 1, 2, 1, 3)], "alt",
    "Skeleton Legion: 10 + 3 x hero level Skeleton Warriors and 1 + hero level / 3 Liches.",
    "Legion Szkieletów: 10 + 3 x poziom bohatera Szkieletów-Wojowników i 1 + poziom / 3 Liszy.")
eff(194, prim(a=5) + [{"type": "LOTS_UNDEAD_SLAYER", "val": 100}])
eff(195, [after_attack("thunderbolt", 100)], "alt",
    "Lightning damage grows with the attacking stack's size, not the hero's level.",
    "Obrażenia pioruna zależą od liczebności oddziału, nie od poziomu bohatera.")
eff(196, [{"type": "MORALE", "val": 1}], "ok", "", "Bez dźwięku rogu.")
eff(198, [spell("townPortal", 3)])
eff(199, prim(d=3) + [ob("forgetfulness")])
eff(200, prim(a=5) + limited([{"type": "ADDITIONAL_ATTACK", "val": 2}], creatures("ballista")), "alt",
    "Instead of two extra Ballistae, the Ballista shoots 3 times.", "Zamiast dwóch dodatkowych balist balista strzela 3 razy.")
eff(201, prim(a=5), "ok", "", "", {"warriorL": [{"type": "ENEMY_DEFENCE_REDUCTION", "val": 40}]})
eff(202, prim(a=2) + [ob(S("lotsArtVampire"), 1)], "part",
    "The hero's Vampirism from Tears of Ashan 2 lasts twice as long (needs that mod).",
    "Wampiryzm z Tears of Ashan 2 rzucany przez bohatera trwa dwa razy dłużej (potrzebny ten mod).")
eff(203, prim(p=4) + [art_spell(S("lotsArtEnchant"), 3, 0, 0, 0)], "alt",
    "Enchant: +3 Attack and Defense and +20% magic resistance for the hero's Power in rounds.",
    "Zaczarowanie: +3 ataku i obrony oraz +20% odporności na magię na tyle rund, ile wynosi Moc bohatera.")
eff(204, prim(a=3, d=3, k=6, p=3) + [spell("frostRing"), immune("frostRing"), after_attack("frostRing", 20)], "alt",
    "Frost Ring instead of Blizzard (Blizzard does not exist in VCMI).",
    "Pierścień Mrozu zamiast Zamieci (Zamieci nie ma w VCMI).")
eff(205, [ob("prayer")])
eff(206, prim(a=-15, d=-5, p=22, k=5) + [{"type": "MORALE", "val": -1}, ob("curse")])
eff(207, prim(a=15, d=15, p=-15, k=-15) + [{"type": "MORALE", "val": 1}, ob("bless")])
eff(208, [ob("precision")])
eff(209, [ob("haste")])
eff(210, prim(d=6) + [ob("deathRipple", 1)])
eff(211, [{"type": "CREATURE_DAMAGE", "subtype": "creatureDamageBoth", "val": 1}]
    + [b for lvl, v in ((1, 20), (2, 16), (3, 12), (4, 8), (5, 4), (6, 2))
       for b in limited(prim(a=v, d=v), {"type": "CREATURE_LEVEL_LIMITER", "minLevel": lvl, "maxlevel": lvl})],
    "ok", "", "Premie dla poziomów 1-6: 20/16/12/8/4/2 (LotS nie podaje dokładnych liczb).")
eff(212, prim(a=2, d=2), "alt", "Field Marshal: an expert Force Field in the middle of the battlefield for 3 rounds.",
    "Feldmarszałek: eksperckie Pole Siłowe na środku pola bitwy na 3 rundy.",
    {"fieldMarshal": [art_spell("forceField", 3, 0, 0, -2, 3)]})
eff(214, [ob("shield")])
eff(216, prim(a=5) + [ob(S("lotsArtFrenzy"), 1)])
eff(217, [{"type": "GENERATE_RESOURCE", "subtype": "resource.gold", "val": 250}], "alt",
    "+250 gold per day (same stand-in as the Lord class ability).",
    "+250 złota dziennie (taki sam zamiennik jak zdolność klasowa Władca).")
eff(218, prim(p=3), "alt", "The Ghosts (hero Power) come from Tears of Ashan 2 (needs that mod).",
    "Duchy (tyle, ile Mocy bohatera) pochodzą z Tears of Ashan 2 (potrzebny ten mod).")
eff(219, [{"type": "HERO_SPELL_CASTS_PER_COMBAT_TURN", "val": 1, "valueType": "BASE_NUMBER"}], "part",
    "No +30 support magic effectiveness.", "Brak +30 skuteczności magii wspierającej.")
eff(220, prim(a=6, p=6) + [spell("chainLightning"), immune("chainLightning"), after_attack("chainLightning", 100, 1, 1)],
    "alt", "Melee attacks cast Chain Lightning (not the LotS damage formula).",
    "Ataki wręcz rzucają Łańcuch Piorunów (inna siła niż w LotS).")
eff(223, prim(a=2) + [ob("bloodlust"), {"type": "LOTS_DAILY_UPGRADE", "subtype": "creature.mage", "addInfo": "lich"}, {"type": "LOTS_DAILY_UPGRADE", "subtype": "creature.monk", "addInfo": "lich"}])
eff(224, allp(2) + [{"type": "SPELL", "subtype": S("lotsArtDwarfMine"), "val": 0}], "alt",
    "The hero gets the spell Dwarven Mines (as Land Mine, level 3 Earth) which summons Dwarves instead of mines.",
    "Bohater dostaje czar Krasnoludzkie Miny (jak Pole Minowe, 3 poziom Ziemi), który przywołuje Krasnoludy zamiast min.")
eff(225, prim(k=4) + [spell("townPortal")])
eff(226, prim(k=10))
eff(227, prim(a=3, d=3), classes={"*": {"warrior": 15, "adventurer": 15, "mage": -25}})
eff(228, prim(p=6), classes={"*": {"mage": 25, "warrior": -10, "adventurer": -10}})
eff(229, prim(d=3, k=3), classes={"*": {"adventurer": 15, "mage": 15, "warrior": -25}})
eff(230, prim(a=3, k=3), classes={"*": {"adventurer": 25, "warrior": -10, "mage": -10}})
eff(231, prim(a=6), classes={"*": {"warrior": 25, "adventurer": -10, "mage": -10}})
eff(232, prim(a=8, d=8) + [{"type": "MOVEMENT", "subtype": "heroMovementLand", "val": 200}], "alt",
    "Warpath = +200 movement (same stand-in as the class ability).",
    "Ścieżka Wojny = +200 ruchu (taki sam zamiennik jak zdolność klasowa).")
eff(233, prim(p=10) + [{"type": "LOTS_EXTRA_OFFENSIVE_CAST", "val": 1}])
eff(234, prim(a=3, p=3), classes={"*": {"warrior": 15, "mage": 15, "adventurer": -25}})
eff(235, [art_spell(S("lotsArtDragonStrength"), 3, 1, 0, 1, 1)], "alt",
    "Dragon Strength: +4 Attack and +25% damage for one round.", "Smocza Siła: +4 ataku i +25% obrażeń na jedną rundę.")
eff(236, prim(d=5) + [ob("quicksand", 99)])
eff(237, prim(k=5) + [immune("armageddon")])
eff(238, allp(5))
eff(240, allp(2) + [{"type": "LOTS_RANDOM_POSITIONS"}])
eff(241, prim(a=6, d=-2), "part", "Set (4 pieces): no Liches from Sacrifice.", "Zestaw (4 części): bez Liszy z Ofiary.")
eff(242, prim(d=6) + [{"type": "STACK_HEALTH", "val": 8}])
eff(243, prim(p=2, k=2) + [{"type": "LOTS_IGNORE_MAGIC_BLOCK"}])
eff(245, [{"type": "MOVEMENT", "subtype": "heroMovementLand", "val": 20, "valueType": "PERCENT_TO_BASE"}], "alt",
    "+20% land movement (as Advanced Logistics), also with Logistics; slow troops still slow the hero.",
    "+20% ruchu na lądzie (jak Zaawansowana Logistyka), także z Logistyką; wolne jednostki nadal spowalniają.")
eff(246, prim(d=6))
eff(248, prim(p=5, k=5), "part", "Releasing the seal (Shift+click) is not in VCMI.",
    "Brak zdejmowania pieczęci (Shift+klik).")
eff(249, [ob("slow")])
eff(251, prim(a=6, d=-2), "part", "Set (4 pieces): no Liches from Sacrifice.", "Zestaw (4 części): bez Liszy z Ofiary.")
eff(252, [ob("dispel", 1)])
eff(253, [{"type": "LOTS_RANDOM_SPELL_AFTER_SHOT", "subtype": "spell." + s, "val": 2}
           for s in ("weakness", "slow", "curse", "misfortune", "sorrow", "forgetfulness")], "alt",
    "The random debuff is one of: Weakness, Slow, Curse, Misfortune, Sorrow, Forgetfulness (advanced level).",
    "Losowe osłabienie to jedno z: Osłabienie, Spowolnienie, Przekleństwo, Pech, Smutek, Zapomnienie (poziom zaawansowany).")
eff(254, prim(d=6) + [ob("destroyUndead", 1)])
eff(256, allp(3) + [dict(b, propagator="BATTLE_WIDE",
                         limiters=["CREATURES_ONLY", {"type": "FACTION_LIMITER", "faction": "inferno"}])
                    for b in ({"type": "GENERAL_DAMAGE_PREMY", "val": 30},
                              {"type": "GENERAL_DAMAGE_REDUCTION", "subtype": "damageTypeAll", "val": 30})])
eff(258, prim(a=5, d=5) + [{"type": "ADDITIONAL_RETALIATION", "val": 1}, {"type": "LOTS_RETALIATION_DAMAGE", "val": 100}])
eff(259, prim(p=5) + [{"type": "LOTS_SPELL_EXTRA_TARGETS", "subtype": "spell.resurrection", "val": 0, "addInfo": 3}])
eff(260, prim(p=5) + [ob("poison")])
eff(264, prim(p=5) + [{"type": "LOTS_DESTROY_CORPSES"}])
eff(265, [{"type": "STACK_HEALTH", "val": 8}, art_summon(S("lotsEmissaryOfPeace"), 1),
           {"type": "STACK_HEALTH", "val": 100, "updater": "TIMES_HERO_LEVEL",
            "limiters": [{"type": "CREATURE_TYPE_LIMITER", "creature": S("lotsEmissaryOfPeace")}]}], "alt",
    "Devotion: the Emissary takes half of the damage dealt to adjacent allies. Its health grows by 100 per hero level.",
    "Oddanie: Emisariusz przyjmuje połowę obrażeń zadawanych sąsiednim sojusznikom. Jego zdrowie rośnie o 100 na poziom bohatera.")
eff(266, prim(p=8) + [{"type": "UNDEAD"}, spell("animateDead")])
eff(267, prim(p=4, k=4) + [{"type": "LOTS_SPELL_ANY_TARGET", "subtype": "spell." + x} for x in ("frenzy", "teleport")])
eff(268, allp(3) + [{"type": "LOTS_BALLISTA_FOLLOWUP"}])
eff(276, limited([{"type": "STACK_HEALTH", "val": 2500}], creatures(*WAR_MACHINES)))
eff(277, allp(12) + [{"type": "ADDITIONAL_ATTACK", "val": 1}])
eff(278, allp(8) + [{"type": "GENERAL_DAMAGE_REDUCTION", "subtype": "damageTypeAll", "val": 30},
                    {"type": "SPELL_DAMAGE_REDUCTION", "subtype": "spellSchool.any", "val": 30},
                    {"type": "LOTS_ART_SHIELD", "val": 50}])
eff(279, allp(8) + [{"type": "SPECIFIC_SPELL_DAMAGE", "subtype": "spell.fireball", "val": 100},
                    {"type": "LOTS_IGNORE_RESISTANCE", "subtype": "spell.fireball"}])
eff(280, allp(8) + [immune("armageddon"), after_attack("armageddon", 20, 3),
                    {"type": "LOTS_IGNORE_RESISTANCE", "subtype": "spell.armageddon"}])
eff(281, allp(5) + [{"type": "FLYING"}, {"type": "STACKS_SPEED", "val": 10},
                    {"type": "MOVEMENT", "subtype": "heroMovementLand", "val": 200},
                    {"type": "LOTS_BATTLE_MOVEMENT", "val": 10}], "alt",
    "+200 hero movement; every won battle adds 10 land movement for good.",
    "Ruch bohatera +200; każda wygrana bitwa trwale dodaje 10 punktów ruchu na lądzie.")
eff(284, allp(5) + [spell("dimensionDoor", 3)], "alt", "Expert Dimension Door instead of a daily jump anywhere.",
    "Ekspercka Brama Wymiarów zamiast codziennego skoku w dowolne miejsce.")

eff(197, [art_summon(e, 0, 1, 1, 2) for e in ("fireElemental", "earthElemental", "waterElemental", "airElemental")],
    "alt", "Summons each of the four Elementals: hero Power / 2 of each.",
    "Przywołuje po jednym oddziale każdego z czterech Żywiołaków: Moc bohatera / 2 każdego.")

eff(215, [{"type": "LOTS_SUMMON_EXTRA", "val": 1}])

eff(221, [{"type": "LOTS_CLONE_EXTRA", "val": 1}, {"type": "LOTS_SPELL_ANY_TARGET", "subtype": "spell.clone"}])

eff(191, [{"type": "LOTS_CONSUME_ON_EQUIP", "val": 1}])

eff(270, [{"type": "LOTS_CONSUME_ON_EQUIP", "val": 2}])

eff(239, [{"type": "LOTS_ADVENTURE_EXPERT"}])

eff(263, [{"type": "LOTS_ACTS_FIRST"}])

eff(257, [{"type": "LOTS_DAILY_UPGRADE", "subtype": "creature.peasant", "addInfo": "troglodyte"}, {"type": "LOTS_DAILY_UPGRADE", "subtype": "creature.halfling", "addInfo": "troglodyte"}, {"type": "LOTS_DAILY_UPGRADE", "subtype": "creature.angel", "addInfo": "devil"}, {"type": "LOTS_DAILY_UPGRADE", "subtype": "creature.archangel", "addInfo": "archDevil"}], "part",
    "Angels become Devils (there are no Satans in VCMI).",
    "Anioły zamieniają się w Diabły (w VCMI nie ma Szatanów).")

eff(261, [{"type": "LOTS_DAILY_CREATURES", "subtype": "creature.peasant", "val": 1},
           {"type": "CREATURE_DAMAGE", "subtype": "creatureDamageBoth", "val": 1,
            "limiters": [{"type": "CREATURE_TYPE_LIMITER", "creature": "peasant", "includeUpgrades": False}]}], "alt",
    "The Peasants' extra damage equal to their number: +1 damage for every Peasant.",
    "Dodatkowe obrażenia Chłopów równe ich liczbie: +1 obrażeń na każdego Chłopa.")

eff(222, [art_spell("landMine", mastery=2, targets=-3)], "part",
    "Advanced Land Mine at battle start (a second copy of Witchking Artifacts' Dwarven Mine).",
    "Zaawansowane Pole Minowe na początku bitwy (druga wersja Dwarven Mine z Witchking Artifacts).")
eff(247, [{"type": "LOTS_TROGLODYTE_RISE"}, {"type": "NO_LUCK"}], "part",
    "After a won battle the destroyed stacks rise as Troglodytes of the same total health; luck is always 0.",
    "Po wygranej bitwie zniszczone oddziały powstają jako Troglodyci o tej samej łącznej liczbie punktów życia; szczęście zawsze 0.")
eff(269, [{"type": "LOTS_DIG_HAMMER"}], "part",
    "Digging takes half of the movement and finds resources; no underground attackers, the Grail is not destroyed.",
    "Kopanie zabiera połowę ruchu i daje surowce; bez ataku spod ziemi, Graal nie jest niszczony.")
eff(272, [{"type": "LOTS_CONSUME_ON_EQUIP", "val": 4}], "part", "The hero loses 5 levels.", "Bohater traci 5 poziomów.")
eff(273, [{"type": "LOTS_FIRST_ROUND_HASTE", "val": 2}], "alt",
    "New effect chosen by the user (army stack experience is off in this game).",
    "Nowy efekt zamiast doświadczenia oddziałów (wyłączonego w tej grze).")
eff(282, allp(5) + [{"type": "LOTS_EXP_REGRESSION"}], "part",
    "Experience from any source is taken away instead of given.", "Doświadczenie z każdego źródła jest odbierane zamiast dawane.")
eff(283, allp(5) + [{"type": "LOTS_FOREIGN_UPGRADE"}])

# the user (20.12): Dragon Fury becomes the Dragon Relic
TEXT_OVERRIDE = {
    250: ("Dragon Relic", "Once a week one dragon joins the hero's army: a Faerie, Rust, Crystal or Azure Dragon.",
          "Smoczy Relikt", "Raz na tydzień do armii bohatera dołącza jeden smok: Czarodziejski, Rdzawy, Kryształowy lub Błękitny."),
    273: ("Crystal of Time", "In the first round of every battle all the hero's troops get +2 Speed and move before all the enemies.",
          "Kryształ Czasu", "W pierwszej rundzie każdej bitwy wszystkie oddziały bohatera mają +2 do szybkości i ruszają się przed wszystkimi wrogami."),
}
eff(250, [{"type": "LOTS_WEEKLY_CREATURE", "subtype": "creature." + c, "val": 1}
          for c in ("fairieDragon", "rustDragon", "crystalDragon", "azureDragon")], "alt",
    "New effect chosen by the user instead of the LotS Dragon Fury.",
    "Nowy efekt zamiast Smoczej Furii z LotS.")

NOT_PORTED = {
    213: ("left out on purpose: Commander artifact", "pominięty celowo: artefakt dowódcy"),
    255: ("free teleport by right-click in battle", "darmowy teleport prawym klikiem w bitwie"),
    262: ("hero swap by hotkey", "zamiana bohaterów klawiszem"),
    271: ("consumed on use (change town faction)", "jednorazowy (zmiana frakcji miasta)"),
    274: ("consumed on equip (pick a skill)", "jednorazowy (wybór umiejętności)"),
    275: ("left out on purpose: Commander artifact", "pominięty celowo: artefakt dowódcy"),
    285: ("free choice of class by hotkey", "wybór klasy klawiszem"),
}


# icons that other installed mods already use: recolor ours so the two artifacts can be told apart
#   224 Dwarf King's Armor = The Great Expansion "Mail of Enlightenment" -> silver
#   253 Elf King's Arrow   = Wake of Gods "Gold Tower Arrow"             -> green (elven)
ICON_TINT = {224: "silver", 253: "green"}


def tint(img, mode):
    import colorsys
    px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = px[x, y]
            if not a:
                continue
            h, l, sat = colorsys.rgb_to_hls(r / 255, g / 255, b / 255)
            if mode == "silver":
                l, sat = min(1.0, l * 1.12 + 0.04), sat * 0.12
                h = 0.6
            elif mode == "green" and sat > 0.15:  # leave the grey steel tip alone
                h = 0.33
            r, g, b = colorsys.hls_to_rgb(h, l, sat)
            px[x, y] = (int(r * 255), int(g * 255), int(b * 255), a)
    return img


# ---------------------------------------------------------------- data from LotS
def read_artraits(path):
    raw = open(path, "rb").read().decode("cp1250", errors="replace")
    lines = raw.split("\r\n")
    header = lines[1].split("\t")
    out = {}
    for i, line in enumerate(lines[2:]):
        f = line.split("\t")
        if not 171 <= i <= 285 or len(f) < 23:
            continue
        slots = []
        for k in range(2, 21):
            if f[k].strip().lower() == "x":
                s = SLOT_MAP[header[k]]
                if s not in slots:
                    slots.append(s)
        desc = f[22].strip().strip('"')
        desc = desc.replace("ˇŻ", "'").replace("ˇ°", '"').replace("ˇ±", '"')
        desc = re.sub(r"\{~[^}]*\}", "", desc)
        desc = re.sub(r"[ \t]+", " ", desc).strip()
        desc = re.sub(r"^\{[^}]*\}\s*", "", desc)
        out[i] = {"name": f[0].strip(), "value": int(f[1]) if f[1].strip().isdigit() else 0,
                  "class": CLASS_MAP[f[21].strip()], "slots": slots, "desc": desc}
    return out


def read_polish(path):
    """{id: (polish name, polish description)} and {set name EN: polish text} from Artefakty_LotS_opis.txt."""
    text = open(path, encoding="utf-8").read()
    part2 = text.split("CZĘŚĆ 2.")[1].split("UWAGI")[0]
    out = {}
    for m in re.finditer(r"^(\d{3}) – (.+?) \((.+?)\) \[[^\]]*\](?: \([^)]*\))?\n((?:      .*\n)+)", part2, re.M):
        body = " ".join(x.strip() for x in m.group(4).splitlines())
        body = re.sub(r"\s*\(W VCMI jest podobny.*?\)", "", body)
        out[int(m.group(1))] = (m.group(3).strip(), body.strip())
    part1 = text.split("CZĘŚĆ 1.")[1].split("CZĘŚĆ 2.")[0]
    sets = {}
    for block in re.split(r"\n\n", part1):
        m = re.match(r"\s*([A-Z' ]+?) \((.+?)\)", block)
        if m:
            rows = block.splitlines()
            first = next((n for n, x in enumerate(rows) if re.match(r"\s+\d części:", x)), len(rows))
            sets[m.group(1).strip()] = (m.group(2), " ".join(x.strip() for x in rows[first:]))
    return out, sets


SET_TITLE = {"lotsSetDespair": "UNENDING DESPAIR", "lotsSetBarbarian": "BARBARIAN LORD'S SET",
             "lotsSetSealed": "SEALED WIZARD'S ROBE", "lotsSetAnduran": "ANDURAN'S LEGACY",
             "lotsSetHarvest": "BOUNTIFUL HARVEST", "lotsSetDoom": "DOOM SET", "lotsSetDeath": "DEATH SET",
             "lotsSetForgottenKing": "FORGOTTEN KING'S ARMOR", "lotsSetGuardian": "GUARDIAN SET"}


def key_of(name):
    words = re.sub(r"[^A-Za-z0-9 ]", "", name).split()
    return "lots" + "".join(w[:1].upper() + w[1:] for w in words)


# ---------------------------------------------------------------- helper spells
def spells():
    school = {"air": False, "earth": False, "fire": False, "water": False}
    out = {}
    for s in SETS:
        out[s] = {"type": "ability", "targetType": "NO_TARGET", "name": "LotS set counter", "school": school,
                  "level": 0, "power": 0, "defaultGainChance": 0, "gainChance": {},
                  "flags": {"special": True, "indifferent": True},
                  "graphics": {"iconEffect": "lots/artifacts/setCounter", "iconImmune": "lots/artifacts/setCounter"},
                  "levels": {"base": {"cost": 0, "range": "0", "power": 0, "description": "Internal counter. Never cast."},
                             "none": {}, "basic": {}, "advanced": {}, "expert": {}}}

    def battle(name, title, desc, effects, positive, anim, sound):
        out[name] = {"type": "ability", "targetType": "CREATURE", "name": title, "school": school, "level": 1,
                     "power": 0, "defaultGainChance": 0, "gainChance": {},
                     "flags": {"special": True, "positive" if positive else "negative": True},
                     "animation": {"affect": [anim]}, "sounds": {"cast": sound},
                     "graphics": {"iconEffect": f"lots/artifacts/{name}", "iconImmune": f"lots/artifacts/{name}"},
                     "levels": {"base": {"cost": 0, "range": "0", "power": 0, "description": desc,
                                         "targetModifier": {"smart": True}, "effects": effects},
                                "none": {}, "basic": {}, "advanced": {}, "expert": {"range": "X"}}}

    def timed(btype, val, vt="ADDITIVE_VALUE", subtype=None):
        b = {"type": btype, "val": val, "valueType": vt, "duration": "N_TURNS"}
        if subtype:
            b["subtype"] = subtype
        return b

    battle("lotsArtWither", "Unending Despair", "{Unending Despair}\n\n-40% health.",
           {"stackHealth": timed("STACK_HEALTH", -40, "PERCENT_TO_ALL")}, False, "C17SPW0", "WEAKNESS")
    battle("lotsArtVampire", "Vampiric Touch", "{Vampiric Touch}\n\nDrains life from the attacked unit.",
           {"drain": timed("LIFE_DRAIN", 100)}, True, "C13SPE0", "BLOODLUS")
    battle("lotsArtFrenzy", "Frenzy", "{Frenzy}\n\nDefense turns into attack.",
           {"frenzy": timed("IN_FRENZY", 100)}, True, "C01SPF0", "FRENZY")
    # Barbarian Lord's Set: Frenzy thrown at the enemy that acts first
    battle("lotsArtFrenzyEnemy", "Frenzy", "{Frenzy}\n\nDefense turns into attack.",
           {"frenzy": timed("IN_FRENZY", 100)}, False, "C01SPF0", "FRENZY")
    # ERA spells of LotS that VCMI does not have (our reading of their effect)
    battle("lotsArtDragonStrength", "Dragon Strength", "{Dragon Strength}\n\n+4 Attack and +25% damage.",
           {"attack": timed("PRIMARY_SKILL", 4, subtype="primarySkill.attack"),
            "damage": timed("CREATURE_DAMAGE", 25, "PERCENT_TO_BASE", "creatureDamageBoth")}, True, "C04SPE0", "BLOODLUS")
    battle("lotsArtEnchant", "Enchant", "{Enchant}\n\n+3 Attack and Defense, +20% magic resistance.",
           {"attack": timed("PRIMARY_SKILL", 3, subtype="primarySkill.attack"),
            "defence": timed("PRIMARY_SKILL", 3, subtype="primarySkill.defence"),
            "resist": timed("MAGIC_RESISTANCE", 20)}, True, "C01SPW", "BLESS")
    # Dwarf King's Armor: "Land Mine summons Dwarves" - its own Earth spell (level 3, cost of Land Mine)
    out["lotsArtDwarfMine"] = {
        "type": "combat", "targetType": "NO_TARGET", "name": "Dwarven Mines", "school": {"air": False, "earth": True, "fire": False, "water": False},
        "level": 3, "power": 10, "defaultGainChance": 0, "gainChance": {}, "flags": {"special": True, "indifferent": True},
        "animation": {"cast": ["C12SPE0"]}, "sounds": {"cast": "SUMMELEM"},
        "graphics": {"iconBook": "lots/artifacts/spells/lotsArtDwarfMineBook", "iconScroll": "lots/artifacts/spells/lotsArtDwarfMineScroll",
                     "iconEffect": "lots/artifacts/lotsArtDwarfMine", "iconScenarioBonus": "lots/artifacts/lotsArtDwarfMine"},
        "levels": {"base": {"cost": 18, "range": "0", "power": 2, "description": "{Dwarven Mines}\n\nInstead of mines, the Dwarf King's Armor brings Dwarves: hero Power x 2 (Advanced Earth Magic x 3, Expert x 4).",
                            "battleEffects": {"summon": {"type": "core:summon", "id": "dwarf", "permanent": False, "exclusive": False}}},
                   "none": {}, "basic": {"power": 2}, "advanced": {"power": 3}, "expert": {"power": 4}}}
    return out


def emissary_creature():
    return {"lotsEmissaryOfPeace": {
        "name": {"singular": "Emissary of Peace", "plural": "Emissaries of Peace"}, "faction": "neutral", "special": True,
        "level": 6, "cost": {"gold": 30000}, "speed": 4, "hitPoints": 2000, "attack": 0, "defense": 10,
        "damage": {"min": 1, "max": 1}, "fightValue": 10, "aiValue": 2000, "growth": 0, "hasDoubleWeek": False,
        "advMapAmount": {"min": 1, "max": 1},
        "abilities": {"teleporting": {"type": "FLYING", "subtype": "movementTeleporting"},
                      "spellImmunity": {"type": "LEVEL_SPELL_IMMUNITY", "val": 5},
                      "devotion": {"type": "LOTS_SHARE_DAMAGE", "val": 50}},
        "graphics": {"animation": "lots/artifacts/emissary/zm161g", "iconSmall": "lots/artifacts/emissary/CPrS161G",
                     "iconLarge": "lots/artifacts/emissary/CPrL161G", "timeBetweenFidgets": 1,
                     "animationTime": {"walk": 2, "attack": 1, "idle": 10}},
        "sound": {"attack": "AAGLATTK.wav", "defend": "AAGLDFND.wav", "killed": "AAGLKILL.wav", "move": "AAGLMOVE.wav",
                  "wince": "AAGLWNCE.wav"}}}


# ---------------------------------------------------------------- build
def build(extract, polish_path, root):
    arts = read_artraits(os.path.join(extract, "artraits.txt"))
    pl, pl_sets = read_polish(polish_path)
    icons = Def(os.path.join(extract, "artifact.def"))
    base = os.path.join(root, "mods", MOD)
    shutil.rmtree(base, ignore_errors=True)
    sprites = os.path.join(base, "content", "sprites", "lots", "artifacts")
    os.makedirs(os.path.join(sprites, "icons"), exist_ok=True)
    os.makedirs(os.path.join(sprites, "map"), exist_ok=True)

    config, tr_pl, class_patch, report = {}, {}, {}, {"part": [], "alt": [], "skip": []}
    for i, a in sorted(arts.items()):
        if i in NOT_PORTED:
            report["skip"].append((i, a["name"], *NOT_PORTED[i]))
            continue
        if i not in E:
            continue
        bonuses, classes, status, note_en, note_pl = E[i]
        key = key_of(a["name"])
        if i in TEXT_OVERRIDE:
            o = TEXT_OVERRIDE[i]
            a = dict(a, name=o[0], desc=o[1])
            pl[i] = (o[2], o[3])
        frame = icons.groups[0][i]
        img = icons.image(frame)
        if i in ICON_TINT:
            img = tint(img, ICON_TINT[i])
        img.save(os.path.join(sprites, "icons", key + ".png"))
        src = [f for f in os.listdir(extract) if f.lower() == f"ava{i:04d}.def"][0]
        shutil.copy(os.path.join(extract, src), os.path.join(sprites, "map", f"AVA{i:04d}.def"))

        bl = {}
        for n, b in enumerate(bonuses):
            bl[f"b{n}"] = b
        s = SET_OF.get(i)
        if s:
            bl["setPiece"] = {"type": "SPECIFIC_SPELL_POWER", "subtype": S(s), "val": 1, "valueType": "BASE_NUMBER",
                              "stacking": "ALWAYS", "hidden": True}
            for pieces, sb in SETS[s][1].items():
                for n, b in enumerate(sb):
                    b = dict(b)
                    b["limiters"] = [has(S(s), pieces)] + (b.get("limiters") or [])
                    b["stacking"] = f"{s}_{pieces}_{n}"
                    bl[f"set{pieces}_{n}"] = b
        en_note = f"\n\n{{VCMI:}} {note_en}" if note_en else ""
        pl_name, pl_desc = pl[i]
        pl_note = f"\n\n{{VCMI:}} {note_pl}" if note_pl else ""
        set_pl = ""
        if s:
            title, txt = pl_sets[SET_TITLE[s]]
            set_pl = f"\n\n{{{title}}} {txt}"
        config[key] = {
            "type": ["HERO"], "class": a["class"], "slot": a["slots"][0] if len(a["slots"]) == 1 else a["slots"],
            "value": a["value"],
            "text": {"name": a["name"], "description": f"{{{a['name']}}}\n\n{a['desc']}{en_note}",
                     "event": f"You have found the {a['name']}."},
            "graphics": {"image": f"lots/artifacts/icons/{key}",
                         "map": f"lots/artifacts/map/AVA{i:04d}"},
            "bonuses": bl,
        }
        tr_pl[f"artifact.{SCOPE}.{key}.name"] = pl_name
        tr_pl[f"artifact.{SCOPE}.{key}.description"] = f"{{{pl_name}}}\n\n{pl_desc}{set_pl}{pl_note}"
        tr_pl[f"artifact.{SCOPE}.{key}.event"] = f"Znajdujesz: {pl_name}."
        if classes:
            patch = {}
            for c, cb in classes.items():
                if c == "*":  # class points
                    for pool, v in cb.items():
                        patch[f"cls_{pool}"] = {"type": "SPECIFIC_SPELL_POWER", "subtype": SA(COUNTER[pool]),
                                                "val": v, "valueType": "BASE_NUMBER", "stacking": "ALWAYS",
                                                "hidden": True}
                else:
                    for n, b in enumerate(cb):
                        b = dict(b)
                        b["limiters"] = [has(SA(class_flag(c)), 1)]
                        patch[f"cls_{c}_{n}"] = b
            class_patch[f"{SCOPE}:{key}"] = {"bonuses": patch}
        if status in ("part", "alt"):
            report[status].append((i, a["name"], note_en, note_pl))

    war_banner(config, tr_pl, sprites)
    cfg = os.path.join(base, "content", "config", "lots", "artifacts")
    write(os.path.join(cfg, "artifacts.json"), config)
    write(os.path.join(cfg, "spells.json"), spells())
    write(os.path.join(cfg, "creatures.json"), emissary_creature())
    tr_pl[f"creatures.{SCOPE}.lotsEmissaryOfPeace.name.singular"] = "Emisariusz Pokoju"
    tr_pl[f"creatures.{SCOPE}.lotsEmissaryOfPeace.name.plural"] = "Emisariusze Pokoju"
    tr_pl[f"spell.{SCOPE}.lotsArtDwarfMine.name"] = "Krasnoludzkie Miny"
    tr_pl[f"spell.{SCOPE}.lotsArtDwarfMine.description.base"] = ("{Krasnoludzkie Miny}\n\nZamiast min Zbroja "
        "Krasnoludzkiego Króla przywołuje Krasnoludy: Moc bohatera x 2 (zaawansowana Magia Ziemi x 3, ekspercka x 4).")
    write(os.path.join(cfg, "texts-polish.json"), tr_pl)
    emi_src = os.environ.get("LOTS_EMISSARY_DIR", "/tmp/emis")
    emi_dst = os.path.join(sprites, "emissary")
    os.makedirs(emi_dst, exist_ok=True)
    shutil.copy(os.path.join(emi_src, "sprites", "creatures", "emissaryOfPeace", "zm161g.def"), emi_dst)
    for name in ("CPrS161G", "CPrL161G"):
        Image.open(os.path.join(emi_src, "data", "creatures", "emissaryOfPeace", name + ".bmp")).convert("RGBA").save(
            os.path.join(emi_dst, name + ".png"))
    # Dwarven Mines icons: the Dwarf King's Armor icon on spell-book / scroll sized canvases
    os.makedirs(os.path.join(sprites, "spells"), exist_ok=True)
    armor = icons.image(icons.groups[0][224]).convert("RGBA")
    for name, size in (("lotsArtDwarfMineBook", (83, 61)), ("lotsArtDwarfMineScroll", (58, 64))):
        canvas = Image.new("RGBA", size, (0, 0, 0, 0))
        canvas.alpha_composite(armor, ((size[0] - armor.width) // 2, (size[1] - armor.height) // 2))
        canvas.save(os.path.join(sprites, "spells", name + ".png"))
    write(os.path.join(cfg, "texts-polish.json"), tr_pl)
    # spell effect icons: reuse the icon of a fitting artifact
    for name, src in (("setCounter", 171), ("lotsArtWither", 171), ("lotsArtVampire", 202), ("lotsArtFrenzy", 216),
                      ("lotsArtFrenzyEnemy", 179), ("lotsArtDragonStrength", 235), ("lotsArtEnchant", 203),
                      ("lotsArtDwarfMine", 224)):
        icons.image(icons.groups[0][src]).resize((24, 24)).save(os.path.join(sprites, name + ".png"))
    write(os.path.join(base, "mod.json"), {
        "name": "Artifacts", "description": f"{len(config)} artifacts from Legacy of the Silence (ERA ids 171-285), "
        "with their set bonuses. Effects VCMI cannot do are left out or replaced; each artifact says so in its description.",
        "polish": {"name": "Artefakty", "description": f"{len(config)} artefaktów z Legacy of the Silence (numery ERA "
                   "171-285) z premiami za zestawy. Efekty, których VCMI nie potrafi, są pominięte albo zastąpione; "
                   "opis każdego artefaktu o tym mówi.", "translations": ["config/lots/artifacts/texts-polish.json"]},
        "version": VERSION, "author": AUTHOR, "modType": "Artifacts",
        "artifacts": ["config/lots/artifacts/artifacts.json"], "spells": ["config/lots/artifacts/spells.json"],
        "creatures": ["config/lots/artifacts/creatures.json"],
    })
    cdir = os.path.join(base, "mods", "classes")
    write(os.path.join(cdir, "content", "config", "lots", "artifacts", "classArtifacts.json"), class_patch)
    write(os.path.join(cdir, "mod.json"), {
        "name": "Artifacts: class effects", "description": "Class points and class-only effects of LotS artifacts. "
        "Turns on automatically together with Advanced Classes.",
        "polish": {"name": "Artefakty: efekty klas", "description": "Punkty klas i efekty tylko dla klas z artefaktów "
                   "LotS. Działa razem z modułem Zaawansowane klasy."},
        "version": VERSION, "author": AUTHOR, "modType": "Compatibility",
        "depends": [AC_ID], "artifacts": ["config/lots/artifacts/classArtifacts.json"],
    })
    # Staff of the Afterlife: Ghosts from Tears of Ashan 2 (a cross-mod creature needs its own sub-mod)
    key218 = key_of(arts[218]["name"])
    tdir = os.path.join(base, "mods", "compat-toa2")
    write(os.path.join(tdir, "content", "config", "lots", "artifacts", "toa2Artifacts.json"),
          {f"{SCOPE}:{key218}": {"bonuses": {"ghosts": art_summon("tears-of-ashan2:creature.mdtGhost", 0, 1, 1)}},
           f"{SCOPE}:{key_of(arts[202]['name'])}": {"bonuses": {"vampirism": {
               "type": "LOTS_SPELL_DURATION_PERCENT", "subtype": "tears-of-ashan2:spell.mdtVampirism", "val": 100}}}})
    write(os.path.join(tdir, "mod.json"), {
        "name": "Artifacts: Tears of Ashan 2 creatures", "description": "Staff of the Afterlife summons Ghosts (hero Power) "
        "from Tears of Ashan 2 at the start of every battle.",
        "polish": {"name": "Artefakty: istoty Tears of Ashan 2", "description": "Kostur Zaświatów przywołuje na początku "
                   "każdej bitwy Duchy z Tears of Ashan 2 (tyle, ile Mocy ma bohater)."},
        "version": VERSION, "author": AUTHOR, "modType": "Compatibility",
        "depends": ["tears-of-ashan2"], "artifacts": ["config/lots/artifacts/toa2Artifacts.json"],
    })
    return config, report


# The War Banner (the user, 20.12; LotS / WoG Warlord's Banner): a stack artifact; when it is put on a troop the player
# picks two of these bonuses (engine: LOTS_WAR_BANNER, CGameHandler::lotsWarBannerChoose). "+50% experience" is left out:
# stack experience is off. Doubling the current bonus from experience is the WoG +10% of the stat.
BANNER_OPTIONS = [
    ("+2 Health (+10%)", "+2 do życia (+10%)",
     [{"type": "STACK_HEALTH", "val": 2}, {"type": "STACK_HEALTH", "val": 10, "valueType": "PERCENT_TO_ALL"}]),
    ("+2 Attack (+10%)", "+2 do ataku (+10%)",
     [{"type": "PRIMARY_SKILL", "subtype": "primarySkill.attack", "val": 2},
      {"type": "PRIMARY_SKILL", "subtype": "primarySkill.attack", "val": 10, "valueType": "PERCENT_TO_ALL"}]),
    ("+2 Defense (+10%)", "+2 do obrony (+10%)",
     [{"type": "PRIMARY_SKILL", "subtype": "primarySkill.defence", "val": 2},
      {"type": "PRIMARY_SKILL", "subtype": "primarySkill.defence", "val": 10, "valueType": "PERCENT_TO_ALL"}]),
    ("+1 Damage (+10%)", "+1 do obrażeń (+10%)",
     [{"type": "CREATURE_DAMAGE", "subtype": "creatureDamageBoth", "val": 1},
      {"type": "CREATURE_DAMAGE", "subtype": "creatureDamageBoth", "val": 10, "valueType": "PERCENT_TO_ALL"}]),
    ("+1 Speed", "+1 do szybkości", [{"type": "STACKS_SPEED", "val": 1}]),
    ("Reduces the target's Defense by 25%", "Obniża obronę celu o 25%", [{"type": "ENEMY_DEFENCE_REDUCTION", "val": 25}]),
    ("25% chance to block 50% of the damage", "25% szans na zablokowanie 50% obrażeń", [{"type": "LOTS_PARTIAL_BLOCK", "val": 25}]),
    ("2 extra retaliations", "2 dodatkowe kontrataki", [{"type": "ADDITIONAL_RETALIATION", "val": 2}]),
]


def war_banner(config, tr_pl, sprites):
    src = os.environ.get("LOTS_WOG_STACKART_DIR", "/tmp/wsa")
    dst = os.path.join(sprites, "warBanner")
    os.makedirs(dst, exist_ok=True)
    shutil.copy(os.path.join(src, "sprites", "artifacts", "zart156.def"), dst)
    for name in ("HrArt156", "HrArt156L"):
        Image.open(os.path.join(src, "data", "artifacts", name + ".bmp")).convert("RGBA").save(os.path.join(dst, name + ".png"))
    gfx = {"image": "lots/artifacts/warBanner/HrArt156", "scenarioBonus": "lots/artifacts/warBanner/HrArt156L",
           "map": "lots/artifacts/warBanner/zart156"}
    marker = lambda t, v: {"type": t, "val": v, "hidden": True}
    desc_en = ("When put on a troop, the War Banner gives it two bonuses of the player's choice. To choose them again, take the "
               "banner off and put it back on (not in combat).")
    desc_pl = ("Sztandar Wojny nałożony na oddział daje mu dwie premie wybrane przez gracza. Aby wybrać je ponownie, zdejmij "
               "sztandar i nałóż go jeszcze raz (nie w czasie bitwy).")
    config["lotsWarBanner"] = {
        "type": ["CREATURE"], "class": "MAJOR", "slot": "MISC", "value": 5000, "graphics": gfx,
        "text": {"name": "War Banner", "description": "{War Banner}\n\n" + desc_en, "event": "You have found the War Banner."},
        "bonuses": {"banner": marker("LOTS_WAR_BANNER", 0)},
    }
    tr_pl[f"artifact.{SCOPE}.lotsWarBanner.name"] = "Sztandar Wojny"
    tr_pl[f"artifact.{SCOPE}.lotsWarBanner.description"] = "{Sztandar Wojny}\n\n" + desc_pl
    tr_pl[f"artifact.{SCOPE}.lotsWarBanner.event"] = "Znajdujesz: Sztandar Wojny."
    for n, (en, pl, bonuses) in enumerate(BANNER_OPTIONS):
        key = f"lotsWarBannerOption{n}"
        config[key] = {"type": ["CREATURE"], "class": "SPECIAL", "slot": "MISC", "value": 0, "graphics": gfx,
                       "text": {"name": en, "description": "{War Banner}\n\n" + en, "event": ""},
                       "bonuses": {"option": marker("LOTS_WAR_BANNER_OPTION", n)}}
        tr_pl[f"artifact.{SCOPE}.{key}.name"] = pl
        tr_pl[f"artifact.{SCOPE}.{key}.description"] = "{Sztandar Wojny}\n\n" + pl
        tr_pl[f"artifact.{SCOPE}.{key}.event"] = ""
    for a in range(len(BANNER_OPTIONS)):
        for b in range(a + 1, len(BANNER_OPTIONS)):
            key = f"lotsWarBanner{a}{b}"
            bl = {"banner": marker("LOTS_WAR_BANNER", 100 + 10 * a + b)}
            for o in (a, b):
                for m, bonus in enumerate(BANNER_OPTIONS[o][2]):
                    bl[f"o{o}_{m}"] = bonus
            en = f"{BANNER_OPTIONS[a][0]}; {BANNER_OPTIONS[b][0]}."
            pl = f"{BANNER_OPTIONS[a][1]}; {BANNER_OPTIONS[b][1]}."
            config[key] = {"type": ["CREATURE"], "class": "SPECIAL", "slot": "MISC", "value": 5000, "graphics": gfx,
                           "text": {"name": "War Banner", "description": "{War Banner}\n\n" + en + "\n\n" + desc_en,
                                    "event": "You have found the War Banner."},
                           "bonuses": bl}
            tr_pl[f"artifact.{SCOPE}.{key}.name"] = "Sztandar Wojny"
            tr_pl[f"artifact.{SCOPE}.{key}.description"] = "{Sztandar Wojny}\n\n" + pl + "\n\n" + desc_pl
            tr_pl[f"artifact.{SCOPE}.{key}.event"] = "Znajdujesz: Sztandar Wojny."


def write_report(report, path):
    lines = ["ARTEFAKTY LOTS – CO NIE DZIAŁA W VCMI TAK JAK W LEGACY OF THE SILENCE", "=" * 70, "",
             "1. NIEPRZENIESIONE (efekt główny niemożliwy w VCMI 1.7 bez programowania silnika)", ""]
    for i, name, _en, pl in report["skip"]:
        lines.append(f"  {i} – {name}: {pl}")
    lines += ["", "2. PRZENIESIONE CZĘŚCIOWO (część efektu działa, reszty brak)", ""]
    for i, name, _en, pl in report["part"]:
        lines.append(f"  {i} – {name}: {pl}")
    lines += ["", "3. PRZENIESIONE Z ZAMIENNIKIEM (podobny efekt zamiast oryginalnego)", ""]
    for i, name, _en, pl in report["alt"]:
        lines.append(f"  {i} – {name}: {pl}")
    lines += ["", "UWAGI OGÓLNE",
              f"- Czary rzucane na początku bitwy trwają {ROUNDS} rund (LotS liczy czas z Mocy bohatera).",
              "- Zestawy Barbarian Lord's Set, Anduran's Legacy, Death Set i Guardian Set nie mają premii za komplet "
              "(efekty niemożliwe w VCMI); pozostałe zestawy działają w zakresie statystyk.",
              "- Premie za zestaw Regnan's Glory (artefakty HotA) nie zostały dodane.",
              "- Artefakty z efektami dla klas (Watażka, Heretyk, Legendarny Wojownik, Legendarny Poszukiwacz) i "
              "zmieniające punkty klas działają tylko z modułem Zaawansowane klasy.",
              "- Nieprzetestowane w grze; mogą wymagać poprawek po pierwszym uruchomieniu."]
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def main(extract, polish, root, report_path):
    write_root(root)
    config, report = build(extract, polish, root)
    write_report(report, report_path)
    print(f"artifacts: {len(config)}, partial: {len(report['part'])}, stand-in: {len(report['alt'])}, "
          f"not ported: {len(report['skip'])}")


if __name__ == "__main__":
    main(*sys.argv[1:5])
