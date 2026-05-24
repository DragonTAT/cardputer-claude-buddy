#include "Storage.h"
#include <Arduino.h>
#include <string.h>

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

// ---- Buddy V2 ----

uint32_t Storage::getBuddyNap()              { return prefs.getUInt("b_nap", 0); }
void     Storage::setBuddyNap(uint32_t s)    { prefs.putUInt("b_nap", s); }

void Storage::getBuddyVel(uint16_t out[8]) {
    size_t got = prefs.getBytes("b_vel", out, sizeof(uint16_t) * 8);
    if (got != sizeof(uint16_t) * 8) {
        for (int i = 0; i < 8; i++) out[i] = 0;
    }
}
void Storage::setBuddyVel(const uint16_t v[8]) {
    prefs.putBytes("b_vel", v, sizeof(uint16_t) * 8);
}

uint8_t  Storage::getBuddyVelIdx()           { return prefs.getUChar("b_vidx", 0); }
void     Storage::setBuddyVelIdx(uint8_t v)  { prefs.putUChar("b_vidx", v); }
uint8_t  Storage::getBuddyVelCnt()           { return prefs.getUChar("b_vcnt", 0); }
void     Storage::setBuddyVelCnt(uint8_t v)  { prefs.putUChar("b_vcnt", v); }
uint8_t  Storage::getBuddyLvl()              { return prefs.getUChar("b_lvl", 0); }
void     Storage::setBuddyLvl(uint8_t v)     { prefs.putUChar("b_lvl", v); }
uint32_t Storage::getBuddyTok()              { return prefs.getUInt("b_tok", 0); }
void     Storage::setBuddyTok(uint32_t v)    { prefs.putUInt("b_tok", v); }
uint8_t  Storage::getBuddySpecies()          { return prefs.getUChar("b_sp", 0); }
void     Storage::setBuddySpecies(uint8_t i) { prefs.putUChar("b_sp", i); }
bool     Storage::getBuddySound()            { return prefs.getBool("b_snd", false); }
void     Storage::setBuddySound(bool v)      { prefs.putBool("b_snd", v); }
uint8_t  Storage::getBuddyBri()              { return prefs.getUChar("b_bri", 2); }
void     Storage::setBuddyBri(uint8_t v)     { prefs.putUChar("b_bri", v > 4 ? 4 : v); }

void Storage::getBuddyPetName(char* out, size_t cap) {
    if (cap == 0) return;
    size_t n = prefs.getString("b_pname", out, cap);
    if (n == 0) { strncpy(out, "Buddy", cap - 1); out[cap - 1] = 0; }
}
void Storage::setBuddyPetName(const char* s) {
    prefs.putString("b_pname", s ? s : "");
}
void Storage::getBuddyOwner(char* out, size_t cap) {
    if (cap == 0) return;
    size_t n = prefs.getString("b_own", out, cap);
    if (n == 0) out[0] = 0;
}
void Storage::setBuddyOwner(const char* s) {
    prefs.putString("b_own", s ? s : "");
}
