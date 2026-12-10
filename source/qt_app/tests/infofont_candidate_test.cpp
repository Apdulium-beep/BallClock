#include "infofont5x7.h"
#include "geometry.h"
#include <cstdio>
#include <initializer_list>

int main(){
    if(!geo::init())return 1;
    const int count=sizeof(info5::KEYS)-1;
    for(int a=0;a<count;++a){
        const uint64_t bits=info5::GLYPHS[a];
        if(!bits||bits>=(uint64_t(1)<<35))return 2;
        for(int b=a+1;b<count;++b)if(bits==info5::GLYPHS[b])return 3;
        int expected=0,actual=0;
        for(int row=0;row<7;++row)for(int col=0;col<5;++col)expected+=info5::pixel(info5::KEYS[a],row,col);
        for(int i=0;i<geo::LED_COUNT;++i)actual+=info5::pixel(info5::KEYS[a],geo::ledRow[i],(geo::ledX[i]+1)/2-8);
        if(expected!=actual)return 4;
    }
    for(const char *pair:{"0O","1I","2Z","5S","8B","6G"}){
        uint64_t difference=info5::glyph(pair[0])^info5::glyph(pair[1]);int bits=0;
        while(difference){bits+=difference&1;difference>>=1;}
        if(bits<2)return 5;
    }
    // Three letters fill the 17 columns that exist on EVERY physical row.
    for(int row=0;row<7;++row)for(int col=2;col<=18;++col){
        int found=0;for(int i=0;i<128;++i)found+=geo::ledRow[i]==row&&(geo::ledX[i]+1)/2==col;
        if(found!=1)return 6;
    }
    std::puts("PASS: 42 unique 5x7 glyphs, distinct lookalike pairs, no missing centered pixels, safe 17-column viewport on all seven honeycomb rows.");
}
