#include "net.h"
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#ifdef ARDUINO
#include <WiFiUdp.h>
static WiFiUDP discovery;
static void discoverTick() {
  const int count = discovery.parsePacket();
  if (!count) return;
  char request[16] = {};
  const int bytes = discovery.read(request, sizeof(request));
  if (count != 11 || bytes != 11 || memcmp(request, "BALLCLOCK/3", 11)) return;
  if (discovery.beginPacket(discovery.remoteIP(), discovery.remotePort())) {
    discovery.print("BALLCLOCK/3");
    discovery.endPacket();
  }
}
#endif
#include "config.h"
#include "settings.h"

static uint32_t lostAt, lastProbe, verifiedAt, lastRetry;
static bool verified, recovered, initialJoin;
static bool backup;
static uint32_t connectedAt;
static constexpr uint32_t STABLE_MS = 15000u;
bool netOnBackup() { return backup && !S.apOnly; }

static uint8_t step, triedProfiles, reasonProfile, reasonPhy;
static uint32_t attempts, reasonAt;
static bool phyFailed;
static const WiFiPhyMode_t modes[] = {WIFI_PHY_MODE_11N, WIFI_PHY_MODE_11G, WIFI_PHY_MODE_11B};

static void tryRadio(uint8_t index) {
  step = index;
  ++attempts;
  const auto wanted = modes[index];
  phyFailed = WiFi.getPhyMode()!=wanted && !WiFi.setPhyMode(wanted);
  WiFi.begin(backup ? S.ssid2 : S.ssid, backup ? S.pass2 : S.pass);
}

static void joinProfile(bool second) {
  backup = second && S.ssid2[0] && strcmp(S.ssid, S.ssid2);
  lastRetry = millis();
  // Direct association also works when the SSID is absent from the UI scan.
  tryRadio(0);
}
static char recoveryKey[9] = {};

static bool internetReachable() {
#ifdef ARDUINO
  WiFiClient probe;
  probe.setTimeout(1200);
  bool ok = probe.connect(IPAddress(1,1,1,1), 443) ||
            probe.connect(IPAddress(8,8,8,8), 443);
  probe.stop();
  return ok;
#else
  return WiFi.internet;
#endif
}

static bool ap = false, wasConn = false, evt = false;
static uint32_t apCheckAt = 0;
static uint32_t apStarts = 0;
static WiFiEventHandler disconnectHandler;
static int disconnectReason=0;
String netDiagnostics() {
  return String(",\"wifiPhy\":") + String(int(WiFi.getPhyMode()))
    + ",\"wifiPhyFailed\":" + String(phyFailed?1:0)
    + ",\"wifiAttempts\":" + String(attempts)
    + ",\"reasonProfile\":" + String(int(reasonProfile))
    + ",\"reasonPhy\":" + String(int(reasonPhy))
    + ",\"reasonAge\":" + String((millis()-reasonAt)/1000u);
}
static char appliedApPassword[64]={};
static bool apPasswordPending=false;
static uint32_t apPasswordAt=0;
static bool scanning=false,scanRestoreAp=false,scanAttempted=false;
static uint32_t scanAt=0;
static const char *scanError="";
static String scanNames[20];
static int scanSignals[20],scanCount=0;

static bool scanNameSafe(const String &name){
  if(!name.length()||name.length()>32||name.length()!=strlen(name.c_str()))return false;
  const unsigned char *p=(const unsigned char*)name.c_str(),*end=p+name.length();
  while(p<end){uint32_t cp=*p++,minimum=0;int extra=0;
    if(cp>=0xc2&&cp<=0xdf){cp&=31;extra=1;minimum=0x80;}
    else if(cp>=0xe0&&cp<=0xef){cp&=15;extra=2;minimum=0x800;}
    else if(cp>=0xf0&&cp<=0xf4){cp&=7;extra=3;minimum=0x10000;}
    else if(cp>=0x80)return false;
    while(extra--){if(p>=end||(*p&0xc0)!=0x80)return false;cp=(cp<<6)|(*p++&63);}
    if(cp<minimum||cp<32||(cp>=127&&cp<=159)||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff)||(cp>=0x2028&&cp<=0x202e)||(cp>=0x2066&&cp<=0x2069))return false;
  }return true;
}

