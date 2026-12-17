#include "render.h"
#include "geometry.h"
#include "LittleFS.h"
#include <cassert>
std::map<std::string,std::string> FS_; LittleFSClass LittleFS;
int main() {
  assert(geo::init());
  CRGB leds[geo::LED_COUNT];
  drawPasswordLabel(leds);
  int lit[4]={};
  for(int y=0;y<geo::ROWS;++y) {
    for(int x=0;x<geo::HALF_W;++x) {
      int i=geo::grid[y][x];
      if(i<0){putchar(' ');continue;}
      bool on=leds[i].r;
      if(on){assert(y>0 && y<6);++lit[x/10];}
      putchar(on?'#':'.');
    }
    puts("");
  }
  for(int n:lit) assert(n>=5);
}
#include "artcodec.h"
ArtPixel Drawing[ART_COUNT];
