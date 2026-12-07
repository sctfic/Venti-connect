#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <cmath>

#if __has_include("Alimentation.local.h")
#include "Alimentation.local.h"
#endif
// Set from a known voltage at the main supply and the corresponding GPIO33 reading.
#ifndef VENTI_MAIN_DIVIDER_RATIO
#define VENTI_MAIN_DIVIDER_RATIO 0.0
#endif
static constexpr double mainDividerRatio = VENTI_MAIN_DIVIDER_RATIO;
static_assert(mainDividerRatio == 0.0 || mainDividerRatio >= 1.0, "Main supply divider ratio");

// Stock curves at 0x400dae2c and 0x400db13c use the same constants.
static double thermistorCelsius(unsigned raw, double low, double high) {
    if (raw == 0 || raw >= 4096 - 160) return NAN;
    const double ratio = (4096.0 / (raw + 160.0) - 1.0) * 0.9900000095367432;
    const double celsius = 1.0 / (std::log(ratio) * 0.0002958579862024635 +
                                   0.0033540164586156607) - 273.15;
    return celsius > low && celsius < high ? celsius : NAN;
}

static void formatAnalogNumber(char *text, size_t capacity, double value) {
    if (std::isfinite(value)) snprintf(text, capacity, "%.2f", value);
    else strcpy(text, "null");
}
#endif
