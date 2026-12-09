#pragma once

#include <cerrno>
#include <freertos/stream_buffer.h>

enum class FirmwareImage { Application, Package, Reference };
static constexpr size_t firmwareBlockSize = 8192;

struct FirmwareProgress {
    uint32_t id = 0;
    size_t written = 0, total = 0;
    const char *phase = "attente";
    const char *error = "";
    bool ready = false, done = false;
};

static FirmwareProgress transferProgress;
static portMUX_TYPE transferProgressLock = portMUX_INITIALIZER_UNLOCKED;
static SemaphoreHandle_t transferMutex;
static StreamBufferHandle_t transferStream;
static std::atomic<bool> transferCancelled{false};
static size_t transferReceived, transferLength;
static FirmwareImage transferImage;

static bool waitForProbeIdle();
static void wakeProbeAfterMaintenance();

static bool enterFirmwareMaintenance() {
    bool idle = false;
    return firmwareMaintenance.compare_exchange_strong(idle, true);
}

static void leaveFirmwareMaintenance() {
    if (restartScheduled) return;
    firmwareMaintenance = false;
    wakeProbeAfterMaintenance();
}

class ScopedFirmwareMaintenance {
    const bool acquired = enterFirmwareMaintenance();
public:
    ~ScopedFirmwareMaintenance() { if (acquired) leaveFirmwareMaintenance(); }
    bool ready() const { return acquired && waitForProbeIdle(); }
};

static esp_err_t firmwareMaintenanceUnavailable(httpd_req_t *request) {
    httpd_resp_set_hdr(request, "Retry-After", "3");
    return sendText(request, "503 Service Unavailable", "Mise à jour en cours ou centrale en préparation.");
}

static FirmwareProgress firmwareProgress() {
    portENTER_CRITICAL(&transferProgressLock);
    const auto progress = transferProgress;
    portEXIT_CRITICAL(&transferProgressLock);
    return progress;
}

class FirmwareInput {
    httpd_req_t *request;
    const int64_t deadline;
public:
    const size_t length;
    const bool replace;
    FirmwareInput(httpd_req_t *request, size_t length, bool replace)
        : request(request), deadline(esp_timer_get_time() + (request ? 120000000LL : 600000000LL)),
          length(length), replace(replace) {}

    bool receive(uint8_t *buffer, size_t count) {
        int64_t last = esp_timer_get_time();
        while (count) {
            const int64_t now = esp_timer_get_time();
            if (now > deadline) return false;
            size_t received;
            if (request) {
                const int n = httpd_req_recv(request, reinterpret_cast<char *>(buffer), count);
                if (n <= 0) return false;
                received = n;
            } else {
                if (transferCancelled || now - last > 12000000LL) return false;
                received = xStreamBufferReceive(transferStream, buffer, count, pdMS_TO_TICKS(500));
                if (!received) continue;
                last = esp_timer_get_time();
            }
            buffer += received;
            count -= received;
        }
        return true;
    }

    void progress(const char *phase, size_t written, size_t total) {
        if (request) return;
        portENTER_CRITICAL(&transferProgressLock);
        transferProgress.phase = phase;
        transferProgress.written = written;
        transferProgress.total = total;
        portEXIT_CRITICAL(&transferProgressLock);
    }

    esp_err_t reply(const char *status, const char *message) {
        if (request) return sendText(request, status, message);
        portENTER_CRITICAL(&transferProgressLock);
        transferProgress.phase = "erreur";
        transferProgress.error = message;
        portEXIT_CRITICAL(&transferProgressLock);
        return ESP_FAIL;
    }

    esp_err_t restarted() {
        const auto result = queueRestart(request);
        if (!request) {
            portENTER_CRITICAL(&transferProgressLock);
            transferProgress.phase = "redemarrage";
            portEXIT_CRITICAL(&transferProgressLock);
        }
        return result;
    }
};

static esp_err_t processFirmware(FirmwareInput &input, bool restore);
static esp_err_t processPackage(FirmwareInput &input, bool install);

static bool prepareFirmwareStream(FirmwareInput &input) {
    if (!waitForProbeIdle()) {
        input.reply("503 Service Unavailable", "Probe n’a pas libéré ses ressources à temps.");
        return false;
    }

    xSemaphoreTake(transferMutex, portMAX_DELAY);
    transferStream = xStreamBufferCreate(2 * firmwareBlockSize, 1);
    const bool ready = transferStream != nullptr;
    if (ready) {
        portENTER_CRITICAL(&transferProgressLock);
        transferProgress.ready = true;
        portEXIT_CRITICAL(&transferProgressLock);
    }
    xSemaphoreGive(transferMutex);
    if (!ready) input.reply("503 Service Unavailable", "Mémoire insuffisante pour ouvrir le transfert.");
    return ready;
}

static void firmwareWorker(void *) {
    FirmwareInput input(nullptr, transferLength, transferImage != FirmwareImage::Reference);
    if (prepareFirmwareStream(input)) {
        if (transferImage == FirmwareImage::Package) processPackage(input, true);
        else processFirmware(input, transferImage == FirmwareImage::Reference);
    }

    xSemaphoreTake(transferMutex, portMAX_DELAY);
    if (transferStream) vStreamBufferDelete(transferStream);
    transferStream = nullptr;
    portENTER_CRITICAL(&transferProgressLock);
    transferProgress.done = true;
    portEXIT_CRITICAL(&transferProgressLock);
    leaveFirmwareMaintenance();
    xSemaphoreGive(transferMutex);
    vTaskDelete(nullptr);
}

