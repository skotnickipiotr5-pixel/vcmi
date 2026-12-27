"""Model swaps from Heroes Memorial for Tower and Inferno units (town-tweaks sub-mods tower-models, inferno-models)."""
import json, os, sys

MEM = json.load(open('/tmp/memcreatures.json'))
T = "tears-of-ashan2:"
L8 = "legacy-of-the-silence.level8:"

MODS = {
    "tower-models": {
        "name": ("Tower: new models", "Wieża: nowe modele"),
        "desc": ("Heroes Memorial models: Obsidian Gargoyle (H5), Marble Gargoyle (H7 Gargoyle), Magnetic Golem (H5 Steel Golem), "
                 "Genie Vizier renamed to Djinn Channeler (H7 model), Naga Guardian (H4 Naga), Thunderlord (H5 Titan). Other stats and abilities unchanged.",
                 "Modele z Heroes Memorial: Obsydianowy gargulec (H5), Marmurowy gargulec (Gargulec z H7), Magnetyczny golem (Stalowy golem z H5), "
                 "Dżin wezyr przemianowany na Dżina przewodnika (model z H7), Naga strażniczka (Naga z H4), Władca Piorunów (Tytan z H5). Pozostałe statystyki i zdolności bez zmian."),
        "depends": ["tears-of-ashan2", "heroes-memorial.h4", "heroes-memorial.h5", "heroes-memorial.h7", "legacy-of-the-silence.level8"],
        "units": [
            ("core:obsidianGargoyle", "heroes-memorial.h5:h5AcademyObsidianGargoyle"),
            (T + "marbleGargoyle", "heroes-memorial.h7:h7AcademyGargoyle"),
            (T + "magneticGolemAU", "heroes-memorial.h5:h5AcademySteelGolem"),
            (T + "genieVizierAU", "heroes-memorial.h7:h7AcademyDjinnChanneler"),
            (T + "nagaGuardian", "heroes-memorial.h4:h4Naga"),
            (L8 + "lots8Colossus", "heroes-memorial.h5:h5AcademyTitan"),
        ],
        "names": {T + "genieVizierAU": ("Djinn Channeler", "Djinn Channelers", "Dżin przewodnik", "Dżiny przewodnicy")},
    },
    "inferno-models": {
        "name": ("Inferno: new models", "Inferno: nowe modele"),
        "desc": ("Heroes Memorial models: Vermin (H5 Devil Spawn), Fire Hound (H7 Hell Hound), Deadly Hound (H5 Hell Hound), "
                 "Gore Demon (H7 Horned Overseer, gains Cursed Claws), Arch Demon (H5 Arch Devil), Reaper Devil (H7 Arch Devil), Succubus, Succubus Seducer and Lilim (H5 Succubus, Succubus Seducer, Succubus Mistress), Hell Steed, Nightmare and Hell Stallion (H5 Hell Steed, Nightmare, Hellmare), Efreet Sufi (H7 Ifrit Sultan). Stats unchanged.",
                 "Modele z Heroes Memorial: Szkodnik (Diabelski pomiot z H5), Ognisty ogar (Piekielny ogar z H7), Zabójczy ogar (Piekielny ogar z H5), "
                 "Krwawy demon (Rogaty nadzorca z H7, dostaje Przeklęte pazury), Arcydemon (Arcydiabeł z H5), Diabeł żniwiarz (Arcydiabeł z H7), Sukkub, Sukkub uwodzicielka i Lilim (Sukkub, Sukkub uwodzicielka i Pani sukkubów z H5), Piekielny rumak, Koszmar i Piekielny ogier (Piekielny rumak, Koszmar i Piekielna klacz z H5), Ifryt sufi (Sułtan ifrytów z H7). Statystyki bez zmian."),
        "depends": ["tears-of-ashan2", "heroes-memorial.h5", "heroes-memorial.h7"],
        "units": [
            (T + "verminAU", "heroes-memorial.h5:h5InfernoFamiliar"),
            (T + "fireHoundAU", "heroes-memorial.h7:h7InfernoHellHound"),
            (T + "fireHound", "heroes-memorial.h5:h5InfernoHellHound"),
            (T + "goreDemonAU", "heroes-memorial.h7:h7InfernoSupervisorDemon"),
            (T + "archDemonAU", "heroes-memorial.h5:h5InfernoArchDevil"),
            (T + "reaperDevil", "heroes-memorial.h7:h7InfernoArchDevil"),
            (T + "succubusAU", "heroes-memorial.h5:h5InfernoSuccubus"),
            (T + "succubusSeducerAU", "heroes-memorial.h5:h5Inferno3rdSuccubusSeducer"),
            (T + "lilimAU", "heroes-memorial.h5:h5InfernoInfernalSuccubus"),
            (T + "hellSteedAU", "heroes-memorial.h5:h5InfernoNightmare"),
            (T + "nightmareAU", "heroes-memorial.h5:h5InfernoFrightfulNightmare"),
            (T + "hellStallionAU", "heroes-memorial.h5:h5Inferno3rdHellmare"),
            (T + "efreetSufiAU", "heroes-memorial.h7:h7InfernoEfreetSultan"),
        ],
        "names": {},
    },
}

