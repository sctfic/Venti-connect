#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <atomic>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_http_server.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
#include <stdint.h>
#include <stdio.h>

enum class BluetoothBootStage : uint32_t {
    Queue, Device, Mtu, GapHandler, Server, Service, TelemetryCharacteristic,
    TelemetryConfiguration, Write2a3b, Write2a3c, StartService, InitialTelemetry,
    AdvertisementData, StartAdvertising, AdvertisingResult,
    ControllerInit, ControllerEnable, BluedroidInit, BluedroidEnable, ReleaseClassic, Count,
};

enum class BluetoothBootPhase : uint32_t { Before, After, Failed, Result, Count };

static constexpr const char *bluetoothBootStages[] = {
    "xQueueCreate", "BLEDevice::init", "BLEDevice::setMTU", "BLEDevice::setCustomGapHandler",
    "BLEDevice::createServer", "BLEServer::createService", "createCharacteristic_2a38",
    "configurer_2a38", "createCharacteristic_2a3b", "createCharacteristic_2a3c", "BLEService::start",
    "publishRadioTelemetry", "setAdvertisementData", "BLEDevice::startAdvertising", "ESP_GAP_BLE_ADV_START_COMPLETE_EVT",
    "esp_bt_controller_init", "esp_bt_controller_enable", "esp_bluedroid_init", "esp_bluedroid_enable",
    "esp_bt_controller_mem_release(CLASSIC)",
};
static constexpr const char *bluetoothBootPhases[] = {"avant", "apres", "echec", "resultat"};
static_assert(sizeof(bluetoothBootStages) / sizeof(bluetoothBootStages[0]) == uint32_t(BluetoothBootStage::Count),
              "Chaque étape doit avoir un libellé.");
static_assert(sizeof(bluetoothBootPhases) / sizeof(bluetoothBootPhases[0]) == uint32_t(BluetoothBootPhase::Count),
              "Chaque phase doit avoir un libellé.");

static constexpr uint32_t bluetoothTraceSignature = 0x56425402;
static constexpr uint32_t bluetoothTraceCapacity = 40;
static constexpr int32_t bluetoothTraceNoCode = INT32_MIN;

struct BluetoothBootEvent {
    uint8_t stage;
    uint8_t phase;
    uint32_t uptimeMs;
    int32_t code;
};

struct BluetoothBootTrace {
    uint32_t signature;
    uint32_t bootId;
    uint32_t count;
    uint32_t freeBefore;
    uint32_t largestBefore;
    bool finished;
    bool guarded;
    BluetoothBootEvent events[bluetoothTraceCapacity];
};

RTC_NOINIT_ATTR static volatile BluetoothBootTrace retainedBluetoothTrace;
static BluetoothBootTrace previousBluetoothTrace;
static portMUX_TYPE bluetoothTraceLock = portMUX_INITIALIZER_UNLOCKED;
static std::atomic<bool> bluetoothGuarded{false};
enum class BluetoothActivation : uint8_t { Off, Requested, Started };
static std::atomic<BluetoothActivation> bluetoothActivation{BluetoothActivation::Off};
static std::atomic<bool> bluetoothStarting{false};
static uint32_t currentBluetoothBootId;

static void copyBluetoothTrace(BluetoothBootTrace &trace) {
    trace.signature = bluetoothTraceSignature;
    trace.bootId = retainedBluetoothTrace.bootId;
    trace.freeBefore = retainedBluetoothTrace.freeBefore;
    trace.largestBefore = retainedBluetoothTrace.largestBefore;
    trace.finished = retainedBluetoothTrace.finished;
    for (uint32_t i = 0; i < retainedBluetoothTrace.count && i < bluetoothTraceCapacity; ++i) {
        const auto &event = retainedBluetoothTrace.events[i];
        const uint8_t stage = event.stage, phase = event.phase;
        if (stage >= uint8_t(BluetoothBootStage::Count) || phase >= uint8_t(BluetoothBootPhase::Count)) break;
        trace.events[trace.count++] = {stage, phase, event.uptimeMs, event.code};
    }
}

static void resetBluetoothBootTrace(uint32_t bootId) {
    retainedBluetoothTrace.signature = 0;
    __sync_synchronize();
    retainedBluetoothTrace.bootId = bootId;
    retainedBluetoothTrace.count = 0;
    retainedBluetoothTrace.freeBefore = retainedBluetoothTrace.largestBefore = 0;
    retainedBluetoothTrace.finished = retainedBluetoothTrace.guarded = false;
    __sync_synchronize();
    retainedBluetoothTrace.signature = bluetoothTraceSignature;
}

