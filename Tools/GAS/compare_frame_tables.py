"""Compares two frame tables of Tools/GAS/move_migration.py (MM_MODE=FrameTable): before and after a move migration (move-as-asset phase 4).
python Tools/GAS/compare_frame_tables.py <before.csv> <after.csv> [report.txt]
A row is a binding of a kit (kit, source, command, context) or a named phase of its class; every frame value and the hash of the data it plays must be
the same. The move column may change (the binding now names a move asset); rows only in "after" that are a move's phases are listed apart. Exit 1
when a row differs or is missing. The checksum lines are compared and listed: a kit whose bindings now name a move has another checksum (expected).
"""
import csv
import sys

FIELDS = ['class', 'total', 'faf', 'startup', 'active', 'recovery', 'cancel', 'hitboxes', 'montage', 'datahash']


def read(path):
    rows, sums = {}, {}
    with open(path, encoding='utf-8') as fh:
        lines = fh.read().splitlines()
    data = [l for l in lines if not l.startswith('#')]
    for row in csv.DictReader(data):
        key = '|'.join(row[k] for k in ('kit', 'source', 'command', 'context', 'phase'))
        rows[key] = row
    for l in lines:
        if l.startswith('# checksum,'):
            _, kit, crc = l.split(',')
            sums[kit] = crc
    return rows, sums


def main():
    before, sums_b = read(sys.argv[1])
    after, sums_a = read(sys.argv[2])
    out = []
    bad = 0
    moved = 0
    for key, row in sorted(before.items()):
        other = after.get(key)
        if other is None:
            out.append(f'MISSING {key}')
            bad += 1
            continue
        diffs = [f'{f}: {row[f]} -> {other[f]}' for f in FIELDS if row[f] != other[f]]
        if diffs:
            out.append(f'DIFF {key}: ' + '; '.join(diffs))
            bad += 1
        if row['move'] != other['move']:
            moved += 1
    extra = [k for k in after if k not in before]
    for key in sorted(extra):
        row = after[key]
        out.append(f'ONLY AFTER {key} ({row["move"]} {row["datahash"]})')
    out.append(f'rows {len(before)} before, {len(after)} after; {bad} differ or missing; {moved} now play a move asset; {len(extra)} only after')
    for kit in sorted(set(sums_b) | set(sums_a)):
        b, a = sums_b.get(kit), sums_a.get(kit)
        out.append(f'checksum {kit}: {b} -> {a}' + ('' if a == b else ' (changed)'))
    text = '\n'.join(out) + '\n'
    if len(sys.argv) > 3:
        open(sys.argv[3], 'w', encoding='utf-8').write(text)
    print(text)
    return 1 if bad or any(k.split('|')[4] == 'main' for k in extra) else 0


if __name__ == '__main__':
    sys.exit(main())
