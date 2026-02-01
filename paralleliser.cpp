#include "paralleliser.h"

void Paralleliser::draw(std::vector<Strip *> strips)
{
    std::vector<unsigned int> clockPins;
    std::vector<Strip *> supportedStrips;

    for (unsigned int i = 0; i < strips.size(); i++)
    {
        Strip *strip = strips.at(i);
        strip->draw();

        if (strip->driver->supportsParallelisation())
        {
            // If we haven't seen this pin before, remember it.
            if (std::find(clockPins.begin(), clockPins.end(), strip->clockPin) == clockPins.end())
            {
                clockPins.push_back(strip->clockPin);
            }
            supportedStrips.push_back(strip);
        }
    }

    bool allEmpty = false;
    unsigned int count = 0;

    while (!allEmpty && count < 5000)
    {
        allEmpty = true;

        std::vector<uint8_t> values;

        for (unsigned int i = 0; i < supportedStrips.size(); i++)
        {
            Strip *strip = supportedStrips.at(i);
            values.push_back(strip->driver->popPrepared());
            allEmpty = allEmpty && strip->driver->queueEmpty;
        }

        for (int bit = 7; bit >= 0; bit--)
        {
            for (unsigned int i = 0; i < values.size(); i++)
            {
                digitalWrite(supportedStrips.at(i)->dataPin, (values.at(i) >> bit) & 1);
            }

            for (unsigned int i = 0; i < clockPins.size(); i++)
            {
                digitalWrite(clockPins.at(i), HIGH);
                digitalWrite(clockPins.at(i), LOW);
            }
        }

        count++;
    }

    if (count >= 5000)
    {
        Serial.println("Warning: Paralleliser took too long");
    }
}