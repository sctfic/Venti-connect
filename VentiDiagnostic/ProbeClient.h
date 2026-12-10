#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <cJSON.h>
#include <esp_attr.h>
#include <esp_http_client.h>
#include <limits>
#include <memory>
#include <new>
#include <nvs.h>
#include <time.h>
#include "JsonLimite.h"
#include "JsonFlux.h"

struct ProbeSettings {
    char host[96];
    char station[64];
};

struct ProbeReading {
    double insideTemperature = NAN;
    double outsideTemperature = NAN;
    double insideHumidity = NAN;
    double outsideHumidity = NAN;
    double irradiance = NAN;
    double dailyRain = NAN;
    uint64_t receivedMs = 0;
    char station[sizeof(ProbeSettings::station)]{};
};

static constexpr unsigned probeHourSeconds = 3600;
static constexpr unsigned probeHistoryHours = 72;
static constexpr unsigned probeForecastHours = 24;
static constexpr unsigned probeStepCount = 200;
static constexpr uint64_t probeIndoorFreshMs = 180000;
enum class MotorIndoorSource : uint8_t { Wireless, Wired, Probe };
static constexpr MotorIndoorSource motorIndoorOrders[6][3] = {
    {MotorIndoorSource::Wireless, MotorIndoorSource::Wired, MotorIndoorSource::Probe},
    {MotorIndoorSource::Wireless, MotorIndoorSource::Probe, MotorIndoorSource::Wired},
    {MotorIndoorSource::Wired, MotorIndoorSource::Wireless, MotorIndoorSource::Probe},
    {MotorIndoorSource::Wired, MotorIndoorSource::Probe, MotorIndoorSource::Wireless},
    {MotorIndoorSource::Probe, MotorIndoorSource::Wireless, MotorIndoorSource::Wired},
    {MotorIndoorSource::Probe, MotorIndoorSource::Wired, MotorIndoorSource::Wireless},
};
static std::atomic<uint8_t> motorIndoorPriority{0};
static constexpr unsigned probeSeriesPeriod = probeHourSeconds;
static constexpr int seasonalDecisionHour = 19;
static constexpr int seasonalDeadband = 60;  // Hundredths of a degree Celsius.
struct ProbeSeriesSensor {
    const char *key;
    unsigned historyHours;
};
static constexpr ProbeSeriesSensor probeSeriesSensors[] = {
    {"temperature:outTemp", probeHistoryHours}, {"temperature:inTemp", probeHistoryHours},
    {"humidity:outHumidity", probeHistoryHours}, {"humidity:inHumidity", probeHistoryHours},
    {"rain:rainFall", probeHistoryHours}, {"irradiance:solar", probeHistoryHours},
};
static constexpr size_t probeSeriesSensorCount = sizeof(probeSeriesSensors) / sizeof(probeSeriesSensors[0]);

struct ProbeSeriesReport {
    const char *status = "attente";
    int httpCode = 0;
    uint64_t checkedMs = 0;
    unsigned history[probeSeriesSensorCount]{};
    unsigned forecast[probeSeriesSensorCount]{};
};

struct ProbeChartPoint {
    uint32_t timestamp;
    int16_t values[probeSeriesSensorCount];
};

struct ProbeChart {
    ProbeChartPoint points[probeStepCount + 1];  // A grid can include both endpoints.
    size_t count;
    int16_t outsideMean;
    unsigned outsideCount;
    unsigned coveredDays;
    time_t anchor;
};

struct ProbeHistorySlot {
    uint32_t signature;
    ProbeChart chart;
};

struct RetainedProbeHistory {
    uint32_t signature;
    ProbeSettings source;
    uint32_t lastAttempt;
    unsigned selected;
    ProbeHistorySlot slots[2];
};

static constexpr uint32_t probeHistorySignature = 0x56505201;
static constexpr uint32_t probeChartSignature = 0x56504301;
static constexpr unsigned noProbeChart = 2;
RTC_NOINIT_ATTR static RetainedProbeHistory retainedProbe;
static unsigned probeChartSlot = noProbeChart;
static uint64_t probeChartLoadedMs;

enum class SeasonalMode : uint8_t { NoTarget, Unavailable, Heating, Cooling, Balanced };

static SeasonalMode seasonalMode(int16_t target, int16_t mean, unsigned days, bool fresh);

struct SeasonalDecision {
    time_t calculatedAt = 0;
    int16_t target = noHistoryValue, average = noHistoryValue;
    uint16_t count = 0;
    uint8_t days = 0;
    SeasonalMode mode = SeasonalMode::Unavailable;
};

struct SavedSeasonalDecision {
    ProbeSettings source;
    SeasonalDecision decision;
};

static SeasonalDecision currentSeason;

struct ProbeState {
    ProbeSettings settings{};
    ProbeReading reading;
    ProbeSeriesReport series;
    char station[sizeof(ProbeSettings::station)]{};
    const char *status = "desactive";
    unsigned generation = 0;
    int httpCode = 0;
};

static ProbeState probeState;
static portMUX_TYPE probeLock = portMUX_INITIALIZER_UNLOCKED;
static TaskHandle_t probeTask;
static unsigned probeStackAvailable() {
    return probeTask ? unsigned(uxTaskGetStackHighWaterMark(probeTask)) : 0;
}
static std::atomic<bool> probeBusy{false};
static constexpr size_t probeMaxJson = 32 * 1024;
static constexpr size_t probeSeriesMaxJson = 64 * 1024;
static constexpr unsigned probePeriodMs = 60000;

static bool sameProbeSource(const ProbeSettings &a, const ProbeSettings &b) {
    return memcmp(&a, &b, sizeof(a)) == 0;
}

static const ProbeChart *activeProbeChart() {
    return probeChartSlot < noProbeChart ? &retainedProbe.slots[probeChartSlot].chart : nullptr;
}

static void resetProbeHistory(const ProbeSettings &settings) {
    retainedProbe.signature = 0;
    __sync_synchronize();
    retainedProbe.source = settings;
    retainedProbe.lastAttempt = 0;
    retainedProbe.selected = probeChartSlot = noProbeChart;
    for (auto &slot : retainedProbe.slots) slot.signature = 0;
    probeChartLoadedMs = 0;
    __sync_synchronize();
    retainedProbe.signature = probeHistorySignature;
}

static void restoreProbeHistory() {
    const auto reason = esp_reset_reason();
    if (reason == ESP_RST_POWERON || reason == ESP_RST_BROWNOUT || reason == ESP_RST_UNKNOWN ||
        retainedProbe.signature != probeHistorySignature ||
        !sameProbeSource(retainedProbe.source, probeState.settings)) {
        resetProbeHistory(probeState.settings);
        return;
    }

    const unsigned selected = retainedProbe.selected;
    if (selected < noProbeChart) {
        const auto &slot = retainedProbe.slots[selected];
        if (slot.signature == probeChartSignature && slot.chart.anchor >= firstHistoryClock &&
            slot.chart.count && slot.chart.count <= probeStepCount + 1)
            probeChartSlot = selected;
    }
}

static void publishProbeHistory(const ProbeChart &chart, uint64_t loadedMs) {
    // Keep the previous slot intact until the new one has been fully copied.
    const unsigned next = probeChartSlot == 0 ? 1 : 0;
    auto &slot = retainedProbe.slots[next];
    slot.signature = 0;
    __sync_synchronize();
    slot.chart = chart;
    __sync_synchronize();
    slot.signature = probeChartSignature;
    __sync_synchronize();
    retainedProbe.selected = probeChartSlot = next;
    probeChartLoadedMs = loadedMs;
}

static constexpr bool probeIntervalElapsed(time_t now, time_t previous, unsigned period) {
    return !previous || (now >= previous && now - previous >= period);
}

static time_t seasonalCutoff(time_t now) {
    struct tm local{};
    if (now < firstHistoryClock || !localtime_r(&now, &local)) return 0;
    local.tm_hour = seasonalDecisionHour;
    local.tm_min = local.tm_sec = 0;
    local.tm_isdst = -1;
    const time_t cutoff = mktime(&local);
    return cutoff > 0 ? cutoff : 0;
}

static constexpr bool seasonalDecisionDue(time_t now, time_t cutoff, time_t previous) {
    return cutoff > 0 && now >= cutoff && previous < cutoff;
}

