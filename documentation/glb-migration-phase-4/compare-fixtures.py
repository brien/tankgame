"""Compare PPM captures within each platform, never across different drivers.
Usage: python3 compare-fixtures.py CAPTURE_DIRECTORY OUTPUT_JSON
"""
import hashlib
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
report = {}

def pixels(name):
    header, size, maximum, data = (root / name).read_bytes().split(b'\n', 3)
    assert (header, size, maximum) == (b'P6', b'480 480', b'255')
    assert len(data) == 480 * 480 * 3
    return data

for platform in ('native', 'browser'):
    frames = []
    for frame in range(9):
        before = pixels(f'{platform}-reference-{frame}.ppm')
        after = pixels(f'{platform}-after-{frame}.ppm')
        changes = sum(a != b for a, b in zip(before, after))
        assert changes == 0, (platform, frame, changes)
        frames.append({'frame': frame, 'changed_channels': changes,
                       'rgb_sha256': hashlib.sha256(after).hexdigest()})
    coverage = {}
    for label, first, second in [('turret_rotation', 0, 1), ('production_overlay', 5, 6),
                                 ('isolated_body_overlay', 5, 7), ('charged_turret_overlay', 7, 8)]:
        a = pixels(f'{platform}-after-{first}.ppm')
        b = pixels(f'{platform}-after-{second}.ppm')
        changes = sum(x != y for x, y in zip(a, b))
        coverage[label] = {'frames': [first, second], 'changed_channels': changes}
        if label != 'production_overlay':
            assert changes > 0, (platform, label, 'empty coverage')
    report[platform] = {'frames': frames, 'coverage': coverage}
pathlib.Path(sys.argv[2]).write_text(json.dumps(report, indent=2) + '\n')