# abilities added or replaced, per target
ABILITIES = {
    T + "goreDemonAU": {
        "h7InfClaw": {"type": "BATTLE_EVENT_TRIGGER", "subtype": "heroes-memorial.h7:h7InfTrait", "val": 0,
                      "addInfo": {"kind": "claw", "turns": 2}, "stacking": "h7Inf_claw", "icon": "h7/abilities/h7InfClaw",
                      "description": "{Cursed Claws}\nWounded living foes can't heal for 2 rounds."},
    },
}
ABILITY_PL = {
    (T + "goreDemonAU", "h7InfClaw"): "{Przeklęte pazury}\nZranione żywe jednostki wroga nie mogą się leczyć przez 2 rundy.",
}
# the Magnetic Golem takes the Heroes V abilities instead of the Tears of Ashan 2 ones
REPLACE = {}
SCOPE_FIX = {"h5EnchantedObsidian": "heroes-memorial.h5:h5EnchantedObsidian", "h5MagicMagnetism": "heroes-memorial.h5:h5MagicMagnetism"}


def build(out_root):
    for sub, m in MODS.items():
        d = os.path.join(out_root, sub)
        cfg = os.path.join(d, "content", "config", "lots", sub)
        os.makedirs(cfg, exist_ok=True)
        crs, pl = {}, {}
        for target, src in m["units"]:
            s = MEM[src]
            g = dict(s["graphics"])
            g.pop("missile", None) if "missile" not in s["graphics"] else None
            if "missile" not in s["graphics"]:
                g.pop("missile", None)
            patch = {"graphics": g, "doubleWide": bool(s.get("doubleWide", False))}
            if "sound" in s:
                patch["sound"] = s["sound"]
            abil = {}
            if target in REPLACE:
                old, srcId, keys = REPLACE[target]
                for k in old:
                    abil[k] = None
                for k in keys:
                    b = json.loads(json.dumps(MEM[srcId]["abilities"][k]))
                    if b.get("subtype") in SCOPE_FIX:
                        b["subtype"] = SCOPE_FIX[b["subtype"]]
                    abil[k] = b
            abil.update(ABILITIES.get(target, {}))
            if abil:
                patch["abilities"] = abil
            crs[target] = patch
            scope, key = target.split(":")
            if target in m["names"]:
                en_s, en_p, pl_s, pl_p = m["names"][target]
                patch["name"] = {"singular": en_s, "plural": en_p}
                pl[f"creatures.{scope}.{key}.name.singular"] = pl_s
                pl[f"creatures.{scope}.{key}.name.plural"] = pl_p
        for (target, k), text in ABILITY_PL.items():
            if target in crs:
                scope, key = target.split(":")
                pl[f"creatures.{scope}.{key}.bonus.{k}"] = text
        json.dump(crs, open(os.path.join(cfg, "creatures.json"), "w"), indent="\t", ensure_ascii=False)
        json.dump(pl, open(os.path.join(cfg, "polish.json"), "w"), indent="\t", ensure_ascii=False)
        mod = {"name": m["name"][0], "description": m["desc"][0],
               "polish": {"name": m["name"][1], "description": m["desc"][1], "translations": [f"config/lots/{sub}/polish.json"]},
               "version": "0.1.0", "author": "Legacy of the Silence port", "modType": "Graphical",
               "depends": m["depends"], "creatures": [f"config/lots/{sub}/creatures.json"]}
        json.dump(mod, open(os.path.join(d, "mod.json"), "w"), indent="\t", ensure_ascii=False)
        print(sub, len(crs), "units")


build(sys.argv[1])
