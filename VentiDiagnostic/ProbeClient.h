#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <cJSON.h>
#include <esp_http_client.h>
#include <memory>
#include <new>
#include <nvs.h>
#include <time.h>
#include "JsonLimite.h"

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
};

static constexpr unsigned probeHourSeconds = 3600;
static constexpr unsigned probeHistoryHours = 72;
static constexpr unsigned probeForecastHours = 24;
struct ProbeSeriesSensor {
    const char *key;
    unsigned historyHours;
};
static constexpr ProbeSeriesSensor probeSeriesSensors[] = {
    {"temperature:outTemp", probeHistoryHours}, {"temperature:inTemp", probeHistoryHours},
    {"humidity:outHumidity", 24}, {"humidity:inHumidity", 24},
    {"rain:rainFall", 24}, {"irradiance:solar", 0},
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
    ProbeChartPoint points[128];
    size_t count = 0;
    int16_t outsideMean = noHistoryValue;
    unsigned outsideCount = 0;
    unsigned coveredDays = 0;
    uint64_t checkedMs = 0;
};

static ProbeChart probeChart;
static std::atomic<int16_t> temperatureTarget{noHistoryValue};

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
static constexpr size_t probeMaxJson = 32 * 1024;
static constexpr unsigned probePeriodMs = 60000;
static constexpr int64_t probeSeriesPeriodUs = 5 * 60 * 1000000LL;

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
    nvs_close(config);
}

using ProbeJson = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

static ProbeJson fetchProbeJson(const char *host, const char *path, int &status, const char *&fault) {
    ProbeJson result(nullptr, cJSON_Delete);
    status = 0;
    fault = "connexion";
    char url[416];
    const int urlSize = snprintf(url, sizeof(url), "http://%s%s", host, path);
    if (urlSize < 0 || size_t(urlSize) >= sizeof(url)) return result;
    esp_http_client_config_t config{};
    config.url = url;
    config.method = HTTP_METHOD_GET;
    config.timeout_ms = 6000;
    config.disable_auto_redirect = true;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return result;
    esp_http_client_set_header(client, "Accept", "application/json");
    esp_http_client_set_header(client, "Accept-Encoding", "identity");
    if (esp_http_client_open(client, 0) == ESP_OK) {
        const int length = esp_http_client_fetch_headers(client);
        status = esp_http_client_get_status_code(client);
        if (length >= 0 && status != 200) fault = "http";
        else if (length > int(probeMaxJson)) fault = "taille";
        else if (length >= 0 && status == 200) {
            const size_t limit = length > 0 ? size_t(length) : probeMaxJson + 1;
            std::unique_ptr<char[]> body(new (std::nothrow) char[limit + 1]);
            if (!body) {
                fault = "memoire";
            } else {
                size_t used = 0;
                bool complete = false;
                const int64_t deadline = esp_timer_get_time() + 12000000;
                while (used < limit && esp_timer_get_time() < deadline) {
                    const int count = esp_http_client_read(client, body.get() + used,
                                                          min(size_t(1024), limit - used));
                    if (count < 0) break;
                    if (count == 0) {
                        complete = esp_http_client_is_complete_data_received(client);
                        break;
                    }
                    used += size_t(count);
                }
                if (length > 0)
                    complete = used == limit && esp_http_client_is_complete_data_received(client);
                if (used > probeMaxJson) fault = "taille";
                else if (!complete) fault = "transfert";
                else {
                    body[used] = '\0';
                    fault = "reponse";
                    if (used && !memchr(body.get(), 0, used) && jsonDepthAtMost(body.get(), used, 12))
                        result.reset(cJSON_ParseWithLengthOpts(body.get(), used + 1, nullptr, true));
                }
            }
        }
        esp_http_client_close(client);
    }
    esp_http_client_cleanup(client);
    if (!cJSON_IsObject(result.get()) ||
        !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(result.get(), "success"))) result.reset();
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

enum class ProbeQuantity { Temperature, Humidity, Irradiance, Rain };

static double probeWeatherValue(const cJSON *data, const char *key, const char *legacyKey, ProbeQuantity quantity) {
    const auto *sensor = cJSON_GetObjectItemCaseSensitive(data, key);
    if (!sensor) sensor = cJSON_GetObjectItemCaseSensitive(data, legacyKey);
    const auto *number = cJSON_GetObjectItemCaseSensitive(sensor, "Value");
    const char *unit = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(sensor, "Unit"));
    if (!cJSON_IsNumber(number) || !unit || !std::isfinite(number->valuedouble)) return NAN;
    double value = number->valuedouble;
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

