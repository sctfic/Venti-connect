#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <cmath>
#include <esp_adc_cal.h>

#if __has_include("Alimentation.local.h")
#include "Alimentation.local.h"
#endif
// Set from a known voltage at the main supply and the corresponding GPIO33 reading.
#ifndef VENTI_MAIN_DIVIDER_RATIO
#define VENTI_MAIN_DIVIDER_RATIO 0.0
#endif
static constexpr double mainDividerRatio = VENTI_MAIN_DIVIDER_RATIO;
static_assert(mainDividerRatio == 0.0 || mainDividerRatio >= 1.0, "Main supply divider ratio");

static double mainSupplyVoltage(unsigned raw, unsigned senseMv) {
    if (!raw || raw >= 4095) return NAN;
    if (mainDividerRatio > 0) return senseMv ? senseMv * mainDividerRatio / 1000.0 : NAN;
    // Interpret Boisurel's V field as centivolts until the divider is measured.
    return raw / 100.0;
}

#ifndef VENTI_12V_DIVIDER_RATIO
#define VENTI_12V_DIVIDER_RATIO 0.0
#endif
static constexpr double railDividerRatio = VENTI_12V_DIVIDER_RATIO;
static_assert(railDividerRatio == 0.0 || railDividerRatio >= 1.0, "12 V rail divider ratio");

static unsigned railPinMilliVolts(unsigned raw) {
    if (raw == 0 || raw >= 4095) return 0;
    static const auto calibration = [] {
        esp_adc_cal_characteristics_t result = {};
        esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_11, ADC_WIDTH_BIT_12, 1100, &result);
        return result;
    }();
    const unsigned mv = esp_adc_cal_raw_to_voltage(raw, &calibration);
    return mv >= 150 && mv <= 2450 ? mv : 0;
}

static double railVoltage(unsigned raw, unsigned senseMv) {
    if (railDividerRatio > 0) return senseMv ? senseMv * railDividerRatio / 1000.0 : NAN;
    // Interpret the raw 12V field as centivolts until the divider is measured.
    return raw < 4095 ? raw / 100.0 : NAN;
}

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