static void finishScan(int count){
  scanCount=0;
  if(count<0)scanError="scan_failed";
  else {
    scanError="";
    for(int i=0;i<count;++i){
      const String name=WiFi.SSID(i);if(!scanNameSafe(name)||name==AP_NAME)continue;
      const int signal=WiFi.RSSI(i);int slot=-1;
      for(int j=0;j<scanCount;++j)if(scanNames[j]==name){slot=j;break;}
      if(slot>=0){if(signal>scanSignals[slot])scanSignals[slot]=signal;continue;}
      if(scanCount<20)slot=scanCount++;
      else {slot=0;for(int j=1;j<20;++j)if(scanSignals[j]<scanSignals[slot])slot=j;if(signal<=scanSignals[slot])continue;}
      scanNames[slot]=name;scanSignals[slot]=signal;
    }
    for(int i=0;i<scanCount;++i)for(int j=i+1;j<scanCount;++j)if(scanSignals[j]>scanSignals[i]){String name=scanNames[i];scanNames[i]=scanNames[j];scanNames[j]=name;int signal=scanSignals[i];scanSignals[i]=scanSignals[j];scanSignals[j]=signal;}
  }
  for(int i=scanCount;i<20;++i)scanNames[i]="";
  WiFi.scanDelete();scanning=false;
  // Scanning temporarily needs STA, but NEVER disables/recreates BallClock AP.
  if(scanRestoreAp&&S.apOnly&&WiFi.getMode()!=WIFI_AP)WiFi.mode(WIFI_AP);
  scanRestoreAp=false;
}

bool netScanStart(){
  if(scanning)return true;
  if(scanAttempted&&millis()-scanAt<10000u)return false;
  scanAttempted=true;scanAt=millis();scanError="";
  scanRestoreAp=!(WiFi.getMode()&WIFI_STA);
  if(scanRestoreAp&&!WiFi.mode(WIFI_AP_STA)){scanRestoreAp=false;scanError="scan_failed";return false;}
  WiFi.scanDelete();scanning=true;
  const int result=WiFi.scanNetworks(true,false);
  if(result!=WIFI_SCAN_RUNNING)finishScan(result);
  return !scanError[0];
}
bool netScanBusy(){return scanning;}
String netScanJson(bool startIfUnused){
  if(startIfUnused&&!scanAttempted)netScanStart(); // legacy /api/scan starts its first explicit lookup
  String result=String("{\"supported\":1,\"scanning\":")+(scanning?"1":"0")+",\"error\":\""+scanError+"\",\"nets\":[";
  for(int i=0;i<scanCount;++i){if(i)result+=',';result+='"';for(size_t j=0;j<scanNames[i].length();++j){char c=scanNames[i][j];if(c=='"'||c=='\\')result+='\\';result+=c;}result+='"';}
  return result+"]}";
}

static bool apConfigured() {
  return (WiFi.getMode() & WIFI_AP) && WiFi.softAPSSID()==AP_NAME &&
    WiFi.softAPIP()==IPAddress(192,168,4,1);
}

static void startAP(bool force=false) {
  if(!force&&apConfigured()){ap=true;return;}
  const auto wanted=!S.apOnly && S.ssid[0] ? WIFI_AP_STA : WIFI_AP;
  const bool modeOk=WiFi.getMode()==wanted || WiFi.mode(wanted);
  const IPAddress address(192,168,4,1),mask(255,255,255,0);
  // Configure SSID/beacons BEFORE IP/DHCP. After stopping the AP its old
  // configuration may be empty; an early IP failure must not skip softAP().
  if (recovered && !S.apPass[0] && !recoveryKey[0]) {
#ifdef ARDUINO
    snprintf(recoveryKey, sizeof(recoveryKey), "%04u%04u",
             unsigned(1000u + os_random() % 9000u), unsigned(1000u + os_random() % 9000u));
#else
    strcpy(recoveryKey, "12345678");
#endif
  }
  const char *password = recovered && !S.apPass[0] ? recoveryKey : S.apPass;
  ++apStarts;
  ap = modeOk && WiFi.softAP(AP_NAME,password,WiFi.channel()?WiFi.channel():6,false,4) &&
    (WiFi.softAPIP()==address || WiFi.softAPConfig(address,address,mask)) && apConfigured();
  if(ap)strlcpy(appliedApPassword,password,sizeof(appliedApPassword));
}

void netBegin() {
  disconnectHandler=WiFi.onStationModeDisconnected([](const WiFiEventStationModeDisconnected &event){
    disconnectReason=event.reason;
    reasonProfile=backup?2:1;
    reasonPhy=WiFi.getPhyMode();
    reasonAt=millis();
  });
  triedProfiles=attempts=0;
  WiFi.persistent(false);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);        // без энергосбережения: стабильнее отдаёт страницы
  WiFi.hostname(HOSTNAME);
  lostAt = lastRetry = millis();
  wasConn = verified = recovered = initialJoin = false;
  if (!S.apOnly && S.ssid[0]) {
    WiFi.mode(WIFI_STA);
    ap = false;
    joinProfile(false);
  } else startAP(true);
#ifdef ARDUINO
  discovery.begin(4210);
#endif
}