static const char *decodeProbeWeather(const cJSON *response, const char *station, ProbeReading &reading) {
    const char *reported = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(response, "stationId"));
    if (!reported || strcmp(reported, station) != 0) return "reponse";
    const cJSON *data = cJSON_GetObjectItemCaseSensitive(response, "data");
    reading.insideTemperature = probeWeatherValue(data, "temperature:inTemp", "inTemp", ProbeQuantity::Temperature);
    reading.outsideTemperature = probeWeatherValue(data, "temperature:outTemp", "outTemp", ProbeQuantity::Temperature);
    reading.insideHumidity = probeWeatherValue(data, "humidity:inHumidity", "inHumidity", ProbeQuantity::Humidity);
    reading.outsideHumidity = probeWeatherValue(data, "humidity:outHumidity", "outHumidity", ProbeQuantity::Humidity);
    reading.irradiance = probeWeatherValue(data, "irradiance:solar", "solar", ProbeQuantity::Irradiance);
    reading.dailyRain = probeWeatherValue(data, "rain:rainFall", "dayRain", ProbeQuantity::Rain);
    return std::isfinite(reading.insideTemperature) || std::isfinite(reading.outsideTemperature) ||
           std::isfinite(reading.insideHumidity) || std::isfinite(reading.outsideHumidity) ||
           std::isfinite(reading.irradiance) || std::isfinite(reading.dailyRain) ? nullptr : "mesures_absentes";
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
    // The firmware sets the time zone to UTC before parsing timestamps.
    const time_t stamp = mktime(&calendar);
    char normalized[21];
    return stamp > 0 && strftime(normalized, sizeof(normalized), "%Y-%m-%dT%H:%M:%S", &calendar) == 19 &&
           strncmp(normalized, text, 19) == 0 ? stamp : 0;
}

static time_t probeLatestObservation(const cJSON *response) {
    const auto *data = cJSON_GetObjectItemCaseSensitive(response, "data");
    time_t latest = 0;
    for (const auto &sensor : probeSeriesSensors) {
        const auto *entry = cJSON_GetObjectItemCaseSensitive(data, sensor.key);
        const char *timestamp = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(entry, "d"));
        latest = max(latest, probeUtcTimestamp(timestamp));
    }
    return latest;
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
                                 from, to, probeHistoryHours + probeForecastHours);
    return written >= 0 && size_t(written) < capacity - used;
}

static const char *decodeProbeSeries(const cJSON *response, const char *station, time_t anchor, ProbeSeriesReport &report) {
    const auto *metadata = cJSON_GetObjectItemCaseSensitive(response, "metadata");
    const auto *reported = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(metadata, "stationId"));
    const auto *data = cJSON_GetObjectItemCaseSensitive(response, "data");
    if (!reported || strcmp(reported, station) != 0 || !cJSON_IsArray(data)) return "reponse";
    const time_t forecastEnd = anchor + probeForecastHours * probeHourSeconds;
    time_t latestForecast[probeSeriesSensorCount]{};
    const cJSON *point;
    cJSON_ArrayForEach(point, data) {
        const auto *date = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(point, "d"));
        const time_t stamp = probeUtcTimestamp(date);
        if (!stamp || stamp > forecastEnd) continue;
        for (size_t i = 0; i < probeSeriesSensorCount; ++i) {
            const auto &sensor = probeSeriesSensors[i];
            const auto *value = cJSON_GetObjectItemCaseSensitive(point, sensor.key);
            if (!cJSON_IsNumber(value) || !std::isfinite(value->valuedouble)) continue;
            if (stamp > anchor) {
                ++report.forecast[i];
                latestForecast[i] = max(latestForecast[i], stamp);
            } else if (sensor.historyHours && stamp >= anchor - sensor.historyHours * probeHourSeconds) {
                ++report.history[i];
            }
        }
    }
    bool any = false, missing = false;
    for (size_t i = 0; i < probeSeriesSensorCount; ++i) {
        any = any || report.history[i] || report.forecast[i];
        missing = missing || latestForecast[i] < forecastEnd - probeHourSeconds ||
                  (probeSeriesSensors[i].historyHours && !report.history[i]);
    }
    return any ? (missing ? "partiel" : "ok") : "mesures_absentes";
}

