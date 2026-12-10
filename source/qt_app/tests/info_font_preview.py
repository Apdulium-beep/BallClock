"""Offline diagnostic PNG from the actual shared renderer (no device changes)."""
import ctypes
import math
import struct
import sys
import zlib
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pc_to_clock_test import ROOT, Parameters


def main():
    positions = []
    lengths = [17, 18, 19, 20, 19, 18, 17]
    for group in range(20):
        for row in (range(7) if group & 1 else range(6, -1, -1)):
            first = 20 - lengths[row]
            for x in (2 * group - 1, 2 * group):
                if first <= x <= first + 2 * (lengths[row] - 1) and (x - first) % 2 == 0:
                    positions.append((x, row))
    assert len(positions) == 128
    library = ctypes.CDLL(str(ROOT/'build/qt/clockengine.dll'))
    render = library.clock_render
    render.argtypes = [ctypes.POINTER(Parameters), ctypes.c_int, ctypes.c_int, ctypes.c_uint32,
                       ctypes.POINTER(ctypes.c_uint8), ctypes.POINTER(ctypes.c_uint8)]
    render.restype = None
    examples=[(b'BTC',0),(b'MNK',0),(b'HHH',0),(b'BTC 50692 USD',4500)]
    if len(sys.argv)>1 and sys.argv[1].startswith('clock-font'):
        examples=[(b'0 O',0),(b'1 I',0),(b'2 Z',0),(b'5 S',0),(b'8 B',0),(b'MNK',0),(b'BTC',0),(b'USD',0)]
    width, height = 640, len(examples)*110
    image = bytearray(bytes((11, 16, 24)) * width * height)
    p = Parameters();p.font=int(sys.argv[2]) if len(sys.argv)>2 else 2;p.color=0xffffff;p.bright=255;p.info.active=True;p.info.duration=10000
    for panel, (text, elapsed) in enumerate(examples):
        p.info.text=text;p.info.elapsed=elapsed
        raw=(ctypes.c_uint8*384)();shown=(ctypes.c_uint8*384)()
        render(ctypes.byref(p),0,0,0,raw,shown)
        for i, (x, row) in enumerate(positions):
            cx=30+x*15;cy=15+panel*110+row*13
            color=tuple(raw[i*3:i*3+3])
            for yy in range(cy-6, cy+7):
                for xx in range(cx-6, cx+7):
                    distance=math.hypot(xx-cx, yy-cy)
                    if distance<=6:
                        pixel=color if distance<5 else (64, 84, 107)
                        index=(yy*width+xx)*3;image[index:index+3]=bytes(pixel)
    def chunk(kind, data):
        return struct.pack('>I', len(data))+kind+data+struct.pack('>I', zlib.crc32(kind+data)&0xffffffff)
    scanlines=b''.join(b'\0'+image[y*width*3:(y+1)*width*3] for y in range(height))
    png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(scanlines))+chunk(b'IEND',b'')
    output=ROOT/'build'/('info-font-'+(sys.argv[1] if len(sys.argv)>1 else 'preview')+'.png')
    output.write_bytes(png)
    print(output)


if __name__ == '__main__':
    main()