static void beginBluetoothBootTrace(uint32_t bootId) {
    currentBluetoothBootId = bootId;
    const auto reason = esp_reset_reason();
    const bool warm = reason != ESP_RST_POWERON && reason != ESP_RST_BROWNOUT && reason != ESP_RST_UNKNOWN;
    if (warm && retainedBluetoothTrace.signature == bluetoothTraceSignature && retainedBluetoothTrace.count) {
        copyBluetoothTrace(previousBluetoothTrace);
        const bool unexpectedReset = reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT ||
                                     reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT;
        if (retainedBluetoothTrace.guarded ||
            (unexpectedReset && previousBluetoothTrace.count && !previousBluetoothTrace.finished)) {
            retainedBluetoothTrace.guarded = true;
            bluetoothGuarded = true;
        }
        return;
    }
    resetBluetoothBootTrace(bootId);
}

static void recordBluetoothMemory() {
    retainedBluetoothTrace.freeBefore = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    retainedBluetoothTrace.largestBefore = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

static void markBluetoothBoot(BluetoothBootStage stage, BluetoothBootPhase phase, int32_t code = bluetoothTraceNoCode) {
    const auto uptime = static_cast<uint32_t>(esp_timer_get_time() / 1000);
    portENTER_CRITICAL(&bluetoothTraceLock);
    const uint32_t index = retainedBluetoothTrace.count;
    if (index < bluetoothTraceCapacity) {
        auto &event = retainedBluetoothTrace.events[index];
        event.stage = uint8_t(stage);
        event.phase = uint8_t(phase);
        event.uptimeMs = uptime;
        event.code = code;
        // A panic between writes must leave the preceding entries readable after reset.
        __sync_synchronize();
        retainedBluetoothTrace.count = index + 1;
    }
    portEXIT_CRITICAL(&bluetoothTraceLock);
}

static esp_err_t bluetoothBootTraceResponse(httpd_req_t *request) {
    BluetoothBootTrace current{};
    portENTER_CRITICAL(&bluetoothTraceLock);
    if (retainedBluetoothTrace.bootId == currentBluetoothBootId && retainedBluetoothTrace.count)
        copyBluetoothTrace(current);
    portEXIT_CRITICAL(&bluetoothTraceLock);
    const auto &trace = current.count ? current : previousBluetoothTrace;
    const bool available = trace.signature == bluetoothTraceSignature;
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    char bootId[12] = "null", chunk[344];
    if (available) snprintf(bootId, sizeof(bootId), "\"%08lx\"", static_cast<unsigned long>(trace.bootId));
    char previousId[12] = "null";
    if (previousBluetoothTrace.signature == bluetoothTraceSignature)
        snprintf(previousId, sizeof(previousId), "\"%08lx\"", static_cast<unsigned long>(previousBluetoothTrace.bootId));
    snprintf(chunk, sizeof(chunk), "{\"trace_disponible\":%s,\"demarrage_precedent\":%s,\"trace_demarrage\":%s,"
             "\"raison_reinitialisation\":%d,\"bluetooth_suspendu\":%s,\"ram_interne_avant\":%u,"
             "\"bloc_interne_max_avant\":%u,\"etapes\":[",
             available ? "true" : "false", previousId, bootId, int(esp_reset_reason()),
             bluetoothGuarded ? "true" : "false", unsigned(trace.freeBefore), unsigned(trace.largestBefore));
    if (httpd_resp_sendstr_chunk(request, chunk) != ESP_OK) return ESP_FAIL;
    for (uint32_t i = 0; i < trace.count; ++i) {
        const auto &event = trace.events[i];
        char code[16] = "null";
        if (event.code != bluetoothTraceNoCode) snprintf(code, sizeof(code), "%ld", static_cast<long>(event.code));
        snprintf(chunk, sizeof(chunk), "%s{\"etape\":\"%s\",\"phase\":\"%s\",\"ms_depuis_demarrage\":%lu,\"code\":%s}",
                 i ? "," : "", bluetoothBootStages[event.stage], bluetoothBootPhases[event.phase],
                 static_cast<unsigned long>(event.uptimeMs), code);
        if (httpd_resp_sendstr_chunk(request, chunk) != ESP_OK) return ESP_FAIL;
    }
    if (httpd_resp_sendstr_chunk(request, "]}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}
#endif
