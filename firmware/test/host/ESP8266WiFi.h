#pragma once
#include "Arduino.h"
#include <functional>
#include <memory>
struct WiFiEventStationModeDisconnected { int reason=0; };
using WiFiEventHandler=std::shared_ptr<std::function<void(const WiFiEventStationModeDisconnected&)>>;
enum { WIFI_OFF=0, WIFI_AP=1, WIFI_STA=2, WIFI_AP_STA=3, WIFI_NONE_SLEEP=0, WL_CONNECTED=3 };
enum { WIFI_SCAN_RUNNING=-1,WIFI_SCAN_FAILED=-2 };
struct IPAddress {
  uint8_t bytes[4];
  IPAddress(uint8_t a,uint8_t b,uint8_t c,uint8_t d):bytes{a,b,c,d} {}
  bool operator==(const IPAddress& other) const { return memcmp(bytes,other.bytes,4)==0; }
};
enum WiFiPhyMode_t { WIFI_PHY_MODE_11B=1, WIFI_PHY_MODE_11G, WIFI_PHY_MODE_11N };
struct HostWifi {
  WiFiPhyMode_t phy=WIFI_PHY_MODE_11N;
  bool allowPhy=true;
  WiFiPhyMode_t getPhyMode(){return phy;}
  bool setPhyMode(WiFiPhyMode_t value){if(allowPhy)phy=value;return allowPhy;}
  WiFiEventHandler disconnectHandler;
  template<class F> WiFiEventHandler onStationModeDisconnected(F callback){disconnectHandler=std::make_shared<std::function<void(const WiFiEventStationModeDisconnected&)>>(callback);return disconnectHandler;}
  int currentMode=0,connectionStatus=0,beginCalls=0,apCalls=0,currentChannel=0,radioOffCalls=0,apDisableCalls=0;
  bool internet=false;
  bool configOk=true,apOk=true,hidden=true;
  int scanStatus=WIFI_SCAN_FAILED,scanReturn=WIFI_SCAN_RUNNING,scanCalls=0;
  std::vector<std::pair<std::string,int>> networks;
  int scanNetworks(bool,bool){++scanCalls;scanStatus=scanReturn;return scanReturn;}
  int scanComplete(){return scanStatus;}
  void scanDelete(){scanStatus=WIFI_SCAN_FAILED;}
  String SSID(int i){return networks.at(i).first;}
  int RSSI(int i){return networks.at(i).second;}
  std::string apName,apPassword;
  int channel() const{return currentChannel;}
  void persistent(bool) {}
  void setSleepMode(int) {}
  void hostname(const char*) {}
  bool mode(int value) { if(value==WIFI_OFF)++radioOffCalls;if((currentMode&WIFI_AP)&&!(value&WIFI_AP))++apDisableCalls;currentMode=value; if(value==WIFI_AP || value==WIFI_OFF) connectionStatus=0; return true; }
  int getMode() const { return currentMode; }
  String softAPSSID() const { return apName; }
  IPAddress softAPIP() const { return IPAddress(192,168,4,1); }
  bool softAPConfig(const IPAddress& ip,const IPAddress&,const IPAddress&) {
    return !apName.empty() && configOk && ip.bytes[0]==192 && ip.bytes[1]==168 && ip.bytes[2]==4 && ip.bytes[3]==1;
  }
  bool softAP(const char* name,const char* password,int ch,bool hide,int) {
    ++apCalls;if(!apOk)return false;apName=name;apPassword=password;currentChannel=ch;hidden=hide;return true;
  }
  std::string joined, credential;
  void begin(const char* name,const char* key) { ++beginCalls;joined=name;credential=key; }
  void disconnect() { connectionStatus=0; }
  void softAPdisconnect(bool) { ++apDisableCalls;apName.clear(); }
  int status() const { return connectionStatus; }
};
inline HostWifi WiFi;
