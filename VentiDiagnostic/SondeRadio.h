#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <NimBLEDevice.h>
#include <cJSON.h>
#include <nvs.h>
#include <freertos/queue.h>
#include "JsonLimite.h"
#include "TraceBluetooth.h"

static constexpr size_t radioMaxWrite = 512;
static constexpr uint16_t radioServiceUuid = 0x180d;
static constexpr uint16_t radioTelemetryUuid = 0x2a38;
static constexpr uint16_t radioWriteUuid1 = 0x2a3b;
static constexpr uint16_t radioWriteUuid2 = 0x2a3c;
static constexpr unsigned long radioTelemetryPeriodMs = 4000UL;
static constexpr uint64_t radioReadingFreshMs = 45 * 60 * 1000ULL;
// CR123A measured at 3.04 V for a reported value of 1651.
static constexpr double radioBatteryVoltsPerCount = 3.04 / 1651;

struct RadioFrame {
    char json[radioMaxWrite + 1];
    size_t size;
    uint16_t characteristic, connection;
    uint64_t receivedMs;
};

struct RadioReading {
    double temperature = NAN;
    double humidity = NAN;
    int batteryRaw = -1;
    int sensorStatus = -1;
    uint16_t characteristic = 0;
    uint64_t receivedMs = 0;
};

enum class RadioSecurity { NoneObserved, Succeeded, Failed };
enum class RadioFrameResult : uint8_t { Valid, InvalidBuffer, InvalidJson, OtherMessage, InvalidMeasurements, QueueFull };
enum class RadioLinkEvent : uint8_t { Connect, Disconnect, Mtu, Subscribe, Read, Write, Accepted, Rejected, Notify, Encryption };

struct RadioLinkEntry {
    uint32_t ms;
    RadioLinkEvent event;
    uint16_t connection, detail;
    int32_t code;
};

struct RadioLinkLog {
    size_t sequence = 0;
    RadioLinkEntry entries[24]{};
    uint16_t rejectedCharacteristic = 0, rejectedLength = 0;
    uint8_t rejected[80]{};
};

struct RadioStatus {
    const char *state = "arrete";
    unsigned connections = 0;
    unsigned valid = 0;
    unsigned invalid = 0;
    unsigned dropped = 0;
    unsigned notifications = 0;
    unsigned unsubscribed = 0;
    RadioSecurity security = RadioSecurity::NoneObserved;
    RadioReading reading;
};

static QueueHandle_t radioFrames;
static NimBLECharacteristic *radioTelemetry;
static portMUX_TYPE radioLock = portMUX_INITIALIZER_UNLOCKED;
static RadioStatus radioStatus;
static RadioLinkLog radioLinkLog;
static std::atomic<bool> radioResumeAdvertising{false};
static std::atomic<bool> radioConnected{false};
static std::atomic<bool> radioSubscribed{false};
static std::atomic<bool> radioTelemetryDue{false};
static char radioName[23] = "boisurel";

// Caller holds radioLock, so a diagnostic snapshot contains complete entries.
static void recordRadioLink(RadioLinkEvent event, uint16_t connection, uint16_t detail = 0, int32_t code = 0) {
    const uint32_t ms = esp_timer_get_time() / 1000;
    const size_t capacity = sizeof(radioLinkLog.entries) / sizeof(radioLinkLog.entries[0]);
    radioLinkLog.entries[radioLinkLog.sequence % capacity] = {ms, event, connection, detail, code};
    ++radioLinkLog.sequence;
}

static void recordRejectedRadio(uint16_t connection, uint16_t characteristic, RadioFrameResult result,
                                const void *bytes, size_t length) {
    ++radioStatus.invalid;
    recordRadioLink(RadioLinkEvent::Rejected, connection, characteristic, int32_t(result));
    radioLinkLog.rejectedCharacteristic = characteristic;
    radioLinkLog.rejectedLength = length;
    if (length) memcpy(radioLinkLog.rejected, bytes, min(length, sizeof(radioLinkLog.rejected)));
}

