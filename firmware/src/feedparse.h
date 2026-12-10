#pragma once
#include <ArduinoJson.h>
#include "feedcodec.h"
#include "timezones.h"

struct FeedWeather {
 double values[8]={}; uint16_t mask=0; uint32_t sunrise=0,sunset=0,observed=0;int offset=0;
};
inline bool feedNumeric(JsonVariantConst v,double lo,double hi,double &out){
 if(!v.is<double>())return false;
 double n=v.as<double>();if(!std::isfinite(n)||n<lo||n>hi)return false;out=n;return true;
}
// Parse into a temporary: a malformed or truncated response never replaces cache.
inline bool feedParseWeather(const char *body,FeedWeather &out){
 DynamicJsonDocument doc(4096);if(deserializeJson(doc,body))return false;
 auto c=doc["current"].as<JsonObjectConst>();auto d=doc["daily"].as<JsonObjectConst>();if(c.isNull()||d.isNull())return false;
 FeedWeather w;const char *keys[]={"temperature_2m","apparent_temperature","surface_pressure","relative_humidity_2m","wind_speed_10m","weather_code","temperature_2m_min","temperature_2m_max"};
 const double lo[]={-100,-120,100,0,0,0,-100,-100},hi[]={70,100,1200,100,150,99,70,70};
 for(int i=0;i<8;++i){JsonVariantConst v=i<6?c[keys[i]]:d[keys[i]][0];if(feedNumeric(v,lo[i],hi[i],w.values[i]))w.mask|=1u<<i;}
 double n;if(feedNumeric(c["time"],1600000000.,4294967295.,n))w.observed=uint32_t(n);
 if(feedNumeric(d["sunrise"][0],1600000000.,4294967295.,n))w.sunrise=uint32_t(n);
 if(feedNumeric(d["sunset"][0],1600000000.,4294967295.,n))w.sunset=uint32_t(n);
 if(!feedNumeric(doc["utc_offset_seconds"],-43200,50400,n)||std::fmod(n,900.)!=0)return false;
 w.offset=int(n/60);
 if(!w.observed||!w.mask)return false;
 out=w;return true;
}
inline const char *feedKrakenPair(const char *coin){
 if(!strcmp(coin,"BTC"))return "XBTUSD";
 if(!strcmp(coin,"DOGE"))return "XDGUSD";
 return nullptr; // Other supported symbols use <symbol>USD.
}
inline const char *feedKrakenAlias(const char *coin){
 if(!strcmp(coin,"BTC"))return "XXBTZUSD";
 if(!strcmp(coin,"ETH"))return "XETHZUSD";
 if(!strcmp(coin,"LTC"))return "XLTCZUSD";
 if(!strcmp(coin,"XRP"))return "XXRPZUSD";
 if(!strcmp(coin,"DOGE"))return "XXDGZUSD";
 return nullptr;
}
inline bool feedParsePrices(const char *body,bool crypto,const char *const symbols[3],double out[3],uint8_t &mask,uint32_t &sourceDay,double *usdRub=nullptr){
 DynamicJsonDocument doc(4096);if(deserializeJson(doc,body))return false;
 if(crypto){auto errors=doc["error"].as<JsonArrayConst>();if(errors.isNull()||errors.size())return false;}
 else if(strcmp(doc["base"]|"","RUB"))return false;
 auto obj=doc[crypto?"result":"rates"].as<JsonObjectConst>();if(obj.isNull())return false;
 double prices[3]={};uint8_t valid=0;
 for(int i=0;i<3;++i){double value=0;
  if(crypto){char pair[16];snprintf(pair,sizeof(pair),"%sUSD",symbols[i]);const char *alias=feedKrakenAlias(symbols[i]);JsonVariantConst v=alias?obj[alias]["c"][0]:obj[pair]["c"][0];
   if(v.isNull())v=obj[pair]["c"][0]; // Kraken also accepts unprefixed aliases.
   if(v.isNull()&&feedKrakenPair(symbols[i]))v=obj[feedKrakenPair(symbols[i])]["c"][0];
   const char *text=v.as<const char*>();if(!text||!*text)continue;char *end=nullptr;value=strtod(text,&end);if(end==text||*end||!std::isfinite(value)||value<=0||value>1e12)continue;
  }else{if(!strcmp(symbols[i],"RUB"))value=1;else{double rate;if(!feedNumeric(obj[symbols[i]],1e-12,1e12,rate))continue;value=1/rate;}}
  prices[i]=value;valid|=1u<<i;
 }
 if(!valid)return false;
 memcpy(out,prices,sizeof(prices));mask=valid;
 if(usdRub&&!crypto){double usd;if(feedNumeric(obj["USD"],1e-12,1e12,usd))*usdRub=1/usd;else *usdRub=0;}
 // latest.js date is retained separately by the caller's JSON status, not
 // confused with the actual fetch instant (CBR rates normally change daily).
 sourceDay=0;if(!crypto){const char *date=doc["date"]|"";int y,m,d;if(sscanf(date,"%d-%d-%d",&y,&m,&d)==3&&y>=2020&&y<=2100&&m>=1&&m<=12&&d>=1&&d<=31)sourceDay=y*10000u+m*100u+d;}
 return true;
}
struct FeedCity {char name[65]={},location[32]={};};
inline int feedParseCities(const char *body,FeedCity cities[5]){
 DynamicJsonDocument doc(6144);if(deserializeJson(doc,body)||doc["error"].as<bool>())return -1;
 if(!doc["results"].isNull()&&!doc["results"].is<JsonArray>())return -1;
 int count=0;for(JsonObjectConst c:doc["results"].as<JsonArrayConst>()){
  double lat,lon;if(count==5)break;if(!feedNumeric(c["latitude"],-90,90,lat)||!feedNumeric(c["longitude"],-180,180,lon))continue;
  const char *name=c["name"]|"",*country=c["country_code"]|"";if(!*name)continue;
  size_t length=strlen(name);if(length>52)length=52;while(length&&(uint8_t(name[length])&0xc0)==0x80)--length;
  snprintf(cities[count].name,65,"%.*s%s%.2s",int(length),name,*country?" ":"",country);
  char check[96];snprintf(check,sizeof(check),"%s|ffffff,ffffff,ffffff,ffffff",cities[count].name);if(!gradientValid(check))continue;
  snprintf(cities[count].location,32,"%.5f,%.5f",lat,lon);++count;
 }return count;
}
