#pragma once
#include <LittleFS.h>
#include "infotext.h"

inline void infoFontLoad() {
    File file = LittleFS.open("/infofont", "r");
    if (!file || file.size() != INFO_CUSTOM_SIZE) return;
    char data[INFO_CUSTOM_SIZE];
    const size_t count = file.readBytes(data, sizeof(data));
    if (infoCustomValid(data, count)) memcpy(infoCustomFont, data, count);
}

inline bool infoFontSave(const char *data) {
    File file = LittleFS.open("/infofont.tmp", "w");
    if (!file) return false;
    const bool written = file.write(reinterpret_cast<const uint8_t *>(data), INFO_CUSTOM_SIZE) == INFO_CUSTOM_SIZE;
    file.close();
    if (!written || !LittleFS.rename("/infofont.tmp", "/infofont")) {
        LittleFS.remove("/infofont.tmp");
        return false;
    }
    memcpy(infoCustomFont, data, INFO_CUSTOM_SIZE);
    return true;
}