static void readRadioName() {
    // Boisurel 260311 reads its BLE name from sauvegarde/HOST in the stock NVS.
    nvs_handle_t config;
    if (nvs_open("sauvegarde", NVS_READONLY, &config) != ESP_OK) return;
    char saved[sizeof(radioName)] = {};
    size_t length = sizeof(saved);
    const esp_err_t result = nvs_get_str(config, "HOST", saved, &length);
    nvs_close(config);
    if (result != ESP_OK || length < 2) return;
    // A DNS label fits the advertisement and is safe to include in JSON as-is.
    for (size_t i = 0; i + 1 < length; ++i) {
        const char c = saved[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '-')) return;
    }
    memcpy(radioName, saved, length);
}

static double radioNumber(const cJSON *object, const char *key) {
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, key);
    if (cJSON_IsNumber(item)) return item->valuedouble;
    if (!cJSON_IsString(item) || !item->valuestring) return NAN;
    char *end;
    const double value = strtod(item->valuestring, &end);
    return end != item->valuestring && *end == '\0' ? value : NAN;
}

static int radioUnsignedField(const cJSON *object, const char *key) {
    const double value = radioNumber(object, key);
    return value >= 0 && value <= 65535 && value == floor(value) ? int(value) : -1;
}

static RadioFrameResult decodeRadioReading(const RadioFrame &frame, RadioReading &reading) {
    if (!jsonDepthAtMost(frame.json, frame.size, 4)) return RadioFrameResult::InvalidJson;
    cJSON *message = cJSON_ParseWithLengthOpts(frame.json, frame.size + 1, nullptr, true);
    if (!message) return RadioFrameResult::InvalidJson;
    const bool measurement = cJSON_IsObject(message) && radioNumber(message, "T") == 1 && radioNumber(message, "ID") == 1;
    if (measurement) {
        const double temperature = radioNumber(message, "TI");
        const double humidity = radioNumber(message, "H");
        if (temperature >= -40 && temperature <= 125) reading.temperature = temperature;
        if (humidity >= 0 && humidity <= 100) reading.humidity = humidity;
        reading.batteryRaw = radioUnsignedField(message, "V");
        reading.sensorStatus = radioUnsignedField(message, "R");
    }
    cJSON_Delete(message);
    if (!measurement) return RadioFrameResult::OtherMessage;
    if (!std::isfinite(reading.temperature) && !std::isfinite(reading.humidity)) return RadioFrameResult::InvalidMeasurements;
    reading.characteristic = frame.characteristic;
    reading.receivedMs = frame.receivedMs;
    return RadioFrameResult::Valid;
}

class RadioWriteCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &peer) override {
        const auto value = characteristic->getValue();
        RadioFrame frame{};
        frame.characteristic = BLE_UUID16(characteristic->getUUID().getBase())->value;
        frame.connection = peer.getConnHandle();
        frame.receivedMs = esp_timer_get_time() / 1000;
        frame.size = value.size();
        portENTER_CRITICAL(&radioLock);
        recordRadioLink(RadioLinkEvent::Write, frame.connection, frame.characteristic, value.size());
        portEXIT_CRITICAL(&radioLock);
        while (frame.size && value[frame.size - 1] == '\0') --frame.size;
        if (!frame.size || frame.size > radioMaxWrite || memchr(value.data(), '\0', frame.size)) {
            portENTER_CRITICAL(&radioLock);
            recordRejectedRadio(frame.connection, frame.characteristic, RadioFrameResult::InvalidBuffer, value.data(), value.size());
            portEXIT_CRITICAL(&radioLock);
            return;
        }
        memcpy(frame.json, value.data(), frame.size);
        frame.json[frame.size] = '\0';
        if (xQueueSend(radioFrames, &frame, 0) != pdTRUE) {
            portENTER_CRITICAL(&radioLock);
            ++radioStatus.dropped;
            recordRadioLink(RadioLinkEvent::Rejected, frame.connection, frame.characteristic, int32_t(RadioFrameResult::QueueFull));
            portEXIT_CRITICAL(&radioLock);
        }
    }
};

class RadioServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer *, NimBLEConnInfo &peer) override {
        portENTER_CRITICAL(&radioLock);
        ++radioStatus.connections;
        radioStatus.state = "connecte";
        radioStatus.security = RadioSecurity::NoneObserved;
        recordRadioLink(RadioLinkEvent::Connect, peer.getConnHandle(), peer.getConnInterval());
        radioConnected = true;
        portEXIT_CRITICAL(&radioLock);
        radioTelemetryDue = true;
    }

    void onDisconnect(NimBLEServer *, NimBLEConnInfo &peer, int reason) override {
        portENTER_CRITICAL(&radioLock);
        recordRadioLink(RadioLinkEvent::Disconnect, peer.getConnHandle(), 0, reason);
        portEXIT_CRITICAL(&radioLock);
        radioConnected = false;
        radioSubscribed = false;
        radioResumeAdvertising = true;
    }

    void onMTUChange(uint16_t mtu, NimBLEConnInfo &peer) override {
        portENTER_CRITICAL(&radioLock);
        recordRadioLink(RadioLinkEvent::Mtu, peer.getConnHandle(), mtu);
        portEXIT_CRITICAL(&radioLock);
    }
};

class RadioTelemetryCallbacks : public NimBLECharacteristicCallbacks {
    void onRead(NimBLECharacteristic *, NimBLEConnInfo &peer) override {
        portENTER_CRITICAL(&radioLock);
        recordRadioLink(RadioLinkEvent::Read, peer.getConnHandle(), radioTelemetryUuid);
        portEXIT_CRITICAL(&radioLock);
    }

    void onSubscribe(NimBLECharacteristic *, NimBLEConnInfo &peer, uint16_t flags) override {
        portENTER_CRITICAL(&radioLock);
        recordRadioLink(RadioLinkEvent::Subscribe, peer.getConnHandle(), flags);
        portEXIT_CRITICAL(&radioLock);
        radioSubscribed = flags & 1;
        if (flags & 1) radioTelemetryDue = true;
    }

    void onStatus(NimBLECharacteristic *, NimBLEConnInfo &peer, int status) override {
        portENTER_CRITICAL(&radioLock);
        if (!status) ++radioStatus.notifications;
        recordRadioLink(RadioLinkEvent::Notify, peer.getConnHandle(), radioTelemetryUuid, status);
        portEXIT_CRITICAL(&radioLock);
    }
};

static RadioServerCallbacks radioServerCallbacks;
static RadioWriteCallbacks radioWriteCallbacks;
static RadioTelemetryCallbacks radioTelemetryCallbacks;

static void formatRadioValue(char *text, size_t capacity, double value) {
    if (std::isfinite(value)) snprintf(text, capacity, "%.0f", value);
    else strcpy(text, "null");
}

static void formatRadioTelemetry(char *text, size_t capacity, const RadioReading &reading,
                                 const SensorValues &inside, const SensorValues &intake) {
    char ti[10], te[10], hi[10], he[10];
    formatRadioValue(ti, sizeof(ti), std::isfinite(reading.temperature) ? reading.temperature : inside.temperature);
    formatRadioValue(hi, sizeof(hi), std::isfinite(reading.humidity) ? reading.humidity : inside.humidity);
    formatRadioValue(te, sizeof(te), intake.temperature);
    formatRadioValue(he, sizeof(he), intake.humidity);
    snprintf(text, capacity, "{\"T\":1,\"TI\":%s,\"TE\":%s,\"HI\":%s,\"HE\":%s}", ti, te, hi, he);
}

