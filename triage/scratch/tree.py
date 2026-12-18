#!/usr/bin/env python3
"""Render the parsed gameSkeleton registrations as a tree in Markdown.

Usage: tree.py <skel.json> <cracked.json>  > tree.md
"""
import json, re, sys

ORDER = ['sub_1458A1490', 'sub_14589F400', 'sub_14589F720', 'sub_14589FDE0',
         'sub_1458A2480', 'sub_1458A04D0', 'sub_14589F120', 'sub_14589F200']


def main():
    d = json.load(open(sys.argv[1]))
    names = {int(k, 16): v[0] for k, v in json.load(open(sys.argv[2]))['map'].items()}

    def nm(h):
        if not isinstance(h, int):
            return str(h)
        return '%s (0x%08X)' % (names[h], h) if h in names else '0x%08X' % h

    for f in ORDER:
        recs = d.get(f, [])
        print('\n### %s\n' % f)
        depth = 0
        for r in recs:
            k = r[0]
            ind = '  ' * depth
            if k == 'level':
                m = re.search(r'= (0x[0-9A-Fa-f]+|\d+)', r[1])
                v = int(m.group(1), 0)
                if 'LODWORD' in r[1]:
                    print('- level %d' % v)
                else:
                    print('- **init type mask 0x%X**, level %d' % (v >> 32, v & 0xFFFFFFFF))
            elif k == 'shutmask':
                print('- **shutdown type mask %s**' % r[1])
            elif k == 'mode':
                print('- **update type %s**' % r[1])
            elif k == 'push':
                print('%s- group %s' % (ind, nm(r[1])))
                depth += 1
            elif k == 'pop':
                depth = max(0, depth - 1)
            elif k == 'dep':
                print('%s  - depends on %s' % (ind, nm(r[1])))
            else:
                extra = ' deps' if len(r) > 3 and str(r[3]) not in ('0',) else ''
                print('%s- %s `%s`%s' % (ind, nm(r[2]), r[1], extra))


if __name__ == '__main__':
    main()
