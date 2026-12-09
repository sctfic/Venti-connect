#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <atomic>
#include <stddef.h>
#include <esp_heap_caps.h>
#include <esp_http_server.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
#include <nvs.h>
#include <stdint.h>
#include <stdio.h>

enum class BluetoothBootStage : uint32_t {
    Queue, Device, Mtu, GapHandler, Server, Service, TelemetryCharacteristic,
    TelemetryConfiguration, Write2a3b, Write2a3c, StartService, InitialTelemetry,
    AdvertisementData, StartAdvertising, AdvertisingResult,
    ControllerInit, ControllerEnable, BluedroidInit, BluedroidEnable, ReleaseClassic,
    NimbleInit, NimbleMtu, NimbleGap, NimbleServer, NimbleService, NimbleGattStart, NimbleAdvertising, Count,
};

enum class BluetoothBootPhase : uint32_t { Before, After, Failed, Result, Count };

static constexpr const char *bluetoothBootStages[] = {
    "xQueueCreate", "BLEDevice::init", "BLEDevice::setMTU", "BLEDevice::setCustomGapHandler",
    "BLEDevice::createServer", "BLEServer::createService", "createCharacteristic_2a38",
    "configurer_2a38", "createCharacteristic_2a3b", "createCharacteristic_2a3c", "BLEService::start",
    "publishRadioTelemetry", "setAdvertisementData", "BLEDevice::startAdvertising", "ESP_GAP_BLE_ADV_START_COMPLETE_EVT",
    "esp_bt_controller_init", "esp_bt_controller_enable", "esp_bluedroid_init", "esp_bluedroid_enable",
    "esp_bt_controller_mem_release(CLASSIC)",
    "NimBLEDevice::init", "NimBLEDevice::setMTU", "NimBLEDevice::setCustomGapHandler",
    "NimBLEDevice::createServer", "NimBLEServer::createService", "NimBLEServer::start",
    "NimBLEAdvertising::start",
};
static constexpr const char *bluetoothBootPhases[] = {"avant", "apres", "echec", "resultat"};
static_assert(sizeof(bluetoothBootStages) / sizeof(bluetoothBootStages[0]) == uint32_t(BluetoothBootStage::Count),
              "Chaque étape doit avoir un libellé.");
static_assert(sizeof(bluetoothBootPhases) / sizeof(bluetoothBootPhases[0]) == uint32_t(BluetoothBootPhase::Count),
              "Chaque phase doit avoir un libellé.");

static constexpr uint32_t bluetoothTraceSignature = 0x56425403;
static constexpr uint32_t bluetoothTraceCapacity = 40;
static constexpr int32_t bluetoothTraceNoCode = INT32_MIN;

struct BluetoothBootEvent {
    uint8_t stage;
    uint8_t phase;
    uint32_t uptimeMs;
    int32_t code;
    uint32_t freeInternal;
    uint32_t largestInternal;
};

struct BluetoothBootTrace {
    uint32_t signature;
    uint32_t bootId;
    uint32_t count;
    uint32_t freeBefore;
    uint32_t largestBefore;
    bool finished;
    BluetoothBootEvent events[bluetoothTraceCapacity];
};

static BluetoothBootTrace bluetoothTrace;
static portMUX_TYPE bluetoothTraceLock = portMUX_INITIALIZER_UNLOCKED;
static std::atomic<bool> bluetoothGuarded{false};
enum class BluetoothActivation : uint8_t { Off, Requested, Started };
static std::atomic<BluetoothActivation> bluetoothActivation{BluetoothActivation::Off};
static std::atomic<bool> bluetoothStarting{false};
static std::atomic<bool> bluetoothTraceFlashPending{false};
static uint32_t currentBluetoothBootId, previousBluetoothBootId;
static bool previousBluetoothTraceAvailable;
static uint32_t bluetoothFlashBootId, bluetoothFlashCount;
static esp_err_t bluetoothFlashError = ESP_OK;

static size_t bluetoothTraceSize(uint32_t count) {
    return offsetof(BluetoothBootTrace, events) + count * sizeof(BluetoothBootEvent);
}

static bool validBluetoothTrace(const BluetoothBootTrace &trace, size_t size) {
    if (trace.signature != bluetoothTraceSignature || !trace.count ||
        trace.count > bluetoothTraceCapacity || size != bluetoothTraceSize(trace.count)) return false;
    for (uint32_t i = 0; i < trace.count; ++i) {
        const auto &event = trace.events[i];
        if (event.stage >= uint8_t(BluetoothBootStage::Count) || event.phase >= uint8_t(BluetoothBootPhase::Count))
            return false;
    }
    return true;
}

static void saveBluetoothTrace() {
    portENTER_CRITICAL(&bluetoothTraceLock);
    const auto trace = bluetoothTrace;
    portEXIT_CRITICAL(&bluetoothTraceLock);
    if (!trace.count) return;

    nvs_handle_t config;
    esp_err_t result = nvs_open("ventible", NVS_READWRITE, &config);
    if (result == ESP_OK) {
        result = nvs_set_blob(config, "trace", &trace, bluetoothTraceSize(trace.count));
        if (result == ESP_OK) result = nvs_commit(config);
        nvs_close(config);
    }
    portENTER_CRITICAL(&bluetoothTraceLock);
    bluetoothFlashError = result;
    if (result == ESP_OK) {
        bluetoothFlashBootId = trace.bootId;
        bluetoothFlashCount = trace.count;
    }
    portEXIT_CRITICAL(&bluetoothTraceLock);
}

