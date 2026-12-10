#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <esp_attr.h>
#include <time.h>

static constexpr int16_t noHistoryValue = INT16_MIN;
static constexpr time_t firstHistoryClock = 1577836800;
static constexpr unsigned historyWindowSeconds = 72 * 3600;
static constexpr unsigned historyHour = 3600;
static constexpr unsigned historyDay = 24 * historyHour;
static std::atomic<int16_t> temperatureTarget{noHistoryValue};

static int16_t historyValue(double value, double scale = 100) {
    value *= scale;
    return std::isfinite(value) && value > INT16_MIN && value <= INT16_MAX ? int16_t(lround(value)) : noHistoryValue;
}

static void formatHistoryValue(char *text, size_t capacity, int16_t value, double scale = 100) {
    if (value == noHistoryValue) strcpy(text, "null");
    else snprintf(text, capacity, "%.2f", value / scale);
}

struct LocalHistoryPoint {
    uint32_t slot;
    int16_t inside, intake, panel, humidityInside, humidityIntake, rpm;
};

struct LocalIndoorSensors {
    int16_t wired, wireless;
    int16_t wiredHumidity, wirelessHumidity;
};

struct TargetChange {
    uint32_t stamp;
    int16_t value;
};

struct HistoryTier {
    LocalHistoryPoint *points;
    size_t count;
    unsigned seconds;

    LocalHistoryPoint read(uint32_t slot) const {
        return points[slot % count];
    }
};

static constexpr unsigned minuteStep = 60, fiveMinuteStep = 300;
static LocalHistoryPoint minutePoints[historyHour / minuteStep + 1];
static LocalHistoryPoint fiveMinutePoints[historyDay / fiveMinuteStep + 1];
static LocalHistoryPoint hourPoints[historyWindowSeconds / historyHour + 1];
static const HistoryTier historyMinutes{minutePoints, sizeof(minutePoints) / sizeof(minutePoints[0]), minuteStep};
static const HistoryTier historyFiveMinutes{fiveMinutePoints, sizeof(fiveMinutePoints) / sizeof(fiveMinutePoints[0]), fiveMinuteStep};
static const HistoryTier historyHours{hourPoints, sizeof(hourPoints) / sizeof(hourPoints[0]), historyHour};

static TargetChange targetChanges[64];
static uint32_t targetSequence;
static int16_t lastLocalTarget = noHistoryValue;
static portMUX_TYPE localHistoryLock = portMUX_INITIALIZER_UNLOCKED;
static constexpr uint32_t localHistorySignature = 0x564C4802;
static constexpr int16_t supplyWarningCentiVolts = 2300;
static constexpr bool lowSupply(int16_t value) { return value != noHistoryValue && value < supplyWarningCentiVolts; }
static_assert(lowSupply(2299) && !lowSupply(2300) && !lowSupply(noHistoryValue), "Supply warning threshold");
struct SupplyHistoryPoint {
    uint32_t slot, firstSample, minimumAt, firstLow, lastLow, lowCount;
    int16_t minimum;
};
// Separate from the retained climate layout: older temperature histories stay compatible.
static SupplyHistoryPoint supplyHistory[72];

static void recordSupplyHistory(uint32_t stamp, int16_t voltage) {
    if (voltage == noHistoryValue) return;
    const uint32_t slot = stamp / historyHour;
    auto &point = supplyHistory[slot % 72];
    if (point.slot != slot) point = {slot, stamp, stamp, 0, 0, 0, voltage};
    if (voltage < point.minimum) { point.minimum = voltage; point.minimumAt = stamp; }
    if (lowSupply(voltage)) {
        if (!point.firstLow) point.firstLow = stamp;
        point.lastLow = stamp;
        ++point.lowCount;
    }
}

