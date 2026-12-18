#!/usr/bin/env python3
"""Small targeted cracker for script member-name hashes (case-preserved and lowercase joaat).
Usage: crack_methods.py natives.tsv out.tsv
Candidate names = verbs x nouns compositions focused on world queries / physics / entity API.
"""
import sys, itertools

def joaat(s, lower):
    h = 0
    for c in (s.lower() if lower else s).encode():
        h = (h + c) & 0xffffffff; h = (h + (h << 10)) & 0xffffffff; h ^= h >> 6
    h = (h + (h << 3)) & 0xffffffff; h ^= h >> 11; h = (h + (h << 15)) & 0xffffffff
    return h

targets = {}
for ln in open(sys.argv[1]):
    p = ln.rstrip('\n').split('\t')
    if p[0] == 'registrar' or p[3]:
        continue
    targets.setdefault(int(p[2], 16), []).append((p[0], p[1], p[5]))

verbs = ['', 'Get', 'Set', 'Is', 'Has', 'Can', 'Find', 'Start', 'Cast', 'Test', 'Query', 'Add', 'Remove',
         'Create', 'Destroy', 'Do', 'Try', 'Compute', 'Calc', 'Check', 'Request', 'Submit', 'Run', 'Begin',
         'End', 'Update', 'Apply', 'Clear', 'Enable', 'Disable', 'Load', 'Release', 'Spawn', 'Delete', 'Teleport',
         'Warp', 'Attach', 'Detach', 'Freeze', 'Kill', 'Resurrect', 'Give', 'Take', 'Count', 'Num', 'For', 'Each',
         'All', 'Closest', 'Nearest', 'First', 'Async', 'Sync']
nouns = ['', 'Ray', 'Raycast', 'RayCast', 'Probe', 'Shape', 'ShapeTest', 'Sphere', 'Capsule', 'Box', 'Line',
         'LineOfSight', 'Los', 'LOS', 'Sweep', 'Overlap', 'Hit', 'Hits', 'Result', 'Results', 'Intersection',
         'Intersect', 'Collision', 'Collisions', 'Contact', 'Contacts', 'Position', 'Pos', 'Normal', 'Entity',
         'Entities', 'Ped', 'Peds', 'Vehicle', 'Vehicles', 'Object', 'Objects', 'Player', 'Players', 'Local',
         'LocalPlayer', 'PlayerPed', 'Coords', 'Coordinates', 'Location', 'Heading', 'Rotation', 'Velocity',
         'Health', 'Model', 'ModelHash', 'Hash', 'Handle', 'Distance', 'Radius', 'Area', 'Volume', 'Nearby',
         'InRadius', 'InArea', 'InRange', 'InSphere', 'InBox', 'Ground', 'GroundZ', 'Height', 'Water', 'Material',
         'Bound', 'Bounds', 'Inst', 'Instance', 'Level', 'World', 'Camera', 'Cam', 'Fov', 'Gameplay', 'Scripted',
         'Screen', 'ScreenPosition', 'WorldToScreen', 'Visible', 'OnScreen', 'Weapon', 'Ammo', 'Task', 'Tasks',
         'Wanted', 'Time', 'Weather', 'Exists', 'Alive', 'Dead', 'Valid']
tails = ['', 'Async', 'Result', 'Results', 'Position', 'Entity', 'Normal', 'Distance', 'Count', 'Ex', '2', 'Internal']

found = []
seen = set()
for v, n, t in itertools.product(verbs, nouns, tails):
    s = v + n + t
    if not s or s in seen:
        continue
    seen.add(s)
    for lower in (False, True):
        h = joaat(s, lower)
        if h in targets:
            for reg, typ, impl in targets[h]:
                found.append(('%08X' % h, s, 'lower' if lower else 'case', reg, typ, impl))
with open(sys.argv[2], 'w') as o:
    o.write('hash\tname\tmode\tregistrar\ttype\timpl\n')
    for r in found:
        o.write('\t'.join(r) + '\n')
print(len(seen), 'candidates;', len(found), 'hits')
