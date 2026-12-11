"""Compare before/after RGB captures within each platform, not across drivers.
Usage: python3 compare-fixtures.py CAPTURE_DIRECTORY OUTPUT_JSON
"""
import hashlib
import json
from pathlib import Path
import sys

root = Path(sys.argv[1])
report = {}

def pixels(name):
    magic, size, maximum, data = (root / name).read_bytes().split(b'\n', 3)
    assert (magic, size, maximum) == (b'P6', b'480 480', b'255')
    assert len(data) == 480 * 480 * 3
    return data

for platform in ('native', 'browser'):
    frames = []
    blank = pixels(f'{platform}-after-10.ppm')
    for frame in range(12):
        before = pixels(f'{platform}-before-{frame}.ppm')
        after = pixels(f'{platform}-after-{frame}.ppm')
        changes = sum(a != b for a, b in zip(before, after))
        error = max(abs(a - b) for a, b in zip(before, after))
        foreground = sum(after[i:i+3] != blank[i:i+3] for i in range(0, len(after), 3))
        assert error == 0, (platform, frame, changes, error)
        assert foreground > 0 if frame < 10 else foreground == 0
        frames.append({'frame': frame, 'changed_channels': changes, 'max_channel_error': error,
                       'foreground_pixels': foreground, 'rgb_sha256': hashlib.sha256(after).hexdigest()})
    coverage = {}
    for label, first, second in [('body_and_turret_yaw', 5, 6), ('relative_aim', 5, 7),
                                 ('pitch_roll', 5, 8), ('damaged_health', 5, 9)]:
        a = pixels(f'{platform}-after-{first}.ppm')
        b = pixels(f'{platform}-after-{second}.ppm')
        changes = sum(x != y for x, y in zip(a, b))
        assert changes > 0, (platform, label)
        coverage[label] = {'frames': [first, second], 'changed_channels': changes}
    # Five primary-type rows each contain every secondary type, left to right.
    type_pairs = []
    for frame in range(5):
        data = pixels(f'{platform}-after-{frame}.ppm')
        columns = [sum(data[(y*480+x)*3:(y*480+x)*3+3] != blank[(y*480+x)*3:(y*480+x)*3+3]
                       for y in range(480) for x in range(column*96, (column+1)*96)) for column in range(5)]
        assert all(count > 0 for count in columns), (platform, frame, columns)
        type_pairs.append(columns)
    report[platform] = {'frames': frames, 'coverage': coverage, 'type_pair_foreground_pixels': type_pairs}
Path(sys.argv[2]).write_text(json.dumps(report, indent=2) + '\n')