static void formatSupplyHistory(char *buffer, size_t capacity) {
    const time_t clock = time(nullptr);
    const uint32_t currentSlot = clock >= firstHistoryClock ? uint32_t(clock) / historyHour : 0;
    uint32_t since = 0, minimumAt = 0, firstLow = 0, lastLow = 0, lowCount = 0;
    int16_t minimum = noHistoryValue;
    portENTER_CRITICAL(&localHistoryLock);
    for (const auto &point : supplyHistory) {
        if (!currentSlot || !point.slot || point.slot > currentSlot || currentSlot - point.slot >= 72) continue;
        if (!since || point.firstSample < since) since = point.firstSample;
        if (minimum == noHistoryValue || point.minimum < minimum) { minimum = point.minimum; minimumAt = point.minimumAt; }
        if (point.firstLow && (!firstLow || point.firstLow < firstLow)) firstLow = point.firstLow;
        lastLow = max(lastLow, point.lastLow);
        lowCount += point.lowCount;
    }
    portEXIT_CRITICAL(&localHistoryLock);
    char value[12];formatHistoryValue(value, sizeof(value), minimum);
    snprintf(buffer, capacity, "{\"seuil_V\":23,\"minimum_V\":%s,\"minimum_utc\":%lu,"
             "\"premiere_baisse_utc\":%lu,\"derniere_baisse_utc\":%lu,\"releves_sous_seuil\":%lu,"
             "\"depuis_utc\":%lu,\"fenetre_max_h\":72}", value, (unsigned long)minimumAt,
             (unsigned long)firstLow, (unsigned long)lastLow, (unsigned long)lowCount, (unsigned long)since);
}
struct RecentLocalHistory {
    uint32_t signature;
    LocalHistoryPoint fiveMinutes[16];
    LocalHistoryPoint minutes[8];
    TargetChange targets[8];
    uint32_t targetSequence;
};
RTC_NOINIT_ATTR static RecentLocalHistory recentLocalHistory;
static const HistoryTier retainedMinutes{recentLocalHistory.minutes, 8, minuteStep};
static const HistoryTier retainedFiveMinutes{recentLocalHistory.fiveMinutes, 16, fiveMinuteStep};

static void seedHistoryTier(const HistoryTier &source, const HistoryTier &dest) {
    for (size_t i = 0; i < source.count; ++i) {
        const auto &point = source.points[i];
        if (point.slot >= firstHistoryClock / source.seconds)
            dest.points[point.slot % dest.count] = point;
    }
}

static void restoreLocalHistory() {
    const auto reason = esp_reset_reason();
    if (reason == ESP_RST_POWERON || reason == ESP_RST_BROWNOUT || reason == ESP_RST_UNKNOWN ||
        recentLocalHistory.signature != localHistorySignature) {
        recentLocalHistory = {};
        recentLocalHistory.signature = localHistorySignature;
        return;
    }
    seedHistoryTier(retainedMinutes, historyMinutes);
    seedHistoryTier(retainedFiveMinutes, historyFiveMinutes);
    constexpr uint32_t capacity = sizeof(recentLocalHistory.targets) / sizeof(recentLocalHistory.targets[0]);
    const uint32_t end = recentLocalHistory.targetSequence;
    for (uint32_t i = end - min(end, capacity); i < end; ++i) {
        const auto &point = recentLocalHistory.targets[i % capacity];
        if (point.stamp < firstHistoryClock) continue;
        targetChanges[targetSequence++] = point;
        lastLocalTarget = point.value;
    }
}

static void recordLocalTarget() {
    const time_t stamp = time(nullptr);
    if (stamp < firstHistoryClock) return;
    portENTER_CRITICAL(&localHistoryLock);
    const int16_t value = temperatureTarget.load();
    if (value != lastLocalTarget) {
        constexpr size_t capacity = sizeof(targetChanges) / sizeof(targetChanges[0]);
        constexpr size_t retainedCapacity = sizeof(recentLocalHistory.targets) / sizeof(recentLocalHistory.targets[0]);
        const TargetChange change{uint32_t(stamp), value};
        targetChanges[targetSequence++ % capacity] = change;
        const auto saved = recentLocalHistory.targetSequence;
        auto &retained = recentLocalHistory.targets[saved % retainedCapacity];
        retained.stamp = 0;
        retained.value = value;
        __sync_synchronize();
        retained.stamp = change.stamp;
        __sync_synchronize();
        recentLocalHistory.targetSequence = saved + 1;
        lastLocalTarget = value;
    }
    portEXIT_CRITICAL(&localHistoryLock);
}

