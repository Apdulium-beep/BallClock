#pragma once
#include <cstdint>

// PROPOSAL ONLY. Not selected by the installed renderer/firmware.
// Five physical columns, seven honeycomb rows; no accumulated diagonal shear.
// Human-readable rows make the shape reviewable without decoding long literals.
namespace info5 {
constexpr int WIDTH=5,HEIGHT=7,ADVANCE=6;
constexpr uint64_t pack(const char *rows){
    uint64_t bits=0;
    for(int i=0;rows[i];++i)if(rows[i]=='0'||rows[i]=='1')bits=(bits<<1)|(rows[i]=='1');
    return bits;
}
constexpr char KEYS[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-+.:/%";
constexpr uint64_t GLYPHS[]={
    pack("01110/10001/10011/10101/11001/10001/01110"), // 0: diagonal inside the bowl
    pack("00100/01100/10100/00100/00100/00100/11111"), // 1: flag and baseline
    pack("01110/10001/00001/00010/00100/01000/11111"), // 2
    pack("11110/00001/00001/01110/00001/00001/11110"), // 3
    pack("00010/00110/01010/10010/11111/00010/00010"), // 4
    pack("11111/10000/10000/11110/00001/00001/11110"), // 5
    pack("00110/01000/10000/11110/10001/10001/01110"), // 6
    pack("11111/00001/00010/00100/01000/01000/01000"), // 7
    pack("01110/10001/10001/01110/10001/10001/01110"), // 8
    pack("01110/10001/10001/01111/00001/00010/01100"), // 9
    pack("00100/01010/10001/10001/11111/10001/10001"), // A
    pack("11110/10001/10001/11110/10001/10001/11110"), // B: continuous left stem
    pack("01110/10001/10000/10000/10000/10001/01110"), // C
    pack("11100/10010/10001/10001/10001/10010/11100"), // D
    pack("11111/10000/10000/11110/10000/10000/11111"), // E
    pack("11111/10000/10000/11110/10000/10000/10000"), // F
    pack("01110/10001/10000/10111/10001/10001/01111"), // G
    pack("10001/10001/10001/11111/10001/10001/10001"), // H
    pack("11111/00100/00100/00100/00100/00100/11111"), // I: full cap/base, no flag
    pack("00111/00010/00010/00010/00010/10010/01100"), // J
    pack("10001/10010/10100/11000/10100/10010/10001"), // K
    pack("10000/10000/10000/10000/10000/10000/11111"), // L
    pack("10001/11011/10101/10101/10001/10001/10001"), // M
    pack("10001/11001/11001/10101/10011/10011/10001"), // N
    pack("01110/10001/10001/10001/10001/10001/01110"), // O: open bowl, NO slash
    pack("11110/10001/10001/11110/10000/10000/10000"), // P
    pack("01110/10001/10001/10001/10101/10010/01101"), // Q: descending tail
    pack("11110/10001/10001/11110/10100/10010/10001"), // R
    pack("01111/10000/10000/01110/00001/00001/11110"), // S: rounded top/middle
    pack("11111/00100/00100/00100/00100/00100/00100"), // T
    pack("10001/10001/10001/10001/10001/10001/01110"), // U
    pack("10001/10001/10001/10001/10001/01010/00100"), // V
    pack("10001/10001/10001/10101/10101/10101/01010"), // W
    pack("10001/10001/01010/00100/01010/10001/10001"), // X
    pack("10001/10001/01010/00100/00100/00100/00100"), // Y
    pack("11111/00001/00010/00100/01000/10000/11111"), // Z: flat cap/base
    pack("00000/00000/00000/11111/00000/00000/00000"), // -
    pack("00000/00100/00100/11111/00100/00100/00000"), // +
    pack("00000/00000/00000/00000/00000/00100/00100"), // .: two-ball decimal point
    pack("00000/00000/00100/00000/00100/00000/00000"), // :
    pack("00001/00010/00010/00100/01000/01000/10000"), // /
    pack("11001/11010/00010/00100/01000/01011/10011")  // %
};
static_assert(sizeof(GLYPHS)/sizeof(GLYPHS[0])==sizeof(KEYS)-1,"Complete 5x7 font");
constexpr uint64_t glyph(char c){for(int i=0;KEYS[i];++i)if(KEYS[i]==c)return GLYPHS[i];return 0;}
constexpr bool pixel(char c,int row,int column){return row>=0&&row<HEIGHT&&column>=0&&column<WIDTH&&(glyph(c)&(uint64_t(1)<<((HEIGHT-1-row)*WIDTH+WIDTH-1-column)));}
static_assert(glyph('0')!=glyph('O')&&pixel('0',3,2)&&!pixel('O',3,2),"Slashed zero versus open O");
}
