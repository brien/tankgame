"""Offline parser failure cases and independent GLB-to-production comparisons."""
import hashlib
import json
import math
from pathlib import Path
import struct
import unittest
import export_models as exporter

ROOT = exporter.ROOT


def decode(path):
    data = path.read_bytes()
    magic, version, length = struct.unpack_from('<III', data)
    assert (magic, version, length) == (0x46546c67, 2, len(data))
    size, kind = struct.unpack_from('<II', data, 12)
    assert kind == 0x4e4f534a
    doc = json.loads(data[20:20+size])
    offset = 20+size
    size, kind = struct.unpack_from('<II', data, offset)
    assert kind == 0x004e4942 and offset+8+size == len(data)
    binary = data[offset+8:]
    primitive = doc['meshes'][0]['primitives'][0]
    assert primitive['mode'] == 4 and 'indices' not in primitive
    assert doc['nodes'] == [{'name': path.stem, 'mesh': 0}]
    arrays = []
    for key, width in [('POSITION',3), ('NORMAL',3), ('TEXCOORD_0',2)]:
        accessor = doc['accessors'][primitive['attributes'][key]]
        view = doc['bufferViews'][accessor['bufferView']]
        assert accessor['componentType'] == 5126
        start = view.get('byteOffset', 0) + accessor.get('byteOffset', 0)
        arrays.append([struct.unpack_from('<'+'f'*width, binary, start+i*width*4) for i in range(accessor['count'])])
    return [p+n+uv for p,n,uv in zip(*arrays)]


class InvalidGSM(unittest.TestCase):
    def setUp(self):
        self.data = (ROOT/'tools/model-export/legacy/body.gsm').read_bytes()

    def test_bad_header(self):
        with self.assertRaises(ValueError): exporter.read_gsm(b'BAD'+self.data[3:])

    def test_truncation_and_excessive_count(self):
        for length in [0, 12, 14, 50, len(self.data)-1]:
            with self.subTest(length=length), self.assertRaises(ValueError):
                exporter.read_gsm(self.data[:length])
        data = bytearray(self.data)
        struct.pack_into('<I', data, 13, 0xffffffff)
        with self.assertRaises(ValueError): exporter.read_gsm(data)

    def test_invalid_triangle_and_edge_indices(self):
        for offset, fmt, value in [(17+42*32+4, 'I',42), (17+42*32+4+80*40+4, 'f',42.5)]:
            data = bytearray(self.data)
            struct.pack_into('<'+fmt, data, offset, value)
            with self.assertRaises(ValueError): exporter.read_gsm(data)

    def test_nonfinite_and_trailing_data(self):
        data = bytearray(self.data)
        struct.pack_into('<f', data, 17, float('nan'))
        with self.assertRaises(ValueError): exporter.read_gsm(data)
        with self.assertRaises(ValueError): exporter.read_gsm(self.data+b'extra')

    def test_known_triangle_extrusion_and_optional_edges(self):
        data = b'IGTL_GSMV1.0\n'+struct.pack('<I',3)
        for position in [(0,0,0),(1,0,0),(0,1,0)]:
            data += struct.pack('<8f',*position,0,0,1,0,0)
        data += struct.pack('<IIII6fI',1,0,1,2,0,0,1,1,1,1,0)
        rows = exporter.read_gsm(data, True)
        self.assertEqual(rows[1][:3], [1,0,exporter.f32(.01)])
        self.assertEqual(rows[2][3:], [0,0,1,0,0])


class ExportedAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source = exporter.source_geometry('c++', production_only=True)

    def test_geometry_against_sources_and_manifest(self):
        manifest = json.loads((ROOT/'runtime/models/manifest.json').read_text())
        results = {}
        for name, original in self.source.items():
            path = ROOT/'runtime/models'/(name+'.glb')
            rows = decode(path)
            self.assertEqual(len(rows), len(original))
            # Restore clockwise ordering for comparison with the offline legacy snapshot.
            if name.startswith('enemy-'):
                rows = [rows[base+i] for base in range(0,len(rows),3) for i in (0,2,1)]
            errors = [0.,0.,0.]
            for row, source in zip(rows,original):
                length = math.sqrt(sum(x*x for x in source[3:6]))
                expected = source[:3]+[x/length for x in source[3:6]]+source[6:]
                for slot, indices in enumerate([range(3),range(3,6),range(6,8)]):
                    errors[slot] = max(errors[slot], *(abs(row[i]-expected[i]) for i in indices))
                self.assertAlmostEqual(sum(x*x for x in row[3:6]),1,places=6)
            self.assertLessEqual(max(errors),1e-7)
            info = manifest['assets'][path.name]
            self.assertEqual(info['sha256'],hashlib.sha256(path.read_bytes()).hexdigest())
            for source, digest in info['source_sha256'].items():
                self.assertEqual(digest,hashlib.sha256((ROOT/source).read_bytes()).hexdigest())
            results[name] = {'triangles':len(rows)//3,'max_position_error':errors[0],
                             'max_unit_normal_error':errors[1],'max_uv_error':errors[2]}
        (ROOT/'documentation/glb-migration-phase-2/geometry-comparison.json').write_text(json.dumps(results,indent=2,sort_keys=True)+'\n')

    def test_deterministic_export(self):
        for name, original in self.source.items():
            expected = (ROOT/'runtime/models'/(name+'.glb')).read_bytes()
            self.assertEqual(exporter.glb(name,exporter.canonical(original,name.startswith('enemy-'))),expected)

if __name__ == '__main__':
    unittest.main()
