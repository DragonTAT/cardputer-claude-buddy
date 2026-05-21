// BleBridge.cpp — 移植自 anthropics/claude-desktop-buddy src/ble_bridge.cpp
#include "BleBridge.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLESecurity.h>
#include <BLE2902.h>
#include <Arduino.h>
#if defined(CONFIG_BLUEDROID_ENABLED)
#include <esp_gap_ble_api.h>
#endif
#if defined(CONFIG_NIMBLE_ENABLED)
#include <host/ble_store.h>
#endif

#define NUS_SERVICE_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_RX_UUID      "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_TX_UUID      "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

static const size_t RX_CAP = 2048;
static uint8_t  rxBuf[RX_CAP];
static volatile size_t rxHead = 0;
static volatile size_t rxTail = 0;

static BLEServer*         server = nullptr;
static BLECharacteristic* txChar = nullptr;
static BLECharacteristic* rxChar = nullptr;
static volatile bool      initialized = false;
static volatile bool      connected = false;
static volatile bool      secure = false;
static volatile uint32_t  passkey = 0;
static volatile uint16_t  mtu = 23;

static void rxPush(const uint8_t* p, size_t n) {
    for (size_t i = 0; i < n; i++) {
        size_t next = (rxHead + 1) % RX_CAP;
        if (next == rxTail) return;       // full — drop
        rxBuf[rxHead] = p[i];
        rxHead = next;
    }
}

class RxCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* c) override {
        size_t len = c->getLength();
        uint8_t* data = c->getData();
        if (len > 0 && data) rxPush(data, len);
    }
};

class ServerCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer* s) override {
        (void)s;
        connected = true;
        Serial.println("[ble] connected");
    }

    void onDisconnect(BLEServer* s) override {
        (void)s;
        connected = false;
        secure = false;
        passkey = 0;
        mtu = 23;
        Serial.println("[ble] disconnected");
        BLEDevice::startAdvertising();
    }

#if defined(CONFIG_BLUEDROID_ENABLED)
    void onMtuChanged(BLEServer*, esp_ble_gatts_cb_param_t* param) override {
        mtu = param->mtu.mtu;
        Serial.printf("[ble] mtu=%u\n", mtu);
    }
#endif

#if defined(CONFIG_NIMBLE_ENABLED)
    void onMtuChanged(BLEServer*, ble_gap_conn_desc*, uint16_t newMtu) override {
        mtu = newMtu;
        Serial.printf("[ble] mtu=%u\n", mtu);
    }
#endif
};

class SecCallbacks : public BLESecurityCallbacks {
    uint32_t onPassKeyRequest() override { return 0; }
    bool onConfirmPIN(uint32_t) override { return false; }
    bool onSecurityRequest() override { return true; }
    bool onAuthorizationRequest(uint16_t, uint16_t, bool) override { return true; }

    void onPassKeyNotify(uint32_t pk) override {
        passkey = pk;
        Serial.printf("[ble] passkey %06lu\n", (unsigned long)pk);
    }

#if defined(CONFIG_BLUEDROID_ENABLED)
    void onAuthenticationComplete(esp_ble_auth_cmpl_t cmpl) override {
        passkey = 0;
        secure = cmpl.success;
        Serial.printf("[ble] auth %s\n", cmpl.success ? "ok" : "FAIL");
        if (!cmpl.success && server) server->disconnect(server->getConnId());
    }
#endif

#if defined(CONFIG_NIMBLE_ENABLED)
    void onAuthenticationComplete(ble_gap_conn_desc* desc) override {
        passkey = 0;
        secure = desc && desc->sec_state.encrypted;
        Serial.printf("[ble] auth %s\n", secure ? "ok" : "FAIL");
        if (!secure && server) server->disconnect(server->getConnId());
    }
#endif
};

void bleInit(const char* deviceName) {
    if (initialized) return;
    initialized = true;

    BLEDevice::init(deviceName);
    BLEDevice::setMTU(517);

    BLEDevice::setSecurityCallbacks(new SecCallbacks());

    server = BLEDevice::createServer();
    server->setCallbacks(new ServerCallbacks());

    BLEService* svc = server->createService(NUS_SERVICE_UUID);

    txChar = svc->createCharacteristic(
        NUS_TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
    txChar->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED);
    BLE2902* cccd = new BLE2902();
    cccd->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED |
                               ESP_GATT_PERM_WRITE_ENCRYPTED);
    txChar->addDescriptor(cccd);

    rxChar = svc->createCharacteristic(
        NUS_RX_UUID,
        BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
    rxChar->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
    rxChar->setCallbacks(new RxCallbacks());

    svc->start();

    BLESecurity* sec = new BLESecurity();
    sec->setAuthenticationMode(true, true, true);
    sec->setCapability(ESP_IO_CAP_OUT);
    sec->setKeySize(16);
    sec->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
    sec->setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
    sec->setPassKey(false);
    sec->regenPassKeyOnConnect(true);

    BLEAdvertising* adv = BLEDevice::getAdvertising();
    adv->addServiceUUID(NUS_SERVICE_UUID);
    adv->setScanResponse(true);
    adv->setMinPreferred(0x06);
    adv->setMaxPreferred(0x12);
    BLEDevice::startAdvertising();
    Serial.printf("[ble] advertising as '%s'\n", deviceName);
}

bool bleConnected() { return connected; }
bool bleSecure() { return secure; }
uint32_t blePasskey() { return passkey; }

void bleClearBonds() {
#if defined(CONFIG_BLUEDROID_ENABLED)
    int n = esp_ble_get_bond_device_num();
    if (n <= 0) return;
    esp_ble_bond_dev_t* list =
        (esp_ble_bond_dev_t*)malloc(n * sizeof(esp_ble_bond_dev_t));
    if (!list) return;
    esp_ble_get_bond_device_list(&n, list);
    for (int i = 0; i < n; i++) esp_ble_remove_bond_device(list[i].bd_addr);
    free(list);
    Serial.printf("[ble] cleared %d bond(s)\n", n);
#elif defined(CONFIG_NIMBLE_ENABLED)
    int rc = ble_store_clear();
    Serial.printf("[ble] cleared bonds rc=%d\n", rc);
#endif
}

size_t bleAvailable() {
    return (rxHead + RX_CAP - rxTail) % RX_CAP;
}

int bleRead() {
    if (rxHead == rxTail) return -1;
    int b = rxBuf[rxTail];
    rxTail = (rxTail + 1) % RX_CAP;
    return b;
}

size_t bleWrite(const uint8_t* data, size_t len) {
    if (!connected || !txChar) return 0;
    size_t chunk = mtu > 3 ? mtu - 3 : 20;
    if (chunk > 180) chunk = 180;
    size_t sent = 0;
    while (sent < len) {
        size_t n = len - sent;
        if (n > chunk) n = chunk;
        txChar->setValue(data + sent, n);
        txChar->notify();
        sent += n;
        delay(4);
    }
    return sent;
}
