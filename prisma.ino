#include "strip.h"
#include "controller.h"
#include "bluetooth.h"

#define LINEAR_VIRTUAL_STRIP_SIZE 6
#define MATRIX_VIRTUAL_STRIP_SIZE 12
#define MASK_SIZE 3

#define FILL_COLOUR_SIZE 9
#define FILL_BLEND_SIZE 13

Bluetooth *bluetooth;

Controller lights = Controller(STRIPS, STRIP_COUNT);

uint8_t address[6];

void setup()
{
    Serial.begin(115200);

    bluetooth = BluetoothFactory::create();
    bluetooth->setMessageHandler(&processBuffer);
    lights.setMelds(DEFAULT_MELDS);

    Serial.println("PRISMA ready :)");
}

void loop()
{
    bluetooth->read();
    delay(5);
}

void processBuffer(const uint8_t *buffer, uint16_t contentSize)
{
    // Decide what to do based on the first byte.
    switch (buffer[0])
    {
    case 'M':
        handleMeld(buffer);
        break;
    case 'V':
        handleLinearVirtualStrips(buffer, contentSize);
        break;
    case 'S':
        handleMatrixStrips(buffer, contentSize);
        break;
    case 'B':
        handleMask(buffer, contentSize);
        break;
    case 'F':
        handleFill(buffer, contentSize);
        break;
    case 'X':
        handleMatrix(buffer);
        break;
    case 'R':
        handleRegion(buffer, contentSize);
        break;
    case '.':
        lights.clearAll();
        break;
    case ',':
        lights.getMatrix()->setPixel(buffer[1], buffer[2], parseRGBA(buffer, 3));
        lights.draw();
        break;

    default:
        Serial.println("Invalid message");
    }
}

/**
 * Handle a meld message
 */
void handleMeld(const uint8_t *buffer)
{
    bool melds[STRIP_COUNT];
    char order[STRIP_COUNT];

    for (unsigned int strip = 0; strip < STRIP_COUNT; strip++)
    {
        order[strip] = buffer[strip + 1];
        melds[strip] = ((buffer[(strip / 8) + STRIP_COUNT + 1]) >> (7 - (strip % 8))) & 1;
    }

    lights.setMelds(melds);
    lights.setOrder(order);
}

void handleLinearVirtualStrips(const uint8_t *buffer, uint16_t contentSize)
{
    static LinearVirtualStripMessage virtualStrips[MAX_VIRTUAL_STRIPS];
    unsigned int stripCount = (contentSize - 1) / LINEAR_VIRTUAL_STRIP_SIZE;

    if ((contentSize - 1) % LINEAR_VIRTUAL_STRIP_SIZE)
    {
        // Invalid message!
        Serial.println("Invalid virtual strip message");
        return;
    }

    for (unsigned int strip = 0; strip < stripCount; strip++)
    {
        virtualStrips[strip] = {
            (bool)buffer[(strip * LINEAR_VIRTUAL_STRIP_SIZE + 1)],
            (MaskMode)buffer[(strip * LINEAR_VIRTUAL_STRIP_SIZE + 2)],
            parseUInt16(buffer, (strip * LINEAR_VIRTUAL_STRIP_SIZE) + 3),
            parseUInt16(buffer, (strip * LINEAR_VIRTUAL_STRIP_SIZE) + 5)};
    }

    VirtualStripStatus error = lights.setVirtualStrips(virtualStrips, stripCount);

    switch (error)
    {
    case VirtualStripStatus::OutOfBounds:
        Serial.println("One or more virtual strips go out of bounds");
        lights.setAll({255, 0, 0});
        lights.draw();
        delay(500);
        lights.setAll({0, 0, 0});
        lights.draw();
        break;
    }

    for (unsigned int strip = 0; strip < stripCount; strip++)
    {
        lights.getVirtualStrip(strip)->setAll({255, 255, 255, 0.5});
    }
}

void handleMatrixStrips(const uint8_t *buffer, uint16_t contentSize)
{
    static MatrixVirtualStripMessage virtualStrips[MAX_VIRTUAL_STRIPS];
    unsigned int stripCount = (contentSize - 1) / MATRIX_VIRTUAL_STRIP_SIZE;

    if ((contentSize - 1) % MATRIX_VIRTUAL_STRIP_SIZE)
    {
        // Invalid message!
        Serial.println("Invalid virtual strip message");
        return;
    }

    for (unsigned int strip = 0; strip < stripCount; strip++)
    {
        unsigned int cursor = strip * MATRIX_VIRTUAL_STRIP_SIZE;
        virtualStrips[strip] = {
            (bool)buffer[(cursor + 1)],
            (MaskMode)buffer[(cursor + 2)],
            (bool)buffer[(cursor + 3)],
            (bool)buffer[(cursor + 4)],
            parseUInt16(buffer, (cursor) + 5),
            parseUInt16(buffer, (cursor) + 7),
            parseUInt16(buffer, (cursor) + 9),
            parseUInt16(buffer, (cursor) + 11)};
    }

    lights.getMatrix()->setVirtualStrips(virtualStrips, stripCount);
}

