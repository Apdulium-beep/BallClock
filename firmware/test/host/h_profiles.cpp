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
  tick(9000,true); tick(12000,false); tick(24000,true); tick(29000,false);
  assert(!netOnBackup()); tick(30000,false);
  assert(netOnBackup() && WiFi.joined=="second" && WiFi.credential=="second-secret");
  tick(60000,false); assert(!netOnBackup() && netApMode());
  tick(90000,false); WiFi.internet=true;
  tick(91000,true); tick(104000,true); assert(netApMode());
  tick(106000,true); assert(!netApMode() && netOnBackup());
  tick(200000,true); assert(netOnBackup());
  tick(201000,false); tick(231000,false); assert(WiFi.joined=="first");
  settingsSet("ssid2",""); tick(261000,false); assert(WiFi.joined=="first");
  settingsSet("apOnly","1"); netConnect(S.ssid,S.pass);
  int attempts=WiFi.beginCalls; tick(340000,false);
  assert(netApMode() && attempts==WiFi.beginCalls);
  puts("network profiles OK");
}
