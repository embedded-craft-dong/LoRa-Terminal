# @learning ZH: render_ui_png 工程工具，在电脑运行。
# EN: Project tool: render_ui_png, executed on the host.
"""Convert the deterministic headless LVGL RGB output without extra dependencies."""
from pathlib import Path
import struct
import zlib

root = Path(__file__).resolve().parents[1] / 'Tests/out'

# ZH: 函数 chunk；所属工具 render_ui_png。
# EN: chunk
def chunk(kind, data):
    return (struct.pack('>I', len(data)) + kind + data
            + struct.pack('>I', zlib.crc32(kind + data)))

for name in (path.stem for path in root.glob('ui_*.ppm')):
    magic, dimensions, maximum, pixels = (root / (name + '.ppm')).read_bytes().split(b'\n', 3)
    assert magic == b'P6' and maximum == b'255'
    width, height = map(int, dimensions.split())
    assert len(pixels) == width * height * 3
    rows = b''.join(b'\0' + pixels[y*width*3:(y+1)*width*3] for y in range(height))
    (root / (name + '.png')).write_bytes(
        b'\x89PNG\r\n\x1a\n'
        + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
        + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))