static void extractProbeChart(const cJSON *response, time_t anchor, ProbeChart &chart) {
    const auto *data = cJSON_GetObjectItemCaseSensitive(response, "data");
    const cJSON *row;
    double outsideSum = 0;
    unsigned coverage = 0;
    cJSON_ArrayForEach(row, data) {
        const auto *date = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(row, "d"));
        const time_t stamp = probeUtcTimestamp(date);
        if (!stamp || stamp > anchor || stamp < anchor - historyWindowSeconds) continue;
        if (chart.count >= sizeof(chart.points) / sizeof(chart.points[0])) break;
        ProbeChartPoint point{static_cast<uint32_t>(stamp), {}};
        bool any = false;
        for (size_t i = 0; i < probeSeriesSensorCount; ++i) {
            const auto *node = cJSON_GetObjectItemCaseSensitive(row, probeSeriesSensors[i].key);
            double value = cJSON_IsNumber(node) ? node->valuedouble : NAN;
            if (i < 2) value -= 273.15;  // Raws returns temperatures in kelvins.
            const bool valid = std::isfinite(value) && (i < 2 ? value >= -100 && value <= 80 : value >= 0) &&
                               (i != 2 && i != 3 ? true : value <= 100);
            point.values[i] = valid ? historyValue(value, i == 5 ? 10 : 100) : noHistoryValue;
            any = any || point.values[i] != noHistoryValue;
            if (i == 0 && point.values[i] != noHistoryValue) {
                outsideSum += value;
                ++chart.outsideCount;
                coverage |= 1U << min(2U, unsigned(anchor - stamp) / (24 * probeHourSeconds));
            }
        }
        if (any) chart.points[chart.count++] = point;
    }
    if (chart.outsideCount) chart.outsideMean = historyValue(outsideSum / chart.outsideCount);
    chart.coveredDays = (coverage & 1) + ((coverage >> 1) & 1) + ((coverage >> 2) & 1);
}

static void collectProbeSeries(const ProbeSettings &settings, const char *station, time_t anchor, unsigned revision) {
    ProbeSeriesReport report;
    report.status = "reponse";
    std::unique_ptr<ProbeChart> chart;
    char path[300];
    if (probeSeriesPath(path, sizeof(path), station, anchor)) {
        const auto response = fetchProbeJson(settings.host, path, report.httpCode, report.status);
        if (response) {
            report.status = decodeProbeSeries(response.get(), station, anchor, report);
            if (strcmp(report.status, "reponse") != 0) {
                chart.reset(new (std::nothrow) ProbeChart{});
                if (chart) extractProbeChart(response.get(), anchor, *chart);
            }
        }
    }
    report.checkedMs = esp_timer_get_time() / 1000;
    if (chart) chart->checkedMs = report.checkedMs;
    portENTER_CRITICAL(&probeLock);
    if (revision == probeState.generation) {
        probeState.series = report;
        if (chart) probeChart = *chart;
    }
    portEXIT_CRITICAL(&probeLock);
}

static void probeWorker(void *) {
    char station[sizeof(ProbeSettings::station)]{};
    unsigned generation = 0;
    int64_t nextSeriesUs = 0;
    for (;;) {
        portENTER_CRITICAL(&probeLock);
        const auto settings = probeState.settings;
        const unsigned revision = probeState.generation;
        portEXIT_CRITICAL(&probeLock);
        if (revision != generation || *settings.station) {
            generation = revision;
            strcpy(station, settings.station);
        }
        if (!*settings.host) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        int httpCode = 0;
        const char *fault = nullptr;
        ProbeReading reading;
        time_t observation = 0;
        const bool wifi = WiFi.status() == WL_CONNECTED;
        if (!wifi) fault = "wifi";
        if (!fault && !*station) {
            const auto response = fetchProbeJson(settings.host, "/api/stations", httpCode, fault);
            if (response) fault = decodeProbeStation(response.get(), station);
        }
        if (!fault) {
            char path[104];
            snprintf(path, sizeof(path), "/api/station/%s/current-conditions", station);
            const auto response = fetchProbeJson(settings.host, path, httpCode, fault);
            if (response) {
                fault = decodeProbeWeather(response.get(), station, reading);
                if (!fault) observation = probeLatestObservation(response.get());
            }
            if (!fault) reading.receivedMs = esp_timer_get_time() / 1000;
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
        if (wifi && *station && nowUs >= nextSeriesUs) {
            const time_t clock = time(nullptr);
            const time_t anchor = clock >= firstHistoryClock ? clock : observation;
            if (anchor) {
                nextSeriesUs = nowUs + probeSeriesPeriodUs;
                collectProbeSeries(settings, station, anchor, revision);
            }
        }
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wifi ? probePeriodMs : 10000));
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
        probeChart.count = 0;
        probeChart.outsideCount = 0;
        probeChart.outsideMean = noHistoryValue;
        probeChart.coveredDays = 0;
        probeChart.checkedMs = 0;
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
    }
    return sendText(request, "200 OK", "Consigne enregistrée.");
}