static void publishRadioTelemetry() {
    portENTER_CRITICAL(&radioLock);
    const RadioReading reading = radioStatus.reading;
    portEXIT_CRITICAL(&radioLock);
    portENTER_CRITICAL(&sampleLock);
    const unsigned long measured = lastSampleTime;
    const SensorValues inside = lastInside, intake = lastIntake;
    portEXIT_CRITICAL(&sampleLock);
    const bool fresh = measured && millis() - measured <= sensorStaleMs;
    char message[80];
    formatRadioTelemetry(message, sizeof(message), reading,
                         fresh ? inside : SensorValues{}, fresh ? intake : SensorValues{});
    radioTelemetry->setValue(reinterpret_cast<const uint8_t *>(message), strlen(message));
    if (radioConnected) {
        if (radioSubscribed) radioTelemetry->notify();
        else {
            portENTER_CRITICAL(&radioLock);
            ++radioStatus.unsubscribed;
            portEXIT_CRITICAL(&radioLock);
        }
    }
}

static int radioGapEvent(ble_gap_event *event, void *) {
    if (event->type == BLE_GAP_EVENT_ENC_CHANGE) {
        portENTER_CRITICAL(&radioLock);
        radioStatus.security = event->enc_change.status == 0 ? RadioSecurity::Succeeded : RadioSecurity::Failed;
        recordRadioLink(RadioLinkEvent::Encryption, event->enc_change.conn_handle, 0, event->enc_change.status);
        portEXIT_CRITICAL(&radioLock);
    }
    return 0;
}

static bool startRadioAdvertising() {
    const bool started = NimBLEDevice::startAdvertising();
    portENTER_CRITICAL(&radioLock);
    if (!radioConnected) radioStatus.state = started ? "en_ecoute" : "erreur";
    portEXIT_CRITICAL(&radioLock);
    return started;
}

static void startRadioReceiver() {
    using Stage = BluetoothBootStage;
    using Phase = BluetoothBootPhase;
    const auto fail = [](Stage stage) {
        markBluetoothBoot(stage, Phase::Failed);
        portENTER_CRITICAL(&radioLock);
        radioStatus.state = "erreur";
        portEXIT_CRITICAL(&radioLock);
    };
    recordBluetoothMemory();
    markBluetoothBoot(Stage::Queue, Phase::Before);
    radioFrames = xQueueCreate(4, sizeof(RadioFrame));
    if (!radioFrames) return fail(Stage::Queue);
    markBluetoothBoot(Stage::Queue, Phase::After);
    markBluetoothBoot(Stage::NimbleInit, Phase::Before);
    if (!NimBLEDevice::init(radioName)) return fail(Stage::NimbleInit);
    markBluetoothBoot(Stage::NimbleInit, Phase::After);
    markBluetoothBoot(Stage::NimbleMtu, Phase::Before);
    markBluetoothBoot(Stage::NimbleMtu, NimBLEDevice::setMTU(517) ? Phase::After : Phase::Failed);
    markBluetoothBoot(Stage::NimbleGap, Phase::Before);
    if (!NimBLEDevice::setCustomGapHandler(radioGapEvent)) return fail(Stage::NimbleGap);
    markBluetoothBoot(Stage::NimbleGap, Phase::After);
    markBluetoothBoot(Stage::NimbleServer, Phase::Before);
    auto *server = NimBLEDevice::createServer();
    if (!server) return fail(Stage::NimbleServer);
    markBluetoothBoot(Stage::NimbleServer, Phase::After);
    server->setCallbacks(&radioServerCallbacks, false);
    markBluetoothBoot(Stage::NimbleService, Phase::Before);
    auto *service = server->createService(NimBLEUUID(radioServiceUuid));
    if (!service) return fail(Stage::NimbleService);
    markBluetoothBoot(Stage::NimbleService, Phase::After);
    markBluetoothBoot(Stage::TelemetryCharacteristic, Phase::Before);
    radioTelemetry = service->createCharacteristic(NimBLEUUID(radioTelemetryUuid),
                                                    NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY, 80);
    if (!radioTelemetry) return fail(Stage::TelemetryCharacteristic);
    markBluetoothBoot(Stage::TelemetryCharacteristic, Phase::After);
    markBluetoothBoot(Stage::TelemetryConfiguration, Phase::Before);
    // NimBLE creates the client configuration descriptor for a Notify characteristic.
    radioTelemetry->setCallbacks(&radioTelemetryCallbacks);
    markBluetoothBoot(Stage::TelemetryConfiguration, Phase::After);
    // The test accepts ordinary writes, as both stock measurement characteristics do.
    for (const uint16_t uuid : {radioWriteUuid1, radioWriteUuid2}) {
        const auto stage = uuid == radioWriteUuid1 ? Stage::Write2a3b : Stage::Write2a3c;
        markBluetoothBoot(stage, Phase::Before);
        auto *characteristic = service->createCharacteristic(NimBLEUUID(uuid), NIMBLE_PROPERTY::WRITE, radioMaxWrite);
        if (!characteristic) return fail(stage);
        characteristic->setCallbacks(&radioWriteCallbacks);
        markBluetoothBoot(stage, Phase::After);
    }
    markBluetoothBoot(Stage::NimbleGattStart, Phase::Before);
    if (!service->start()) return fail(Stage::NimbleGattStart);
    server->start();
    uint16_t handle;
    if (ble_gatts_find_chr(service->getUUID().getBase(), radioTelemetry->getUUID().getBase(), nullptr, &handle))
        return fail(Stage::NimbleGattStart);
    markBluetoothBoot(Stage::NimbleGattStart, Phase::After);
    markBluetoothBoot(Stage::InitialTelemetry, Phase::Before);
    publishRadioTelemetry();
    markBluetoothBoot(Stage::InitialTelemetry, Phase::After);
    markBluetoothBoot(Stage::AdvertisementData, Phase::Before);
    NimBLEAdvertisementData advertisement;
    if (!advertisement.setFlags(0x06) || !advertisement.setCompleteServices(NimBLEUUID(radioServiceUuid)) ||
        !advertisement.setName(radioName) || !NimBLEDevice::getAdvertising()->setAdvertisementData(advertisement))
        return fail(Stage::AdvertisementData);
    markBluetoothBoot(Stage::AdvertisementData, Phase::After);
    markBluetoothBoot(Stage::NimbleAdvertising, Phase::Before);
    markBluetoothBoot(Stage::NimbleAdvertising, startRadioAdvertising() ? Phase::After : Phase::Failed);
}

