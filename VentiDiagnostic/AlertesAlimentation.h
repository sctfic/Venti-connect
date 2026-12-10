#pragma once
#include <nvs.h>

static constexpr unsigned supplySlots = 81;
static constexpr unsigned supplySlotSeconds = 3 * 3600;
struct SupplyAlertHour {
    uint32_t slot, count, minimumAt, lastAt;
    int16_t minimum;
    uint16_t reserved;
};
static SupplyAlertHour supplyAlerts[supplySlots];
static uint32_t supplyAcknowledged;
static bool supplyPersistenceError;
static SemaphoreHandle_t supplyStoreMutex;

static void loadSupplyAlerts() {
    supplyStoreMutex = xSemaphoreCreateMutex();
    nvs_handle_t config;
    if (nvs_open("ventialim", NVS_READONLY, &config) != ESP_OK) return;
    nvs_get_u32(config, "vu", &supplyAcknowledged);
    for (unsigned i = 0; i < supplySlots; ++i) {
        char key[12];snprintf(key, sizeof(key), "h%u", i);
        SupplyAlertHour entry{};size_t length = sizeof(entry);
        if (nvs_get_blob(config, key, &entry, &length) == ESP_OK && length == sizeof(entry) &&
            entry.slot % supplySlots == i && entry.count && entry.minimum > 0 && entry.minimum < 2300 &&
            entry.lastAt / supplySlotSeconds == entry.slot && entry.minimumAt >= firstHistoryClock)
            supplyAlerts[i] = entry;
    }
    nvs_close(config);
}

// Three fresh low readings spanning ten seconds. A normal/missing sample cancels the candidate.
struct SupplyConfirmation {
    unsigned long firstMs = 0, lastMs = 0;
    uint32_t minimumAt = 0;
    int16_t minimum = noHistoryValue;
    unsigned count = 0;
    bool sample(unsigned long ms, uint32_t stamp, int16_t voltage) {
        if (voltage == noHistoryValue || voltage >= 2300) { count = 0; return false; }
        if (count && (ms - lastMs > 6000 || ms - firstMs > 12000)) count = 0;
        if (!count) { firstMs = lastMs = ms; minimum = voltage; minimumAt = stamp; count = 1; return false; }
        if (voltage < minimum) { minimum = voltage; minimumAt = stamp; }
        if (ms - lastMs < 5000) return false;
        lastMs = ms;
        return ++count == 3 && ms - firstMs >= 10000;
    }
};
static SupplyConfirmation supplyConfirmation;
static unsigned long lastSupplyAdcAt;

static void recordSupplyHistory(uint32_t stamp, int16_t voltage, unsigned long adcAt) {
    if (firmwareMaintenance) { supplyConfirmation.count = 0; return; }
    if (adcAt == lastSupplyAdcAt && voltage != noHistoryValue) return;
    lastSupplyAdcAt = adcAt;
    if (!supplyConfirmation.sample(millis(), stamp, voltage)) return;
    supplyConfirmation.count = 0;
    if (!supplyStoreMutex) return;
    xSemaphoreTake(supplyStoreMutex, portMAX_DELAY);
    const unsigned index = stamp / supplySlotSeconds % supplySlots;
    SupplyAlertHour entry;
    portENTER_CRITICAL(&localHistoryLock);
    entry = supplyAlerts[index];
    portEXIT_CRITICAL(&localHistoryLock);
    if (entry.slot != stamp / supplySlotSeconds) entry = {stamp / supplySlotSeconds, 0, supplyConfirmation.minimumAt, 0, supplyConfirmation.minimum, 0};
    if (supplyConfirmation.minimum < entry.minimum) { entry.minimum = supplyConfirmation.minimum; entry.minimumAt = supplyConfirmation.minimumAt; }
    ++entry.count;entry.lastAt = stamp;
    nvs_handle_t config;
    esp_err_t result = nvs_open("ventialim", NVS_READWRITE, &config);
    if (result == ESP_OK) {
        char key[12];snprintf(key, sizeof(key), "h%u", index);
        result = nvs_set_blob(config, key, &entry, sizeof(entry));
        if (result == ESP_OK) result = nvs_commit(config);
        nvs_close(config);
    }
    portENTER_CRITICAL(&localHistoryLock);
    supplyAlerts[index] = entry;supplyPersistenceError = result != ESP_OK;
    portEXIT_CRITICAL(&localHistoryLock);
    xSemaphoreGive(supplyStoreMutex);
}