static void restoreBluetoothTrace() {
    BluetoothBootTrace trace{};
    nvs_handle_t config;
    esp_err_t result = nvs_open("ventible", NVS_READONLY, &config);
    if (result == ESP_OK) {
        size_t size = sizeof(trace);
        result = nvs_get_blob(config, "trace", &trace, &size);
        nvs_close(config);
        if (result == ESP_OK) {
            if (!validBluetoothTrace(trace, size)) {
                result = ESP_ERR_INVALID_STATE;
            } else {
                bluetoothFlashBootId = trace.bootId;
                bluetoothFlashCount = trace.count;
                previousBluetoothBootId = trace.bootId;
                previousBluetoothTraceAvailable = true;
                bluetoothTrace = trace;
                bluetoothGuarded = !trace.finished;
            }
        }
    }
    if (result != ESP_ERR_NVS_NOT_FOUND) bluetoothFlashError = result;
}

static void resetBluetoothBootTrace(uint32_t bootId) {
    bluetoothTrace = {};
    bluetoothTrace.bootId = bootId;
    bluetoothTrace.signature = bluetoothTraceSignature;
}

static void beginBluetoothBootTrace(uint32_t bootId) {
    currentBluetoothBootId = bootId;
    resetBluetoothBootTrace(bootId);
    restoreBluetoothTrace();
}

static void recordBluetoothMemory() {
    const auto freeInternal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const auto largestInternal = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    portENTER_CRITICAL(&bluetoothTraceLock);
    bluetoothTrace.freeBefore = freeInternal;
    bluetoothTrace.largestBefore = largestInternal;
    portEXIT_CRITICAL(&bluetoothTraceLock);
}

static void markBluetoothBoot(BluetoothBootStage stage, BluetoothBootPhase phase, int32_t code = bluetoothTraceNoCode) {
    const auto uptime = static_cast<uint32_t>(esp_timer_get_time() / 1000);
    const auto freeInternal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const auto largestInternal = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    portENTER_CRITICAL(&bluetoothTraceLock);
    const uint32_t index = bluetoothTrace.count;
    if (index < bluetoothTraceCapacity) {
        auto &event = bluetoothTrace.events[index];
        event.stage = uint8_t(stage);
        event.phase = uint8_t(phase);
        event.uptimeMs = uptime;
        event.code = code;
        event.freeInternal = freeInternal;
        event.largestInternal = largestInternal;
        bluetoothTrace.count = index + 1;
    }
    portEXIT_CRITICAL(&bluetoothTraceLock);
    // Commit before a Bluetooth call can stall. The GAP callback leaves flash writes to loop().
    if (phase == BluetoothBootPhase::Before) saveBluetoothTrace();
    if (phase == BluetoothBootPhase::Result) bluetoothTraceFlashPending = true;
}

static void finishBluetoothTrace() {
    portENTER_CRITICAL(&bluetoothTraceLock);
    bluetoothTrace.finished = true;
    portEXIT_CRITICAL(&bluetoothTraceLock);
    saveBluetoothTrace();
}

static esp_err_t bluetoothBootTraceResponse(httpd_req_t *request) {
    portENTER_CRITICAL(&bluetoothTraceLock);
    const auto trace = bluetoothTrace;
    const auto flashBootId = bluetoothFlashBootId;
    const auto flashCount = bluetoothFlashCount;
    const auto flashError = bluetoothFlashError;
    portEXIT_CRITICAL(&bluetoothTraceLock);
    const bool available = trace.count != 0;
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    char bootId[12] = "null", chunk[448];
    if (available) snprintf(bootId, sizeof(bootId), "\"%08lx\"", static_cast<unsigned long>(trace.bootId));
    char previousId[12] = "null";
    if (previousBluetoothTraceAvailable)
        snprintf(previousId, sizeof(previousId), "\"%08lx\"", static_cast<unsigned long>(previousBluetoothBootId));
    snprintf(chunk, sizeof(chunk), "{\"trace_disponible\":%s,\"demarrage_precedent\":%s,\"trace_demarrage\":%s,"
             "\"raison_reinitialisation\":%d,\"bluetooth_suspendu\":%s,\"ram_interne_avant\":%u,"
             "\"bloc_interne_max_avant\":%u,\"initialisation_terminee\":%s,"
             "\"etapes_sauvees_flash\":%u,\"erreur_flash\":%d,\"etapes\":[",
             available ? "true" : "false", previousId, bootId, int(esp_reset_reason()),
             bluetoothGuarded ? "true" : "false", unsigned(trace.freeBefore), unsigned(trace.largestBefore),
             trace.finished ? "true" : "false", trace.bootId == flashBootId ? unsigned(flashCount) : 0U,
             int(flashError));
    if (httpd_resp_sendstr_chunk(request, chunk) != ESP_OK) return ESP_FAIL;
    for (uint32_t i = 0; i < trace.count; ++i) {
        const auto &event = trace.events[i];
        char code[16] = "null";
        if (event.code != bluetoothTraceNoCode) snprintf(code, sizeof(code), "%ld", static_cast<long>(event.code));
        snprintf(chunk, sizeof(chunk), "%s{\"etape\":\"%s\",\"phase\":\"%s\",\"ms_depuis_demarrage\":%lu,\"code\":%s,"
                 "\"memoire_interne_octets\":%u,\"bloc_interne_max_octets\":%u}",
                 i ? "," : "", bluetoothBootStages[event.stage], bluetoothBootPhases[event.phase],
                 static_cast<unsigned long>(event.uptimeMs), code, unsigned(event.freeInternal), unsigned(event.largestInternal));
        if (httpd_resp_sendstr_chunk(request, chunk) != ESP_OK) return ESP_FAIL;
    }
    if (httpd_resp_sendstr_chunk(request, "]}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}
#endif
