#pragma once
#include <cstdint>
#include <cstring>
#include "infofont_balanced5.h"

namespace infofont = infofont_balanced5;
constexpr int INFO_GLYPH_HEIGHT = infofont::HEIGHT;
constexpr int INFO_GLYPH_ADVANCE = infofont::ADVANCE;
constexpr int INFO_MASK_WIDTH = 10;
constexpr int INFO_MASK_SHIFT = infofont::ROW_MASK_SHIFT;
constexpr int INFO_CUSTOM_SIZE = (sizeof(infofont::KEYS) - 1) * INFO_GLYPH_HEIGHT * 3;
constexpr uint16_t INFO_DEFAULT_ROW = 0xfff;

inline char infoCustomFont[INFO_CUSTOM_SIZE + 1] = {};

inline uint16_t infoDecodeRow(const char *text) {
    uint16_t value = 0;
    for (int i = 0; i < 3; ++i) {
        const char c = text[i];
        if (c >= '0' && c <= '9') value = (value << 4) | (c - '0');
        else if (c >= 'a' && c <= 'f') value = (value << 4) | (c - 'a' + 10);
        else return 0xffff;
    }
    return value;
}

inline bool infoCustomValid(const char *data, size_t length) {
    if (length != INFO_CUSTOM_SIZE) return false;
    for (int i = 0; i < INFO_CUSTOM_SIZE / 3; ++i) {
        const uint16_t value = infoDecodeRow(data + i * 3);
        const uint16_t allowed = (i % INFO_GLYPH_HEIGHT) % 2 ? 0x2aa : 0x155;
        if (value != INFO_DEFAULT_ROW && (value & ~allowed)) return false;
    }
    return true;
}

inline void infoGlyphRows(char c, uint8_t style, uint16_t rows[INFO_GLYPH_HEIGHT]) {
    const char *found = c && *infoCustomFont ? strchr(infofont::KEYS, c) : nullptr;
    for (int y = 0; y < INFO_GLYPH_HEIGHT; ++y) {
        const uint16_t custom = found
            ? infoDecodeRow(infoCustomFont + ((found - infofont::KEYS) * INFO_GLYPH_HEIGHT + y) * 3)
            : INFO_DEFAULT_ROW;
        rows[y] = custom == INFO_DEFAULT_ROW ? infofont::rowMask(c, y, style) : custom;
    }
}

inline uint64_t infoGlyph(char c,uint8_t style=2){
    uint16_t rows[5];infoGlyphRows(c,style,rows);uint64_t result=0;
    for(int y=0;y<5;++y)result|=uint64_t(rows[y])<<(y*INFO_MASK_WIDTH);
    return result;
}
inline int infoAdvance(char c) {
    if (c == ' ') return infofont::SPACE_ADVANCE;
    if (c == 'O' || (c >= '0' && c <= '9')) return 4;
    return INFO_GLYPH_ADVANCE;
}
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
