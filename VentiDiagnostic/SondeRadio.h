#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <BLE2902.h>
#include <BLEDevice.h>
#include <cJSON.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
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

struct RadioFrame {
    char json[radioMaxWrite + 1];
    size_t size;
    uint16_t characteristic;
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
static BLECharacteristic *radioTelemetry;
static portMUX_TYPE radioLock = portMUX_INITIALIZER_UNLOCKED;
static RadioStatus radioStatus;
static std::atomic<bool> radioResumeAdvertising{false};
static std::atomic<bool> radioConnected{false};
static char radioName[23] = "boisurel";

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

static bool decodeRadioReading(const RadioFrame &frame, RadioReading &reading) {
    if (!jsonDepthAtMost(frame.json, frame.size, 4)) return false;
    cJSON *message = cJSON_ParseWithLengthOpts(frame.json, frame.size + 1, nullptr, true);
    if (cJSON_IsObject(message) && radioNumber(message, "T") == 1 && radioNumber(message, "ID") == 1) {
        const double temperature = radioNumber(message, "TI");
        const double humidity = radioNumber(message, "H");
        if (temperature >= -40 && temperature <= 125) reading.temperature = temperature;
        if (humidity >= 0 && humidity <= 100) reading.humidity = humidity;
        reading.batteryRaw = radioUnsignedField(message, "V");
        reading.sensorStatus = radioUnsignedField(message, "R");
    }
    cJSON_Delete(message);
    if (!std::isfinite(reading.temperature) && !std::isfinite(reading.humidity)) return false;
    reading.characteristic = frame.characteristic;
    reading.receivedMs = frame.receivedMs;
    return true;
}

class RadioWriteCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *characteristic) override {
        const std::string value = characteristic->getValue();
        RadioFrame frame;
        frame.size = value.size();
        while (frame.size && value[frame.size - 1] == '\0') --frame.size;
        if (!frame.size || frame.size > radioMaxWrite || memchr(value.data(), '\0', frame.size)) {
            portENTER_CRITICAL(&radioLock);
            ++radioStatus.invalid;
            portEXIT_CRITICAL(&radioLock);
            return;
        }
        memcpy(frame.json, value.data(), frame.size);
        frame.json[frame.size] = '\0';
        frame.characteristic = characteristic->getUUID().getNative()->uuid.uuid16;
        frame.receivedMs = esp_timer_get_time() / 1000;
        if (xQueueSend(radioFrames, &frame, 0) != pdTRUE) {
            portENTER_CRITICAL(&radioLock);
            ++radioStatus.dropped;
            portEXIT_CRITICAL(&radioLock);
        }
    }
};

class RadioServerCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer *) override {
        portENTER_CRITICAL(&radioLock);
        ++radioStatus.connections;
        radioStatus.state = "connecte";
        radioStatus.security = RadioSecurity::NoneObserved;
        portEXIT_CRITICAL(&radioLock);
        radioConnected = true;
    }

    void onDisconnect(BLEServer *) override {
        radioConnected = false;
        radioResumeAdvertising = true;
    }
};

