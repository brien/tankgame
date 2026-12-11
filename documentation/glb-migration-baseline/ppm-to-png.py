"""Losslessly encode the fixture's RGB PPM captures as PNG using the stdlib."""
import pathlib, struct, sys, zlib

def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

for arg in sys.argv[1:]:
    path = pathlib.Path(arg)
    magic, size, maximum, data = path.read_bytes().split(b'\n', 3)
    assert magic == b'P6' and maximum == b'255'
    width, height = map(int, size.split())
    assert len(data) == width * height * 3
    rows = b''.join(b'\0' + data[y*width*3:(y+1)*width*3] for y in range(height))
    png = b'\x89PNG\r\n\x1a\n'
    png += chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b'')
    path.with_suffix('.png').write_bytes(png)
    path.unlink()