static bool reserveProbeAttempt(time_t anchor, unsigned revision) {
    portENTER_CRITICAL(&probeLock);
    const bool due = revision == probeState.generation &&
                     probeIntervalElapsed(anchor, retainedProbe.lastAttempt, probeSeriesPeriod);
    if (due) retainedProbe.lastAttempt = uint32_t(anchor);
    portEXIT_CRITICAL(&probeLock);
    return due;
}

static bool probeAsciiLetter(char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
}

static bool probeAsciiDigit(char character) {
    return character >= '0' && character <= '9';
}

static bool validateProbeStation(const char *id) {
    if (strlen(id) >= sizeof(ProbeSettings::station)) return false;
    for (const char *character = id; *character; ++character) {
        if (!probeAsciiLetter(*character) && !probeAsciiDigit(*character) &&
            *character != '_' && *character != '-') return false;
    }
    return true;
}

static bool validateProbeHost(const char *host) {
    if (strlen(host) >= sizeof(ProbeSettings::host)) return false;
    if (!*host) return true;
    size_t labelLength = 0;
    bool lastHyphen = false;
    const char *character = host;
    for (; *character && *character != ':'; ++character) {
        const char value = *character;
        if (value == '.') {
            if (!labelLength || lastHyphen) return false;
            labelLength = 0;
        } else {
            if (!probeAsciiLetter(value) && !probeAsciiDigit(value) && value != '-') return false;
            if ((!labelLength && value == '-') || ++labelLength > 63) return false;
        }
        lastHyphen = value == '-';
    }
    if (lastHyphen) return false;
    // Allow a final DNS dot, including before an explicit HTTP port.
    if (!labelLength && (character == host || character[-1] != '.')) return false;
    if (!*character) return true;
    unsigned port = 0;
    size_t digits = 0;
    while (*++character) {
        if (!probeAsciiDigit(*character) || ++digits > 5) return false;
        port = port * 10 + unsigned(*character - '0');
    }
    return port > 0 && port <= 65535;
}

static void loadProbeSettings() {
    strcpy(probeState.settings.host, "probe.lan");
    probeState.status = "attente";
    nvs_handle_t config;
    if (nvs_open("ventiprobe", NVS_READONLY, &config) != ESP_OK) return;
    ProbeSettings saved{};
    size_t length = sizeof(saved);
    const esp_err_t result = nvs_get_blob(config, "reglages", &saved, &length);
    nvs_close(config);
    if (result != ESP_OK || length != sizeof(saved) ||
        !memchr(saved.host, 0, sizeof(saved.host)) || !memchr(saved.station, 0, sizeof(saved.station)) ||
        !validateProbeHost(saved.host) || !validateProbeStation(saved.station)) return;
    probeState.settings = saved;
    probeState.status = *saved.host ? "attente" : "desactive";
}

static void loadTemperatureTarget() {
    nvs_handle_t config;
    if (nvs_open("ventiregul", NVS_READONLY, &config) != ESP_OK) return;
    int16_t saved;
    if (nvs_get_i16(config, "consigne", &saved) == ESP_OK && saved >= 0 && saved <= 500)
        temperatureTarget.store(saved * 10);
    uint8_t priority;
    if (nvs_get_u8(config, "priorite_int", &priority) == ESP_OK && priority < 6)
        motorIndoorPriority.store(priority);
    SavedSeasonalDecision record{};
    size_t size = sizeof(record);
    if (nvs_get_blob(config, "mode_jour", &record, &size) == ESP_OK && size == sizeof(record) &&
        sameProbeSource(record.source, probeState.settings) &&
        record.decision.calculatedAt >= firstHistoryClock &&
        record.decision.target >= 0 && record.decision.target <= 5000 && record.decision.days == 3 &&
        record.decision.average != noHistoryValue && record.decision.count > 0 &&
        record.decision.count <= probeStepCount + 1 &&
        record.decision.mode == seasonalMode(record.decision.target, record.decision.average, record.decision.days, true))
        currentSeason = record.decision;
    nvs_close(config);
}

using ProbeJson = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

enum class ProbeRequest { Stations, Conditions, History };

struct ProbeExchange {
    char url[416];
    char contentType[96];
    char encoding[32];
    char excerpt[1024];
    size_t kept, received;
    int status, length;
    bool complete, chunked;
    const char *result;
};

static ProbeExchange probeExchanges[3];

static esp_err_t probeExchangeResponse(httpd_req_t *request) {
    std::unique_ptr<ProbeExchange> exchange(new (std::nothrow) ProbeExchange);
    if (!exchange) return sendText(request, "503 Service Unavailable", "Diagnostic Probe momentanément indisponible.");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_type(request, "text/plain; charset=utf-8");
    const char *titles[] = {"Stations", "Mesures actuelles", "Historique et prévisions"};
    for (size_t i = 0; i < 3; ++i) {
        portENTER_CRITICAL(&probeLock);
        *exchange = probeExchanges[i];
        portEXIT_CRITICAL(&probeLock);
        char part[352];
        snprintf(part, sizeof(part), "\n=== %s ===\n", titles[i]);
        if (httpd_resp_sendstr_chunk(request, part) != ESP_OK) return ESP_FAIL;
        if (!*exchange->url) {
            if (httpd_resp_sendstr_chunk(request, "Aucune requête depuis le démarrage.\n") != ESP_OK) return ESP_FAIL;
            continue;
        }
        if (httpd_resp_sendstr_chunk(request, "GET ") != ESP_OK ||
            httpd_resp_sendstr_chunk(request, exchange->url) != ESP_OK ||
            httpd_resp_sendstr_chunk(request, "\nAccept: application/json\nAccept-Encoding: identity\n") != ESP_OK)
            return ESP_FAIL;
        snprintf(part, sizeof(part), "\nHTTP %d · %s\nContent-Type: %s\nContent-Encoding: %s\n"
                 "Content-Length: %d\nChunked: %s\nCorps: %u octets lus, %u affichés (%s)\n\n",
                 exchange->status, exchange->result, exchange->contentType, exchange->encoding,
                 exchange->length, exchange->chunked ? "oui" : "non", unsigned(exchange->received),
                 unsigned(exchange->kept), exchange->complete && exchange->kept == exchange->received
                 ? "complet" : "aperçu");
        if (httpd_resp_sendstr_chunk(request, part) != ESP_OK ||
            (exchange->kept && httpd_resp_send_chunk(request, exchange->excerpt, exchange->kept) != ESP_OK) ||
            httpd_resp_sendstr_chunk(request, "\n") != ESP_OK) return ESP_FAIL;
    }
    return httpd_resp_send_chunk(request, nullptr, 0);
}

class ProbeHttpBody {
    esp_http_client_handle_t client = nullptr;
    int64_t deadline = 0;
    const char *&fault;
    const size_t maxBytes;
    size_t received = 0;
    int length = -1;
    ProbeExchange &exchange;

    static esp_err_t onEvent(esp_http_client_event_t *event) {
        if (event->event_id != HTTP_EVENT_ON_HEADER) return ESP_OK;
        auto &trace = *static_cast<ProbeExchange *>(event->user_data);
        portENTER_CRITICAL(&probeLock);
        if (!strcasecmp(event->header_key, "Content-Type"))
            strlcpy(trace.contentType, event->header_value, sizeof(trace.contentType));
        if (!strcasecmp(event->header_key, "Content-Encoding"))
            strlcpy(trace.encoding, event->header_value, sizeof(trace.encoding));
        portEXIT_CRITICAL(&probeLock);
        return ESP_OK;
    }
public:
    bool available = false;

