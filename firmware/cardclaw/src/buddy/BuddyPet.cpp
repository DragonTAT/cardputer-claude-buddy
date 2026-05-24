// BuddyPet.cpp — 移植自 anthropics/claude-desktop-buddy src/buddy.cpp。
// 删除:_scale/peek (只用 1×)、buddyRenderTo (无 landscape clock)。
// 替换:Preferences 读写物种 idx → cardclaw Storage。

#include "BuddyPet.h"
#include "BuddyPetCommon.h"
#include "../core/Storage.h"
#include <M5GFX.h>
#include <Arduino.h>
#include <string.h>

extern const Species AXOLOTL_SPECIES;
extern const Species BLOB_SPECIES;
extern const Species CACTUS_SPECIES;
extern const Species CAPYBARA_SPECIES;
extern const Species CAT_SPECIES;
extern const Species CHONK_SPECIES;
extern const Species DRAGON_SPECIES;
extern const Species DUCK_SPECIES;
extern const Species GHOST_SPECIES;
extern const Species GOOSE_SPECIES;
extern const Species MUSHROOM_SPECIES;
extern const Species OCTOPUS_SPECIES;
extern const Species OWL_SPECIES;
extern const Species PENGUIN_SPECIES;
extern const Species RABBIT_SPECIES;
extern const Species ROBOT_SPECIES;
extern const Species SNAIL_SPECIES;
extern const Species TURTLE_SPECIES;

// 物种顺序跟官方 buddy.cpp 一致 —— 切换键 'p' 按此循环
static const Species* SPECIES_TABLE[] = {
    &CAPYBARA_SPECIES, &DUCK_SPECIES, &GOOSE_SPECIES, &BLOB_SPECIES,
    &CAT_SPECIES, &DRAGON_SPECIES, &OCTOPUS_SPECIES, &OWL_SPECIES,
    &PENGUIN_SPECIES, &TURTLE_SPECIES, &SNAIL_SPECIES, &GHOST_SPECIES,
    &AXOLOTL_SPECIES, &CACTUS_SPECIES, &ROBOT_SPECIES, &RABBIT_SPECIES,
    &MUSHROOM_SPECIES, &CHONK_SPECIES,
};
static const uint8_t N_SPECIES = sizeof(SPECIES_TABLE) / sizeof(SPECIES_TABLE[0]);

static Storage* _storage     = nullptr;
static uint8_t  _currentIdx  = 0;
static uint32_t _tickCount   = 0;
static uint32_t _nextTickAt  = 0;
static const uint32_t TICK_MS = 200;

static uint8_t _lastDrawnState   = 0xFF;
static uint8_t _lastDrawnSpecies = 0xFF;

void buddyPetBegin(Storage* storage) {
    _storage = storage;
    _tickCount = 0;
    _nextTickAt = 0;
    _lastDrawnState = 0xFF;
    _lastDrawnSpecies = 0xFF;
    if (_storage) {
        uint8_t saved = _storage->getBuddySpecies();
        if (saved < N_SPECIES) _currentIdx = saved;
    }
}

void buddyInvalidate() {
    _lastDrawnState = 0xFF;
    _lastDrawnSpecies = 0xFF;
}

bool buddyShouldRedraw(uint8_t personaState) {
    if (personaState >= 7) personaState = 1;  // IDLE
    uint32_t now = millis();
    bool tickDue = (int32_t)(now - _nextTickAt) >= 0;
    bool stateChanged = personaState != _lastDrawnState || _currentIdx != _lastDrawnSpecies;
    return tickDue || stateChanged;
}

void buddyRender(M5Canvas* canvas, uint8_t personaState) {
    if (!canvas) return;
    if (personaState >= 7) personaState = 1;

    uint32_t now = millis();
    if ((int32_t)(now - _nextTickAt) >= 0) {
        _nextTickAt = now + TICK_MS;
        _tickCount++;
    }
    _lastDrawnState   = personaState;
    _lastDrawnSpecies = _currentIdx;

    buddyBindCanvas(canvas);
    buddyClearArea();

    const Species* sp = SPECIES_TABLE[_currentIdx];
    if (sp && sp->states[personaState]) {
        sp->states[personaState](_tickCount);
    }
}

void buddyNextSpecies() {
    _currentIdx = (_currentIdx + 1) % N_SPECIES;
    if (_storage) _storage->setBuddySpecies(_currentIdx);
    buddyInvalidate();
}

uint8_t buddySpeciesIdx()    { return _currentIdx; }
uint8_t buddySpeciesCount()  { return N_SPECIES; }
const char* buddySpeciesName() {
    if (_currentIdx >= N_SPECIES) return "?";
    return SPECIES_TABLE[_currentIdx]->name;
}
