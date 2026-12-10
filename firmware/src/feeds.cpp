#include "feeds.h"
#include "settings.h"
#include "core.h"
#include "net.h"
#include "feedparse.h"
#include "feedhttp.h"
#include <ESP8266WiFi.h>
#include <WiFiClientSecureBearSSL.h>
#include <LittleFS.h>
#include <memory>
#include <algorithm>
#include <time.h>
#include "feedtls.h"

namespace {
constexpr size_t BODY_MAX=6144;
struct Source {uint32_t fetched=0,at=0,next=0,lastAttempt=0,lastDisk=0,day=0;uint8_t failures=0;bool valid=false,attempted=false;const char *error="not_loaded";};
Source sources[4];FeedWeather weather;double fiat[3]={},coins[3]={},usdRub=0;uint8_t fiatMask=0,coinMask=0;
FeedCity cities[5];int cityCount=0;uint32_t searchId=0;String searchQuery,keys[3];bool searchPending=false,initialized=false;
FeedScheduler scheduler;int active=-1,lastSource=2,job=-1;uint32_t available=0,staleMask=0,started=0,lastByte=0,lastFetchEnd=0,connectMs=0;
uint32_t minHeap=0;int tlsError=0;
bool force[3]={};
std::unique_ptr<BearSSL::WiFiClientSecure> tls;
std::unique_ptr<BearSSL::X509List> anchors;
File download;
std::unique_ptr<FeedHttp> http;
String jobKey;
uint32_t period(int s){return uint32_t(s==0?S.weatherMin:s==1?S.fxMin:S.cryptoMin)*60000u;}
String keyFor(int s){return s==0?String(S.location):s==1?String(S.fiat0)+","+S.fiat1+","+S.fiat2:String(S.coin0)+","+S.coin1+","+S.coin2;}
uint32_t age(int s){if(!sources[s].valid)return 0;uint32_t monotonic=(millis()-sources[s].at)/1000u;time_t now=time(nullptr);return sources[s].fetched&&now>=sources[s].fetched?std::max(monotonic,uint32_t(now-sources[s].fetched)):monotonic;}
bool isStale(int s){
 if(!timeValid()||age(s)>std::max(600u,period(s)/1000u*2u))return true;
 const time_t now=time(nullptr);
 return s==0&&weather.observed&&now>=weather.observed&&uint32_t(now-weather.observed)>std::max(1800u,period(0)/1000u*2u);
}
bool parse(int s,const char *data){
 if(s==0)return feedParseWeather(data,weather);
 if(s==3){cityCount=feedParseCities(data,cities);if(cityCount<0){cityCount=0;return false;}return true;}
 const char *symbols[3]={s==1?S.fiat0:S.coin0,s==1?S.fiat1:S.coin1,s==1?S.fiat2:S.coin2};
 return feedParsePrices(data,s==2,symbols,s==1?fiat:coins,s==1?fiatMask:coinMask,sources[s].day,s==1?&usdRub:nullptr);
}
void release(){if(tls)tls->stop();tls.reset();anchors.reset();http.reset();if(download){download.flush();download.close();}}
void finish(const char *error){
 const int s=job;if(s<0)return;release();auto &src=sources[s];
 String payload;
 if(!error){File f=LittleFS.open("/feed-download.tmp","r");if(!f||f.size()>BODY_MAX)error="download_failed";else payload=f.readString();if(f)f.close();}
 if(!error && s<3 && jobKey!=keyFor(s))error="configuration_changed";
 if(!error&&!parse(s,payload.c_str()))error="invalid_data";
 if(error){src.error=error;src.failures=std::min(6,int(src.failures)+1);src.next=millis()+std::min(3600000u,60000u<<(src.failures-1));}
 else {
  src.error="";src.valid=true;src.fetched=time(nullptr);src.at=millis();src.failures=0;src.next=millis()+(s<3?period(s):60000u);
  if(s==0&&S.netAutoTZ&&timezoneValid(weather.offset)&&S.gmt!=weather.offset){settingsSet("gmt",String(weather.offset));timeApply();}
  if(s<3&&(!src.lastDisk||millis()-src.lastDisk>=1800000u)){
   String path=String("/feed")+s;File f=LittleFS.open(path+".tmp","w");bool ok=false;
   if(f){f.println(jobKey);f.println(String(src.fetched));f.print(payload);f.flush();ok=f.getWriteError()==0;f.close();if(ok)ok=LittleFS.rename(path+".tmp",path+".json");}
   if(ok)src.lastDisk=millis()?millis():1;
  }
 }
 job=-1;lastFetchEnd=millis();
}
String encoded(const String &text){String out;const char *hex="0123456789ABCDEF";for(size_t i=0;i<text.length();++i){uint8_t c=text[i];if((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='.'||c=='_')out+=char(c);else{out+='%';out+=hex[c>>4];out+=hex[c&15];}}return out;}
bool needed(int s){
 if(s==3)return searchPending;
 if(force[s])return s!=0||S.location[0];
 if(s==0&&S.netAutoTZ&&S.location[0])return true;
 int begin=s==0?0:s==1?12:15,end=s==0?8:s==1?15:18;
 for(int i=begin;i<end;++i)if(feedRule(S.feedRules+6*i).enabled)return s!=0||S.location[0];
 if(s==0&&(feedRule(S.feedRules+60).enabled||feedRule(S.feedRules+66).enabled))return S.location[0];
 return s==1&&S.coinRub;
}
void begin(int s){
 auto &src=sources[s];src.attempted=true;src.lastAttempt=millis();src.next=millis()+60000u;job=s;jobKey=s<3?keyFor(s):searchQuery;
 if(s==3)searchPending=false;
 else force[s]=false;
 // Spool the bounded body to LittleFS, then RELEASE TLS before JSON parsing.
  // Bounded TLS records save 12 KiB versus the default RX allocation. Certificate,
  // hostname and time verification remain enabled; oversized records fail closed.
  if(ESP.getFreeHeap()<21000||ESP.getMaxFreeBlockSize()<10000){finish("low_memory");return;}
 download=LittleFS.open("/feed-download.tmp","w");if(!download){finish("download_failed");return;}
 anchors.reset(new(std::nothrow) BearSSL::X509List(FEED_ROOTS));tls.reset(new(std::nothrow) BearSSL::WiFiClientSecure);
 if(!anchors||!tls){finish("low_memory");return;}
  tls->setTrustAnchors(anchors.get());tls->setX509Time(time(nullptr));tls->setTimeout(4000);tls->setBufferSizes(4096,512);
 const char *host=s==0?"api.open-meteo.com":s==1?"www.cbr-xml-daily.ru":s==2?"api.kraken.com":"geocoding-api.open-meteo.com";
 String path;
 if(s==0){double lat=0,lon=0;if(!feedLocation(S.location,lat,lon)){finish("location_required");return;}path="/v1/forecast?latitude="+String(lat,5)+"&longitude="+String(lon,5)+"&current=temperature_2m,relative_humidity_2m,apparent_temperature,surface_pressure,wind_speed_10m,weather_code&daily=temperature_2m_min,temperature_2m_max,sunrise,sunset&forecast_days=1&timezone=auto&timeformat=unixtime&wind_speed_unit=ms";}
 else if(s==1)path="/latest.js";
 else if(s==2){path="/0/public/Ticker?pair=";for(int i=0;i<3;++i){if(i)path+=',';const char *coin=i==0?S.coin0:i==1?S.coin1:S.coin2;const char *pair=feedKrakenPair(coin);path+=pair?String(pair):String(coin)+"USD";}}
 else path="/v1/search?name="+encoded(searchQuery)+"&count=5&language=ru&format=json";
 const uint32_t before=millis();bool ok=tls->connect(host,443);connectMs=millis()-before;minHeap=ESP.getFreeHeap();tlsError=tls->getLastSSLError();
 if(!ok){finish("tls_or_connect");return;}
 String request="GET "+path+" HTTP/1.1\r\nHost: "+host+"\r\nUser-Agent: BallClock/1.9\r\nAccept: application/json\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n";
 if(tls->print(request)!=request.length()){finish("request_failed");return;}
 http.reset(new(std::nothrow) FeedHttp(&download,[](void *f,char c){auto *file=static_cast<File*>(f);return file->write(uint8_t(c))==1&&file->getWriteError()==0;},BODY_MAX));if(!http){finish("low_memory");return;}
 started=lastByte=millis();src.error="loading";
}
void initialize(){
 initialized=true;
 for(int s=0;s<3;++s){keys[s]=keyFor(s);String path=String("/feed")+s+".json";File f=LittleFS.open(path,"r");if(!f)continue;
  String key=f.readStringUntil('\n');key.trim();String stamp=f.readStringUntil('\n');stamp.trim();
  if(key==keys[s]&&f.available()&&f.size()<=BODY_MAX+160){String data=f.readString();if(parse(s,data.c_str())){sources[s].valid=true;sources[s].fetched=strtoul(stamp.c_str(),nullptr,10);sources[s].error="cached";}}
  f.close();
 }
}
const char *conditions(int code){if(code==0)return "CLEAR";if(code<=3)return "CLOUD";if(code<=48)return "FOG";if(code<=57)return "DRIZZLE";if(code<=67)return "RAIN";if(code<=77)return "SNOW";if(code<=82)return "SHOWERS";if(code<=86)return "SNOW";return "STORM";}
bool textFor(int id,char *out,size_t cap){
 out[0]=0;time_t now=time(nullptr);tm t;localtime_r(&now,&t);
 if(id<8){if(!(weather.mask&(1u<<id)))return false;double v=weather.values[id];
  const char *labels[]={"T","FEEL","P","HUM","WIND","","MIN","MAX"};
  if(id==5)snprintf(out,cap,"%s",conditions(int(v)));
  else if(id==2)snprintf(out,cap,"P %.0f MM",v*.750061683);
  else if(id==3)snprintf(out,cap,"HUM %.0f%%",v);
  else if(id==4)snprintf(out,cap,"WIND %.1f M/S",v);
  else snprintf(out,cap,"%s %+.1fC",labels[id],v);
 }else if(id==8)snprintf(out,cap,"%02d.%02d.%04d",t.tm_mday,t.tm_mon+1,t.tm_year+1900);
 else if(id==9){const char *days[]={"SUN","MON","TUE","WED","THU","FRI","SAT"};snprintf(out,cap,"%s",days[t.tm_wday]);}
 else if(id<12){time_t sun=id==10?weather.sunrise:weather.sunset;if(!sun)return false;localtime_r(&sun,&t);snprintf(out,cap,"%s %02d:%02d",id==10?"RISE":"SET",t.tm_hour,t.tm_min);}
 else{int i=(id-12)%3;bool coin=id>=15;if(!((coin?coinMask:fiatMask)&(1u<<i)))return false;double price=coin?coins[i]:fiat[i];if(coin&&S.coinRub){if(!sources[1].valid||usdRub<=0||(!S.feedStale&&isStale(1)))return false;price*=usdRub;}
  const char *symbol=coin?(i==0?S.coin0:i==1?S.coin1:S.coin2):(i==0?S.fiat0:i==1?S.fiat1:S.fiat2);
  int decimals=price<1?4:price<10000?2:0;snprintf(out,cap,"%s %.*f %s",symbol,decimals,price,coin&&!S.coinRub?"USD":"RUB");
 }return true;
}
void updateOverlay(bool allowed){
 available=staleMask=0;
 for(int i=0;i<FEED_COUNT;++i){int s=i<8||i==10||i==11?0:i>=15?2:i>=12?1:-1;
  if(s>=0&&(!sources[s].valid||(!S.feedStale&&isStale(s))))continue;
  if(s<0&&!timeValid())continue;
  char text[80];if(!textFor(i,text,sizeof(text)))continue;available|=1ul<<i;
  if(s>=0&&(isStale(s)||(i>=15&&S.coinRub&&isStale(1))))staleMask|=1ul<<i;
 }
  active=scheduler.tick(millis(),S.feedRules,available,allowed,job>=0);
 InfoOverlay.active=active>=0;InfoOverlay.elapsed=scheduler.elapsed(millis());InfoOverlay.duration=scheduler.durationMs();InfoOverlay.stale=active>=0&&(staleMask&(1ul<<active));
 if(active>=0){char text[80];textFor(active,text,sizeof(text));snprintf(InfoOverlay.text,sizeof(InfoOverlay.text),"%s%s",InfoOverlay.stale?"OLD ":"",text);}
}
}

void feedsTick(bool displayAllowed,bool fetchAllowed){
 if(!initialized)initialize();
 if(job<0)for(int s=0;s<3;++s){String key=keyFor(s);if(key!=keys[s]){keys[s]=key;sources[s]=Source();if(s==0)weather=FeedWeather();else if(s==1){fiatMask=0;usdRub=0;}else coinMask=0;}}
 updateOverlay(displayAllowed);
 if((!S.netData&&!searchPending&&job!=3)||!netConnected()||!timeValid()){if(job>=0)finish("offline");return;}
 if(job>=0){if(millis()-started>15000u||millis()-lastByte>5000u){finish("timeout");return;}
  minHeap=std::min(minHeap,ESP.getFreeHeap());
  const uint32_t deadline=micros();int budget=256;while(budget--&&tls->available()&&micros()-deadline<2000){int c=tls->read();if(c<0)break;http->push(char(c));lastByte=millis();if(http->done()||http->failed())break;}
  if(!tls->connected()&&!tls->available())http->close();
  if(http->done())finish(nullptr);else if(http->failed())finish("http_or_size");return;
 }
  if(!fetchAllowed||active>=0||millis()-lastFetchEnd<2000u)return; // TLS/JSON/disk work only BETWEEN information screens.
 if(searchPending&&(!sources[3].attempted||millis()-sources[3].lastAttempt>=10000u)){begin(3);return;}
 if(!S.netData)return;
 for(int n=1;n<=3;++n){int s=(lastSource+n)%3;if(needed(s)&&(!sources[s].attempted||int32_t(millis()-sources[s].next)>=0)){lastSource=s;begin(s);return;}}
}
void feedsRefresh(){for(int i=0;i<3;++i)if(!sources[i].attempted||millis()-sources[i].lastAttempt>=60000u){sources[i].next=millis();force[i]=true;}}
bool feedsPreview(int id){if(!S.netData||id<0||id>=FEED_COUNT||!(available&(1ul<<id)))return false;return scheduler.show(id,millis(),10);}
bool feedsBusy(){return job>=0;}
void feedsYieldForControl(){if(job>=0)finish("controller_busy");}
bool feedsSearch(const String &query){if(!netConnected()||!timeValid()||query.length()<2||query.length()>64||query.length()!=strlen(query.c_str()))return false;for(size_t i=0;i<query.length();++i)if(uint8_t(query[i])<32)return false;if(job==3||searchPending)return false;searchQuery=query;searchPending=true;cityCount=0;++searchId;sources[3].valid=false;sources[3].error="queued";return true;}
String feedsJson(){
 DynamicJsonDocument doc(4096);doc["version"]=1;doc["busy"]=job;doc["connectMs"]=connectMs;doc["minHeap"]=minHeap;doc["tlsError"]=tlsError;doc["active"]=active;doc["available"]=available;doc["stale"]=staleMask;
  doc["searchId"]=searchId;doc["status"]=!S.netData?"disabled":!netConnected()?"wifi_required":!timeValid()?"time_required":"ready";
 auto list=doc.createNestedArray("sources");for(int s=0;s<4;++s){auto o=list.createNestedObject();o["ok"]=sources[s].valid;o["age"]=age(s);o["utc"]=sources[s].fetched;o["error"]=sources[s].error;o["day"]=sources[s].day;}
 auto values=doc.createNestedArray("values");for(int i=0;i<FEED_COUNT;++i){char text[80];if((available&(1ul<<i))&&textFor(i,text,sizeof(text)))values.add(text);else values.add(nullptr);}
 auto places=doc.createNestedArray("cities");for(int i=0;i<cityCount;++i){auto o=places.createNestedObject();o["name"]=cities[i].name;o["location"]=cities[i].location;}
 String result;serializeJson(doc,result);return result;
}
