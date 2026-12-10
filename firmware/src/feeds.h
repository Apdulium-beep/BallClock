#pragma once
#include <Arduino.h>
void feedsTick(bool displayAllowed,bool fetchAllowed);
String feedsJson();
bool feedsSearch(const String &query);
bool feedsPreview(int screen);
void feedsRefresh();
bool feedsBusy();
void feedsYieldForControl();