static esp_err_t firmwareProgressResponse(httpd_req_t *request) {
    const auto state = firmwareProgress();
    char json[390];
    snprintf(json, sizeof(json), "{\"id\":%lu,\"phase\":\"%s\",\"ecrits\":%u,\"total\":%u,"
             "\"pret\":%s,\"termine\":%s,\"erreur\":\"%s\",\"demarrage\":\"%s\",\"bloc\":%u}",
             static_cast<unsigned long>(state.id), state.phase, unsigned(state.written), unsigned(state.total),
             state.ready ? "true" : "false", state.done ? "true" : "false", state.error, otaBootId,
             unsigned(firmwareBlockSize));
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_sendstr(request, json);
}

static bool firmwareNumberHeader(httpd_req_t *request, const char *name, unsigned long &number) {
    char value[12], *end;
    if (httpd_req_get_hdr_value_str(request, name, value, sizeof(value)) != ESP_OK ||
        value[0] < '0' || value[0] > '9')
        return false;
    errno = 0;
    number = strtoul(value, &end, 10);
    return !*end && errno != ERANGE;
}

static esp_err_t beginFirmwareTransfer(httpd_req_t *request) {
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    if (!transferMutex) return sendText(request, "503 Service Unavailable", "Transfert indisponible.");
    unsigned long length;
    if (request->content_len || !firmwareNumberHeader(request, "X-Venti-Length", length) ||
        !length || length > 2110000)
        return sendText(request, "400 Bad Request", "Taille de transfert incorrecte.");
    FirmwareImage image;
    if (headerEquals(request, "X-Venti-Image", "boisurel") && length == referenceSize) image = FirmwareImage::Reference;
    else if (headerEquals(request, "X-Venti-Replace", "oui") && headerEquals(request, "X-Venti-Image", "github"))
        image = FirmwareImage::Package;
    else if (headerEquals(request, "X-Venti-Replace", "oui") && headerEquals(request, "X-Venti-Image", "application"))
        image = FirmwareImage::Application;
    else return sendText(request, "400 Bad Request", "Type d’image ou autorisation de remplacement manquante.");
    if (motorForced()) return sendText(request, "409 Conflict", "Quitte le forçage moteur avant la mise à jour.");

    xSemaphoreTake(transferMutex, portMAX_DELAY);
    if (restartScheduled || !enterFirmwareMaintenance()) {
        xSemaphoreGive(transferMutex);
        return sendText(request, "409 Conflict", "Un transfert ou un redémarrage est en cours.");
    }
    transferLength = length;
    transferImage = image;
    transferReceived = 0;
    transferCancelled = false;
    const uint32_t id = esp_random() | 1U;
    portENTER_CRITICAL(&transferProgressLock);
    transferProgress = {};
    transferProgress.id = id;
    transferProgress.phase = "preparation";
    portEXIT_CRITICAL(&transferProgressLock);
    if (xTaskCreate(firmwareWorker, "venti-ota", 6144, nullptr, 4, nullptr) != pdPASS) {
        portENTER_CRITICAL(&transferProgressLock);
        transferProgress = {};
        portEXIT_CRITICAL(&transferProgressLock);
        leaveFirmwareMaintenance();
        xSemaphoreGive(transferMutex);
        return sendText(request, "503 Service Unavailable", "Impossible de démarrer le transfert.");
    }
    xSemaphoreGive(transferMutex);
    return firmwareProgressResponse(request);
}

static esp_err_t appendFirmwareBlock(httpd_req_t *request) {
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    if (!transferMutex) return sendText(request, "503 Service Unavailable", "Transfert indisponible.");
    unsigned long id, offset;
    if (!firmwareNumberHeader(request, "X-Venti-Transfer", id) ||
        !firmwareNumberHeader(request, "X-Venti-Offset", offset) ||
        !headerEquals(request, "Content-Type", "application/octet-stream") ||
        !request->content_len || request->content_len > firmwareBlockSize)
        return sendText(request, "400 Bad Request", "Bloc de transfert invalide.");
    xSemaphoreTake(transferMutex, portMAX_DELAY);
    const auto state = firmwareProgress();
    if (id != state.id || offset != transferReceived || request->content_len > transferLength - transferReceived) {
        xSemaphoreGive(transferMutex);
        return sendText(request, "409 Conflict", "Position ou identifiant de transfert incorrect.");
    }
    if (!state.ready && !state.done && !state.error[0]) {
        xSemaphoreGive(transferMutex);
        return firmwareMaintenanceUnavailable(request);
    }
    if (!transferStream || state.error[0]) {
        xSemaphoreGive(transferMutex);
        return firmwareProgressResponse(request);
    }
    uint8_t bytes[1024];
    size_t remaining = request->content_len;
    const int64_t deadline = esp_timer_get_time() + 5000000;
    while (remaining && esp_timer_get_time() < deadline) {
        const int n = httpd_req_recv(request, reinterpret_cast<char *>(bytes), min(remaining, sizeof(bytes)));
        if (n <= 0) break;
        if (xStreamBufferSend(transferStream, bytes, n, pdMS_TO_TICKS(750)) != size_t(n)) break;
        remaining -= n;
        transferReceived += n;
    }
    if (remaining) transferCancelled = true;
    xSemaphoreGive(transferMutex);
    if (remaining && !firmwareProgress().error[0])
        return sendText(request, "503 Service Unavailable", "La réception d’un bloc a été interrompue.");
    return firmwareProgressResponse(request);
}
