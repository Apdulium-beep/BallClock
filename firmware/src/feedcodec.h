#pragma once
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include "gradient.h"
constexpr int FEED_COUNT=18, FEED_RULE_BYTES=FEED_COUNT*6;
#define FEED_DEFAULT_RULES_TEXT "000505000505000505000505000505000505000505000505000505" \
 "000505000505000505000505000505000505000505000505000505"
static_assert(sizeof(FEED_DEFAULT_RULES_TEXT)==FEED_RULE_BYTES+1,"Every screen needs one six-character rule");
struct FeedRule{bool enabled=false;uint16_t every=5;uint8_t seconds=5;};
inline bool feedRulesValid(const char *text){
 if(!text||strlen(text)!=FEED_RULE_BYTES)return false;
 for(int i=0;i<FEED_COUNT;++i){const char *p=text+i*6;if(p[0]!='0'&&p[0]!='1')return false;for(int j=1;j<6;++j)if(gradientHex(p[j])<0)return false;
  int every=(gradientHex(p[1])<<8)|(gradientHex(p[2])<<4)|gradientHex(p[3]),seconds=(gradientHex(p[4])<<4)|gradientHex(p[5]);if(every<1||every>1440||seconds<3||seconds>60)return false;
 }return true;
}
inline FeedRule feedRule(const char *p){FeedRule r;r.enabled=p[0]=='1';r.every=(gradientHex(p[1])<<8)|(gradientHex(p[2])<<4)|gradientHex(p[3]);r.seconds=(gradientHex(p[4])<<4)|gradientHex(p[5]);return r;}
inline bool feedLocation(const char *text,double &lat,double &lon){if(!text||!*text||strlen(text)>31)return false;for(const char *p=text;*p;++p)if(!((*p>='0'&&*p<='9')||*p=='-'||*p=='+'||*p=='.'||*p==','))return false;char *end=nullptr;lat=strtod(text,&end);if(end==text||*end!=',')return false;const char *second=end+1;lon=strtod(second,&end);return end!=second&&!*end&&std::isfinite(lat)&&std::isfinite(lon)&&lat>=-90&&lat<=90&&lon>=-180&&lon<=180;}
inline bool feedLocationValid(const char *text){double lat,lon;return text&&(!*text||feedLocation(text,lat,lon));}
inline bool feedCurrencyValid(const char *text){if(!text||strlen(text)!=3)return false;for(int i=0;i<3;++i)if(text[i]<'A'||text[i]>'Z')return false;return true;}
inline bool feedCoinValid(const char *text){const char *known[]={"BTC","ETH","SOL","LTC","XRP","DOGE","ADA","DOT","AVAX","LINK","BCH"};for(const char *v:known)if(text&&strcmp(text,v)==0)return true;return false;}
struct FeedOverlay {bool active=false,stale=false;uint32_t elapsed=0,duration=0;char text[96]={};};
extern FeedOverlay InfoOverlay;
class FeedScheduler{
 char previous[FEED_RULE_BYTES+1]={};uint32_t due[FEED_COUNT]={},started=0,gapUntil=0;int active=-1,last=-1;uint8_t duration=5;
 static bool reached(uint32_t now,uint32_t deadline){return int32_t(now-deadline)>=0;}
public:
  int tick(uint32_t now,const char *rules,uint32_t available,bool allowed,bool fetching=false){
  if(!feedRulesValid(rules)){active=-1;return -1;}
  if(strcmp(previous,rules)){memcpy(previous,rules,FEED_RULE_BYTES+1);active=-1;gapUntil=now;for(int i=0;i<FEED_COUNT;++i)due[i]=now+uint32_t(feedRule(rules+i*6).every)*60000u;}
  if(!allowed){active=-1;gapUntil=now+5000;return -1;}
   if(active>=0){if((available&(1ul<<active))&&now-started<uint32_t(duration)*1000u)return active;active=-1;gapUntil=now+5000;}
   if(fetching)return -1; // A blocking TLS handshake must finish BEFORE a new scrolling screen starts.
  if(!reached(now,gapUntil))return -1;
  for(int n=1;n<=FEED_COUNT;++n){int i=(last+n)%FEED_COUNT;auto r=feedRule(rules+i*6);if(r.enabled&&(available&(1ul<<i))&&reached(now,due[i])){active=last=i;started=now;duration=r.seconds;due[i]=now+uint32_t(r.every)*60000u;return i;}}
  return -1;
 }
 bool show(int id,uint32_t now,int seconds=8){if(id<0||id>=FEED_COUNT||seconds<3||seconds>60)return false;active=last=id;started=now;duration=seconds;return true;}
 uint32_t elapsed(uint32_t now)const{return now-started;}
 uint32_t durationMs()const{return uint32_t(duration)*1000u;}
};
