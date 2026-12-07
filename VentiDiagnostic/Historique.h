#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <time.h>

static constexpr int16_t noHistoryValue = INT16_MIN;
static constexpr time_t firstHistoryClock = 1577836800;
static constexpr unsigned historyWindowSeconds = 72 * 3600;
static constexpr unsigned localHistoryStep = 5 * 60;
static constexpr size_t localHistorySize = historyWindowSeconds / localHistoryStep + 1;

static int16_t historyValue(double value, double scale = 100) {
    value *= scale;
    return std::isfinite(value) && value > INT16_MIN && value <= INT16_MAX ? int16_t(lround(value)) : noHistoryValue;
}

static void formatHistoryValue(char *text, size_t capacity, int16_t value, double scale = 100) {
    if (value == noHistoryValue) strcpy(text, "null");
    else snprintf(text, capacity, "%.2f", value / scale);
}

struct LocalHistoryPoint {
    uint32_t slot = 0;
    int16_t inside = noHistoryValue;
    int16_t intake = noHistoryValue;
    int16_t panel = noHistoryValue;
    int16_t humidityInside = noHistoryValue;
    int16_t humidityIntake = noHistoryValue;
    int16_t rpm = noHistoryValue;
};

static LocalHistoryPoint localHistory[localHistorySize];
static portMUX_TYPE localHistoryLock = portMUX_INITIALIZER_UNLOCKED;

static LocalHistoryPoint readLocalClimate() {
    portENTER_CRITICAL(&sampleLock);
    const auto inside = lastInside, intake = lastIntake;
    const auto measured = lastSampleTime;
    portEXIT_CRITICAL(&sampleLock);
    portENTER_CRITICAL(&radioLock);
    const RadioReading radio = radioStatus.reading;
    portEXIT_CRITICAL(&radioLock);
    const bool freshI2c = measured && millis() - measured <= sensorStaleMs;
    const bool freshRadio = radio.receivedMs && esp_timer_get_time() / 1000 - radio.receivedMs <= 15 * 60 * 1000;
    const double insideTemperature = freshRadio && std::isfinite(radio.temperature) ? radio.temperature : freshI2c ? inside.temperature : NAN;
    const double insideHumidity = freshRadio && std::isfinite(radio.humidity) ? radio.humidity : freshI2c ? inside.humidity : NAN;
    LocalHistoryPoint point;
    point.inside = historyValue(insideTemperature);
    point.humidityInside = historyValue(insideHumidity);
    point.intake = historyValue(freshI2c ? intake.temperature : NAN);
    point.humidityIntake = historyValue(freshI2c ? intake.humidity : NAN);
    point.panel = historyValue(thermistorCelsius(dashboardAnalog().panel, -15.0, 135.0));
    return point;
}

static void sampleLocalHistory() {
    static unsigned long lastSample = 0;
    static unsigned long lastSensors = 0;
    const unsigned long uptime = millis();
    if (uptime - lastSample < 1000) return;
    lastSample = uptime;
    const time_t clock = time(nullptr);
    if (clock < firstHistoryClock) return;
    const uint32_t slot = clock / localHistoryStep;
    auto &entry = localHistory[slot % localHistorySize];
    const int rpm = fanRpm.load();
    if (entry.slot != slot || uptime - lastSensors >= 15000) {
        lastSensors = uptime;
        LocalHistoryPoint sample = readLocalClimate();
        sample.slot = slot;
        portENTER_CRITICAL(&localHistoryLock);
        if (entry.slot == slot) sample.rpm = entry.rpm;
        entry = sample;
        portEXIT_CRITICAL(&localHistoryLock);
    }
    if (rpm >= 0 && rpm <= INT16_MAX) {
        portENTER_CRITICAL(&localHistoryLock);
        entry.rpm = max(entry.rpm, int16_t(rpm));
        portEXIT_CRITICAL(&localHistoryLock);
    }
}

// Small, batched responses keep the HTTP task available for the motor controls.
static esp_err_t localHistoryResponse(httpd_req_t *request) {
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    const time_t clock = time(nullptr);
    if (clock < firstHistoryClock) return httpd_resp_sendstr(request, "{\"fin\":null,\"points\":[]}");
    char buffer[1024];
    snprintf(buffer, sizeof(buffer), "{\"fin\":%lu,\"points\":[", static_cast<unsigned long>(clock));
    if (httpd_resp_sendstr_chunk(request, buffer) != ESP_OK) return ESP_FAIL;
    size_t used = 0;
    bool first = true;
    const uint32_t last = clock / localHistoryStep;
    const uint32_t start = (clock - historyWindowSeconds + localHistoryStep - 1) / localHistoryStep;
    for (uint32_t slot = start; slot <= last; ++slot) {
        portENTER_CRITICAL(&localHistoryLock);
        const LocalHistoryPoint point = localHistory[slot % localHistorySize];
        portEXIT_CRITICAL(&localHistoryLock);
        if (point.slot != slot) continue;
        const int16_t values[] = {point.inside, point.intake, point.panel, point.humidityInside, point.humidityIntake, point.rpm};
        char text[6][12];
        for (size_t i = 0; i < 6; ++i) formatHistoryValue(text[i], sizeof(text[i]), values[i], i == 5 ? 1 : 100);
        if (sizeof(buffer) - used < 100) {
            if (httpd_resp_send_chunk(request, buffer, used) != ESP_OK) return ESP_FAIL;
            used = 0;
        }
        used += snprintf(buffer + used, sizeof(buffer) - used, "%s[%lu,%s,%s,%s,%s,%s,%s]", first ? "" : ",",
                         static_cast<unsigned long>(slot * localHistoryStep), text[0], text[1], text[2], text[3], text[4], text[5]);
        first = false;
    }
    if (used && httpd_resp_send_chunk(request, buffer, used) != ESP_OK) return ESP_FAIL;
    if (httpd_resp_sendstr_chunk(request, "]}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}
#endif
