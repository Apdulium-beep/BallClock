#pragma once
#include <Arduino.h>
#include "gradient.h"
#include "feedcodec.h"

enum FontStyle : uint8_t { FS_NONE = 0, FS_DIAG = 1, FS_4X5 = 2, FS_CUSTOM = 3 };   // шрифт часов
enum BgMode    : uint8_t { BG_NONE = 0, BG_GRADIENT = 1, BG_NOISE = 2, BG_SOLID = 3, BG_DRAW = 4 };

#include "digitfont.h"
struct Settings {
  char digitFont[51] = "350ac224483462c3468c156883168c316ac34444356ac3568c";
  // Часы
  uint8_t  font   = FS_DIAG;    // FontStyle
  uint32_t color  = 0xFFFFFF;
  bool     lead   = false;      // ведущий ноль (07:30)
  bool     blink  = true;       // мигание двоеточия
  // Фон
  uint8_t  bmode   = BG_GRADIENT; // BgMode
  uint8_t  pal     = 0;
  uint8_t  bbright = 200;
  uint32_t bcolor  = 0x063C6D;  // отдельный цвет однотонного фона
  char gradients[GRADIENT_SLOTS][GRADIENT_BYTES] = {};
  uint8_t drawSlot=0;
  bool drawDigits=false;
  uint8_t  speed   = 50;
  uint8_t  scale   = 50;
  int16_t  angle   = 0;         // -180..180
  // Яркость
  bool     autoB  = false;
  uint8_t  bright = 100;
  uint8_t  bmin   = 10, bmax = 255;
  uint16_t adcMin = 0, adcMax = 1023;
  // Ночной режим
  bool     night  = false;
  uint32_t ncolor = 0xFF0000;
  uint16_t nthr   = 50;
  // Время
  int16_t  gmt    = 60;         // смещение от UTC в минутах
  char     ntp[40] = "pool.ntp.org";
  // WiFi
  bool     apOnly = true;       // прямое управление через точку BallClock
  bool     showIp = true;
  char     ssid[33] = "";
  char     pass[65] = "";
  char     ssid2[33] = "";
  char     pass2[65] = "";
  char     apPass[64] = ""; // independent WPA2 password for BallClock; empty preserves legacy open AP
  // External requests stay off until the user configures home Wi-Fi and opts in.
  bool netData=false,netAutoTZ=false,feedNight=false,feedStale=false,coinRub=false;
  char location[32]="",place[65]="";
  char fiat0[4]="USD",fiat1[4]="EUR",fiat2[4]="CNY";
  char coin0[6]="BTC",coin1[6]="ETH",coin2[6]="SOL";
  uint16_t weatherMin=15,fxMin=240,cryptoMin=10;
  char feedRules[FEED_RULE_BYTES+1]=FEED_DEFAULT_RULES_TEXT;
};
extern Settings S;

void   settingsBegin();                                  // LittleFS + загрузка
void   settingsTick();                                   // отложенное сохранение (через 2 с после изменения)
bool   settingsSaveNow();
bool   settingsAreSaved();
bool   settingsSet(const String& key, const String& value);  // false, если ключ неизвестен
bool   settingsValidate(const String& key, const String& value); // strict validation for API v1
String settingsToJson();                                 // пароль не отдаётся