static LocalHistoryPoint readLocalClimate(LocalIndoorSensors *sources = nullptr) {
    portENTER_CRITICAL(&sampleLock);
    const auto inside = lastInside, intake = lastIntake;
    const auto measured = lastSampleTime;
    portEXIT_CRITICAL(&sampleLock);
    portENTER_CRITICAL(&radioLock);
    const RadioReading radio = radioStatus.reading;
    portEXIT_CRITICAL(&radioLock);
    const bool freshI2c = measured && millis() - measured <= sensorStaleMs;
    const bool freshRadio = radio.receivedMs && esp_timer_get_time() / 1000 - radio.receivedMs <= radioReadingFreshMs;
    if (sources) {
        sources->wired = historyValue(freshI2c ? inside.temperature : NAN);
        sources->wireless = historyValue(freshRadio ? radio.temperature : NAN);
        sources->wiredHumidity = historyValue(freshI2c ? inside.humidity : NAN);
        sources->wirelessHumidity = historyValue(freshRadio ? radio.humidity : NAN);
    }
    const double insideTemperature = freshRadio && std::isfinite(radio.temperature) ? radio.temperature : freshI2c ? inside.temperature : NAN;
    const double insideHumidity = freshRadio && std::isfinite(radio.humidity) ? radio.humidity : freshI2c ? inside.humidity : NAN;
    LocalHistoryPoint point{};
    point.inside = historyValue(insideTemperature);
    point.humidityInside = historyValue(insideHumidity);
    point.intake = historyValue(freshI2c ? intake.temperature : NAN);
    point.humidityIntake = historyValue(freshI2c ? intake.humidity : NAN);
    const auto analog = dashboardAnalog();
    point.panel = millis() - analog.measuredAt <= 5000
                  ? historyValue(thermistorCelsius(analog.panel, -15.0, 135.0)) : noHistoryValue;
    point.rpm = noHistoryValue;
    return point;
}

static void mergeClimate(const HistoryTier &tier, uint32_t stamp, LocalHistoryPoint point) {
    const uint32_t slot = stamp / tier.seconds;
    auto &entry = tier.points[slot % tier.count];
    if (entry.slot == slot) {
        if (point.inside == noHistoryValue) point.inside = entry.inside;
        if (point.intake == noHistoryValue) point.intake = entry.intake;
        if (point.panel == noHistoryValue) point.panel = entry.panel;
        if (point.humidityInside == noHistoryValue) point.humidityInside = entry.humidityInside;
        if (point.humidityIntake == noHistoryValue) point.humidityIntake = entry.humidityIntake;
        point.rpm = max(point.rpm, entry.rpm);
    }
    entry.slot = point.slot = 0;
    __sync_synchronize();
    entry = point;
    __sync_synchronize();
    entry.slot = slot;
}

static void sampleLocalHistory() {
    static unsigned long lastSample = 0;
    const unsigned long uptime = millis();
    if (uptime - lastSample < 1000) return;
    lastSample = uptime;
    const time_t clock = time(nullptr);
    if (clock < firstHistoryClock) return;
    auto sample = readLocalClimate();
    const auto analog = dashboardAnalog();
    const int16_t voltage = uptime - analog.measuredAt <= 5000
        ? historyValue(mainSupplyVoltage(analog.supply, analog.supplyMv)) : noHistoryValue;
    const int rpm = fanRpm.load();
    if (rpm >= 0 && rpm <= INT16_MAX) sample.rpm = int16_t(rpm);
    portENTER_CRITICAL(&localHistoryLock);
    recordSupplyHistory(uint32_t(clock), voltage);
    mergeClimate(historyMinutes, clock, sample);
    mergeClimate(historyFiveMinutes, clock, sample);
    mergeClimate(historyHours, clock, sample);
    mergeClimate(retainedMinutes, clock, sample);
    mergeClimate(retainedFiveMinutes, clock, sample);
    portEXIT_CRITICAL(&localHistoryLock);
    recordLocalTarget();
}

static LocalHistoryPoint historyPoint(const HistoryTier &tier, uint32_t slot) {
    portENTER_CRITICAL(&localHistoryLock);
    const auto point = tier.read(slot);
    portEXIT_CRITICAL(&localHistoryLock);
    return point;
}

class LocalHistoryWriter {
    httpd_req_t *request;
    char buffer[1024];
    size_t used = 0;
    bool first = true;
public:
    explicit LocalHistoryWriter(httpd_req_t *request) : request(request) {}
    bool flush() {
        if (used && httpd_resp_send_chunk(request, buffer, used) != ESP_OK) return false;
        used = 0;
        return true;
    }
    void newArray() { first = true; }
    bool climate(uint32_t stamp, const LocalHistoryPoint &point) {
        if (sizeof(buffer) - used < 100 && !flush()) return false;
        const int16_t values[] = {point.inside, point.intake, point.panel, point.humidityInside,
                                  point.humidityIntake, point.rpm};
        char text[6][12];
        for (size_t i = 0; i < 6; ++i) formatHistoryValue(text[i], sizeof(text[i]), values[i], i == 5 ? 1 : 100);
        used += snprintf(buffer + used, sizeof(buffer) - used, "%s[%lu,%s,%s,%s,%s,%s,%s]", first ? "" : ",",
                         static_cast<unsigned long>(stamp), text[0], text[1], text[2], text[3], text[4], text[5]);
        first = false;
        return true;
    }
    bool target(const TargetChange &change) {
        if (sizeof(buffer) - used < 40 && !flush()) return false;
        char value[12];
        formatHistoryValue(value, sizeof(value), change.value);
        used += snprintf(buffer + used, sizeof(buffer) - used, "%s[%lu,%s]", first ? "" : ",",
                         static_cast<unsigned long>(change.stamp), value);
        first = false;
        return true;
    }
};

