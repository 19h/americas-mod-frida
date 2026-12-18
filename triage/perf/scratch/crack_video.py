#!/usr/bin/env python3
"""Try candidate names against the video-settings member hashes (joaat, case-sensitive and lower)."""
import itertools, sys

def joaat(s):
    h = 0
    for c in s.encode():
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    h = (h + (h << 15)) & 0xFFFFFFFF
    return h

targets = {int(x, 16): x for x in sys.argv[1:]}
words = """Frame Rate Target Limit Lock Cap Max Min Fps FPS VSync Vsync vsync Sync Swap Interval Refresh Triple Buffer Buffered
Buffering Fullscreen Windowed Window Border Borderless Screen Width Height Resolution Size Adapter Output Index Monitor Display
Aspect Ratio Stereo Pause On Focus Loss HDR Hdr Brightness Gamma Mode Performance Quality Fidelity Present Presentation Latency
Low Frames In Flight Queue Count Num Max Pre Rendered Render Ahead Dynamic Scale Scaling Upscale Upscaling Allow Enable Enabled
Use Is Has Variable VRR Hz High Prefer Preferred Request Requested Desired Video Custom Length Period Time Step Simulation Sim
Override Ui UI Back Buffers Interval Image Format Color Space Debug Force Half""".split()
seen = set()
def emit(n):
    for v in (n, n.lower(), n[:1].lower() + n[1:], "m_" + n, "m_" + n[:1].lower() + n[1:]):
        if v in seen: continue
        seen.add(v)
        h = joaat(v)
        if h in targets:
            print(targets[h], v)
for r in (1, 2, 3):
    for combo in itertools.product(words, repeat=r):
        emit("".join(combo))
        if r > 1:
            emit("_".join(combo))