    ProbeHttpBody(const char *host, const char *path, int &status, const char *&fault,
                  ProbeRequest kind, size_t maxBytes = probeMaxJson)
        : fault(fault), maxBytes(maxBytes), exchange(probeExchanges[unsigned(kind)]) {
        status = 0;
        fault = "connexion";
        char url[416];
        const int urlSize = snprintf(url, sizeof(url), "http://%s%s", host, path);
        if (urlSize < 0 || size_t(urlSize) >= sizeof(url)) return;
        portENTER_CRITICAL(&probeLock);
        exchange = {};
        strcpy(exchange.url, url);
        exchange.length = -1;
        exchange.result = "en cours";
        portEXIT_CRITICAL(&probeLock);
        esp_http_client_config_t config{};
        config.url = url;
        config.method = HTTP_METHOD_GET;
        config.timeout_ms = 6000;
        config.disable_auto_redirect = true;
        config.event_handler = onEvent;
        config.user_data = &exchange;
        client = esp_http_client_init(&config);
        if (!client) return;
        esp_http_client_set_header(client, "Accept", "application/json");
        esp_http_client_set_header(client, "Accept-Encoding", "identity");
        if (esp_http_client_open(client, 0) != ESP_OK) return;
        length = esp_http_client_fetch_headers(client);
        status = esp_http_client_get_status_code(client);
        const bool chunked = esp_http_client_is_chunked_response(client);
        portENTER_CRITICAL(&probeLock);
        exchange.status = status;
        exchange.length = length;
        exchange.chunked = chunked;
        portEXIT_CRITICAL(&probeLock);
        if (length < 0) return;
        deadline = esp_timer_get_time() + 12000000;
        if (status != 200) {
            char sample[256];
            read(sample, sizeof(sample));
            fault = "http";
        }
        else if (size_t(length) > maxBytes) fault = "taille";
        else {
            available = true;
        }
    }

    ~ProbeHttpBody() {
        const bool complete = client && esp_http_client_is_complete_data_received(client);
        portENTER_CRITICAL(&probeLock);
        exchange.complete = complete;
        exchange.result = fault ? fault : "ok";
        portEXIT_CRITICAL(&probeLock);
        if (client) esp_http_client_cleanup(client);
    }

    size_t bodyLimit() const { return length > 0 ? size_t(length) : maxBytes + 1; }

    int read(char *buffer, size_t capacity) {
        // The HTTP client's header read can already have buffered body bytes.
        if (length > 0 && received == size_t(length)) {
            if (esp_http_client_is_complete_data_received(client)) return 0;
            fault = "transfert";
            return -1;
        }
        if (esp_timer_get_time() >= deadline) {
            fault = "transfert";
            return -1;
        }
        const int count = esp_http_client_read(client, buffer, min(capacity, maxBytes + 1 - received));
        if (count <= 0) {
            if (count == 0 && esp_http_client_is_complete_data_received(client)) return 0;
            fault = "transfert";
            return -1;
        }
        received += size_t(count);
        portENTER_CRITICAL(&probeLock);
        const size_t keep = min(size_t(count), sizeof(exchange.excerpt) - exchange.kept);
        memcpy(exchange.excerpt + exchange.kept, buffer, keep);
        exchange.kept += keep;
        exchange.received = received;
        portEXIT_CRITICAL(&probeLock);
        if (received > maxBytes) {
            fault = "taille";
            return -1;
        }
        return count;
    }
};

static ProbeJson fetchProbeJson(const char *host, const char *path, int &status, const char *&fault) {
    ProbeJson result(nullptr, cJSON_Delete);
    ProbeHttpBody stream(host, path, status, fault, ProbeRequest::Stations);
    if (!stream.available) return result;
    const size_t limit = stream.bodyLimit();
    std::unique_ptr<char[]> body(new (std::nothrow) char[limit + 1]);
    if (!body) {
        fault = "memoire";
        return result;
    }
    size_t used = 0;
    while (used < limit) {
        const int count = stream.read(body.get() + used, min(size_t(1024), limit - used));
        if (count < 0) return result;
        if (count == 0) break;
        used += size_t(count);
    }
    if (used == limit && stream.read(body.get() + used, 1) != 0) return result;
    fault = "reponse";
    body[used] = '\0';
    if (used && !memchr(body.get(), 0, used) && jsonDepthAtMost(body.get(), used, 12))
        result.reset(cJSON_ParseWithLengthOpts(body.get(), used + 1, nullptr, true));
    if (!cJSON_IsObject(result.get()) ||
        !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(result.get(), "success"))) result.reset();
    else fault = nullptr;
    return result;
}

static const char *decodeProbeStation(const cJSON *response, char *station) {
    const cJSON *stations = cJSON_GetObjectItemCaseSensitive(response, "stations");
    if (!cJSON_IsArray(stations)) return "reponse";
    const int count = cJSON_GetArraySize(stations);
    if (count != 1) return count ? "stations_multiples" : "station_absente";
    const auto id = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(stations, 0), "id"));
    if (!id || !*id || !validateProbeStation(id)) return "station_absente";
    strcpy(station, id);
    return nullptr;
}

struct ProbeStationList {
    char host[sizeof(ProbeSettings::host)]{};
    const char *status = "attente";
    unsigned revision = 0, count = 0;
    uint64_t checkedMs = 0;
    char ids[16][sizeof(ProbeSettings::station)]{};
};
static ProbeStationList probeStationList;

static void fetchRequestedProbeStations() {
    portENTER_CRITICAL(&probeLock);
    auto list = probeStationList;
    portEXIT_CRITICAL(&probeLock);
    if (!*list.host || list.checkedMs || firmwareMaintenance) return;

    int http = 0;
    const char *fault = nullptr;
    const auto response = fetchProbeJson(list.host, "/api/stations", http, fault);
    if (response) {
        const auto *stations = cJSON_GetObjectItemCaseSensitive(response.get(), "stations");
        fault = cJSON_IsArray(stations) ? nullptr : "reponse";
        const cJSON *entry;
        if (!fault) cJSON_ArrayForEach(entry, stations) {
            const char *id = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "id"));
            if (!id || !*id || !validateProbeStation(id)) continue;
            if (list.count == sizeof(list.ids) / sizeof(list.ids[0])) {
                fault = "partiel";
                break;
            }
            strcpy(list.ids[list.count++], id);
        }
    }
    list.status = fault ? fault : list.count ? "ok" : "station_absente";
    list.checkedMs = esp_timer_get_time() / 1000;
    portENTER_CRITICAL(&probeLock);
    if (list.revision == probeStationList.revision) probeStationList = list;
    portEXIT_CRITICAL(&probeLock);
}

