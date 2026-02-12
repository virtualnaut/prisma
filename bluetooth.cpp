#include "bluetooth.h"

Bluetooth *BluetoothFactory::create()
{
#ifdef USE_BLUETOOTH_CLASSIC
    return new BluetoothClassic();
#elifdef USE_BLUETOOTH_LE
    return new BluetoothLE();
#else
#error Could not detect Bluetooth support for the selected board
#endif
}

void Bluetooth::setMessageHandler(void (*callback)(const uint8_t *, uint16_t))
{
    handleMessage = callback;
}

#ifdef USE_BLUETOOTH_CLASSIC
BluetoothClassic::BluetoothClassic()
{
    bluetoothSerial = new BluetoothSerial();
    bluetoothSerial->begin(BLUETOOTH_NAME);

    uint8_t address[6];

    bluetoothSerial->getBtAddress(address);
    Serial.print("Bluetooth address: ");
    Serial.print(address[0], HEX);
    Serial.print(":");
    Serial.print(address[1], HEX);
    Serial.print(":");
    Serial.print(address[2], HEX);
    Serial.print(":");
    Serial.print(address[3], HEX);
    Serial.print(":");
    Serial.print(address[4], HEX);
    Serial.print(":");
    Serial.println(address[5], HEX);
}

void BluetoothClassic::read()
{
    while (bluetoothSerial->available())
    {
        if (!waitingForSegments || (millis() - lastSegmentTime > BLUETOOTH_SPLIT_MESSAGE_WAIT))
        {
            // Ignore everything up to the first hash character.
            bluetoothSerial->readBytesUntil('#', buffer, BLUETOOTH_BUFFER_SIZE);

            if (!bluetoothSerial->available())
            {
                // There was no hash character in the message.
                return;
            }

            // Read the size.
            char sizeBuffer[2];
            bluetoothSerial->readBytes(sizeBuffer, 2);

            contentSize = ((sizeBuffer[0] << 8) + sizeBuffer[1]) - HEADER_SIZE;

            segmentCount = (int)contentSize / MAX_MESSAGE_SIZE;

            if (segmentCount > 0)
            {
                bluetoothSerial->readBytes(buffer, MAX_MESSAGE_SIZE);
                segmentsReceived = 1;
                lastSegmentTime = millis();
                waitingForSegments = true;
            }
            else
            {
                bluetoothSerial->readBytes(buffer, contentSize);
                waitingForSegments = false;
                handleMessage(buffer, contentSize);
            }
        }
        else
        {
            if (segmentsReceived == segmentCount)
            {
                bluetoothSerial->readBytes(
                    buffer + segmentsReceived * MAX_MESSAGE_SIZE,
                    contentSize % MAX_MESSAGE_SIZE);
                waitingForSegments = false;
                handleMessage(buffer, contentSize);
            }
            else
            {
                bluetoothSerial->readBytes(
                    buffer + segmentsReceived * MAX_MESSAGE_SIZE,
                    MAX_MESSAGE_SIZE);
            }
            segmentsReceived++;
        }
    }
}
#endif

#ifdef USE_BLUETOOTH_LE

void BluetoothLEServerCallbacks::onConnect(NimBLEServer *server, NimBLEConnInfo &connInfo)
{
    Serial.printf("Connected to client: %s\n", connInfo.getAddress().toString().c_str());
    server->updateConnParams(connInfo.getConnHandle(), 24, 48, 0, 180);
}

void BluetoothLEServerCallbacks::onDisconnect(NimBLEServer *server, NimBLEConnInfo &connInfo, int reason)
{
    Serial.printf("Disconnected from client - advertising...\n");
    NimBLEDevice::startAdvertising();
}

void BluetoothLEServerCallbacks::onAuthenticationComplete(NimBLEConnInfo &connInfo)
{
    if (!connInfo.isEncrypted())
    {
        NimBLEDevice::getServer()->disconnect(connInfo.getConnHandle());
        Serial.printf("Failed to encrypt connection - disconnecting client\n");
        return;
    }

    Serial.printf("Secured connection to client: %s\n", connInfo.getAddress().toString().c_str());
}

void BluetoothLECharacteristicCallbacks::setMessageHandler(void (*callback)(const uint8_t *, uint16_t))
{
    handleMessage = callback;
}

void BluetoothLECharacteristicCallbacks::onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &connInfo)
{
    value = characteristic->getValue();
    message = value.data();
    uint16_t contentSize = ((message[1] << 8) + message[2]) - HEADER_SIZE;
    handleMessage(message + 3, contentSize);
}

BluetoothLE::BluetoothLE()
{
    NimBLEDevice::init(BLUETOOTH_NAME);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
    NimBLEDevice::setSecurityAuth(false, false, false);

    BluetoothLEServerCallbacks *serverCallbacks = new BluetoothLEServerCallbacks();

    server = NimBLEDevice::createServer();
    server->setCallbacks(serverCallbacks);

    service = server->createService(BLUETOOTH_LE_SERVICE_UUID);

    characteristic = service->createCharacteristic(
        BLUETOOTH_LE_CHARACTERISTIC_UUID,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE);

    service->start();

    advertising = NimBLEDevice::getAdvertising();
    advertising->setName(BLUETOOTH_NAME);
    advertising->addServiceUUID(service->getUUID());
    advertising->enableScanResponse(true);
    advertising->start();

    Serial.println("NimBLE server started - advertising...");
}

void BluetoothLE::setMessageHandler(void (*callback)(const uint8_t *, uint16_t))
{
    BluetoothLECharacteristicCallbacks *characteristicCallbacks = new BluetoothLECharacteristicCallbacks();
    characteristicCallbacks->setMessageHandler(callback);
    characteristic->setCallbacks(characteristicCallbacks);
}

void BluetoothLE::read()
{
    // We don't need to do anything here.
}
#endif