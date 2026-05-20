#include "Storage.h"
#include <Arduino.h>

void Storage::begin() {
    if (!prefs.begin(NS, false)) {
        Serial.println("[storage] NVS begin failed, defaults will be used");
    }
}

int Storage::getLastPage() {
    int v = prefs.getInt("last_page", 0);
    if (v != 0 && v != 1) {
        Serial.printf("[storage] last_page=%d out of range, clamping to 0\n", v);
        v = 0;
    }
    return v;
}

void Storage::setLastPage(int page) {
    if (page != 0 && page != 1) {
        Serial.printf("[storage] setLastPage rejected: %d\n", page);
        return;
    }
    prefs.putInt("last_page", page);
}