void netConnect(const char* ssid, const char* pass) {
  initialJoin = !S.apOnly && ssid[0];
  verified = false;
  lostAt = lastRetry = millis();
  lastProbe = millis() - 15000u;
  if (!initialJoin) recovered = false;
  scanRestoreAp=false; // An explicit mode apply takes priority over scan cleanup.
  MDNS.end();
  const auto wanted=!S.apOnly && ssid[0] ? WIFI_AP_STA : WIFI_AP;
  // Never disable the AP/radio for an explicit network apply. A healthy AP
  // also keeps its DHCP server and associated clients untouched.
  if(WiFi.getMode()!=wanted)WiFi.mode(wanted);
  ap=apConfigured(); if(!ap)startAP();
  wasConn=false;
  backup=false;
  triedProfiles=attempts=0;
  if(initialJoin) joinProfile(false);
  else if(WiFi.getPhyMode()!=WIFI_PHY_MODE_11N) WiFi.setPhyMode(WIFI_PHY_MODE_11N);
}

void netTick() {
#ifdef ARDUINO
  discoverTick();
#endif
  if(apPasswordPending&&!scanning&&int32_t(millis()-apPasswordAt)>=0){
    startAP(true);apPasswordPending=!ap;
    if(apPasswordPending)apPasswordAt=millis()+1000;
  }
  if(scanning){const int result=WiFi.scanComplete();if(result!=WIFI_SCAN_RUNNING)finishScan(result);else if(millis()-scanAt>15000u)finishScan(WIFI_SCAN_FAILED);}
  const uint32_t now = millis();
  const bool router = !S.apOnly && S.ssid[0];
  const bool c = router && WiFi.status() == WL_CONNECTED;
  if (c && !wasConn) connectedAt = now;
  if (!c && wasConn) {
    // A brief DHCP lease must not keep restarting the failover timer.
    if (now - connectedAt >= STABLE_MS) {
      lostAt = lastRetry = now;
      triedProfiles=0;
    }
    verified = false;
    MDNS.end();
  }
  if (router && !c && !scanning) {
    const uint32_t elapsed=now-lastRetry;
    const uint8_t profileBit=backup?2:1;
    if (elapsed>=30000u) {
      triedProfiles |= profileBit;
      joinProfile(!backup);
    } else if (S.wifiCompat && !(triedProfiles & profileBit)) {
      // Bound radio changes to one sweep per profile during an outage.
      // The setup AP shares the radio. Keep it stable during recovery.
      const uint8_t next=elapsed/10000u;
      if (next>step) tryRadio(next);
    }
  }
  if (router && !c && !initialJoin && now - lostAt >= 60000u) recovered = true;
  if (c && !verified && !scanning && (!wasConn || now - lastProbe >= 15000u)) {
    lastProbe = now;
    verified = internetReachable();
    if (verified) verifiedAt = millis();
  }
  if (c && verified && millis() - verifiedAt >= 12000u && now - connectedAt >= STABLE_MS && !scanning) {
    if (!(WiFi.getMode() & WIFI_AP) || WiFi.mode(WIFI_STA)) {
      ap = recovered = initialJoin = false;
      recoveryKey[0] = 0;
    }
  }
  if ((!router || recovered || initialJoin) && millis()-apCheckAt>=1000) {
    apCheckAt=millis();
    if(!apConfigured()) { ap=false; startAP(); }
  }
  if (c && !wasConn) {
    evt = true;
    MDNS.end(); MDNS.begin(HOSTNAME);
  }
  wasConn = c;
  if (c) MDNS.update();
}

bool netConnected() { return !S.apOnly && WiFi.status() == WL_CONNECTED; }
bool netApMode()    { return ap && apConfigured(); }
bool netTakeConnectEvent() { bool e = evt; evt = false; return e; }
uint32_t netApStartCount() { return apStarts; }
int netDisconnectReason() { return disconnectReason; }
bool netApSecured(){return appliedApPassword[0]!=0;}
bool netSetApPassword(const String &password){
  if(!settingsValidate("apPass",password))return false;
  char old[sizeof(S.apPass)];strlcpy(old,S.apPass,sizeof(old));
  settingsSet("apPass",password);
  if(!settingsSaveNow()){settingsSet("apPass",String(old));return false;}
  apPasswordPending=apConfigured() && strcmp(appliedApPassword,S.apPass);
  if(apPasswordPending){
    // Let the HTTP/UART acknowledgement leave BEFORE credentials change.
    apPasswordPending=true;apPasswordAt=millis()+750;
  }
  return true;
}

bool netVerified() { return verified && netConnected(); }
const char *netRecoveryKey() {
  return recovered && netApMode() && !S.apPass[0] ? recoveryKey : "";
}
