#include "LittleFS.h"
#include "ESP8266WiFi.h"
#include "settings.h"
#include "net.h"
#include <cassert>
std::map<std::string,std::string> FS_; LittleFSClass LittleFS;
static void tick(uint32_t t, bool up) {
  hostMillis=t; WiFi.connectionStatus=up?WL_CONNECTED:0; netTick();
}
int main(){
  settingsSet("ssid","first"); settingsSet("pass","first-secret");
  settingsSet("ssid2","second"); settingsSet("pass2","second-secret");
  settingsSet("apOnly","0");
  assert(settingsSaveNow()); S=Settings(); settingsBegin();
  assert(!strstr(settingsToJson().c_str(),"secret"));
  netBegin();
  assert(WiFi.joined=="first" && WiFi.credential=="first-secret");
  assert(WiFi.phy==WIFI_PHY_MODE_11N);
  tick(9000,true); tick(12000,false); tick(24000,true); tick(29000,false);
  assert(WiFi.phy==WIFI_PHY_MODE_11B);
  assert(!netOnBackup()); tick(30000,false);
  assert(netOnBackup() && WiFi.joined=="second" && WiFi.credential=="second-secret");
  assert(WiFi.phy==WIFI_PHY_MODE_11N);
  tick(40000,false); assert(WiFi.phy==WIFI_PHY_MODE_11G);
  (*WiFi.disconnectHandler)({204});
  tick(50000,false); assert(WiFi.phy==WIFI_PHY_MODE_11B);
  assert(netDisconnectReason()==204);
  assert(strstr(netDiagnostics().c_str(),"\"reasonProfile\":2,\"reasonPhy\":2,\"reasonAge\":10"));
  tick(60000,false); assert(!netOnBackup() && netApMode());
  tick(80000,false); assert(WiFi.phy==WIFI_PHY_MODE_11N);
  tick(90000,false); WiFi.internet=true;
  tick(91000,true); tick(104000,true); assert(netApMode());
  tick(106000,true); assert(!netApMode() && netOnBackup());
  tick(200000,true); assert(netOnBackup());
  tick(201000,false); tick(231000,false); assert(WiFi.joined=="first");
  settingsSet("ssid2",""); tick(261000,false); assert(WiFi.joined=="first");
  settingsSet("apOnly","1"); netConnect(S.ssid,S.pass);
  int attempts=WiFi.beginCalls; tick(340000,false);
  assert(netApMode() && attempts==WiFi.beginCalls);
  S.apOnly=false; S.wifiCompat=false; netConnect(S.ssid,S.pass);
  tick(360000,false); assert(WiFi.phy==WIFI_PHY_MODE_11N);
  S.wifiCompat=true; WiFi.allowPhy=false; netConnect(S.ssid,S.pass);
  tick(370000,false); assert(strstr(netDiagnostics().c_str(),"\"wifiPhyFailed\":1"));
  WiFi.allowPhy=true; tick(380000,false); assert(WiFi.phy==WIFI_PHY_MODE_11B);
  tick(381000,true); tick(420000,true); assert(WiFi.phy==WIFI_PHY_MODE_11B);
  puts("network profiles OK");
}