class RadioTelemetryCallbacks : public BLECharacteristicCallbacks {
    void onStatus(BLECharacteristic *, Status status, uint32_t) override {
        portENTER_CRITICAL(&radioLock);
        if (status == Status::SUCCESS_NOTIFY) ++radioStatus.notifications;
        if (status == Status::ERROR_NOTIFY_DISABLED) ++radioStatus.unsubscribed;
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
    radioTelemetry->setValue(reinterpret_cast<uint8_t *>(message), strlen(message));
    if (radioConnected.load()) radioTelemetry->notify();
}

static void radioGapEvent(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
    static bool firstAdvertisingReported;
    if (event == ESP_GAP_BLE_ADV_START_COMPLETE_EVT && !firstAdvertisingReported) {
        firstAdvertisingReported = true;
        markBluetoothBoot(BluetoothBootStage::AdvertisingResult, BluetoothBootPhase::Result,
                          param->adv_start_cmpl.status);
    }
    portENTER_CRITICAL(&radioLock);
    if (event == ESP_GAP_BLE_ADV_START_COMPLETE_EVT)
        radioStatus.state = param->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS ? "en_ecoute" : "erreur";
    if (event == ESP_GAP_BLE_AUTH_CMPL_EVT)
        radioStatus.security = param->ble_security.auth_cmpl.success ? RadioSecurity::Succeeded : RadioSecurity::Failed;
    portEXIT_CRITICAL(&radioLock);
}

static bool prepareBluetoothStack() {
    using Stage = BluetoothBootStage;
    using Phase = BluetoothBootPhase;
    const auto report = [](Stage stage, esp_err_t code) {
        markBluetoothBoot(stage, code == ESP_OK ? Phase::After : Phase::Failed, code);
        return code == ESP_OK;
    };

    esp_bt_controller_config_t config = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    config.mode = ESP_BT_MODE_BLE;
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_IDLE) {
        markBluetoothBoot(Stage::ReleaseClassic, Phase::Before);
        report(Stage::ReleaseClassic, esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
        markBluetoothBoot(Stage::ControllerInit, Phase::Before);
        if (!report(Stage::ControllerInit, esp_bt_controller_init(&config))) return false;
    }
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_INITED) {
        markBluetoothBoot(Stage::ControllerEnable, Phase::Before);
        if (!report(Stage::ControllerEnable, esp_bt_controller_enable(static_cast<esp_bt_mode_t>(config.mode))))
            return false;
    }
    if (esp_bt_controller_get_status() != ESP_BT_CONTROLLER_STATUS_ENABLED) return false;
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_UNINITIALIZED) {
        markBluetoothBoot(Stage::BluedroidInit, Phase::Before);
        if (!report(Stage::BluedroidInit, esp_bluedroid_init())) return false;
    }
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_INITIALIZED) {
        markBluetoothBoot(Stage::BluedroidEnable, Phase::Before);
        if (!report(Stage::BluedroidEnable, esp_bluedroid_enable())) return false;
    }
    return esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_ENABLED;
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
    if (!prepareBluetoothStack()) return fail(Stage::Device);
    markBluetoothBoot(Stage::Queue, Phase::Before);
    radioFrames = xQueueCreate(4, sizeof(RadioFrame));
    if (!radioFrames) return fail(Stage::Queue);
    markBluetoothBoot(Stage::Queue, Phase::After);
    markBluetoothBoot(Stage::Device, Phase::Before);
    BLEDevice::init(radioName);
    if (!BLEDevice::getInitialized()) return fail(Stage::Device);
    markBluetoothBoot(Stage::Device, Phase::After);
    markBluetoothBoot(Stage::Mtu, Phase::Before);
    const esp_err_t mtuResult = BLEDevice::setMTU(517);
    markBluetoothBoot(Stage::Mtu, mtuResult == ESP_OK ? Phase::After : Phase::Failed, mtuResult);
    markBluetoothBoot(Stage::GapHandler, Phase::Before);
    BLEDevice::setCustomGapHandler(radioGapEvent);
    markBluetoothBoot(Stage::GapHandler, Phase::After);
    markBluetoothBoot(Stage::Server, Phase::Before);
    BLEServer *server = BLEDevice::createServer();
    if (!server) return fail(Stage::Server);
    markBluetoothBoot(Stage::Server, Phase::After);
    server->setCallbacks(&radioServerCallbacks);
    markBluetoothBoot(Stage::Service, Phase::Before);
    BLEService *service = server->createService(BLEUUID(radioServiceUuid));
    if (!service) return fail(Stage::Service);
    markBluetoothBoot(Stage::Service, Phase::After);
    markBluetoothBoot(Stage::TelemetryCharacteristic, Phase::Before);
    radioTelemetry = service->createCharacteristic(BLEUUID(radioTelemetryUuid),
                                                    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    if (!radioTelemetry) return fail(Stage::TelemetryCharacteristic);
    markBluetoothBoot(Stage::TelemetryCharacteristic, Phase::After);
    markBluetoothBoot(Stage::TelemetryConfiguration, Phase::Before);
    radioTelemetry->addDescriptor(new BLE2902());
    radioTelemetry->setCallbacks(&radioTelemetryCallbacks);
    markBluetoothBoot(Stage::TelemetryConfiguration, Phase::After);
    // The test accepts ordinary writes, as both stock measurement characteristics do.
    for (const uint16_t uuid : {radioWriteUuid1, radioWriteUuid2}) {
        const auto stage = uuid == radioWriteUuid1 ? Stage::Write2a3b : Stage::Write2a3c;
        markBluetoothBoot(stage, Phase::Before);
        BLECharacteristic *characteristic = service->createCharacteristic(BLEUUID(uuid), BLECharacteristic::PROPERTY_WRITE);
        if (!characteristic) return fail(stage);
        characteristic->setCallbacks(&radioWriteCallbacks);
        markBluetoothBoot(stage, Phase::After);
    }
    markBluetoothBoot(Stage::StartService, Phase::Before);
    service->start();
    markBluetoothBoot(Stage::StartService, Phase::After);
    markBluetoothBoot(Stage::InitialTelemetry, Phase::Before);
    publishRadioTelemetry();
    markBluetoothBoot(Stage::InitialTelemetry, Phase::After);
    markBluetoothBoot(Stage::AdvertisementData, Phase::Before);
    BLEAdvertisementData advertisement;
    advertisement.setFlags(0x06);
    advertisement.setCompleteServices(BLEUUID(radioServiceUuid));
    advertisement.setName(radioName);
    BLEDevice::getAdvertising()->setAdvertisementData(advertisement);
    markBluetoothBoot(Stage::AdvertisementData, Phase::After);
    markBluetoothBoot(Stage::StartAdvertising, Phase::Before);
    BLEDevice::startAdvertising();
    markBluetoothBoot(Stage::StartAdvertising, Phase::After);
}

