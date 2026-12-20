#include "ESP8266WiFi.h"
#include "settings.h"
#include "net.h"
#include <cstdio>
#include "LittleFS.h"
std::map<std::string,std::string> FS_;
LittleFSClass LittleFS;
int main() {
  strlcpy(S.ssid,"saved-router",sizeof(S.ssid));
  netBegin();
  if(!WiFi.disconnectHandler||netDisconnectReason()!=0)return 23;
  (*WiFi.disconnectHandler)(WiFiEventStationModeDisconnected{204});if(netDisconnectReason()!=204)return 24;
  if(!S.apOnly || !netApMode() || WiFi.currentMode!=WIFI_AP || WiFi.beginCalls ||
     WiFi.apName!="BallClock" || WiFi.hidden || WiFi.channel()!=6) return 1;
  hostMillis=60000;netTick();
  if(!netApMode() || WiFi.beginCalls) return 2;
  S.apOnly=false;netConnect(S.ssid,S.pass);
  if(!netApMode() || WiFi.currentMode!=WIFI_AP_STA || WiFi.beginCalls!=1) return 3;
  hostMillis+=21000;netTick();
  if(!netApMode() || WiFi.currentMode!=WIFI_AP_STA) return 4;
  WiFi.connectionStatus=WL_CONNECTED;netTick();
  if(!netApMode() || WiFi.currentMode!=WIFI_AP_STA || !netTakeConnectEvent()) return 5;
  S.apOnly=true;WiFi.apName.clear();WiFi.apOk=false;netConnect(S.ssid,S.pass);
  if(netApMode() || WiFi.currentMode!=WIFI_AP || WiFi.beginCalls!=1) return 6;
  WiFi.apOk=true;hostMillis+=2100;netTick();
  if(!netApMode() || WiFi.beginCalls!=1) return 7;
  WiFi.apName.clear();
  if(netApMode()) return 8; // a stale software flag is not an active AP
  hostMillis+=1100;netTick();
  if(!netApMode() || WiFi.apName!="BallClock") return 9;
  for(int restart=0;restart<3;++restart) {
    netConnect(S.ssid,S.pass);
    if(!netApMode() || WiFi.currentMode!=WIFI_AP) return 10;
  }
  const auto starts=netApStartCount();const int calls=WiFi.apCalls;
  for(int i=0;i<100;++i){S.night=(i&1);S.bright=i;hostMillis+=100;netTick();}
  if(netApStartCount()!=starts||WiFi.apCalls!=calls||!netApMode())return 11;
  for(int i=0;i<10;++i)netConnect(S.ssid,S.pass);
  if(netApStartCount()!=starts||WiFi.apCalls!=calls||WiFi.radioOffCalls||WiFi.apDisableCalls)return 12;
  std::puts("PASS: AP stays enabled in router mode; 100 night/brightness edits and repeated healthy network applies never stop/restart the AP.");
  if(!netScanStart()||!netScanBusy()||WiFi.currentMode!=WIFI_AP_STA||WiFi.beginCalls!=1)return 13;
  netTick();if(!netApMode()||netApStartCount()!=starts)return 14;
  WiFi.networks={{"Home",-70},{"Home",-25},{" Weak ",-80},{"BallClock",-10},{"Дом 2.4",-40},{"Quote\"\\",-50},{"bad\nname",-20},{std::string("\xff",1)+"bad",-20}};
  WiFi.scanStatus=WiFi.networks.size();netTick();const auto list=netScanJson();
  if(netScanBusy()||WiFi.currentMode!=WIFI_AP||!netApMode()||list.find("\"nets\":[\"Home\",\"Дом 2.4\",\"Quote\\\"\\\\\",\" Weak \"]")==std::string::npos)return 15;
  if(list.find("bad")!=std::string::npos||netScanStart()||!S.apOnly||std::string(S.ssid)!="saved-router")return 16;
  hostMillis+=10001;if(!netScanStart())return 17;WiFi.scanStatus=WIFI_SCAN_FAILED;netTick();
  if(netScanBusy()||WiFi.currentMode!=WIFI_AP||netScanJson().find("scan_failed")==std::string::npos)return 18;
  S.apOnly=false;netConnect(S.ssid,S.pass);hostMillis+=10001;if(!netScanStart())return 19;
  WiFi.networks.clear();WiFi.scanStatus=0;netTick();if(netScanBusy()||WiFi.currentMode!=WIFI_AP_STA||!netApMode()||netApStartCount()!=starts||WiFi.apCalls!=calls||WiFi.radioOffCalls||WiFi.apDisableCalls)return 20;
  hostMillis+=10001;if(!netScanStart())return 21;
  for(int i=0;i<40;++i)WiFi.networks.push_back({"Net-"+std::to_string(i),-100+i});
  WiFi.scanStatus=WiFi.networks.size();netTick();const auto bounded=netScanJson();int names=0;for(size_t pos=0;(pos=bounded.find("Net-",pos))!=std::string::npos;pos+=4)++names;
  if(names!=20||bounded.find("\"Net-39\"")==std::string::npos||bounded.find("\"Net-19\"")!=std::string::npos)return 22;
  std::puts("PASS: asynchronous 2.4 GHz scan works from direct AP and router modes; deduplicated signal ordering, UTF-8/JSON safety, cooldown/failure and AP preservation; saved credentials unchanged.");
  const auto before=S;const auto beforeStarts=netApStartCount();const int beforeJoins=WiFi.beginCalls;
  WiFi.currentChannel=11;WiFi.connectionStatus=WL_CONNECTED;
  for(const char *bad:{"short","1234567","password\n","пароль123"})if(netSetApPassword(String(bad)))return 25;
  if(!netSetApPassword("test-AP-2.0"))return 26;
  if(netApSecured()||netApStartCount()!=beforeStarts||std::strcmp(S.apPass,"test-AP-2.0"))return 27;
  hostMillis+=749;netTick();if(netApSecured())return 28;
  hostMillis+=1;netTick();if(!netApSecured()||WiFi.apPassword!="test-AP-2.0"||netApStartCount()!=beforeStarts+1||WiFi.beginCalls!=beforeJoins||WiFi.channel()!=11||WiFi.status()!=WL_CONNECTED||std::strcmp(S.pass,before.pass)||std::strcmp(S.ssid,before.ssid))return 29;
  for(int i=0;i<20;++i){hostMillis+=1000;netTick();}if(netApStartCount()!=beforeStarts+1)return 30;
  if(!netSetApPassword("temporary-draft")||!netSetApPassword("test-AP-2.0"))return 38;
  hostMillis+=1000;netTick();if(netApStartCount()!=beforeStarts+1||WiFi.apPassword!="test-AP-2.0")return 39;
  const auto secretJson=settingsToJson();if(secretJson.find("apPass")!=std::string::npos||secretJson.find("test-AP-2.0")!=std::string::npos)return 31;
  S=Settings();settingsBegin();if(std::strcmp(S.apPass,"test-AP-2.0"))return 32;
  netBegin();
  if(netApMode() || WiFi.currentMode!=WIFI_STA)return 33;
  WiFi.connectionStatus=0;
  hostMillis+=61000;netTick();
  if(!netApSecured() || WiFi.apPassword!="test-AP-2.0")return 40;
  LittleFS.renameOk=false;if(netSetApPassword("changed-but-unsaved")||std::strcmp(S.apPass,"test-AP-2.0"))return 34;
  hostMillis+=1000;netTick();if(WiFi.apPassword!="test-AP-2.0")return 35;
  LittleFS.renameOk=true;if(!netSetApPassword(""))return 36;
  hostMillis+=750;netTick();if(!netApSecured() || WiFi.apPassword.size()!=8 || WiFi.radioOffCalls)return 37;
  std::puts("PASS: independent AP password validates, saves atomically, applies only after acknowledgement delay, survives boot, stays secret, rolls back on flash failure and can be explicitly removed without stopping STA/AP radio.");
  WiFi.internet=true;
  WiFi.connectionStatus=WL_CONNECTED;
  netTick();
  if(!netVerified() || !netApMode())return 41;
  hostMillis+=12001;netTick();
  if(!netApMode())return 45; // 3.0u waits for 15 seconds of stable association.
  hostMillis+=3000;netTick();
  if(netApMode() || WiFi.currentMode!=WIFI_STA)return 42;
  WiFi.connectionStatus=0;netTick();
  hostMillis+=59000;netTick();
  if(netApMode())return 43;
  hostMillis+=2000;netTick();
  if(!netApMode() || !netApSecured() || strlen(netRecoveryKey())!=8)return 44;
  return 0;
}
