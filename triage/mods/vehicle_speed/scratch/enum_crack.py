#!/usr/bin/env python3
"""Read parser enum value tables ({u32 nameHash; i32 value; u32 pad} x N, terminated by hash 0 / value -1)
from the PE file and try to name the value hashes with joaat (lowercased and case-preserved).
Usage: python3 -I enum_crack.py <exe> <va_of_table> [<va> ...]
Prints to stdout only."""
import sys, struct, itertools
import pefile

def joaat(s, lower=True):
    h = 0
    for c in (s.lower() if lower else s).encode('latin1', 'ignore'):
        h = (h + c) & 0xffffffff
        h = (h + (h << 10)) & 0xffffffff
        h ^= h >> 6
    h = (h + (h << 3)) & 0xffffffff
    h ^= h >> 11
    h = (h + (h << 15)) & 0xffffffff
    return h

PREFIXES = ["VEHICLE_TYPE_", "VC_", "VEHICLE_CLASS_", "PLATE_", "VPT_", "VDT_", "VWT_", "SWANKNESS_", ""]
WORDS = """NONE CAR PLANE TRAILER QUADBIKE DRAGGABLE SUBMARINECAR AMPHIBIOUS_AUTOMOBILE AMPHIBIOUS_QUADBIKE HELI
BLIMP AUTOGYRO BIKE BICYCLE BOAT TRAIN SUBMARINE MOTORCYCLE TRUCK QUAD JETSKI SEAPLANE GLIDER HOVERCRAFT TANK
COMPACT SEDAN SUV COUPE MUSCLE SPORT_CLASSIC SPORT SUPER MOTORCYCLE OFF_ROAD INDUSTRIAL UTILITY VANS CYCLE BOATS
HELICOPTER PLANES SERVICE EMERGENCY MILITARY COMMERCIAL RAIL OPEN_WHEEL INVALID MAX COUNT NUM_TYPES AIRBOAT
SUBMARINE_CAR AMPHIBIOUS RC DRONE PARACHUTE CANOE KAYAK RAFT YACHT SHIP AIRCRAFT ROTORCRAFT FIXEDWING
WATERCRAFT LAND AIR SEA SWAMP AIRBOAT GOKART KART TRACTOR FORKLIFT LAWNMOWER GOLFCART ATV UTV DIRTBIKE
SCOOTER MOPED TRICYCLE SIDECAR BUS COACH TAXI POLICE AMBULANCE FIRETRUCK GARBAGE TOW CRANE HELI_AND_PLANE
SWANKNESS_0 SWANKNESS_1 SWANKNESS_2 SWANKNESS_3 SWANKNESS_4 SWANKNESS_5 SWANK_NOT_SPECIFIED""".split()

def main():
    pe = pefile.PE(sys.argv[1], fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    cands = {}
    for p, w in itertools.product(PREFIXES, WORDS):
        for name in (p + w,):
            cands.setdefault(joaat(name, True), set()).add(name + " [lc]")
            cands.setdefault(joaat(name, False), set()).add(name + " [cs]")
    for va in sys.argv[2:]:
        va = int(va, 16)
        print("table 0x%X" % va)
        rva = va - base
        for i in range(64):
            h, v, pad = struct.unpack("<IiI", pe.get_data(rva + 12 * i, 12))
            if h == 0 and v == -1:
                break
            print("  hash 0x%08X value %3d  %s" % (h, v, ", ".join(sorted(cands.get(h, [])))))

main()