void handleMask(const uint8_t *buffer, uint16_t contentSize)
{
    unsigned int maskCount = (contentSize - 1) / MASK_SIZE;

    if ((contentSize - 1) % MASK_SIZE)
    {
        // Invalid message!
        Serial.println("Invalid strip mask message");
        return;
    }

    lights.clearAll();

    for (unsigned int mask = 0; mask < maskCount; mask++)
    {
        lights.setMask(
            buffer[(mask * MASK_SIZE) + 1],
            parseUInt16(buffer, (mask * MASK_SIZE) + 2));
        // (uint16_t)((buffer[(mask * MASK_SIZE) + 2] << 8) + (buffer[(mask * MASK_SIZE) + 3])));
    }
    lights.draw();
}

void handleFill(const uint8_t *buffer, uint16_t contentSize)
{
    unsigned int cursor = 3;

    unsigned int strip = buffer[1];
    bool redraw = buffer[2];

    while (cursor < contentSize)
    {
        switch (buffer[cursor])
        {
        case 'c':
            cursor = handleFillColour(strip, cursor, buffer);
            break;
        case 'b':
            cursor = handleFillBlend(strip, cursor, buffer);
            break;
        default:
            Serial.println("Invalid strip fill definition");
            return;
        }
    }

    if (redraw)
    {
        lights.clearAll();
        lights.draw();
    }
}

void handleMatrix(const uint8_t *buffer)
{
    lights.initialiseMatrix(buffer[1], buffer[2]);
    Matrix *matrix = lights.getMatrix();

    matrix->setHorizontalFlip(buffer[3]);
    matrix->setVerticalFlip(buffer[4]);

    Serial.println("Device has entered matrix mode");
}

void handleRegion(const uint8_t *buffer, uint16_t contentSize)
{
    unsigned int count = buffer[3] * buffer[4];
    bool clear = buffer[5];
    ColourRGBA colours[count];

    unsigned int cursor = 6;
    unsigned int pixel = 0;

    while (cursor < contentSize)
    {
        colours[pixel] = parseRGBA(buffer, cursor);
        cursor += 4;
        pixel++;
    }

    if (clear)
    {
        lights.clearAll();
    }

    lights.getMatrix()
        ->setRegion(buffer[1], buffer[2], buffer[3], buffer[4], colours);
    lights.draw();
}

unsigned int handleFillColour(unsigned int strip, unsigned int cursor, const uint8_t *buffer)
{
    VirtualStrip *virtualStrip = lights.getVirtualStrip(strip);

    if (virtualStrip != nullptr)
    {
        virtualStrip->applyColourRange(
            parseUInt16(buffer, cursor + 1),
            parseUInt16(buffer, cursor + 3),
            parseRGBA(buffer, cursor + 5));
    }
    else
    {
        // Skip the message if the virtual strip index is invalid.
        Serial.println("Invalid strip index when setting fill");
    }
    return cursor + FILL_COLOUR_SIZE;
}

unsigned int handleFillBlend(unsigned int strip, unsigned int cursor, const uint8_t *buffer)
{
    VirtualStrip *virtualStrip = lights.getVirtualStrip(strip);

    if (virtualStrip != nullptr)
    {
        virtualStrip->applyBlendRange(
            parseUInt16(buffer, cursor + 1),
            parseUInt16(buffer, cursor + 3),
            parseRGBA(buffer, cursor + 5),
            parseRGBA(buffer, cursor + 9));
    }
    else
    {
        // Skip the message if the virtual strip index is invalid.
        Serial.println("Invalid strip index when setting fill");
    }

    return cursor + FILL_BLEND_SIZE;
}

uint16_t parseUInt16(const uint8_t *buffer, unsigned int offset)
{
    return (buffer[offset] << 8) + (buffer[offset + 1]);
}

ColourRGBA parseRGBA(const uint8_t *buffer, unsigned int offset)
{
    return {
        buffer[offset],
        buffer[offset + 1],
        buffer[offset + 2],
        (float)buffer[offset + 3] / 255};
}