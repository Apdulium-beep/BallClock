#pragma once
#include <Arduino.h>
void netBegin();
void netTick();
void netConnect(const char* ssid, const char* pass);   // применить режим, не выключая точку BallClock
bool netConnected();
bool netOnBackup();
String netDiagnostics();
bool netApMode();
bool netTakeConnectEvent();                            // true один раз после каждого успешного подключения
uint32_t netApStartCount();
int netDisconnectReason();
bool netSetApPassword(const String &password); // atomic flash-save, then delayed AP-only reconfigure
bool netApSecured();
bool netScanStart();
bool netScanBusy();
String netScanJson(bool startIfUnused=false);

bool netVerified();
const char *netRecoveryKey();