static void pollRadioReceiver() {
    static unsigned long lastTelemetry = 0;
    if (radioResumeAdvertising.exchange(false)) {
        BLEDevice::startAdvertising();
        lastTelemetry = millis() - radioTelemetryPeriodMs;
    }
    RadioFrame frame;
    bool valid = false;
    if (radioFrames && xQueueReceive(radioFrames, &frame, 0) == pdTRUE) {
        RadioReading reading;
        valid = decodeRadioReading(frame, reading);
        portENTER_CRITICAL(&radioLock);
        if (valid) {
            radioStatus.reading = reading;
            ++radioStatus.valid;
        } else {
            ++radioStatus.invalid;
        }
        portEXIT_CRITICAL(&radioLock);
    }
    const unsigned long now = millis();
    if (radioTelemetry && (valid || (radioConnected.load() && now - lastTelemetry >= radioTelemetryPeriodMs))) {
        publishRadioTelemetry();
        lastTelemetry = now;
    }
}

static void formatRadioStatus(char *buffer, size_t capacity) {
    portENTER_CRITICAL(&radioLock);
    const RadioStatus snapshot = radioStatus;
    portEXIT_CRITICAL(&radioLock);
    const auto &reading = snapshot.reading;
    char temperature[16], humidity[16], battery[8] = "null", sensor[8] = "null";
    char characteristic[12] = "null", age[24] = "null";
    const char *security = snapshot.security == RadioSecurity::Succeeded ? "reussie" :
                           snapshot.security == RadioSecurity::Failed ? "echec" : "non_observee";
    formatAnalogNumber(temperature, sizeof(temperature), reading.temperature);
    formatAnalogNumber(humidity, sizeof(humidity), reading.humidity);
    if (reading.batteryRaw >= 0) snprintf(battery, sizeof(battery), "%d", reading.batteryRaw);
    if (reading.sensorStatus >= 0) snprintf(sensor, sizeof(sensor), "%d", reading.sensorStatus);
    if (snapshot.valid) {
        snprintf(characteristic, sizeof(characteristic), "\"0x%04x\"", unsigned(reading.characteristic));
        snprintf(age, sizeof(age), "%llu", static_cast<unsigned long long>(esp_timer_get_time() / 1000 - reading.receivedMs));
    }
    snprintf(buffer, capacity, "{\"nom\":\"%s\",\"etat\":\"%s\",\"authentification\":\"%s\","
             "\"connexions\":%u,\"trames_valides\":%u,\"trames_rejetees\":%u,\"trames_perdues\":%u,"
             "\"notifications_envoyees\":%u,\"notifications_sans_abonnement\":%u,"
             "\"temperature_C\":%s,\"humidite_pct\":%s,\"pile_brute\":%s,\"etat_sonde\":%s,"
             "\"caracteristique\":%s,\"age_ms\":%s}",
             radioName, snapshot.state, security, snapshot.connections, snapshot.valid, snapshot.invalid,
             snapshot.dropped, snapshot.notifications, snapshot.unsubscribed, temperature, humidity,
             battery, sensor, characteristic, age);
}
#endif