static bool supplyAlertVisible(const SupplyAlertHour &entry, uint32_t now) {
    // Keep only hourly summaries entirely inside the last ten days.
    return entry.count && entry.slot <= now / supplySlotSeconds && uint64_t(entry.slot) * supplySlotSeconds >= now - 10 * 86400;
}
static void formatSupplyHistory(char *buffer, size_t capacity) {
    const time_t clock = time(nullptr);const uint32_t now = clock >= firstHistoryClock ? uint32_t(clock) : 0;
    uint32_t count = 0, minimumAt = 0, lastAt = 0, acknowledged;
    int16_t minimum = noHistoryValue;bool error;
    portENTER_CRITICAL(&localHistoryLock);
    for (const auto &entry : supplyAlerts) if (now && supplyAlertVisible(entry, now)) {
        count += entry.count;lastAt = max(lastAt, entry.lastAt);
        if (minimum == noHistoryValue || entry.minimum < minimum) { minimum = entry.minimum;minimumAt = entry.minimumAt; }
    }
    acknowledged = supplyAcknowledged;error = supplyPersistenceError;
    portEXIT_CRITICAL(&localHistoryLock);
    char value[12];formatHistoryValue(value, sizeof(value), minimum);
    snprintf(buffer, capacity, "{\"seuil_V\":23,\"minimum_V\":%s,\"minimum_utc\":%lu,\"derniere_baisse_utc\":%lu,"
        "\"releves_sous_seuil\":%lu,\"acquitte_utc\":%lu,\"nouvelle_alerte\":%s,\"fenetre_max_h\":240,\"erreur_persistance\":%s}",
        value,(unsigned long)minimumAt,(unsigned long)lastAt,(unsigned long)count,(unsigned long)acknowledged,
        lastAt > acknowledged ? "true" : "false",error ? "true" : "false");
}

static esp_err_t supplyAlertDetails(httpd_req_t *request) {
    httpd_resp_set_type(request,"application/json");httpd_resp_set_hdr(request,"Cache-Control","no-store");
    char text[320];formatSupplyHistory(text,sizeof(text));
    if (httpd_resp_sendstr_chunk(request,"{\"resume\":") != ESP_OK || httpd_resp_sendstr_chunk(request,text) != ESP_OK ||
        httpd_resp_sendstr_chunk(request,",\"heures\":[") != ESP_OK) return ESP_FAIL;
    const time_t clock = time(nullptr);bool first = true;
    if (clock >= firstHistoryClock) for (unsigned i = 0; i < supplySlots; ++i) {
        portENTER_CRITICAL(&localHistoryLock);const auto entry = supplyAlerts[i];portEXIT_CRITICAL(&localHistoryLock);
        if (!supplyAlertVisible(entry,uint32_t(clock))) continue;
        snprintf(text,sizeof(text),"%s{\"heure_utc\":%lu,\"nombre\":%lu,\"minimum_V\":%.2f,\"minimum_utc\":%lu,\"derniere_utc\":%lu}",
            first?"":",",(unsigned long)(entry.slot*supplySlotSeconds),(unsigned long)entry.count,entry.minimum/100.0,
            (unsigned long)entry.minimumAt,(unsigned long)entry.lastAt);first = false;
        if (httpd_resp_sendstr_chunk(request,text) != ESP_OK) return ESP_FAIL;
    }
    if (httpd_resp_sendstr_chunk(request,"]}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request,nullptr,0);
}

static esp_err_t acknowledgeSupplyAlerts(httpd_req_t *request) {
    if (const auto *rejection = localActionRejection(request)) return sendText(request,"403 Forbidden",rejection->message);
    char value[16];
    if (request->content_len || httpd_req_get_hdr_value_str(request,"X-Venti-Alert",value,sizeof(value)) != ESP_OK)
        return sendText(request,"400 Bad Request","Identifiant manquant.");
    char *end;const unsigned long seen = strtoul(value,&end,10);
    if (!*value || *end || !seen || seen > uint32_t(time(nullptr))) return sendText(request,"400 Bad Request","Identifiant invalide.");
    if (!supplyStoreMutex) return sendText(request,"503 Service Unavailable","Mémoire indisponible.");
    xSemaphoreTake(supplyStoreMutex,portMAX_DELAY);
    const uint32_t acknowledged = max(supplyAcknowledged,uint32_t(seen));
    nvs_handle_t config;esp_err_t result = nvs_open("ventialim",NVS_READWRITE,&config);
    if (result == ESP_OK) {result = nvs_set_u32(config,"vu",acknowledged);if(result == ESP_OK)result=nvs_commit(config);nvs_close(config);}
    if (result == ESP_OK) {portENTER_CRITICAL(&localHistoryLock);supplyAcknowledged=acknowledged;portEXIT_CRITICAL(&localHistoryLock);}
    xSemaphoreGive(supplyStoreMutex);
    return sendText(request,result == ESP_OK?"200 OK":"500 Internal Server Error",result == ESP_OK?"Alertes consultées.":"Acquittement non enregistré.");
}
