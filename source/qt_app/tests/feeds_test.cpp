#include "feedparse.h"
#include "feedhttp.h"
#include "infotext.h"
#include <string>
#include <fstream>
#include <iostream>
#include <iterator>
#include <cmath>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
static bool decode(const std::string &wire,const char *expected,size_t capacity=128){char output[4096];FeedHttp http(output,capacity);for(char c:wire)http.push(c);http.close();return http.done()&&!http.failed()&&std::string(output)==expected;}
int main(int argc,char **argv){
 CHECK(decode("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}","{}"));
 CHECK(decode("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n1\r\n{\r\n1;test=1\r\n}\r\n0\r\n\r\n","{}"));
 CHECK(decode("HTTP/1.0 200 OK\r\n\r\n{}","{}"));
 CHECK(!decode("HTTP/1.1 302 Found\r\nContent-Length: 2\r\n\r\n{}","{}"));
 CHECK(!decode("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\n{}","{}"));
 CHECK(!decode("HTTP/1.1 200 OK\r\nContent-Length: 2\r\nContent-Length: 1\r\n\r\n{}","{}"));
 CHECK(!decode("HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\n\r\n{}","{}"));
 CHECK(!decode("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n-1\r\nx\r\n0\r\n\r\n",""));
 CHECK(!decode("HTTP/1.1 200 OK\r\n\r\n{}","{}",1));
 CHECK(!decode("HTTP/1.1 200 OK\r\nX: "+std::string(500,'x')+"\r\n\r\n{}","{}"));
 std::string spool;FeedHttp streamed(&spool,[](void *p,char c){static_cast<std::string*>(p)->push_back(c);return true;},128);for(char c:std::string("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}"))streamed.push(c);CHECK(streamed.done()&&spool=="{}");
 FeedWeather w;
 const char *weather=R"({"utc_offset_seconds":25200,"current":{"time":1796789700,"temperature_2m":0,"apparent_temperature":-1.5,"surface_pressure":1000,"relative_humidity_2m":0,"wind_speed_10m":0,"weather_code":0},"daily":{"temperature_2m_min":[-5],"temperature_2m_max":[2],"sunrise":[1796780000],"sunset":[1796800000]}})";
 CHECK(feedParseWeather(weather,w));CHECK(w.mask==255&&w.offset==420&&w.values[0]==0&&w.values[3]==0&&w.values[4]==0);
 CHECK(!feedParseWeather("{}",w));CHECK(w.mask==255);
 CHECK(feedParseWeather(R"({"utc_offset_seconds":0,"current":{"time":1796789700,"temperature_2m":null,"wind_speed_10m":0},"daily":{}})",w));CHECK(w.mask==16);
 CHECK(!feedParseWeather(R"({"utc_offset_seconds":24960,"current":{"time":1796789700,"temperature_2m":1},"daily":{}})",w));
 const char *fiatSymbols[]={"USD","EUR","JPY"};double prices[3]={};uint8_t mask=0;uint32_t day=0;double usd=0;
 CHECK(feedParsePrices(R"({"base":"RUB","date":"2026-12-09","rates":{"USD":0.01,"EUR":0.008,"JPY":2}})",false,fiatSymbols,prices,mask,day,&usd));CHECK(mask==7&&prices[0]==100&&prices[1]==125&&prices[2]==.5&&usd==100&&day==20261209);
 CHECK(!feedParsePrices(R"({"base":"USD","rates":{"USD":1}})",false,fiatSymbols,prices,mask,day));
 CHECK(feedParsePrices(R"({"base":"RUB","rates":{"USD":null,"EUR":0,"JPY":2}})",false,fiatSymbols,prices,mask,day));CHECK(mask==4);
 const char *coinSymbols[]={"BTC","ETH","DOGE"};
 CHECK(feedParsePrices(R"({"error":[],"result":{"XXBTZUSD":{"c":["100000","1"]},"XETHZUSD":{"c":["3000"]},"XDGUSD":{"c":["0.1"]}}})",true,coinSymbols,prices,mask,day));CHECK(mask==7&&prices[0]==100000&&prices[2]==.1);
 CHECK(!feedParsePrices(R"({"error":["bad"],"result":{}})",true,coinSymbols,prices,mask,day));
 CHECK(!feedParsePrices(R"({"error":[],"result":{"XXBTZUSD":{"c":["nan"]},"XETHZUSD":{"c":["0"]}}})",true,coinSymbols,prices,mask,day));
 FeedCity cities[5];CHECK(feedParseCities(R"({"results":[{"name":"Test","country_code":"RU","latitude":55.5,"longitude":37.5},{"name":"Bad","latitude":91,"longitude":0}]})",cities)==1);CHECK(feedLocationValid(cities[0].location));CHECK(feedParseCities("{}",cities)==0);CHECK(feedParseCities("{",cities)==-1);
  for(char c:std::string("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-+.:/%"))CHECK(infoGlyph(c));CHECK(!infoGlyph(' '));
  const std::string alphabet="0123456789ABCDEFGHIJKLMNPQRSTUVWXYZ";
  for(uint8_t style:{1,2})for(size_t i=0;i<alphabet.size();++i){CHECK(infoGlyph(alphabet[i],style)<(uint64_t(1)<<50));for(size_t j=i+1;j<alphabet.size();++j)CHECK(infoGlyph(alphabet[i],style)!=infoGlyph(alphabet[j],style));}
  for(uint8_t style:{1,2})for(char c:alphabet){uint16_t rows[5];infoGlyphRows(c,style,rows);for(int y=0;y<5;++y)for(int bit=0;bit<10;++bit)if(rows[y]&(1u<<bit))CHECK((bit&1)==(y&1));}
  for(uint8_t style:{1,2})for(int digit=0;digit<10;++digit){uint16_t rows[5];infoGlyphRows(char('0'+digit),style,rows);for(int y=0;y<5;++y){uint16_t expected=0;for(int col=0;col<(style==2?4:3);++col)if((style==2?FONT_4X5[digit][col]:FONT_DIAG[digit][col])&(1u<<y))expected|=1u<<(4+2*col-y);CHECK(rows[y]==expected);}}
  for(uint8_t style:{1,2})for(const char *pair:{"I1","B8","S5","Z2"}){uint64_t bits=infoGlyph(pair[0],style)^infoGlyph(pair[1],style);int count=0;while(bits){count+=bits&1;bits>>=1;}CHECK(count>=2);}
  CHECK(infoTextWidth("")==0&&infoTextWidth("BTC")==14&&infoTextWidth("BTC 100000 USD")==57);
  CHECK(infoTextStart("BTC",20,0,10000)==3&&infoTextStart("BTC",20,10000,10000)==3);
  for (uint8_t style : {1, 2}) CHECK(infoGlyph('O', style) == infoGlyph('0', style));
  std::string custom(INFO_CUSTOM_SIZE, 'f');
  CHECK(infoCustomValid(custom.data(), custom.size()));
  CHECK(!infoCustomValid(custom.data(), custom.size() - 1));
  custom.replace(0, 3, "002");
  CHECK(!infoCustomValid(custom.data(), custom.size()));
  custom.replace(0, 3, "004");
  CHECK(infoCustomValid(custom.data(), custom.size()));
  std::memcpy(infoCustomFont, custom.data(), custom.size());
  uint16_t customRows[INFO_GLYPH_HEIGHT];
  infoGlyphRows('A', 2, customRows);
  CHECK(customRows[0] == 4 && customRows[1] == infofont::rowMask('A', 1));
  infoCustomFont[0] = 0;
  int previousStart=infoTextStart("BTC 100000 USD",20,0,10000);
  for(uint32_t ms=250;ms<=10000;ms+=250){int nextStart=infoTextStart("BTC 100000 USD",20,ms,10000);CHECK(nextStart<previousStart&&previousStart-nextStart<=2);previousStart=nextStart;}
  CHECK(previousStart==-57&&infoTextStart("BTC 100000 USD",20,11000,10000)==-57);
 if(argc==5){std::string payloads[4];for(int i=0;i<4;++i){std::ifstream input(argv[i+1]);payloads[i]=std::string(std::istreambuf_iterator<char>(input),{});CHECK(!payloads[i].empty());}CHECK(feedParseWeather(payloads[0].c_str(),w));CHECK(w.mask==255);CHECK(feedParsePrices(payloads[1].c_str(),false,fiatSymbols,prices,mask,day,&usd));const char *liveCoins[]={"BTC","ETH","SOL"};CHECK(feedParsePrices(payloads[2].c_str(),true,liveCoins,prices,mask,day));CHECK(mask==7);CHECK(feedParseCities(payloads[3].c_str(),cities)>0);}
 std::puts("PASS: bounded fixed/chunked/close HTTP, zero vs missing weather, atomic parsing, CBR inverse rates, Kraken aliases/errors, city validation and information font.");
}
