#pragma once
#include <cstdint>
#include <cstring>
#include "font_diag.h"
#include "font_4x5.h"

constexpr int INFO_GLYPH_HEIGHT=5,INFO_GLYPH_ADVANCE=4;
constexpr int INFO_MASK_WIDTH=10,INFO_MASK_SHIFT=2;

// Letter rows are masks of PHYSICAL half-columns, not a rectangular bitmap
// subsequently sheared by the row index. The five rows alternate even/odd
// positions, exactly like the balls. Their height/weight matches clock digits.
inline void infoGlyphRows(char c,uint8_t style,uint16_t rows[5]){
    for(int y=0;y<5;++y)rows[y]=0;
    if(c>='0'&&c<='9'){
        // Reuse the actual selected clock font, with its ORIGINAL projection.
        // No copies, substituted zeros, slashes or newly drawn numeric shapes.
        const int width=style==2?4:3;
        for(int col=0;col<width;++col){
            const uint8_t bits=style==2?FONT_4X5[c-'0'][col]:FONT_DIAG[c-'0'][col];
            for(int y=0;y<5;++y)if(bits&(1u<<y))rows[y]|=uint16_t(1u<<(2+2*col-y+INFO_MASK_SHIFT));
        }
        return;
    }
    static const char keys[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ-+.:/%";
    static const uint8_t letters[][5]={
        {0x14,0x22,0x55,0x22,0x41}, // A: arch, full crossbar, separate feet
        {0x15,0x22,0x15,0x22,0x15}, // B: flat left stem, unlike clock 8
        {0x54,0x02,0x01,0x02,0x54}, // C
        {0x15,0x22,0x41,0x22,0x15}, // D
        {0x55,0x02,0x15,0x02,0x55}, // E
        {0x55,0x02,0x15,0x02,0x01}, // F
        {0x54,0x02,0x51,0x22,0x54}, // G
        {0x41,0x22,0x55,0x22,0x41}, // H
        {0x14,0x08,0x10,0x08,0x14}, // I: caps at BOTH ends; clock 1 unchanged
        {0x50,0x20,0x40,0x22,0x14}, // J
        {0x41,0x0a,0x05,0x0a,0x41}, // K
        {0x01,0x02,0x01,0x02,0x55}, // L
        {0x41,0x2a,0x55,0x22,0x41}, // M
        {0x41,0x2a,0x51,0x22,0x41}, // N
        {0x14,0x22,0x41,0x22,0x14}, // O: continuous bowl; clock 0 is NOT modified
        {0x15,0x22,0x15,0x02,0x01}, // P
        {0x14,0x22,0x41,0x28,0x54}, // Q
        {0x15,0x22,0x15,0x0a,0x41}, // R
        {0x54,0x02,0x14,0x20,0x15}, // S: extended rounded ends, unlike clock 5
        {0x55,0x08,0x10,0x08,0x10}, // T
        {0x41,0x22,0x41,0x22,0x55}, // U: flat base
        {0x41,0x22,0x41,0x22,0x14}, // V: tapered base
        {0x41,0x22,0x55,0x2a,0x14}, // W
        {0x41,0x22,0x14,0x22,0x41}, // X
        {0x41,0x22,0x14,0x08,0x10}, // Y
        {0x55,0x20,0x14,0x02,0x55}, // Z
        {0x00,0x00,0x14,0x00,0x00}, // -
        {0x00,0x08,0x55,0x08,0x00}, // +
        {0x00,0x00,0x00,0x00,0x10}, // .
        {0x00,0x08,0x00,0x08,0x00}, // :
        {0x40,0x20,0x14,0x02,0x01}, // /
        {0x45,0x22,0x14,0x22,0x51}  // %
    };
    static_assert(sizeof(letters)/sizeof(letters[0])==sizeof(keys)-1,"Complete clock-style alphabet");
    const char *found=c?strchr(keys,c):nullptr;
    if(found)for(int y=0;y<5;++y)rows[y]=uint16_t(letters[found-keys][y])<<INFO_MASK_SHIFT;
}

inline uint64_t infoGlyph(char c,uint8_t style=2){
    uint16_t rows[5];infoGlyphRows(c,style,rows);uint64_t result=0;
    for(int y=0;y<5;++y)result|=uint64_t(rows[y])<<(y*INFO_MASK_WIDTH);
    return result;
}
inline int infoAdvance(char c){return c==' '?2:INFO_GLYPH_ADVANCE;}
inline int infoTextWidth(const char *text){int width=0;for(const char *c=text;*c;++c)width+=infoAdvance(*c);return width?width-1:0;}
inline int infoTextStart(const char *text,int viewport,uint32_t elapsed,uint32_t duration){const int width=infoTextWidth(text);if(width<=viewport)return (viewport-width)/2;if(!duration)duration=10000;if(elapsed>duration)elapsed=duration;return viewport-int(uint64_t(elapsed)*(width+viewport)/duration);}
inline void infoRaster(const char *text,uint8_t style,int start,uint64_t mask[5]){
    for(int y=0;y<5;++y)mask[y]=0;
    int cursor=0;
    for(const char *c=text;*c;++c){
        const int origin=2*(start+cursor);
        if(origin+8>=0&&origin-2<=38){
            uint16_t rows[5];infoGlyphRows(*c,style,rows);
            for(int y=0;y<5;++y)for(int bit=0;bit<INFO_MASK_WIDTH;++bit)if(rows[y]&(1u<<bit)){
                const int x=origin+bit-INFO_MASK_SHIFT;
                if(x>=0&&x<=38)mask[y]|=uint64_t(1)<<x;
            }
        }
        cursor+=infoAdvance(*c);
    }
}
