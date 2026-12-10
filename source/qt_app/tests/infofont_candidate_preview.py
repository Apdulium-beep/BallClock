"""Offline 5x7 font proposal on the real 128-ball geometry; not device firmware."""
import math
import re
import struct
import sys
import zlib
from pathlib import Path

ROOT=Path(__file__).resolve().parents[3]
source=(ROOT/'firmware/src/infofont5x7.h').read_text(encoding='utf-8')
keys=re.search(r'KEYS\[\]="([^"]+)"',source).group(1)
rows=re.findall(r'pack\("([01/]+)"\)',source)
assert len(rows)==len(keys)==42
font={key:pattern.split('/') for key,pattern in zip(keys,rows)}
assert all(len(glyph)==7 and all(len(row)==5 for row in glyph) for glyph in font.values())
width,height=1100,600
pixels=bytearray(bytes((11,16,24))*width*height)


def paint(x,y,color):
    if 0<=x<width and 0<=y<height:
        index=(y*width+x)*3;pixels[index:index+3]=bytes(color)


def label(text,x,y):
    for char in text:
        for row,bits in enumerate(font.get(char,['00000']*7)):
            for col,bit in enumerate(bits):
                if bit=='1':
                    for dx in range(2):
                        for dy in range(2):paint(x+col*2+dx,y+row*2+dy,(145,224,194))
        x+=12


def main():
    examples=[('O / 0','O0'),('1 / I','1I'),('2 / Z','2Z'),('5 / S','5S'),
              ('8 / B','8B'),('M N K','MNK'),('B T C','BTC'),('U S D','USD')]
    for panel,(title,text) in enumerate(examples):
        left=panel%2*550;top=panel//2*150
        label(title,left+24,top+8)
        start=2+(17-(len(text)*6-1))//2
        for row,length in enumerate([17,18,19,20,19,18,17]):
            for x in range(20-length,20-length+2*length,2):
                column=(x+1)//2-start
                lit=column>=0 and column//6<len(text) and column%6<5 and font[text[column//6]][row][column%6]=='1'
                cx=left+24+x*13;cy=top+40+row*11
                for yy in range(cy-5,cy+6):
                    for xx in range(cx-5,cx+6):
                        distance=math.hypot(xx-cx,yy-cy)
                        if distance<=5:
                            color=(234,241,248) if lit else (11,16,24)
                            if distance>=4.3:color=(49,68,91)
                            paint(xx,yy,color)
    def chunk(kind,data):
        return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
    scanlines=b''.join(b'\0'+pixels[y*width*3:(y+1)*width*3] for y in range(height))
    png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(scanlines))+chunk(b'IEND',b'')
    output=ROOT/'build/info-font-5x7-proposal.png';output.write_bytes(png);print(output)


if __name__=='__main__':main()