static void pollRadioReceiver() {
    static unsigned long lastTelemetry = 0;
    if (radioResumeAdvertising.exchange(false)) {
        startRadioAdvertising();
        lastTelemetry = millis() - radioTelemetryPeriodMs;
    }
    RadioFrame frame;
    bool valid = false;
    if (radioFrames && xQueueReceive(radioFrames, &frame, 0) == pdTRUE) {
        RadioReading reading;
        const auto result = decodeRadioReading(frame, reading);
        valid = result == RadioFrameResult::Valid;
        portENTER_CRITICAL(&radioLock);
        if (valid) {
            radioStatus.reading = reading;
            ++radioStatus.valid;
            recordRadioLink(RadioLinkEvent::Accepted, frame.connection, frame.characteristic, frame.size);
        } else {
            recordRejectedRadio(frame.connection, frame.characteristic, result, frame.json, frame.size);
        }
        portEXIT_CRITICAL(&radioLock);
    }
    const unsigned long now = millis();
    const bool due = radioTelemetryDue.exchange(false);
    if (radioTelemetry && (valid || (radioConnected && (due || now - lastTelemetry >= radioTelemetryPeriodMs)))) {
        publishRadioTelemetry();
        lastTelemetry = now;
    }
}

static esp_err_t radioLinkResponse(httpd_req_t *request) {
    portENTER_CRITICAL(&radioLock);
    const auto log = radioLinkLog;
    portEXIT_CRITICAL(&radioLock);
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    static constexpr const char *names[] = {"connexion", "deconnexion", "mtu", "abonnement", "lecture",
                                            "ecriture", "acceptee", "rejetee", "notification", "chiffrement"};
    constexpr size_t capacity = sizeof(log.entries) / sizeof(log.entries[0]);
    const size_t first = log.sequence - min(log.sequence, capacity);
    char part[192];
    if (httpd_resp_sendstr_chunk(request, "{\"evenements\":[") != ESP_OK) return ESP_FAIL;
    for (size_t i = first; i < log.sequence; ++i) {
        const auto &entry = log.entries[i % capacity];
        snprintf(part, sizeof(part), "%s{\"ms\":%lu,\"type\":\"%s\",\"liaison\":%u,\"detail\":%u,\"code\":%ld}",
                 i == first ? "" : ",", static_cast<unsigned long>(entry.ms), names[unsigned(entry.event)],
                 unsigned(entry.connection), unsigned(entry.detail), static_cast<long>(entry.code));
        if (httpd_resp_sendstr_chunk(request, part) != ESP_OK) return ESP_FAIL;
    }

    snprintf(part, sizeof(part), "],\"dernier_rejet\":{\"caracteristique\":%u,\"longueur\":%u,\"debut_hex\":\"",
             unsigned(log.rejectedCharacteristic), unsigned(log.rejectedLength));
    if (httpd_resp_sendstr_chunk(request, part) != ESP_OK) return ESP_FAIL;
    static constexpr char hex[] = "0123456789abcdef";
    const size_t kept = min(size_t(log.rejectedLength), sizeof(log.rejected));
    for (size_t i = 0; i < kept; ++i) {
        part[2*i] = hex[log.rejected[i] >> 4];
        part[2*i+1] = hex[log.rejected[i] & 15];
    }
    if (kept && httpd_resp_send_chunk(request, part, 2 * kept) != ESP_OK) return ESP_FAIL;
    if (httpd_resp_sendstr_chunk(request, "\"}}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}

static void formatRadioStatus(char *buffer, size_t capacity) {
    portENTER_CRITICAL(&radioLock);
    const RadioStatus snapshot = radioStatus;
    portEXIT_CRITICAL(&radioLock);
    const auto &reading = snapshot.reading;
    char temperature[16], humidity[16], battery[8] = "null", sensor[8] = "null";
    char batteryVoltage[12];
    char characteristic[12] = "null", age[24] = "null";
    const char *security = snapshot.security == RadioSecurity::Succeeded ? "reussie" :
                           snapshot.security == RadioSecurity::Failed ? "echec" : "non_observee";
    formatAnalogNumber(temperature, sizeof(temperature), reading.temperature);
    formatAnalogNumber(humidity, sizeof(humidity), reading.humidity);
    formatAnalogNumber(batteryVoltage, sizeof(batteryVoltage),
                       reading.batteryRaw >= 0 ? reading.batteryRaw * radioBatteryVoltsPerCount : NAN);
    if (reading.batteryRaw >= 0) snprintf(battery, sizeof(battery), "%d", reading.batteryRaw);
    if (reading.sensorStatus >= 0) snprintf(sensor, sizeof(sensor), "%d", reading.sensorStatus);
    if (snapshot.valid) {
        snprintf(characteristic, sizeof(characteristic), "\"0x%04x\"", unsigned(reading.characteristic));
        snprintf(age, sizeof(age), "%llu", static_cast<unsigned long long>(esp_timer_get_time() / 1000 - reading.receivedMs));
    }
    snprintf(buffer, capacity, "{\"nom\":\"%s\",\"pile\":\"NimBLE\",\"etat\":\"%s\",\"authentification\":\"%s\","
             "\"connexions\":%u,\"trames_valides\":%u,\"trames_rejetees\":%u,\"trames_perdues\":%u,"
             "\"notifications_envoyees\":%u,\"notifications_sans_abonnement\":%u,"
             "\"temperature_C\":%s,\"humidite_pct\":%s,\"pile_brute\":%s,\"tension_pile_V\":%s,\"etat_sonde\":%s,"
             "\"caracteristique\":%s,\"age_ms\":%s}",
             radioName, snapshot.state, security, snapshot.connections, snapshot.valid, snapshot.invalid,
             snapshot.dropped, snapshot.notifications, snapshot.unsubscribed, temperature, humidity,
             battery, batteryVoltage, sensor, characteristic, age);
}
#endif