static const char *seasonalMode(int16_t target, int16_t mean, unsigned days, bool fresh) {
    if (target == noHistoryValue) return "sans_consigne";
    if (mean == noHistoryValue || days < 3 || !fresh) return "indisponible";
    if (mean > target) return "rafraichissement";
    if (mean < target) return "chauffage";
    return "equilibre";
}

struct RegulationStatus {
    int16_t target;
    int16_t average;
    unsigned count;
    unsigned days;
    const char *mode;
};

static RegulationStatus regulationStatus() {
    portENTER_CRITICAL(&probeLock);
    const int16_t average = probeChart.outsideMean;
    const unsigned count = probeChart.outsideCount, days = probeChart.coveredDays;
    const uint64_t updated = probeChart.checkedMs;
    portEXIT_CRITICAL(&probeLock);
    const uint64_t now = esp_timer_get_time() / 1000;
    const bool fresh = updated && now - updated <= 3 * probeSeriesPeriodUs / 1000;
    const int16_t target = temperatureTarget.load();
    return {target, fresh ? average : noHistoryValue, count, days, seasonalMode(target, average, days, fresh)};
}

static void formatRegulation(char *buffer, size_t capacity) {
    const auto status = regulationStatus();
    char setpoint[12], mean[12];
    formatHistoryValue(setpoint, sizeof(setpoint), status.target);
    formatHistoryValue(mean, sizeof(mean), status.average);
    snprintf(buffer, capacity, "{\"consigne_interieure_C\":%s,\"moyenne_exterieure_72h_C\":%s,"
             "\"mode\":\"%s\",\"points_exterieurs\":%u,\"jours_couverts\":%u}",
             setpoint, mean, status.mode, status.count, status.days);
}

static esp_err_t probeHistoryResponse(httpd_req_t *request) {
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    std::unique_ptr<ProbeChart> chart(new (std::nothrow) ProbeChart{});
    if (!chart) return sendText(request, "503 Service Unavailable", "Historique momentanément indisponible.");
    portENTER_CRITICAL(&probeLock);
    *chart = probeChart;
    portEXIT_CRITICAL(&probeLock);
    if (httpd_resp_sendstr_chunk(request, "{\"points\":[") != ESP_OK) return ESP_FAIL;
    for (size_t row = 0; row < chart->count; ++row) {
        const auto &point = chart->points[row];
        char values[probeSeriesSensorCount][12], line[100];
        for (size_t i = 0; i < probeSeriesSensorCount; ++i)
            formatHistoryValue(values[i], sizeof(values[i]), point.values[i], i == 5 ? 10 : 100);
        snprintf(line, sizeof(line), "%s[%lu,%s,%s,%s,%s,%s,%s]", row ? "," : "",
                 static_cast<unsigned long>(point.timestamp), values[0], values[1], values[2], values[3], values[4], values[5]);
        if (httpd_resp_sendstr_chunk(request, line) != ESP_OK) return ESP_FAIL;
    }
    if (httpd_resp_sendstr_chunk(request, "]}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}

static esp_err_t probeSeriesStatus(httpd_req_t *request) {
    portENTER_CRITICAL(&probeLock);
    const ProbeSeriesReport report = probeState.series;
    const bool enabled = *probeState.settings.host;
    portEXIT_CRITICAL(&probeLock);
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    char part[156], age[24] = "null";
    if (report.checkedMs)
        snprintf(age, sizeof(age), "%llu", static_cast<unsigned long long>(esp_timer_get_time() / 1000 - report.checkedMs));
    snprintf(part, sizeof(part), "{\"etat\":\"%s\",\"http\":%d,\"age_ms\":%s,\"points\":{",
             enabled ? report.status : "desactive", report.httpCode, age);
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
