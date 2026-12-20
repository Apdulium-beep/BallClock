#include "LittleFS.h"
#include "settings.h"
#include "framecodec.h"
#include "art.h"
#include <cstdio>

std::map<std::string,std::string> FS_;
LittleFSClass LittleFS;
int main() {
    if(!settingsSet("font","3")||!settingsSet("digitFont",DIGIT_DIAG)||!settingsSaveNow())return 101;
    S=Settings();settingsBegin();
    if(S.font!=FS_CUSTOM||strcmp(S.digitFont,DIGIT_DIAG))return 102;
    if(settingsSet("digitFont","invalid")||strcmp(S.digitFont,DIGIT_DIAG))return 103;
    S=Settings();
    const String before=settingsToJson();
    settingsSet("bright","123");
    if(settingsAreSaved() || !settingsSaveNow() || !settingsAreSaved()) return 10;
    hostMillis=100;settingsSet("bright","124");
    hostMillis=2201;settingsTick();
    if(!settingsAreSaved()) return 11;
    // A disconnected client is not needed for firmware's deferred flash save.
    S=Settings();
    const char *valid[][2]={{"font","2"},{"angle","-180"},{"gmt","840"},{"autoB","1"},{"color","12AbEf"},{"pass","a+b & = pass"},{"ssid","Home 2.4"}};
    const char *invalid[][2]={{"font","4"},{"digitFont","broken"},{"angle","181"},{"bright","-1"},{"bright","1junk"},{"autoB","2"},{"color","GG0000"},{"color","12345"},{"ssid","bad\nssid"},{"ver","2"},{"unknown","1"}};
    for(const auto &f:valid) if(!settingsValidate(f[0],f[1])) return 1;
    for(const auto &f:invalid) if(settingsValidate(f[0],f[1])) return 2;
    if(settingsToJson()!=before) return 3;
    String boundary="";for(int i=0;i<63;++i)boundary+='x';
    if(!settingsValidate("apPass","")||!settingsValidate("apPass","12345678")||!settingsValidate("apPass",boundary))return 55;
    boundary+='x';if(settingsValidate("apPass",boundary)||settingsValidate("apPass","1234567")||settingsValidate("apPass","пароль123"))return 56;
    String nul="12345678";nul+=char(0);if(settingsValidate("apPass",nul))return 57;
    if(!S.apOnly || !settingsValidate("apOnly","0") || settingsValidate("apOnly","2")) return 9;
    if(!settingsValidate("bmode","4")||settingsValidate("bmode","5")||!settingsValidate("bcolor","12AbEf")||settingsValidate("bcolor","xyz123"))return 12;
    settingsSet("bmode","3");settingsSet("bcolor","123456");settingsSet("bbright","87");
    settingsSet("apOnly","0");
    settingsSet("ssid","Home 2.4");settingsSet("pass","  a+b & = pass  ");
    if(!settingsSaveNow()) return 7;
    S=Settings();settingsBegin();
    if(S.apOnly || std::string(S.pass)!="  a+b & = pass  " || std::string(S.ssid)!="Home 2.4") return 8;
    if(S.bmode!=BG_SOLID||S.bcolor!=0x123456||S.bbright!=87)return 13;
    const char *preset="Северное сияние|123456,38c3ff,91e0c2,000000";
    if(!settingsValidate("grad0",preset)||!settingsValidate("grad7","")||!settingsValidate("pal","16")||settingsValidate("pal","17"))return 14;
    for(const char *bad:{"|ffffff,000000,000000,ffffff","Bad|xyzxyz,ffffff,ffffff,ffffff","Bad|ffffff,000000"," Bad|ffffff,ffffff,ffffff,ffffff","Bad\nname|ffffff,ffffff,ffffff,ffffff","Bad|name|ffffff,ffffff,ffffff,ffffff","Bad\xc0\xaf|ffffff,ffffff,ffffff,ffffff"})
        if(settingsValidate("grad0",bad)||settingsSet("grad0",bad))return 15;
    settingsSet("grad0",preset);settingsSet("pal","9");
    if(!settingsSaveNow())return 16;
    S=Settings();settingsBegin();
    if(std::string(S.gradients[0])!=preset||S.pal!=9)return 17;
    uint32_t colors[4];if(!gradientColors(S.gradients[0],colors)||colors[0]!=0x123456||colors[3]!=0)return 18;
    const auto saved=FS_["/settings.txt"];
    settingsSet("grad0","Changed|ffffff,000000,ffffff,000000");LittleFS.renameOk=false;
    if(settingsSaveNow()||settingsAreSaved()||FS_["/settings.txt"]!=saved)return 19;
    LittleFS.renameOk=true;S=Settings();settingsBegin();
    if(std::string(S.gradients[0])!=preset)return 20;
    settingsSet("grad0","");if(!settingsSaveNow())return 21;
    S=Settings();settingsBegin();if(S.gradients[0][0])return 22;
    std::puts("PASS: named UTF-8 gradient validation, deletion, persistence and failed atomic-save recovery.");
    ArtPixel pixels[128];pixels[0].effect=2;pixels[0].rgb[0]=255;pixels[0].rgb[4]=255;pixels[1].effect=3;pixels[1].phase=64;
    char art[ART_DATA+1];artEncode(pixels,art);if(!artDataValid(art)||!artNameValid("Моя картина"))return 23;
    if(artNameValid("Bad|name")||artDataValid("bad"))return 24;
    art[0]='9';if(artDataValid(art))return 25;art[0]='2';
    artBegin();if(!artSave(0,"Моя картина",art))return 26;
    S.drawSlot=0;artBegin();if(Drawing[0].effect!=2||Drawing[0].rgb[0]!=255||Drawing[1].phase!=64)return 27;
    const auto oldArt=FS_["/art0.txt"];LittleFS.renameOk=false;if(artSave(0,"Новая",art)||FS_["/art0.txt"]!=oldArt)return 28;LittleFS.renameOk=true;
    if(!artDelete(0))return 29;artBegin();if(Drawing[0].effect||artJson(false).find("Моя картина")!=std::string::npos)return 30;
    std::puts("PASS: drawing codec, per-pixel effects, named atomic storage, restart load and delete.");
    if(S.netData||strlen(S.feedRules)!=108||!feedRulesValid(S.feedRules))return 31;
    for(int i=0;i<FEED_COUNT;++i)if(feedRule(S.feedRules+i*6).enabled)return 32;
    for(const char *bad:{"416","421","-416","420junk","","900"})if(settingsValidate("gmt",bad)||settingsSet("gmt",bad))return 33;
    for(const char *bad:{"nan,1","1,inf","91,0","0,-181","1,2\n"," 1,2","0x1,2","1,2,3"})if(settingsValidate("location",bad)||settingsSet("location",bad))return 34;
    if(!settingsSet("location","55.75,37.62")||!settingsSet("fiat0","JPY")||!settingsSet("coin0","DOGE")||settingsSet("coin0","FAKE")||settingsSet("fiat0","usd"))return 35;
    if(!settingsSaveNow())return 36;
    S=Settings();settingsBegin();if(std::string(S.location)!="55.75,37.62"||std::string(S.fiat0)!="JPY"||std::string(S.coin0)!="DOGE")return 37;
    FS_["/settings.txt"]="ver=2\ngmt=416\nfont=1\n";LittleFS.renameOk=false;S=Settings();settingsBegin();
    if(S.gmt!=420||S.font!=1||settingsAreSaved())return 38;
    LittleFS.renameOk=true;hostMillis+=2100;settingsTick();if(!settingsAreSaved())return 39;
    S=Settings();settingsBegin();if(S.gmt!=420||S.font!=1)return 40;
    FS_["/settings.txt"]="ver=1\ngmt=-416\nfont=3\n";S=Settings();settingsBegin();if(S.gmt!=-420||S.font!=FS_4X5)return 41;
    char rules[FEED_RULE_BYTES+1]=FEED_DEFAULT_RULES_TEXT;
    rules[0]='1';rules[6]='1';FeedScheduler schedule;
    if(schedule.tick(0,rules,3,true)!=-1||schedule.tick(299999,rules,3,true)!=-1||schedule.tick(300000,rules,3,true)!=0)return 42;
    if(schedule.tick(304999,rules,3,true)!=0||schedule.tick(305000,rules,3,true)!=-1||schedule.tick(310000,rules,3,true)!=1)return 43;
    if(schedule.tick(310001,rules,3,false)!=-1)return 44;
    FeedScheduler wrapped;const uint32_t origin=0xffff0000u;
    wrapped.tick(origin,rules,1,true);if(wrapped.tick(origin+300000u,rules,1,true)!=0)return 45;
    if(!wrapped.show(1,123,8)||wrapped.tick(124,rules,3,true)!=1||wrapped.show(18,0))return 46;
    rules[5]='0';if(feedRulesValid(rules)||settingsSet("feedRules",rules))return 47;
    std::strcpy(rules,FEED_DEFAULT_RULES_TEXT);
    for(int i=0;i<FEED_COUNT;++i)rules[i*6]='1';
    FeedScheduler all;all.tick(0,rules,0x3ffffu,true);
    for(int i=0;i<FEED_COUNT;++i){const uint32_t when=300000u+i*10000u;if(all.tick(when,rules,0x3ffffu,true)!=i||all.tick(when+5000u,rules,0x3ffffu,true)!=-1)return 48;}
    FeedScheduler offline;offline.tick(0,rules,0,true);if(offline.tick(300000,rules,0,true)!=-1||offline.tick(300001,rules,4,true)!=2)return 49;
    FeedScheduler fetching;fetching.tick(0,rules,0x3ffffu,true);
    if(fetching.tick(300000,rules,0x3ffffu,true,true)!=-1||fetching.tick(312000,rules,0x3ffffu,true,true)!=-1||fetching.tick(312001,rules,0x3ffffu,true,false)!=0)return 53;
    if(fetching.elapsed(313001)!=1000||fetching.tick(316999,rules,0x3ffffu,true)!=0||fetching.tick(317001,rules,0x3ffffu,true)!=-1)return 54;
    for(const char *bad:{"000005","05a105","000502","00053d","200505","00050z"}){std::strcpy(rules,FEED_DEFAULT_RULES_TEXT);std::memcpy(rules,bad,6);if(feedRulesValid(rules))return 50;}
    std::strcpy(rules,FEED_DEFAULT_RULES_TEXT);std::memcpy(rules,"15a03c",6);if(!feedRulesValid(rules)||!settingsSet("feedRules",rules)||!settingsSaveNow())return 51;
    S=Settings();settingsBegin();if(std::strcmp(S.feedRules,rules))return 52;
    std::puts("PASS: opt-in feed settings, strict location/symbol/rule validation, timezone/font migration, failed-save retry, fair scheduling and timer wrap.");
    uint8_t output[3]={42,42,42};
    if(!decodeFrameHex("00aBFF",6,output,3) || output[0]!=0 || output[1]!=171 || output[2]!=255) return 4;
    if(decodeFrameHex("ff001z",6,output,3) || output[0]!=0 || output[1]!=171 || output[2]!=255) return 5;
    if(decodeFrameHex("0011",4,output,3)) return 6;
    std::puts("PASS: strict firmware API validation, no state mutation, complete-frame validation before display.");
    return 0;
}
