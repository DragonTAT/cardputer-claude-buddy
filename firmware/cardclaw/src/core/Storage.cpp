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

uint32_t Storage::getApprCount() {
    return prefs.getUInt("appr", 0);
}

uint32_t Storage::getDenyCount() {
    return prefs.getUInt("deny", 0);
}

void Storage::incApprCount() {
    prefs.putUInt("appr", getApprCount() + 1);
}

void Storage::incDenyCount() {
    prefs.putUInt("deny", getDenyCount() + 1);
}

uint32_t Storage::getBest2048() {
    return prefs.getUInt("best2048", 0);
}

void Storage::setBest2048(uint32_t score) {
    prefs.putUInt("best2048", score);
}
