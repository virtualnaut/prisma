#include "bluetooth.h"

Bluetooth *BluetoothFactory::create()
{
#ifdef USE_BLUETOOTH_CLASSIC
    return new BluetoothClassic();
#elifdef USE_BLUETOOTH_LE
#error Not implemented
#else
#error Could not detect Bluetooth support for the selected board
#endif
}

void Bluetooth::onMessage(void (*callback)(uint8_t *buffer, uint16_t))
{
    handleMessage = callback;
}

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