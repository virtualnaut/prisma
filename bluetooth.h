#ifndef BLUETOOTH_H
#define BLUETOOTH_H

#include "setup.h"

#if defined(CONFIG_BT_ENABLED) && defined(CONFIG_BLUEDROID_ENABLED)
#define USE_BLUETOOTH_CLASSIC
#include <BluetoothSerial.h>
#elif __has_include(<NimBLEDevice.h>)
#define USE_BLUETOOTH_LE
#include <NimBLEDevice.h>
#else
#error Could not detect Bluetooth support for the selected board
#endif

#define HEADER_SIZE 3
#define MAX_MESSAGE_SIZE 512

class Bluetooth
{
public:
    virtual void setMessageHandler(void (*)(const uint8_t[BLUETOOTH_BUFFER_SIZE], uint16_t));
    virtual void read() {};

protected:
    void (*handleMessage)(const uint8_t *, uint16_t);
};

class BluetoothFactory
{
public:
    static Bluetooth *create();
};

#ifdef USE_BLUETOOTH_CLASSIC
class BluetoothClassic : public Bluetooth
{
public:
    BluetoothClassic();
    void read();

protected:
    bool waitingForSegments = false;
    unsigned long lastSegmentTime = 0;
    uint8_t segmentCount = 0;
    uint8_t segmentsReceived = 0;
    uint16_t contentSize = 0;
    uint8_t buffer[BLUETOOTH_BUFFER_SIZE];

    BluetoothSerial *bluetoothSerial;
};
#endif

#ifdef USE_BLUETOOTH_LE

#define BLUETOOTH_LE_SERVICE_UUID "389c461e-7623-40ec-a2e0-604d265dabeb"
#define BLUETOOTH_LE_CHARACTERISTIC_UUID "6109e512-73a4-47c9-86a8-15419aee3495"

class BluetoothLEServerCallbacks : public NimBLEServerCallbacks
{
protected:
    void onConnect(NimBLEServer *server, NimBLEConnInfo &connInfo) override;
    void onDisconnect(NimBLEServer *server, NimBLEConnInfo &connInfo, int reason) override;
    void onAuthenticationComplete(NimBLEConnInfo &connInfo) override;
};

class BluetoothLECharacteristicCallbacks : public NimBLECharacteristicCallbacks
{
public:
    void setMessageHandler(void (*callback)(const uint8_t *, uint16_t));

protected:
    NimBLEAttValue value;
    const uint8_t *message;
    void (*handleMessage)(const uint8_t *, uint16_t);
    void onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo) override;
};

class BluetoothLE : public Bluetooth
{
public:
    BluetoothLE();
    virtual void setMessageHandler(void (*)(const uint8_t[BLUETOOTH_BUFFER_SIZE], uint16_t)) override;
    void read();

protected:
    NimBLEServer *server;
    NimBLEService *service;
    NimBLECharacteristic *characteristic;
    NimBLEAdvertising *advertising;
    uint8_t buffer[BLUETOOTH_BUFFER_SIZE];
};
#endif

#endif