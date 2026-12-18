#!/usr/bin/env python3
"""Build jcrack slot files and the target list for the action enum 0xCE566A0F.

Writes only under triage/input/scratch/crack/.
Vocabulary = tokens of every known INPUT_* name (metanames.tsv, GTA V) plus a
hand list of RDR2/GTA-lineage control words (extra_words below), plus the
top-N English/RAGE parts list. Candidates: "input_" + w1 [+ "_" + w2 [+ "_" + w3]].
"""
import os
import re

ROOT = os.path.dirname(os.path.abspath(__file__))
HC = os.path.join(ROOT, "..", "..", "hashcrack")
OUT = os.path.join(ROOT, "crack")
os.makedirs(OUT, exist_ok=True)

extra_words = """
horse whistle loot interact interaction lasso hogtie carry drop eat drink open satchel wheel item items emote emotes
greet antagonize defuse focus eagle eye deadeye mark target targets prompt prompts hold tap lock on off toggle camera
cover crouch stealth sprint jog walk run speed stop brake reverse feed skip option options show info inspect inventory
journal radial quick select selection weapon weapons melee grapple grab push pull shove kick punch block dodge counter
heavy light special ability abilities swap switch cycle next prev previous left right up down lr ud only alt alternate
secondary primary tertiary accept cancel back confirm pause menu map waypoint zoom in out reset recenter center look
aim fire shoot attack reload throw unarmed holster unholster draw equip unequip pickup pick up put away use consume
call phone camera photo selfie text message contacts app apps social gps radio horn lights headlight hazard indicator
signal cruise control engine ignition hotwire steal enter exit leave mount dismount ride drive driver passenger seat
shuffle slide dive jump climb vault ledge swim surface sink ascend descend fly throttle yaw pitch roll gear landing
boat bike bicycle motorbike car vehicle veh plane heli sub submarine parachute wingsuit glide land deploy cut cutscene
skip scene replay record clip editor photo mode hud minimap radar wanted bounty money cash wallet rob robbery hostage
hands surrender comply threaten intimidate calm talk speak chat ping marker markers mark tag tagging companion partner
follow wait stay command order orders crew team gang heist plan scope stash bag duffel loot lockpick hack hacking
minigame mini game cards dice pool darts bowling golf tennis fish fishing cast reel bait hunt hunting skin track
tracking binoculars scope sniper rifle shotgun pistol smg handgun auto explosive grenade molotov sticky detonate mine
knife bat fists unarmed brawl fight fighting dance dancing gesture gestures animal pet dog feed groom brush clean wash
shower sleep rest heal health stamina armor armour medkit snack drink smoke cigarette beer
frontend front end cursor mouse wheel scroll click drag axis x y z lb rb lt rt ls rs lb rt dpad pad button buttons
trigger triggers stick sticks thumb touchpad share view start select options leaderboard social club delete endscreen
expand collapse tab tabs page category filter sort list grid scrollbar slider value increase decrease min max
script debug dev cheat cheats console noclip free freecam spectate spectator
context secondary attack2 sprint2 jump2 special2 action actions primary2 interact2 alt2
character wheel ability special skill skills perk perks upgrade upgrades buy sell shop store purchase price
garage customise customize mod mods paint tune tuning wheelie stunt nitrous boost nos
accelerate decelerate handbrake gas
""".split()


def tokens_from_metanames():
    toks = set()
    with open(os.path.join(HC, "dicts", "metanames.tsv"), errors="replace") as f:
        for line in f:
            parts = line.rstrip("\n").split("\t")
            if len(parts) < 2:
                continue
            name = parts[1]
            if name.startswith("INPUT_"):
                for t in name[6:].split("_"):
                    if t:
                        toks.add(t.lower())
    return toks


def top_parts(n):
    toks = []
    p = os.path.join(HC, "dicts", "parts_top2000.txt")
    with open(p, errors="replace") as f:
        for line in f:
            w = line.strip().split("\t")[0].lower()
            if re.fullmatch(r"[a-z0-9]{1,20}", w):
                toks.append(w)
            if len(toks) >= n:
                break
    return toks


def main():
    base = tokens_from_metanames()
    vocab = set(base) | set(w.lower() for w in extra_words)
    small = sorted(vocab)
    big = sorted(vocab | set(top_parts(2000)))
    with open(os.path.join(OUT, "pre.txt"), "w") as f:
        f.write("input_\n")
    with open(os.path.join(OUT, "w_small.txt"), "w") as f:
        f.write("\n".join(small) + "\n")
    with open(os.path.join(OUT, "w_big.txt"), "w") as f:
        f.write("\n".join(big) + "\n")
    with open(os.path.join(OUT, "sep_w_small.txt"), "w") as f:
        f.write("<e>\n" + "\n".join("_" + w for w in small) + "\n")
    with open(os.path.join(OUT, "sep_w_big.txt"), "w") as f:
        f.write("<e>\n" + "\n".join("_" + w for w in big) + "\n")
    # targets: every enum hash (already-known ones simply re-hit)
    with open(os.path.join(ROOT, "enum_ce566a0f.tsv")) as src, \
            open(os.path.join(OUT, "targets.txt"), "w") as dst:
        next(src)
        for line in src:
            dst.write(line.split("\t")[1] + "\n")
    # Lower-case joaat targets (table 0x146191240) for indices still unnamed in
    # actions.tsv. jcrack lower-cases candidates, so it must crack this table;
    # the case-sensitive parser enum 0xCE566A0F then verifies each hit.
    table = open(os.path.join(ROOT, "action_table_146191240.txt")).read().split()
    named = set()
    with open(os.path.join(ROOT, "actions.tsv")) as f:
        next(f)
        for line in f:
            p = line.rstrip("\n").split("\t")
            if len(p) >= 4 and p[3]:
                named.add(int(p[0]))
    with open(os.path.join(OUT, "targets_lc.txt"), "w") as dst:
        for i, h in enumerate(table):
            if i not in named:
                dst.write(h + "\n")
    print("small", len(small), "big", len(big), "unnamed", len(table) - len(named))


if __name__ == "__main__":
    main()