static esp_err_t probeStationsResponse(httpd_req_t *request) {
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    char host[sizeof(ProbeSettings::host)];
    if (request->content_len || httpd_req_get_hdr_value_str(request, "X-Venti-Probe-Host", host, sizeof(host)) != ESP_OK ||
        !*host || !validateProbeHost(host))
        return sendText(request, "400 Bad Request", "Nom DNS ou port Probe invalide.");
    if (!probeTask) return sendText(request, "503 Service Unavailable", "Lecture des stations indisponible.");
    const uint64_t now = esp_timer_get_time() / 1000;
    portENTER_CRITICAL(&probeLock);
    const bool requestList = strcmp(probeStationList.host, host) ||
                             (probeStationList.checkedMs && now - probeStationList.checkedMs >= 60000);
    if (requestList) {
        strcpy(probeStationList.host, host);
        ++probeStationList.revision;
        probeStationList.status = "attente";
        probeStationList.count = 0;
        probeStationList.checkedMs = 0;
    }
    const auto list = probeStationList;
    portEXIT_CRITICAL(&probeLock);
    if (requestList) xTaskNotifyGive(probeTask);

    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    char part[96];
    snprintf(part, sizeof(part), "{\"etat\":\"%s\",\"stations\":[", list.status);
    if (httpd_resp_sendstr_chunk(request, part) != ESP_OK) return ESP_FAIL;
    for (unsigned i = 0; i < list.count; ++i) {
        snprintf(part, sizeof(part), "%s\"%s\"", i ? "," : "", list.ids[i]);
        if (httpd_resp_sendstr_chunk(request, part) != ESP_OK) return ESP_FAIL;
    }
    if (httpd_resp_sendstr_chunk(request, "]}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}

enum class ProbeQuantity { Temperature, Humidity, Irradiance, Rain };

static double probeWeatherValue(double value, const char *unit, ProbeQuantity quantity) {
    if (!std::isfinite(value)) return NAN;
    switch (quantity) {
        case ProbeQuantity::Temperature:
            if (strcmp(unit, "K") == 0) value -= 273.15;
            else if (strcmp(unit, "\xC2\xB0" "F") == 0) value = (value - 32) * 5 / 9;
            else if (strcmp(unit, "\xC2\xB0" "C") != 0) return NAN;
            return value >= -100 && value <= 80 ? value : NAN;
        case ProbeQuantity::Humidity:
            return strcmp(unit, "%") == 0 && value >= 0 && value <= 100 ? value : NAN;
        case ProbeQuantity::Irradiance:
            return value >= 0 && (strcmp(unit, "w/m\xC2\xB2") == 0 || strcmp(unit, "W/m\xC2\xB2") == 0) ? value : NAN;
        case ProbeQuantity::Rain:
            return strcmp(unit, "mm") == 0 && value >= 0 ? value : NAN;
    }
    return NAN;
}

static time_t probeUtcTimestamp(const char *text) {
    if (!text) return 0;
    struct tm calendar{};
    const char *end = strptime(text, "%Y-%m-%dT%H:%M:%S", &calendar);
    if (!end || end - text != 19 || calendar.tm_year < 120) return 0;
    if (*end == '.') {
        if (!probeAsciiDigit(*++end)) return 0;
        while (probeAsciiDigit(*end)) ++end;
    }
    if (strcmp(end, "Z") != 0) return 0;
    // Probe timestamps are UTC. The system's local time zone is used for scheduling only.
    static constexpr unsigned monthStart[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    const auto leapDaysThrough = [](int year) { return year / 4 - year / 100 + year / 400; };
    const int year = calendar.tm_year + 1900;
    if (calendar.tm_mon < 0 || calendar.tm_mon >= 12) return 0;
    const int leap = calendar.tm_mon >= 2 ? leapDaysThrough(year) - leapDaysThrough(year - 1) : 0;
    const int64_t days = (year - 1970) * 365LL + leapDaysThrough(year - 1) - leapDaysThrough(1969) +
                         monthStart[calendar.tm_mon] + leap + calendar.tm_mday - 1;
    const int64_t seconds = days * 86400 + calendar.tm_hour * 3600 + calendar.tm_min * 60 + calendar.tm_sec;
    if (seconds <= 0 || seconds > std::numeric_limits<time_t>::max()) return 0;
    const time_t stamp = static_cast<time_t>(seconds);
    char normalized[21];
    return gmtime_r(&stamp, &calendar) &&
           strftime(normalized, sizeof(normalized), "%Y-%m-%dT%H:%M:%S", &calendar) == 19 &&
           strncmp(normalized, text, 19) == 0 ? stamp : 0;
}

static const char *decodeProbeWeather(JsonStream &json, const char *station, ProbeReading &reading, time_t &latest) {
    struct WeatherField {
        const char *legacyKey;
        double ProbeReading::*destination;
        ProbeQuantity quantity;
    };
    static constexpr WeatherField fields[] = {
        {"outTemp", &ProbeReading::outsideTemperature, ProbeQuantity::Temperature},
        {"inTemp", &ProbeReading::insideTemperature, ProbeQuantity::Temperature},
        {"outHumidity", &ProbeReading::outsideHumidity, ProbeQuantity::Humidity},
        {"inHumidity", &ProbeReading::insideHumidity, ProbeQuantity::Humidity},
        {"dayRain", &ProbeReading::dailyRain, ProbeQuantity::Rain},
        {"solar", &ProbeReading::irradiance, ProbeQuantity::Irradiance},
    };
    static_assert(sizeof(fields) / sizeof(fields[0]) == probeSeriesSensorCount, "Probe fields");
    bool canonicalSeen[probeSeriesSensorCount]{};
    bool success = false;
    char reported[sizeof(ProbeSettings::station)]{};
    const bool valid = json.begin() && json.object([&](const char *key) {
        if (!strcmp(key, "success")) return json.truth(success);
        if (!strcmp(key, "stationId")) return json.string(reported, sizeof(reported));
        if (strcmp(key, "data") || json.token() != '{') return json.skip(1);
        return json.object([&](const char *sensor) {
            for (size_t i = 0; i < probeSeriesSensorCount; ++i) {
                const bool canonical = !strcmp(sensor, probeSeriesSensors[i].key);
                if (!canonical && strcmp(sensor, fields[i].legacyKey)) continue;
                if (canonicalSeen[i]) return json.skip(2);
                canonicalSeen[i] = canonical;
                double value = NAN;
                char unit[16]{}, stamp[40]{};
                const bool parsed = json.token() == '{' ? json.object([&](const char *name) {
                    const int token = json.token();
                    if (!strcmp(name, "Value") && (token == '-' || (token >= '0' && token <= '9')))
                        return json.number(&value);
                    if (token == '"' && !strcmp(name, "Unit")) return json.string(unit, sizeof(unit));
                    if (token == '"' && canonical && !strcmp(name, "d")) return json.string(stamp, sizeof(stamp));
                    return json.skip(3);
                }) : json.skip(2);
                if (!parsed) return false;
                reading.*(fields[i].destination) = probeWeatherValue(value, unit, fields[i].quantity);
                latest = max(latest, probeUtcTimestamp(stamp));
                return true;
            }
            return json.skip(2);
        });
    });
    if (!valid || !json.finished() || !success || strcmp(reported, station)) return "reponse";
    for (const auto &field : fields)
        if (std::isfinite(reading.*(field.destination))) return nullptr;
    return "mesures_absentes";
}

static bool probeSeriesPath(char *path, size_t capacity, const char *station, time_t anchor) {
    const time_t first = anchor - probeHistoryHours * probeHourSeconds;
    const time_t last = anchor + probeForecastHours * probeHourSeconds;
    struct tm calendar{};
    char from[21], to[21];
    if (!gmtime_r(&first, &calendar) || !strftime(from, sizeof(from), "%Y-%m-%dT%H:%M:%SZ", &calendar) ||
        !gmtime_r(&last, &calendar) || !strftime(to, sizeof(to), "%Y-%m-%dT%H:%M:%SZ", &calendar)) return false;
    int used = snprintf(path, capacity, "/query/%s/Raws/", station);
    for (size_t i = 0; i < probeSeriesSensorCount; ++i) {
        if (used < 0 || size_t(used) >= capacity) return false;
        const int written = snprintf(path + used, capacity - used, "%s%s", i ? "," : "", probeSeriesSensors[i].key);
        if (written < 0) return false;
        used += written;
    }
    if (used < 0 || size_t(used) >= capacity) return false;
    const int written = snprintf(path + used, capacity - used, "?startDate=%s&endDate=%s&stepCount=%u",
                                 from, to, probeStepCount);
    return written >= 0 && size_t(written) < capacity - used;
}

static bool readProbePoint(JsonStream &json, time_t &stamp, double (&values)[probeSeriesSensorCount]) {
    if (json.token() != '{') return json.skip(2);

    unsigned seen = 0;
    bool dateSeen = false;
    return json.object([&](const char *key) {
        if (!dateSeen && !strcmp(key, "d")) {
            dateSeen = true;
            if (json.token() != '"') return json.skip(3);
            char date[48];
            if (!json.string(date, sizeof(date))) return false;
            stamp = probeUtcTimestamp(date);
            return true;
        }
        for (size_t i = 0; i < probeSeriesSensorCount; ++i) {
            if (strcmp(key, probeSeriesSensors[i].key)) continue;
            const unsigned bit = 1U << i;
            if (seen & bit) break;
            seen |= bit;
            const int c = json.token();
            if (c == '-' || (c >= '0' && c <= '9')) return json.number(&values[i]);
            break;
        }
        return json.skip(3);
    });
}

static bool decodeProbeSeries(JsonStream &json, const char *station, time_t anchor,
                              ProbeSeriesReport &report, ProbeChart &chart) {
    const time_t first = anchor - historyWindowSeconds;
    const time_t forecastEnd = anchor + probeForecastHours * probeHourSeconds;
    time_t latestForecast[probeSeriesSensorCount]{};
    double outsideSum = 0;
    unsigned coverage = 0;
    ProbeSeriesReport counts;
    bool success = false, successSeen = false, stationMatches = false, metadataSeen = false, dataSeen = false;
    bool hasHistory = false, overflow = false;

    auto row = [&] {
        time_t stamp = 0;
        double values[probeSeriesSensorCount];
        for (auto &value : values) value = NAN;
        if (!readProbePoint(json, stamp, values)) return false;
        if (stamp < first || stamp > forecastEnd) return true;

        ProbeChartPoint point{static_cast<uint32_t>(stamp), {}};
        bool any = false;
        const bool room = chart.count < sizeof(chart.points) / sizeof(chart.points[0]);
        for (size_t i = 0; i < probeSeriesSensorCount; ++i) {
            double value = values[i];
            if (std::isfinite(value)) {
                if (stamp > anchor) {
                    ++counts.forecast[i];
                    latestForecast[i] = max(latestForecast[i], stamp);
                } else if (stamp >= anchor - probeSeriesSensors[i].historyHours * probeHourSeconds) {
                    ++counts.history[i];
                }
            }
            if (i < 2) value -= 273.15;
            const bool valid = std::isfinite(value) && (i < 2 ? value >= -100 && value <= 80 : value >= 0) &&
                               (i != 2 && i != 3 ? true : value <= 100);
            point.values[i] = valid ? historyValue(value, i == 5 ? 10 : 100) : noHistoryValue;
            any = any || point.values[i] != noHistoryValue;
            if (room && i == 0 && stamp <= anchor && point.values[i] != noHistoryValue) {
                outsideSum += value;
                ++chart.outsideCount;
                coverage |= 1U << min(2U, unsigned(anchor - stamp) / (24 * probeHourSeconds));
            }
        }
        if (any && room) {
            chart.points[chart.count++] = point;
            hasHistory = hasHistory || stamp <= anchor;
        } else if (any) overflow = true;
        return true;
    };

    const bool valid = json.begin() && json.object([&](const char *key) {
        if (!successSeen && !strcmp(key, "success")) {
            successSeen = true;
            return json.truth(success);
        }
        if (!metadataSeen && !strcmp(key, "metadata")) {
            metadataSeen = true;
            bool stationSeen = false;
            return json.object([&](const char *name) {
                if (stationSeen || strcmp(name, "stationId")) return json.skip(2);
                stationSeen = true;
                char id[sizeof(ProbeSettings::station)];
                if (!json.string(id, sizeof(id))) return false;
                stationMatches = strcmp(id, station) == 0;
                return true;
            });
        }
        if (!dataSeen && !strcmp(key, "data")) {
            dataSeen = true;
            return json.array(row);
        }
        return json.skip(1);
    });
    if (!valid || !json.finished() || !success || !stationMatches || !dataSeen) return false;
    if (overflow) {
        report.status = "taille";
        return false;
    }

    bool missing = false;
    for (size_t i = 0; i < probeSeriesSensorCount; ++i) {
        report.history[i] = counts.history[i];
        report.forecast[i] = counts.forecast[i];
        missing = missing || latestForecast[i] < forecastEnd - probeHourSeconds || !counts.history[i];
    }
    report.status = hasHistory ? (missing ? "partiel" : "ok") : "mesures_absentes";
    chart.anchor = anchor;
    chart.outsideMean = chart.outsideCount ? historyValue(outsideSum / chart.outsideCount) : noHistoryValue;
    chart.coveredDays = (coverage & 1) + ((coverage >> 1) & 1) + ((coverage >> 2) & 1);
    return hasHistory;
}

static void collectProbeSeries(const ProbeSettings &settings, const char *station, time_t anchor, unsigned revision) {
    ProbeSeriesReport report;
    report.status = "reponse";
    std::unique_ptr<ProbeChart> chart;
    char path[300];
    if (probeSeriesPath(path, sizeof(path), station, anchor)) {
        ProbeHttpBody body(settings.host, path, report.httpCode, report.status, ProbeRequest::History, probeSeriesMaxJson);
        if (body.available) {
            chart.reset(new (std::nothrow) ProbeChart{});
            if (!chart) report.status = "memoire";
            else {
                report.status = "reponse";
                JsonStream json([](void *source, char *bytes, size_t count) {
                    return static_cast<ProbeHttpBody *>(source)->read(bytes, count);
                }, &body);
                if (!decodeProbeSeries(json, station, anchor, report, *chart)) chart.reset();
            }
        }
    }
    report.checkedMs = esp_timer_get_time() / 1000;
    portENTER_CRITICAL(&probeLock);
    if (revision == probeState.generation) {
        probeState.series = report;
        if (chart) publishProbeHistory(*chart, report.checkedMs);
    }
    portEXIT_CRITICAL(&probeLock);
}

static void updateSeasonalDecision(time_t anchor, const ProbeSettings &source, unsigned revision);

static TickType_t pollProbe(char *station, unsigned &generation, int64_t &nextSeriesUs) {
    portENTER_CRITICAL(&probeLock);
    const auto settings = probeState.settings;
    const unsigned revision = probeState.generation;
    portEXIT_CRITICAL(&probeLock);
    if (revision != generation || *settings.station) {
        if (revision != generation) nextSeriesUs = 0;
        generation = revision;
        strcpy(station, settings.station);
    }
    if (!*settings.host) return portMAX_DELAY;
    const time_t beforePoll = time(nullptr);
    if (!firmwareMaintenance && beforePoll >= firstHistoryClock)
        updateSeasonalDecision(beforePoll, settings, revision);
    int httpCode = 0;
    const char *fault = nullptr;
    ProbeReading reading;
    time_t observation = 0;
    const bool wifi = WiFi.status() == WL_CONNECTED;
    if (!wifi) fault = "wifi";
    if (!fault && !firmwareMaintenance && !*station) {
        const auto response = fetchProbeJson(settings.host, "/api/stations", httpCode, fault);
        if (response) fault = decodeProbeStation(response.get(), station);
    }
    if (firmwareMaintenance) return portMAX_DELAY;
    if (!fault) {
        char path[104];
        snprintf(path, sizeof(path), "/api/station/%s/current-conditions", station);
        ProbeHttpBody body(settings.host, path, httpCode, fault, ProbeRequest::Conditions);
        if (body.available) {
            fault = "reponse";
            JsonStream json([](void *source, char *bytes, size_t count) {
                return static_cast<ProbeHttpBody *>(source)->read(bytes, count);
            }, &body);
            const auto *result = decodeProbeWeather(json, station, reading, observation);
            if (fault == nullptr || !strcmp(fault, "reponse")) fault = result;
        }
        if (!fault) {
            reading.receivedMs = esp_timer_get_time() / 1000;
            strcpy(reading.station, station);
        }
    }
    portENTER_CRITICAL(&probeLock);
    if (revision == probeState.generation) {
        probeState.status = fault ? fault : "ok";
        probeState.httpCode = httpCode;
        strcpy(probeState.station, station);
        if (!fault) probeState.reading = reading;
    }
    portEXIT_CRITICAL(&probeLock);
    if (httpCode == 404 && !*settings.station) station[0] = '\0';
    const int64_t nowUs = esp_timer_get_time();
    const time_t clock = time(nullptr);
    const time_t anchor = clock >= firstHistoryClock ? clock : observation;
    if (!firmwareMaintenance && wifi && *station && anchor >= firstHistoryClock &&
        nowUs >= nextSeriesUs && reserveProbeAttempt(anchor, revision)) {
        nextSeriesUs = nowUs + int64_t(probeSeriesPeriod) * 1000000;
        collectProbeSeries(settings, station, anchor, revision);
    }
    if (!firmwareMaintenance && anchor >= firstHistoryClock) updateSeasonalDecision(anchor, settings, revision);
    const unsigned delayMs = wifi ? probePeriodMs : 10000;
    const time_t afterPoll = time(nullptr);
    const time_t cutoff = seasonalCutoff(afterPoll);
    const time_t secondsUntilCutoff = cutoff - afterPoll;
    return pdMS_TO_TICKS(secondsUntilCutoff > 0 && secondsUntilCutoff <= delayMs / 1000
                       ? unsigned(secondsUntilCutoff) * 1000 : delayMs);
}

static void probeWorker(void *) {
    char station[sizeof(ProbeSettings::station)]{};
    unsigned generation = 0;
    int64_t nextSeriesUs = 0;
    for (;;) {
        probeBusy = true;
        // Test the maintenance flag after setting probeBusy, so OTA can safely wait for idle.
        if (!firmwareMaintenance && !bluetoothStarting) fetchRequestedProbeStations();
        const TickType_t period = firmwareMaintenance || bluetoothStarting
                                  ? portMAX_DELAY : pollProbe(station, generation, nextSeriesUs);
        probeBusy = false;
        ulTaskNotifyTake(pdTRUE, period);
    }
}

static esp_err_t saveProbeSettings(httpd_req_t *request) {
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    char body[224];
    if (!headerEquals(request, "Content-Type", "application/json") ||
        !request->content_len || request->content_len >= sizeof(body))
        return sendText(request, "400 Bad Request", "Réglage Probe invalide.");
    size_t used = 0;
    while (used < request->content_len) {
        const int count = httpd_req_recv(request, body + used, request->content_len - used);
        if (count <= 0) return ESP_FAIL;
        used += size_t(count);
    }
    body[used] = '\0';
    if (memchr(body, 0, used) || !jsonDepthAtMost(body, used, 3))
        return sendText(request, "400 Bad Request", "Réglage Probe invalide.");
    ProbeJson parsed(cJSON_ParseWithLengthOpts(body, used + 1, nullptr, true), cJSON_Delete);
    const char *host = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(parsed.get(), "host"));
    const char *station = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(parsed.get(), "station"));
    if (!host || !station || !validateProbeHost(host) || !validateProbeStation(station))
        return sendText(request, "400 Bad Request", "Vérifie le nom DNS, le port ou l’identifiant de station.");
    ProbeSettings saved{};
    strcpy(saved.host, host);
    strcpy(saved.station, station);
    portENTER_CRITICAL(&probeLock);
    const bool unchanged = strcmp(host, probeState.settings.host) == 0 &&
                           strcmp(station, probeState.settings.station) == 0;
    portEXIT_CRITICAL(&probeLock);
    if (!unchanged) {
        nvs_handle_t config;
        esp_err_t result = nvs_open("ventiprobe", NVS_READWRITE, &config);
        if (result == ESP_OK) {
            result = nvs_set_blob(config, "reglages", &saved, sizeof(saved));
            if (result == ESP_OK) result = nvs_commit(config);
            nvs_close(config);
        }
        if (result != ESP_OK)
            return sendText(request, "500 Internal Server Error", "Impossible d’enregistrer le réglage Probe.");
        portENTER_CRITICAL(&probeLock);
        probeState.settings = saved;
        probeState.reading = ProbeReading{};
        probeState.series = ProbeSeriesReport{};
        resetProbeHistory(saved);
        currentSeason = {};
        probeState.station[0] = '\0';
        probeState.httpCode = 0;
        probeState.status = *host ? "attente" : "desactive";
        ++probeState.generation;
        portEXIT_CRITICAL(&probeLock);
    }
    if (probeTask) xTaskNotifyGive(probeTask);
    return sendText(request, "200 OK", *host ? "Réglage Probe enregistré." : "Connexion Probe désactivée.");
}

static esp_err_t saveTemperatureTarget(httpd_req_t *request) {
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    char body[64];
    if (!headerEquals(request, "Content-Type", "application/json") || !request->content_len ||
        request->content_len >= sizeof(body))
        return sendText(request, "400 Bad Request", "Indique une consigne entre 0 et 50 °C.");
    size_t used = 0;
    while (used < request->content_len) {
        const int count = httpd_req_recv(request, body + used, request->content_len - used);
        if (count <= 0) return ESP_FAIL;
        used += size_t(count);
    }
    body[used] = '\0';
    if (memchr(body, 0, used) || !jsonDepthAtMost(body, used, 2))
        return sendText(request, "400 Bad Request", "Consigne invalide.");
    ProbeJson parsed(cJSON_ParseWithLengthOpts(body, used + 1, nullptr, true), cJSON_Delete);
    const double target = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(parsed.get(), "temperature_C"));
    if (!std::isfinite(target) || target < 0 || target > 50)
        return sendText(request, "400 Bad Request", "Indique une consigne entre 0 et 50 °C.");
    const int16_t tenths = lround(target * 10);
    if (temperatureTarget.load() != tenths * 10) {
        nvs_handle_t config;
        esp_err_t result = nvs_open("ventiregul", NVS_READWRITE, &config);
        if (result == ESP_OK) {
            result = nvs_set_i16(config, "consigne", tenths);
            if (result == ESP_OK) result = nvs_commit(config);
            nvs_close(config);
        }
        if (result != ESP_OK) return sendText(request, "500 Internal Server Error", "Impossible d’enregistrer la consigne.");
        temperatureTarget.store(tenths * 10);
        recordLocalTarget();
        if (probeTask) xTaskNotifyGive(probeTask);
    }
    return sendText(request, "200 OK", "Consigne enregistrée.");
}

static esp_err_t saveIndoorPriority(httpd_req_t *request) {
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    char field[4];
    if (request->content_len || httpd_req_get_hdr_value_str(request, "X-Venti-Indoor-Priority", field, sizeof(field)) != ESP_OK ||
        field[0] < '0' || field[0] > '5' || field[1])
        return sendText(request, "400 Bad Request", "Ordre de priorité invalide.");
    const uint8_t priority = field[0] - '0';
    if (priority != motorIndoorPriority.load()) {
        nvs_handle_t config;
        esp_err_t result = nvs_open("ventiregul", NVS_READWRITE, &config);
        if (result == ESP_OK) {
            result = nvs_set_u8(config, "priorite_int", priority);
            if (result == ESP_OK) result = nvs_commit(config);
            nvs_close(config);
        }
        if (result != ESP_OK)
            return sendText(request, "500 Internal Server Error", "Impossible d’enregistrer la priorité.");
        motorIndoorPriority.store(priority);
    }
    return sendText(request, "200 OK", "Priorité enregistrée.");
}

static SeasonalMode seasonalMode(int16_t target, int16_t mean, unsigned days, bool fresh) {
    if (target == noHistoryValue) return SeasonalMode::NoTarget;
    if (mean == noHistoryValue || days < 3 || !fresh) return SeasonalMode::Unavailable;
    const int delta = int(mean) - target;
    if (delta > seasonalDeadband) return SeasonalMode::Cooling;
    if (delta < -seasonalDeadband) return SeasonalMode::Heating;
    return SeasonalMode::Balanced;
}

static bool probeHistoryFresh(const ProbeChart *chart, time_t clock, uint64_t nowMs) {
    if (!chart) return false;
    constexpr unsigned maxAge = 3 * probeSeriesPeriod;
    if (clock >= firstHistoryClock)
        return clock >= chart->anchor && clock - chart->anchor <= maxAge;
    return probeChartLoadedMs && nowMs - probeChartLoadedMs <= uint64_t(maxAge) * 1000;
}

static void updateSeasonalDecision(time_t anchor, const ProbeSettings &source, unsigned revision) {
    const int16_t target = temperatureTarget.load();
    if (target == noHistoryValue) return;
    const time_t clock = time(nullptr);
    const time_t evaluatedAt = clock >= firstHistoryClock ? clock : anchor;
    const time_t cutoff = seasonalCutoff(evaluatedAt);
    if (evaluatedAt < cutoff || !cutoff) return;
    const uint64_t nowMs = esp_timer_get_time() / 1000;
    SavedSeasonalDecision record{};

    portENTER_CRITICAL(&probeLock);
    const auto *chart = activeProbeChart();
    if (revision == probeState.generation &&
        seasonalDecisionDue(evaluatedAt, cutoff, currentSeason.calculatedAt) &&
        probeHistoryFresh(chart, clock, nowMs)) {
        const auto mode = seasonalMode(target, chart->outsideMean, chart->coveredDays, true);
        if (mode != SeasonalMode::Unavailable) {
            record.source = source;
            auto &decision = record.decision;
            decision.calculatedAt = evaluatedAt;
            decision.target = target;
            decision.average = chart->outsideMean;
            decision.count = chart->outsideCount;
            decision.days = chart->coveredDays;
            decision.mode = mode;
        }
    }
    portEXIT_CRITICAL(&probeLock);
    if (!record.decision.calculatedAt) return;

    nvs_handle_t config;
    esp_err_t result = nvs_open("ventiregul", NVS_READWRITE, &config);
    if (result == ESP_OK) {
        result = nvs_set_blob(config, "mode_jour", &record, sizeof(record));
        if (result == ESP_OK) result = nvs_commit(config);
        nvs_close(config);
    }
    if (result != ESP_OK) Serial.printf("Mode saisonnier : sauvegarde NVS impossible (%d)\n", int(result));
    portENTER_CRITICAL(&probeLock);
    if (revision == probeState.generation) currentSeason = record.decision;
    portEXIT_CRITICAL(&probeLock);
}

static const char *modeName(SeasonalMode mode) {
    switch (mode) {
        case SeasonalMode::Heating: return "chauffage";
        case SeasonalMode::Cooling: return "rafraichissement";
        case SeasonalMode::Balanced: return "equilibre";
        case SeasonalMode::NoTarget: return "sans_consigne";
        default: return "indisponible";
    }
}

struct RegulationStatus {
    int16_t target;
    int16_t latestAverage;
    unsigned count, days;
    SeasonalDecision decision;
    SeasonalMode mode;
};

static RegulationStatus regulationStatus() {
    const time_t clock = time(nullptr);
    const uint64_t nowMs = esp_timer_get_time() / 1000;
    portENTER_CRITICAL(&probeLock);
    const auto decision = currentSeason;
    const auto *chart = activeProbeChart();
    const bool fresh = probeHistoryFresh(chart, clock, nowMs);
    const bool usableForMode = fresh && chart->outsideMean != noHistoryValue && chart->coveredDays == 3;
    const int16_t latest = fresh ? chart->outsideMean : noHistoryValue;
    const unsigned count = chart ? chart->outsideCount : 0, days = chart ? chart->coveredDays : 0;
    portEXIT_CRITICAL(&probeLock);
    const int16_t target = temperatureTarget.load();
    const auto mode = target == noHistoryValue ? SeasonalMode::NoTarget
                    : usableForMode ? decision.mode : SeasonalMode::Unavailable;
    return {target, latest, count, days, decision, mode};
}

static constexpr unsigned motorRpmPerDegree(SeasonalMode mode) {
    return mode == SeasonalMode::Heating ? fanRatedRpm * 5U / 100U :
           mode == SeasonalMode::Cooling ? fanRatedRpm * 15U / 100U : 0;
}

static constexpr int motorDelta(SeasonalMode mode, int reference, int panel) {
    return mode == SeasonalMode::Heating ? panel - reference : reference - panel;
}

static constexpr bool insideAllowsMotor(SeasonalMode mode, int target, int inside) {
    return mode == SeasonalMode::Heating ? inside < target + 200
         : mode == SeasonalMode::Cooling && inside > target - 200;
}

static constexpr unsigned thermalDemand(SeasonalMode mode, int target, int inside, int panel) {
    return target != noHistoryValue && inside != noHistoryValue && panel != noHistoryValue &&
           insideAllowsMotor(mode, target, inside) && motorDelta(mode, inside, panel) > 0 &&
           motorDelta(mode, target, panel) > 0 ? unsigned(motorDelta(mode, target, panel)) : 0;
}
static constexpr unsigned idealMotorRpm(SeasonalMode mode, unsigned delta) {
    return (delta * motorRpmPerDegree(mode) + 50U) / 100U;
}
static constexpr unsigned limitedMotorRpm(SeasonalMode mode, unsigned delta) {
    return !delta || !motorRpmPerDegree(mode) ? 0 : idealMotorRpm(mode, delta) < minRunningRpm ? minRunningRpm
                      : idealMotorRpm(mode, delta) > fanRatedRpm ? fanRatedRpm : idealMotorRpm(mode, delta);
}
static_assert(limitedMotorRpm(SeasonalMode::Heating, 0) == 0 && limitedMotorRpm(SeasonalMode::Heating, 1) == 100 &&
              limitedMotorRpm(SeasonalMode::Heating, 100) == 250 && limitedMotorRpm(SeasonalMode::Heating, 2000) == 5000 &&
              limitedMotorRpm(SeasonalMode::Cooling, 100) == 750 && limitedMotorRpm(SeasonalMode::Cooling, 200) == 1500 &&
              limitedMotorRpm(SeasonalMode::Cooling, 666) == 4995 && limitedMotorRpm(SeasonalMode::Cooling, 667) == 5000 &&
              limitedMotorRpm(SeasonalMode::Balanced, 100) == 0, "Seasonal RPM limits");
static_assert(thermalDemand(SeasonalMode::Heating, 2100, 2299, 2500) == 400 &&
              thermalDemand(SeasonalMode::Heating, 2100, 2300, 2500) == 0 &&
              thermalDemand(SeasonalMode::Heating, 2100, 2200, 2150) == 0 &&
              thermalDemand(SeasonalMode::Heating, 2100, 1800, 2000) == 0 &&
              thermalDemand(SeasonalMode::Cooling, 2100, 1901, 1500) == 600 &&
              thermalDemand(SeasonalMode::Cooling, 2100, 1900, 1500) == 0 &&
              thermalDemand(SeasonalMode::Cooling, 2100, 2300, 2100) == 0, "Seasonal limits");

struct SelectedIndoorTemperature {
    const char *source;
    int16_t value;
    int16_t humidity;
    char station[sizeof(ProbeSettings::station)];
};

static SelectedIndoorTemperature selectMotorIndoor(const LocalIndoorSensors &local, uint8_t order) {
    char station[sizeof(ProbeSettings::station)];
    portENTER_CRITICAL(&probeLock);
    const auto probe = probeState.reading.insideTemperature;
    const auto probeHumidity = probeState.reading.insideHumidity;
    const auto received = probeState.reading.receivedMs;
    memcpy(station, probeState.reading.station, sizeof(station));
    portEXIT_CRITICAL(&probeLock);
    const uint64_t now = esp_timer_get_time() / 1000;
    const bool freshProbe = received && now - received <= probeIndoorFreshMs;
    const SelectedIndoorTemperature candidates[] = {
        {"wireless", local.wireless, local.wirelessHumidity},
        {"filaire", local.wired, local.wiredHumidity},
        {"probe", historyValue(freshProbe ? probe : NAN), historyValue(freshProbe ? probeHumidity : NAN)},
    };
    for (const auto source : motorIndoorOrders[order]) {
        auto candidate = candidates[uint8_t(source)];
        if (source == MotorIndoorSource::Probe) memcpy(candidate.station, station, sizeof(station));
        if (candidate.value != noHistoryValue) return candidate;
    }
    return {"aucune", noHistoryValue, noHistoryValue};
}

static unsigned automaticRpm() {
    const auto status = regulationStatus();
    if (status.mode != SeasonalMode::Heating && status.mode != SeasonalMode::Cooling) return 0;
    LocalIndoorSensors sensors;
    const auto climate = readLocalClimate(&sensors);
    const auto indoor = selectMotorIndoor(sensors, motorIndoorPriority.load());
    const unsigned delta = thermalDemand(status.mode, status.target, indoor.value, climate.panel);
    return limitedMotorRpm(status.mode, delta);
}

static void formatRegulation(char *buffer, size_t capacity) {
    const auto status = regulationStatus();
    const auto &decision = status.decision;
    char setpoint[12], mean[12], usedMean[12], usedTarget[12], evaluated[16] = "null", indoorValue[12], indoorHumidity[12];
    LocalIndoorSensors sensors;
    const auto climate = readLocalClimate(&sensors);
    const uint8_t order = motorIndoorPriority.load();
    const auto indoor = selectMotorIndoor(sensors, order);
    const auto mode = status.mode;
    const bool heating = mode == SeasonalMode::Heating;
    const bool activeMode = heating || mode == SeasonalMode::Cooling;
    const int16_t threshold = activeMode && status.target != noHistoryValue
                              ? status.target + (heating ? 200 : -200) : noHistoryValue;
    const int16_t signedDelta = activeMode && indoor.value != noHistoryValue && climate.panel != noHistoryValue
                                ? motorDelta(mode, indoor.value, climate.panel) : noHistoryValue;
    const int16_t targetDelta = activeMode && status.target != noHistoryValue && climate.panel != noHistoryValue
                                ? motorDelta(mode, status.target, climate.panel) : noHistoryValue;
    const unsigned demand = thermalDemand(mode, status.target, indoor.value, climate.panel);
    const char *condition = !activeMode ? "mode" : signedDelta == noHistoryValue ? "mesure" :
                            !insideAllowsMotor(mode, status.target, indoor.value) ? "seuil" :
                            signedDelta <= 0 ? "delta" : targetDelta <= 0 ? "consigne" : "demande";
    char collector[12], limit[12], delta[12], deltaTarget[12];
    formatHistoryValue(collector, sizeof(collector), climate.panel);
    formatHistoryValue(limit, sizeof(limit), threshold);
    formatHistoryValue(delta, sizeof(delta), signedDelta);
    formatHistoryValue(deltaTarget, sizeof(deltaTarget), targetDelta);
    portENTER_CRITICAL(&motorLogLock);
    const auto motor = automaticMotorDiagnostic;
    portEXIT_CRITICAL(&motorLogLock);
    formatHistoryValue(indoorValue, sizeof(indoorValue), indoor.value);
    formatHistoryValue(indoorHumidity, sizeof(indoorHumidity), indoor.humidity);
    formatHistoryValue(setpoint, sizeof(setpoint), status.target);
    formatHistoryValue(mean, sizeof(mean), status.latestAverage);
    formatHistoryValue(usedMean, sizeof(usedMean), decision.average);
    formatHistoryValue(usedTarget, sizeof(usedTarget), decision.target);
    if (decision.calculatedAt)
        snprintf(evaluated, sizeof(evaluated), "%lu", static_cast<unsigned long>(decision.calculatedAt));
    snprintf(buffer, capacity, "{\"consigne_interieure_C\":%s,\"moyenne_exterieure_72h_C\":%s,"
             "\"mode\":\"%s\",\"points_exterieurs\":%u,\"jours_couverts\":%u,"
             "\"calcul_mode_utc\":%s,\"consigne_calcul_mode_C\":%s,\"moyenne_calcul_mode_C\":%s,"
             "\"priorite_interieure\":%u,\"source_interieure_moteur\":\"%s\",\"temperature_interieure_moteur_C\":%s,"
             "\"humidite_interieure_moteur_pct\":%s,"
             "\"calcul_moteur\":{\"collecteur_C\":%s,\"seuil_interieur_C\":%s,\"delta_C\":%s,\"delta_consigne_C\":%s,"
             "\"condition\":\"%s\",\"demande_brute_tr_min\":%u,\"demande_limitee_tr_min\":%u,"
             "\"plancher_tr_min\":%u,\"plafond_tr_min\":%u,\"pente_tr_min_par_C\":%u,\"pwm_applique_pct\":%u,"
             "\"pente_chauffage_tr_min_par_C\":%u,\"pente_rafraichissement_tr_min_par_C\":%u,"
             "\"blocage\":\"%s\",\"dernier_defaut_automatique\":\"%s\"}}",
             setpoint, mean, modeName(status.mode), status.count, status.days, evaluated, usedTarget, usedMean,
             unsigned(order), indoor.source, indoorValue, indoorHumidity,
             collector, limit, delta, deltaTarget, condition, idealMotorRpm(mode, demand), limitedMotorRpm(mode, demand),
             minRunningRpm, fanRatedRpm, motorRpmPerDegree(mode), (motor.appliedDuty * 100U + maxMotorDuty / 2) / maxMotorDuty,
             motorRpmPerDegree(SeasonalMode::Heating), motorRpmPerDegree(SeasonalMode::Cooling),
             motor.blocker ? motor.blocker : "", motor.lastFault ? motor.lastFault : "");
}

static esp_err_t probeHistoryResponse(httpd_req_t *request) {
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    std::unique_ptr<ProbeChart> chart(new (std::nothrow) ProbeChart{});
    if (!chart) return sendText(request, "503 Service Unavailable", "Historique momentanément indisponible.");
    portENTER_CRITICAL(&probeLock);
    const auto *saved = activeProbeChart();
    if (saved) *chart = *saved;
    portEXIT_CRITICAL(&probeLock);
    if (!saved) return httpd_resp_sendstr(request, "{\"fin\":null,\"points\":[]}");
    char buffer[1024];
    snprintf(buffer, sizeof(buffer), "{\"fin\":%lu,\"points\":[", static_cast<unsigned long>(chart->anchor));
    if (httpd_resp_sendstr_chunk(request, buffer) != ESP_OK) return ESP_FAIL;
    size_t used = 0;
    for (size_t row = 0; row < chart->count; ++row) {
        const auto &point = chart->points[row];
        char values[probeSeriesSensorCount][12];
        for (size_t i = 0; i < probeSeriesSensorCount; ++i)
            formatHistoryValue(values[i], sizeof(values[i]), point.values[i], i == 5 ? 10 : 100);
        if (sizeof(buffer) - used < 100) {
            if (httpd_resp_send_chunk(request, buffer, used) != ESP_OK) return ESP_FAIL;
            used = 0;
        }
        used += snprintf(buffer + used, sizeof(buffer) - used, "%s[%lu,%s,%s,%s,%s,%s,%s]", row ? "," : "",
                         static_cast<unsigned long>(point.timestamp), values[0], values[1], values[2],
                         values[3], values[4], values[5]);
    }
    if (used && httpd_resp_send_chunk(request, buffer, used) != ESP_OK) return ESP_FAIL;
    if (httpd_resp_sendstr_chunk(request, "]}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}

static esp_err_t probeSeriesStatus(httpd_req_t *request) {
    portENTER_CRITICAL(&probeLock);
    const ProbeSeriesReport report = probeState.series;
    const bool enabled = *probeState.settings.host;
    const auto *chart = activeProbeChart();
    const auto lastGood = chart ? chart->anchor : 0;
    const auto lastAttempt = retainedProbe.lastAttempt;
    portEXIT_CRITICAL(&probeLock);
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    char part[240], age[24] = "null", attempt[16] = "null", success[16] = "null";
    if (report.checkedMs)
        snprintf(age, sizeof(age), "%llu", static_cast<unsigned long long>(esp_timer_get_time() / 1000 - report.checkedMs));
    if (lastAttempt) snprintf(attempt, sizeof(attempt), "%lu", static_cast<unsigned long>(lastAttempt));
    if (lastGood) snprintf(success, sizeof(success), "%lu", static_cast<unsigned long>(lastGood));
    snprintf(part, sizeof(part), "{\"etat\":\"%s\",\"http\":%d,\"age_ms\":%s,"
             "\"derniere_tentative_utc\":%s,\"dernier_historique_utc\":%s,\"points\":{",
             enabled ? report.status : "desactive", report.httpCode, age, attempt, success);
    if (httpd_resp_sendstr_chunk(request, part) != ESP_OK) return ESP_FAIL;
    for (size_t i = 0; i < probeSeriesSensorCount; ++i) {
        snprintf(part, sizeof(part), "%s\"%s\":{\"historique\":%u,\"previsions\":%u}",
                 i ? "," : "", probeSeriesSensors[i].key, report.history[i], report.forecast[i]);
        if (httpd_resp_sendstr_chunk(request, part) != ESP_OK) return ESP_FAIL;
    }
    if (httpd_resp_sendstr_chunk(request, "}}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}

static void formatProbeStatus(char *buffer, size_t capacity) {
    portENTER_CRITICAL(&probeLock);
    const ProbeState snapshot = probeState;
    portEXIT_CRITICAL(&probeLock);
    const ProbeReading &reading = snapshot.reading;
    const double values[] = {reading.insideTemperature, reading.outsideTemperature, reading.insideHumidity,
                             reading.outsideHumidity, reading.irradiance, reading.dailyRain};
    char numbers[6][24], age[24] = "null", received[24] = "null";
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        if (std::isfinite(values[i])) snprintf(numbers[i], sizeof(numbers[i]), "%.8g", values[i]);
        else strcpy(numbers[i], "null");
    }
    if (reading.receivedMs) {
        snprintf(age, sizeof(age), "%llu", static_cast<unsigned long long>(esp_timer_get_time() / 1000 - reading.receivedMs));
        snprintf(received, sizeof(received), "%llu", static_cast<unsigned long long>(reading.receivedMs));
    }
    snprintf(buffer, capacity, "{\"hote\":\"%s\",\"station_configuree\":\"%s\",\"station\":\"%s\","
             "\"etat\":\"%s\",\"http\":%d,\"temperature_C\":%s,\"humidite_pct\":%s,"
             "\"temperature_interieure_C\":%s,\"temperature_exterieure_C\":%s,"
             "\"humidite_interieure_pct\":%s,\"humidite_exterieure_pct\":%s,"
             "\"irradiance_W_m2\":%s,\"pluie_jour_mm\":%s,\"age_ms\":%s,\"reception_ms\":%s}",
             snapshot.settings.host, snapshot.settings.station, snapshot.station, snapshot.status,
             snapshot.httpCode, numbers[1], numbers[3], numbers[0], numbers[1], numbers[2], numbers[3],
             numbers[4], numbers[5], age, received);
}
#endif