static bool writeLocalTier(LocalHistoryWriter &writer, const HistoryTier &tier, uint32_t from, uint32_t until) {
    for (uint32_t slot = (from + tier.seconds - 1) / tier.seconds; slot <= until / tier.seconds; ++slot) {
        const auto point = historyPoint(tier, slot);
        if (point.slot == slot && !writer.climate(slot * tier.seconds, point)) return false;
    }
    return true;
}

static bool writeRecentMinutes(LocalHistoryWriter &writer, uint32_t from, uint32_t until) {
    for (uint32_t slot = (from + minuteStep - 1) / minuteStep; slot <= until / minuteStep; ++slot) {
        const uint32_t stamp = slot * minuteStep;
        const auto minute = historyPoint(historyMinutes, slot);
        if (minute.slot == slot) {
            if (!writer.climate(stamp, minute)) return false;
        } else if (stamp % fiveMinuteStep == 0) {
            const uint32_t coarseSlot = stamp / fiveMinuteStep;
            const auto older = historyPoint(historyFiveMinutes, coarseSlot);
            if (older.slot != coarseSlot) continue;
            bool fineAvailable = false;
            for (unsigned k = 1; k < fiveMinuteStep / minuteStep; ++k)
                fineAvailable = fineAvailable || historyPoint(historyMinutes, slot + k).slot == slot + k;
            // Keep the summary after a software restart if no one-minute point survived.
            if (!fineAvailable && !writer.climate(stamp, older)) return false;
        }
    }
    return true;
}

static bool writeTargetChanges(LocalHistoryWriter &writer, uint32_t from, uint32_t until) {
    constexpr uint32_t capacity = sizeof(targetChanges) / sizeof(targetChanges[0]);
    TargetChange points[capacity];
    portENTER_CRITICAL(&localHistoryLock);
    const uint32_t count = min(targetSequence, capacity);
    for (uint32_t i = 0; i < count; ++i) points[i] = targetChanges[(targetSequence - count + i) % capacity];
    portEXIT_CRITICAL(&localHistoryLock);
    TargetChange baseline{};
    for (uint32_t i = 0; i < count; ++i) {
        const auto &change = points[i];
        if (change.stamp < from) baseline = {from, change.value};
        else {
            if (baseline.stamp && change.stamp > from && !writer.target(baseline)) return false;
            baseline.stamp = 0;
            if (change.stamp <= until && !writer.target(change)) return false;
        }
    }
    return (!baseline.stamp || writer.target(baseline)) && writer.flush();
}

static esp_err_t localHistoryResponse(httpd_req_t *request) {
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    const time_t clock = time(nullptr);
    char header[128], target[12];
    formatHistoryValue(target, sizeof(target), temperatureTarget.load());
    if (clock < firstHistoryClock) {
        snprintf(header, sizeof(header), "{\"fin\":null,\"consigne\":%s,\"points\":[],\"consignes\":[]}", target);
        return httpd_resp_sendstr(request, header);
    }
    const uint32_t now = uint32_t(clock), from = now - historyWindowSeconds;
    snprintf(header, sizeof(header), "{\"fin\":%lu,\"consigne\":%s,\"points\":[", static_cast<unsigned long>(now), target);
    if (httpd_resp_sendstr_chunk(request, header) != ESP_OK) return ESP_FAIL;
    LocalHistoryWriter writer(request);
    if (!writeLocalTier(writer, historyHours, from, now - historyDay - 1) ||
        !writeLocalTier(writer, historyFiveMinutes, now - historyDay, now - historyHour - 1) ||
        !writeRecentMinutes(writer, now - historyHour, now) || !writer.flush()) return ESP_FAIL;
    if (httpd_resp_sendstr_chunk(request, "],\"consignes\":[") != ESP_OK) return ESP_FAIL;
    writer.newArray();
    if (!writeTargetChanges(writer, from, now) || httpd_resp_sendstr_chunk(request, "],\"alimentation_historique\":") != ESP_OK) return ESP_FAIL;
    char supply[320];formatSupplyHistory(supply, sizeof(supply));
    if (httpd_resp_sendstr_chunk(request, supply) != ESP_OK || httpd_resp_sendstr_chunk(request, "}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}
#endif
