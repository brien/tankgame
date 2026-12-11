#!/usr/bin/env python3
"""Deterministically export GSM and preserved offline enemy geometry to GLB 2.0."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCES = {'player-body': 'nowbody.gsm', 'player-turret': 'nowturret.gsm', 'item': 'body.gsm'}


def f32(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]


def read_gsm(data, extrude=False):
    """Strict little-endian IGTL_GSMV1.0 reader, including optional edge block."""
    header = b'IGTL_GSMV1.0\n'
    if not data.startswith(header):
        raise ValueError('Invalid GSM header')
    offset = len(header)

    def block(fmt):
        nonlocal offset
        if offset + 4 > len(data):
            raise ValueError('Missing GSM count')
        count, = struct.unpack_from('<I', data, offset)
        offset += 4
        size = struct.calcsize('<' + fmt)
        if count > (len(data) - offset) // size:
            raise ValueError('Truncated GSM block or excessive count')
        rows = list(struct.iter_unpack('<' + fmt, data[offset:offset+count*size]))
        offset += count * size
        if any(isinstance(v, float) and not math.isfinite(v) for row in rows for v in row):
            raise ValueError('Non-finite GSM attribute')
        return rows

    vertices = block('8f')
    triangles = block('III6fI')
    if not vertices or not triangles:
        raise ValueError('Empty GSM mesh')
    for triangle in triangles:
        if any(i >= len(vertices) for i in triangle[:3]):
            raise ValueError('GSM triangle index out of bounds')
    # Legacy edge endpoints are floats, despite fwrite using sizeof(unsigned int).
    if offset < len(data):
        for edge in block('8fI'):
            if any(i != int(i) or not 0 <= i < len(vertices) for i in edge[:2]):
                raise ValueError('Invalid GSM edge index')
    if offset != len(data):
        raise ValueError('Trailing GSM data')
    result = []
    for triangle in triangles:
        for index in triangle[:3]:
            v = vertices[index]
            position = [f32(v[i] + f32(f32(.01) * triangle[3+i])) if extrude else v[i] for i in range(3)]
            result.append(position + list(v[3:8]))
    return result


def canonical(rows, clockwise=False):
    if not rows or len(rows) % 3:
        raise ValueError('Expected non-empty triangle list')
    output = []
    for base in range(0, len(rows), 3):
        for i in ((0, 2, 1) if clockwise else (0, 1, 2)):
            row = rows[base+i]
            if len(row) != 8 or not all(math.isfinite(x) for x in row):
                raise ValueError('Invalid vertex')
            length = math.sqrt(sum(x*x for x in row[3:6]))
            if length == 0:
                raise ValueError('Zero normal')
            output.append([f32(x) for x in row[:3]] + [f32(x/length) for x in row[3:6]] + [f32(x) for x in row[6:]])
    return output


def glb(name, rows):
    binary = b''
    views, accessors = [], []
    for start, width in [(0, 3), (3, 3), (6, 2)]:
        values = [row[start:start+width] for row in rows]
        payload = b''.join(struct.pack('<' + 'f'*width, *v) for v in values)
        views.append({'buffer': 0, 'byteOffset': len(binary), 'byteLength': len(payload), 'target': 34962})
        accessor = {'bufferView': len(views)-1, 'componentType': 5126, 'count': len(rows), 'type': 'VEC'+str(width)}
        if start == 0:
            accessor.update(min=[min(v[i] for v in values) for i in range(width)], max=[max(v[i] for v in values) for i in range(width)])
        accessors.append(accessor)
        binary += payload
    document = {'asset': {'version': '2.0', 'generator': 'tankgame offline model exporter'},
                'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'name': name, 'mesh': 0}],
                'meshes': [{'name': name, 'primitives': [{'mode': 4, 'attributes': {'POSITION': 0, 'NORMAL': 1, 'TEXCOORD_0': 2}}]}],
                'buffers': [{'byteLength': len(binary)}], 'bufferViews': views, 'accessors': accessors}
    encoded = json.dumps(document, sort_keys=True, separators=(',', ':'), allow_nan=False).encode()
    encoded += b' ' * (-len(encoded) % 4)
    return (struct.pack('<III', 0x46546c67, 2, 28+len(encoded)+len(binary)) +
            struct.pack('<II', len(encoded), 0x4e4f534a) + encoded +
            struct.pack('<II', len(binary), 0x004e4942) + binary)


def source_geometry(compiler, production_only=False):
    # Validate all inputs before the production oracle can call its legacy loader.
    parsed = {name: read_gsm((ROOT/'tools/model-export/legacy'/file).read_bytes(), name == 'item') for name, file in SOURCES.items()}
    with tempfile.TemporaryDirectory(prefix='tankgame-models-') as tmp:
        exe = Path(tmp)/'source-geometry'
        subprocess.run([compiler, '-std=c++14', '-ffp-contract=off', '-iquote'+str(ROOT/'src'),
                        str(Path(__file__).with_name('source_geometry.cpp')), str(Path(__file__).with_name('legacy')/'EnemyGeometry.cpp'),
                        str(ROOT/'tools/model-export/legacy/GsmGeometry.cpp'), '-o', str(exe)], check=True)
        original = json.loads(subprocess.check_output([str(exe), str(ROOT/'tools/model-export/legacy')]))
        original = {name: [[f32(v) for v in row] for row in rows] for name, rows in original.items()}
    for name, rows in parsed.items():
        if len(rows) != len(original[name]) or any(abs(a-b)>1e-7 for r,s in zip(rows,original[name]) for a,b in zip(r,s)):
            raise ValueError('GSM parser differs from production geometry: '+name)
    if not production_only:
        original.update(parsed)
    return original


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT/'runtime/models')
    parser.add_argument('--compiler', default='c++')
    args = parser.parse_args()
    original = source_geometry(args.compiler)
    args.output.mkdir(parents=True, exist_ok=True)
    manifest = {'conventions': 'Identity nodes, original local units/origins, CCW triangles, unit normals, unchanged UVs; no materials.', 'assets': {}}
    for name, rows in original.items():
        payload = glb(name, canonical(rows, name.startswith('enemy-')))
        (args.output/(name+'.glb')).write_bytes(payload)
        sources = ['tools/model-export/legacy/'+SOURCES[name], 'tools/model-export/legacy/GsmGeometry.cpp', 'tools/model-export/legacy/GsmGeometry.h'] if name in SOURCES else ['tools/model-export/legacy/EnemyGeometry.cpp', 'tools/model-export/legacy/EnemyGeometry.h']
        manifest['assets'][name+'.glb'] = {'sha256': hashlib.sha256(payload).hexdigest(), 'triangles': len(rows)//3,
            'source_sha256': {s: hashlib.sha256((ROOT/s).read_bytes()).hexdigest() for s in sources},
            'reversed_winding': name.startswith('enemy-'), 'baked_extrusion': .01 if name=='item' else 0}
    (args.output/'manifest.json').write_text(json.dumps(manifest, indent=2, sort_keys=True)+'\n')
    print('Exported', len(original), 'models to', args.output)

if __name__ == '__main__':
    main()
