#ifndef BLUETOOTH_H
#define BLUETOOTH_H

#include "setup.h"

#if defined(CONFIG_BT_ENABLED) && defined(CONFIG_BLUEDROID_ENABLED)
#define USE_BLUETOOTH_CLASSIC
#include <BluetoothSerial.h>
#elif __has_include(<NimBLEDevice.h>)
#define USE_BLUETOOTH_LE
#else
#error Could not detect Bluetooth support for the selected board
#endif

#define HEADER_SIZE 3
#define MAX_MESSAGE_SIZE 512

class Bluetooth
{
public:
    void onMessage(void (*callback)(uint8_t buffer[BLUETOOTH_BUFFER_SIZE], uint16_t));
    virtual void read() {};

protected:
    void (*handleMessage)(uint8_t *, uint16_t);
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

#endif