#pragma once

#include <array>
#include <utility>
#include <vector>

/*  The three era settings behind the ERA switch (and the host's program list).
    Each entry: parameter ID and value in that parameter's own units. */
struct EraPreset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::array<EraPreset, 3>& getEraPresets()
{
    static const std::array<EraPreset, 3> eras { {
        { "1973 Dark Side", {   // warm silicon fuzz, vibe, measured echo
            { "compOn", 1 }, { "sustain", 4.0f }, { "compLevel", 5.0f },
            { "driveOn", 1 }, { "driveType", 0 }, { "driveGain", 6.0f }, { "driveTone", 6.0f }, { "driveLevel", 4.0f }, { "driveMid", 1 },
            { "eqOn", 1 }, { "eq100", 0.0f }, { "eq400", 0.0f }, { "eq800", 2.0f }, { "eq3k2", -3.0f },
            { "modOn", 1 }, { "modType", 0 }, { "modRate", 3.0f }, { "modDepth", 5.0f }, { "modMix", 5.0f },
            { "ampChannel", 0 }, { "ampGain", 4.0f }, { "bass", 5.0f }, { "middle", 6.0f }, { "treble", 6.0f }, { "presence", 5.0f }, { "master", 6.0f },
            { "cabOn", 1 },
            { "echoOn", 1 }, { "echoTime", 7.0f }, { "echoSync", 0 }, { "echoDivision", 1 }, { "echoFeedback", 3.0f },
            { "echoTone", 5.0f }, { "echoWow", 3.0f }, { "echoMix", 3.0f }, { "echoHeads", 6.4f },   // heads 1+3
            { "rotaryOn", 0 }, { "rotaryFast", 0 }, { "rotaryBlend", 7.0f } } },

        { "1975 WYWH", {        // long clean sustain, warm boost, slow rotary, spacious echo
            { "compOn", 1 }, { "sustain", 6.5f }, { "compLevel", 5.0f },
            { "driveOn", 1 }, { "driveType", 2 }, { "driveGain", 4.0f }, { "driveTone", 5.5f }, { "driveLevel", 5.0f }, { "driveMid", 1 },
            { "eqOn", 1 }, { "eq100", -2.0f }, { "eq400", 0.0f }, { "eq800", 3.0f }, { "eq3k2", -2.0f },
            { "modOn", 0 }, { "modType", 0 }, { "modRate", 3.0f }, { "modDepth", 5.0f }, { "modMix", 5.0f },
            { "ampChannel", 1 }, { "ampGain", 5.0f }, { "bass", 4.5f }, { "middle", 6.0f }, { "treble", 5.5f }, { "presence", 5.5f }, { "master", 6.0f },
            { "cabOn", 1 },
            { "echoOn", 1 }, { "echoTime", 8.0f }, { "echoSync", 0 }, { "echoDivision", 1 }, { "echoFeedback", 4.0f },
            { "echoTone", 4.5f }, { "echoWow", 4.0f }, { "echoMix", 3.5f }, { "echoHeads", 8.2f },   // heads 1+2+3
            { "rotaryOn", 1 }, { "rotaryFast", 0 }, { "rotaryBlend", 5.0f } } },

        { "1979 The Wall", {    // singing ram's head lead, flanger, big echo
            { "compOn", 1 }, { "sustain", 5.0f }, { "compLevel", 5.0f },
            { "driveOn", 1 }, { "driveType", 1 }, { "driveGain", 7.0f }, { "driveTone", 5.0f }, { "driveLevel", 2.5f }, { "driveMid", 2 },
            { "eqOn", 1 }, { "eq100", -1.0f }, { "eq400", 1.0f }, { "eq800", 1.0f }, { "eq3k2", -2.5f },
            { "modOn", 1 }, { "modType", 1 }, { "modRate", 2.0f }, { "modDepth", 6.0f }, { "modMix", 5.0f },
            { "ampChannel", 0 }, { "ampGain", 5.0f }, { "bass", 5.0f }, { "middle", 6.0f }, { "treble", 5.5f }, { "presence", 5.5f }, { "master", 6.5f },
            { "cabOn", 1 },
            { "echoOn", 1 }, { "echoTime", 7.0f }, { "echoSync", 0 }, { "echoDivision", 1 }, { "echoFeedback", 3.5f },
            { "echoTone", 5.0f }, { "echoWow", 3.0f }, { "echoMix", 3.5f }, { "echoHeads", 0.9f },   // head 2, about 400 ms
            { "rotaryOn", 0 }, { "rotaryFast", 0 }, { "rotaryBlend", 7.0f } } },
    } };
    return eras;
}
