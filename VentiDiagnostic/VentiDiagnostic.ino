#include <WiFi.h>
#include <Wire.h>
#include <atomic>
#include <driver/pcnt.h>
#include <esp_app_format.h>
#include <esp_heap_caps.h>
#include <esp_http_server.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "AccesWifi.local.h"
#include "Retour.h"
#include "Centrale.h"
#include "Capteurs.h"
#include "MesuresAnalogiques.h"
#include "SondeRadio.h"

struct LocalActionRejection {
    const char *reason;
    const char *message;
};

#ifndef VENTI_VERSION
#define VENTI_VERSION "0.4.20"
#endif

#if CONFIG_IDF_TARGET_ESP32S3
constexpr char networkName[] = "VentiDiagnostic-S3";
constexpr esp_chip_id_t targetChip = ESP_CHIP_ID_ESP32S3;
#else
constexpr char networkName[] = "VentiDiagnostic";
constexpr esp_chip_id_t targetChip = ESP_CHIP_ID_ESP32;
#endif



static esp_timer_handle_t restartTimer;
static std::atomic<bool> restartScheduled{false};
static char otaBootId[9];
static bool otaRoutesReady;
static int64_t receiveDeadline;
static int64_t verifiedUntil;
// Auto-accept after the local OTA routes have been registered. No user action or countdown.
extern "C" bool verifyRollbackLater(void) { return true; }
static uint8_t uploadBuffer[4096];

#if CONFIG_IDF_TARGET_ESP32
static std::atomic<bool> tachometerReady{false};
static unsigned long tachometerStarted;
static std::atomic<int> fanRpm{-1};

static bool startTachometer() {
    pcnt_config_t counter = {};
    counter.pulse_gpio_num = 13;
    counter.ctrl_gpio_num = PCNT_PIN_NOT_USED;
    counter.lctrl_mode = PCNT_MODE_KEEP;
    counter.hctrl_mode = PCNT_MODE_KEEP;
    counter.pos_mode = PCNT_COUNT_INC;
    counter.neg_mode = PCNT_COUNT_DIS;
    counter.counter_h_lim = 10000;
    counter.counter_l_lim = -1;
    counter.unit = PCNT_UNIT_0;
    counter.channel = PCNT_CHANNEL_0;
    tachometerStarted = millis();
    return pcnt_unit_config(&counter) == ESP_OK &&
           pcnt_counter_pause(PCNT_UNIT_0) == ESP_OK &&
           pcnt_set_filter_value(PCNT_UNIT_0, 500) == ESP_OK &&
           pcnt_filter_enable(PCNT_UNIT_0) == ESP_OK &&
           pcnt_counter_clear(PCNT_UNIT_0) == ESP_OK &&
           pcnt_counter_resume(PCNT_UNIT_0) == ESP_OK;
}

static void sampleTachometer() {
    if (!tachometerReady) return;
    const unsigned long now = millis();
    const unsigned long elapsed = now - tachometerStarted;
    if (elapsed < 1000) return;
    int16_t pulses = 0;
    if (pcnt_counter_pause(PCNT_UNIT_0) != ESP_OK ||
        pcnt_get_counter_value(PCNT_UNIT_0, &pulses) != ESP_OK ||
        pcnt_counter_clear(PCNT_UNIT_0) != ESP_OK ||
        pcnt_counter_resume(PCNT_UNIT_0) != ESP_OK) {
        tachometerReady = false;
        fanRpm.store(-1);
        return;
    }
    tachometerStarted = now;
    fanRpm.store((30000UL * unsigned(pulses) + elapsed / 2) / elapsed);
}

static unsigned readingAdc(uint8_t pin) {
    constexpr unsigned samples = 16;
    analogRead(pin);
    unsigned sum = 0;
    for (unsigned index = 0; index < samples; ++index) sum += analogRead(pin);
    return (sum + samples / 2) / samples;
}

struct AnalogSnapshot {
    unsigned panel, outside, supply, rail, supplyMv, railMv;
};

static AnalogSnapshot dashboardAnalog();
static AnalogSnapshot lastAnalog;
static portMUX_TYPE analogLock = portMUX_INITIALIZER_UNLOCKED;

static void sampleDashboardAnalog() {
    const unsigned panel = readingAdc(32), outside = readingAdc(35);
    const unsigned supply = readingAdc(33), rail = readingAdc(34);
    const AnalogSnapshot sample{panel, outside, supply, rail, analogReadMilliVolts(33), railPinMilliVolts(rail)};
    portENTER_CRITICAL(&analogLock);
    lastAnalog = sample;
    portEXIT_CRITICAL(&analogLock);
}

static AnalogSnapshot dashboardAnalog() {
    portENTER_CRITICAL(&analogLock);
    const AnalogSnapshot sample = lastAnalog;
    portEXIT_CRITICAL(&analogLock);
    return sample;
}
#endif

#include "Interface.h"

static esp_err_t sendText(httpd_req_t *request, const char *status, const char *message) {
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "text/plain; charset=utf-8");
    return httpd_resp_sendstr(request, message);
}

static esp_err_t sendHtml(httpd_req_t *request, const char *body) {
    httpd_resp_set_hdr(request, "X-Venti-Boot", otaBootId);
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_sendstr(request, body);
}

static bool headerEquals(httpd_req_t *request, const char *name, const char *expected) {
    char value[48];
    return httpd_req_get_hdr_value_str(request, name, value, sizeof(value)) == ESP_OK &&
           strcmp(value, expected) == 0;
}

static IPAddress webAddress() {
    return VENTI_DHCP ? WiFi.localIP() : WiFi.softAPIP();
}

static bool usesIpAddress(httpd_req_t *request, const String &ip) {
    return headerEquals(request, "Host", ip.c_str()) ||
           headerEquals(request, "Host", (ip + ":80").c_str());
}

static esp_err_t sendLocalPage(httpd_req_t *request, const char *path, const char *body) {
    const IPAddress address = webAddress();
    if (!address) return sendText(request, "503 Service Unavailable", "Adresse IP indisponible.");
    const String ip = address.toString();
    if (usesIpAddress(request, ip)) return sendHtml(request, body);

    // Let any DNS name reach the UI. Its forms run from the device's own numeric origin.
    const String destination = String("http://") + ip + path;
    httpd_resp_set_hdr(request, "Location", destination.c_str());
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return sendText(request, "302 Found", "L’interface s’ouvre à l’adresse IP de la centrale.");
}

static const LocalActionRejection *localActionRejection(httpd_req_t *request) {
    static constexpr LocalActionRejection noAddress = {"adresse_wifi_indisponible",
        "Origine refusée. L’adresse IP de la centrale n’est pas encore disponible."};
    static constexpr LocalActionRejection wrongHost = {"hote_inattendu",
        "Origine refusée. Recharge la page de la centrale pour lancer l’action depuis son interface."};
    static constexpr LocalActionRejection crossSite = {"requete_inter_site",
        "Origine refusée. La requête provient d’un autre site. Ouvre directement la page de la centrale."};
    static constexpr LocalActionRejection wrongOrigin = {"origine_inattendue",
        "Origine refusée. Ouvre la page de la centrale en HTTP et lance l’action depuis cette page."};
    const IPAddress address = webAddress();
    if (!address) return &noAddress;
    const String ip = address.toString();
    if (!usesIpAddress(request, ip)) return &wrongHost;
    if (headerEquals(request, "Sec-Fetch-Site", "cross-site")) return &crossSite;
    const String origin = String("http://") + ip;
    if (httpd_req_get_hdr_value_len(request, "Origin") &&
        !headerEquals(request, "Origin", origin.c_str()) &&
        !headerEquals(request, "Origin", (origin + ":80").c_str())) return &wrongOrigin;
    return nullptr;
}

static bool pendingVerification() {
    const auto *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    return running && esp_ota_get_state_partition(running, &state) == ESP_OK &&
           (state == ESP_OTA_IMG_PENDING_VERIFY || state == ESP_OTA_IMG_NEW);
}

static bool selectedIsRunning() {
    const auto *running = esp_ota_get_running_partition();
    return running && esp_ota_get_boot_partition() == running;
}

static void acceptBootWhenReady() {
    static bool complete;
    static unsigned long previousAttempt;
    if (!otaRoutesReady || complete || restartScheduled) return;
    if (previousAttempt && millis() - previousAttempt < 5000UL) return;
    previousAttempt = millis();
    OtaLock lock;
    if (!lock || !selectedIsRunning()) return;
    const auto *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (!running || esp_ota_get_state_partition(running, &state) != ESP_OK) return;
    if (state == ESP_OTA_IMG_NEW || state == ESP_OTA_IMG_PENDING_VERIFY) {
        if (!powerForWrite() || esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return;
        if (esp_ota_get_state_partition(running, &state) != ESP_OK || state != ESP_OTA_IMG_VALID) return;
    }
    complete = true;
}

static esp_err_t lowSupply(httpd_req_t *request) {
    return sendText(request, "503 Service Unavailable", "Alimentation insuffisante. Écriture suspendue. Vérifie GPIO 25 et ADC 33.");
}

static esp_err_t updateStatus(httpd_req_t *request) {
    char json[360];
    snprintf(json, sizeof(json), "{\"demarrage\":\"%s\",\"version\":\"%s\",\"redemarrage\":%s,"
             "\"raison_reinitialisation\":%d,\"age_demarrage_s\":%llu,\"memoire_libre_octets\":%u,"
             "\"memoire_min_octets\":%u,\"bloc_libre_max_octets\":%u,\"pile_http_disponible_octets\":%u}",
             otaBootId, VENTI_VERSION, restartScheduled ? "true" : "false", int(esp_reset_reason()),
             static_cast<unsigned long long>(esp_timer_get_time() / 1000000), unsigned(esp_get_free_heap_size()),
             unsigned(esp_get_minimum_free_heap_size()), unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)),
             unsigned(uxTaskGetStackHighWaterMark(nullptr)));
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_sendstr(request, json);
}

static esp_err_t queueRestart(httpd_req_t *request) {
    restartScheduled = true;
    httpd_resp_set_hdr(request, "X-Venti-Boot", otaBootId);
    const auto result = sendText(request, "200 OK", "Image sélectionnée. Reconnecte-toi au Wi-Fi après le redémarrage.");
    if (esp_timer_start_once(restartTimer, 1500000) != ESP_OK) {
        delay(1500);
        ESP.restart();
    }
    return result;
}

#include "Moteur.h"

static esp_err_t rebootDevice(httpd_req_t *request) {
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    OtaLock lock;
    if (!lock || restartScheduled || motorBusy || pendingVerification() || !selectedIsRunning())
        return sendText(request, "409 Conflict", "Redémarrage indisponible. Arrête le test moteur et vérifie l’état OTA.");
    if (!powerForWrite()) return lowSupply(request);
    restartScheduled = true;
    if (esp_timer_start_once(restartTimer, 1500000) != ESP_OK) {
        restartScheduled = false;
        return sendText(request, "500 Internal Server Error", "Redémarrage impossible.");
    }
    return sendText(request, "202 Accepted", "Redémarrage demandé. Rouvre l’accueil dans quelques secondes.");
}

static esp_err_t restorePrevious(httpd_req_t *request) {
    if (motorBusy) return sendText(request, "409 Conflict", "Arrête le test moteur avant de changer de version.");
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    OtaLock lock;
    if (!lock || !selectedIsRunning()) return sendText(request, "409 Conflict", "Sélection de démarrage indisponible.");
    if (restartScheduled) return sendText(request, "409 Conflict", "Redémarrage en cours.");
    if (!esp_ota_check_rollback_is_possible()) {
        return sendText(request, "409 Conflict", "Aucune application précédente valide détectée.");
    }

    // IDF preserves its rollback selection rules, including a factory fallback.
    if (!powerForWrite()) return lowSupply(request);
    esp_ota_mark_app_invalid_rollback_and_reboot();
    return sendText(request, "500 Internal Server Error", "Le système n’a pas pu redémarrer sur l’application précédente.");
}

static bool imageHeaderMatches(const uint8_t *bytes) {
    esp_image_header_t header;
    esp_app_desc_t descriptor;
    memcpy(&header, bytes, sizeof(header));
    memcpy(&descriptor, bytes + sizeof(header) + sizeof(esp_image_segment_header_t), sizeof(descriptor));
    return header.magic == ESP_IMAGE_HEADER_MAGIC && header.chip_id == targetChip &&
#if CONFIG_IDF_TARGET_ESP32
           bytes[2] == 1 && bytes[3] == 0x30 &&
#endif
           header.segment_count > 0 && header.hash_appended == 1 &&
           descriptor.magic_word == ESP_APP_DESC_MAGIC_WORD;
}

static bool receiveFirmwareBytes(httpd_req_t *request, uint8_t *buffer, size_t count) {
    while (count > 0) {
        if (esp_timer_get_time() > receiveDeadline) return false;
        const int received = httpd_req_recv(request, reinterpret_cast<char *>(buffer), count);
        if (received <= 0) return false;
        buffer += received;
        count -= received;
    }
    return true;
}

static esp_err_t verifyReferenceFile(httpd_req_t *request) {
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    receiveDeadline = esp_timer_get_time() + 120000000LL;
    verifiedUntil = 0;
    if (restartScheduled || pendingVerification())
        return sendText(request, "409 Conflict", "Validation automatique en attente. Vérifie l’alimentation.");
    if (!headerEquals(request, "Content-Type", "application/octet-stream") || request->content_len != referenceSize)
        return sendText(request, "400 Bad Request", "Format ou taille incompatible avec la référence.");
    ReferenceDigest sha;
    for (size_t remaining = referenceSize; remaining;) {
        const size_t n = min(remaining, sizeof(uploadBuffer));
        if (!receiveFirmwareBytes(request, uploadBuffer, n) || !sha.add(uploadBuffer, n)) return ESP_FAIL;
        remaining -= n;
    }
    if (!sha.matches()) {
        httpd_resp_set_hdr(request, "X-Venti-Reference", "mismatch");
        return sendText(request, "400 Bad Request", "Empreinte incorrecte. Aucune écriture.");
    }
    verifiedUntil = esp_timer_get_time() + 120000000LL;
    return sendText(request, "200 OK", "Fichier de référence vérifié. Aucune écriture.");
}

static esp_err_t uploadFirmware(httpd_req_t *request) {
    if (motorBusy) return sendText(request, "409 Conflict", "Arrête le test moteur avant une mise à jour.");
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    OtaLock lock;
    if (!lock) return sendText(request, "409 Conflict", "Retour en cours.");
    receiveDeadline = esp_timer_get_time() + 120000000LL;
    const bool restore = strcmp(request->uri, "/boisurel") == 0;
    const bool selectOnly = restore && request->content_len == 0;
    if (restartScheduled || (!selectOnly && pendingVerification())) {
        return sendText(request, "409 Conflict", "Redémarrage ou validation automatique en cours.");
    }
    if (!headerEquals(request, "Content-Type", "application/octet-stream")) {
        return sendText(request, "415 Unsupported Media Type", "Une image d’application binaire est attendue.");
    }

    const auto *running = esp_ota_get_running_partition();
    const auto *destination = esp_ota_get_next_update_partition(nullptr);
    if (!running || esp_ota_get_boot_partition() != running)
        return sendText(request, "409 Conflict", "Sélection de démarrage incertaine.");
    if (restore && !selectOnly && (request->content_len != referenceSize || esp_timer_get_time() >= verifiedUntil))
        return sendText(request, "409 Conflict", "Vérifie le fichier de référence avant la restauration.");
    verifiedUntil = 0;
    const esp_partition_t *copy = nullptr;
    if (findReference(&copy) != ESP_OK)
        return sendText(request, "500 Internal Server Error", "Lecture de la mémoire impossible. Aucune écriture.");
    if (selectOnly && !copy) return sendText(request, "409 Conflict", "Aucune copie exacte. Utilise le fichier d’origine.");
    if (restore && copy) {
        if (!selectOnly) {
            ReferenceDigest sha;
            for (size_t remaining = referenceSize; remaining;) {
                const size_t n = min(remaining, sizeof(uploadBuffer));
                if (!receiveFirmwareBytes(request, uploadBuffer, n) || !sha.add(uploadBuffer, n)) return ESP_FAIL;
                remaining -= n;
            }
            if (!sha.matches()) return sendText(request, "400 Bad Request", "Le fichier a changé. Aucune écriture.");
        }
        if (!powerForWrite()) return lowSupply(request);
        if (esp_ota_set_boot_partition(copy) != ESP_OK)
            return sendText(request, "500 Internal Server Error", "Impossible de sélectionner la copie vérifiée.");
        return queueRestart(request);
    }
    if (!isOtaApp(destination) || destination->address == running->address)
        return sendText(request, "409 Conflict", "Aucun emplacement OTA distinct disponible.");
    if (!restore && !headerEquals(request, "X-Venti-Replace", "oui"))
        return sendText(request, "409 Conflict", "Autorise explicitement le remplacement de l’ancienne application.");
    constexpr size_t headerLength = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) +
                                    sizeof(esp_app_desc_t);
    const size_t total = request->content_len;
    if (total <= headerLength || total > destination->size) {
        return sendText(request, "400 Bad Request", "La taille de l’image est incompatible avec l’emplacement OTA.");
    }
    if (!receiveFirmwareBytes(request, uploadBuffer, headerLength)) return ESP_FAIL;
    if (!imageHeaderMatches(uploadBuffer)) {
        return sendText(request, "400 Bad Request", "En-tête incompatible avec cette carte.");
    }

    if (!powerForWrite()) return lowSupply(request);
    esp_ota_handle_t update;
    if (esp_ota_begin(destination, OTA_WITH_SEQUENTIAL_WRITES, &update) != ESP_OK) {
        return sendText(request, "500 Internal Server Error", "L’écriture OTA n’a pas pu commencer.");
    }

    esp_err_t written = esp_ota_write(update, uploadBuffer, headerLength);
    size_t remaining = total - headerLength;
    const int64_t deadline = esp_timer_get_time() + 120000000LL;
    while (written == ESP_OK && remaining > 0) {
        const size_t count = min(remaining, sizeof(uploadBuffer));
        if (esp_timer_get_time() > deadline || !receiveFirmwareBytes(request, uploadBuffer, count)) {
            esp_ota_abort(update);
            return ESP_FAIL;
        }
        if (!powerSampleOK()) {
            esp_ota_abort(update);
            return lowSupply(request);
        }
        written = esp_ota_write(update, uploadBuffer, count);
        remaining -= count;
    }
    if (written != ESP_OK) {
        esp_ota_abort(update);
        return sendText(request, "500 Internal Server Error", "L’écriture a échoué. La version en cours reste active.");
    }
    if (esp_ota_end(update) != ESP_OK) {
        return sendText(request, "400 Bad Request", "L’ESP32 a rejeté l’image.");
    }
    if (restore) {
        bool exact = false;
        if (checkReference(destination, exact) != ESP_OK || !exact)
            return sendText(request, "400 Bad Request", "La copie écrite diffère de l’original. Démarrage inchangé.");
    }
    if (!powerForWrite()) return lowSupply(request);
    if (esp_ota_set_boot_partition(destination) != ESP_OK) {
        return sendText(request, "500 Internal Server Error", "L’image n’a pas pu être sélectionnée pour le démarrage.");
    }
    return queueRestart(request);
}

#include "Distribution.h"
#include "Historique.h"
#include "ProbeClient.h"

static esp_err_t measures(httpd_req_t *request) {
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
#if CONFIG_IDF_TARGET_ESP32
    const LocalHistoryPoint climate = readLocalClimate();
    char inside[12], humidityInside[12], outside[12], humidityOutside[12], panel[12], rpm[12] = "null";
    formatHistoryValue(inside, sizeof(inside), climate.inside);
    formatHistoryValue(humidityInside, sizeof(humidityInside), climate.humidityInside);
    formatHistoryValue(outside, sizeof(outside), climate.intake);
    formatHistoryValue(humidityOutside, sizeof(humidityOutside), climate.humidityIntake);
    formatHistoryValue(panel, sizeof(panel), climate.panel);
    const int speed = fanRpm.load();
    if (speed >= 0) snprintf(rpm, sizeof(rpm), "%d", speed);
    char json[340];
    snprintf(json, sizeof(json), "{\"interieur\":{\"temperature_C\":%s,\"humidite_pct\":%s},"
             "\"exterieur\":{\"temperature_C\":%s,\"humidite_pct\":%s},\"thermistance\":{\"temperature_C\":%s},"
             "\"ventilateur_tr_min\":%s,\"mode\":\"%s\"}",
             inside, humidityInside, outside, humidityOutside, panel, rpm, regulationStatus().mode);
    return httpd_resp_sendstr(request, json);
#else
    return httpd_resp_sendstr(request, "{\"interieur\":null,\"exterieur\":null,\"thermistance\":null,"
                           "\"ventilateur_tr_min\":null,\"mode\":\"indisponible\"}");
#endif
}

static esp_err_t detailedMeasures(httpd_req_t *request) {
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
#if CONFIG_IDF_TARGET_ESP32
    char query[32];
    const bool dashboard = httpd_req_get_url_query_str(request, query, sizeof(query)) == ESP_OK &&
                           strcmp(query, "vue=accueil") == 0;
    char inside[96], intake[96], json[1200];
    portENTER_CRITICAL(&sampleLock);
    const unsigned long measured = lastSampleTime;
    const unsigned long sequence = sampleSequence, duration = lastSampleDuration;
    const SensorDiagnostic result44 = last44, result45 = last45;
    const SensorInitialization init44 = lastInit44, init45 = lastInit45;
    SensorBusRun busRuns[sensorProfileCount];
    if (!dashboard) memcpy(busRuns, lastBusRuns, sizeof(busRuns));
    const auto profile = sensorProfiles[lastProfile];
    const int sda = lastSda, scl = lastScl;
    const int releasedSda = lastReleasedSda, releasedScl = lastReleasedScl;
    const uint32_t frequency = lastFrequency, configuredFrequency = lastConfiguredFrequency;
    const bool busInitialized = lastBusInitialized;
    const SensorValues insideMeasurement = lastInside, intakeMeasurement = lastIntake;
    portEXIT_CRITICAL(&sampleLock);
    const unsigned long now = millis();
    const unsigned long age = measured ? now - measured : 0;
    const bool freshI2c = measured && age <= sensorStaleMs;
    formatSensor(inside, sizeof(inside), freshI2c ? insideMeasurement : SensorValues{});
    formatSensor(intake, sizeof(intake), freshI2c ? intakeMeasurement : SensorValues{});
    const bool waiting = sensorTaskStarted && !measured && now - sensorPowerOn < 15000UL;
    const auto adc = dashboardAnalog();
    const unsigned panel = adc.panel, outside = adc.outside, supply = adc.supply, rail = adc.rail;
    const unsigned supplySenseMv = adc.supplyMv, railSenseMv = adc.railMv;
    const int gpio25 = digitalRead(25);
    char speed[16] = "null", panelC[16], outsideC[16], supplyV[16], roof[48] = "null";
    char railV[16], railPinMv[12] = "null";
    if (railSenseMv) snprintf(railPinMv, sizeof(railPinMv), "%u", railSenseMv);
    char configuredHz[12] = "null";
    if (configuredFrequency) snprintf(configuredHz, sizeof(configuredHz), "%lu", static_cast<unsigned long>(configuredFrequency));
    const int rpm = fanRpm.load();
    if (rpm >= 0) snprintf(speed, sizeof(speed), "%d", rpm);
    formatAnalogNumber(panelC, sizeof(panelC), thermistorCelsius(panel, -15.0, 135.0));
    const double exterior = thermistorCelsius(outside, -25.0, 60.0);
    formatAnalogNumber(outsideC, sizeof(outsideC), exterior);
    if (std::isfinite(exterior)) snprintf(roof, sizeof(roof), "{\"temperature_C\":%s}", outsideC);
    formatAnalogNumber(supplyV, sizeof(supplyV), mainSupplyVoltage(supply, supplySenseMv));
    formatAnalogNumber(railV, sizeof(railV), railVoltage(rail, railSenseMv));
    const int length = snprintf(json, sizeof(json),
             "{\"interieur\":%s,\"air_entrant\":%s,\"exterieur\":%s,\"lecture_en_cours\":%s,"
             "\"adc_brut_12_bits\":{\"thermistance_panneau\":%u,\"thermistance_exterieure\":%u,"
             "\"alimentation_principale\":%u,\"ligne_12V\":%u},"
             "\"analogique\":{\"panneau_C\":%s,\"exterieur_C\":%s,\"alimentation_V\":%s,\"gpio33_mV\":%u,\"alimentation_etalonnage\":%s,"
             "\"ligne_12V_V\":%s,\"gpio34_mV\":%s,\"ligne_12V_etalonnage\":%s},"
             "\"ventilateur_tr_min\":%s,\"etat_gpio25\":%d,\"repos_moteur_configure\":%s,\"sous_tension_detectee\":%s,"
             "\"essai_moteur\":%s,\"consigne_pct\":%u,\"reste_essai_s\":%u,\"etat_moteur\":\"%s\","
             "\"i2c\":{\"hz\":%u,\"0x44\":\"%s\",\"0x45\":\"%s\",\"age_ms\":%lu,\"timeout_ms\":%u,"
             "\"initialise\":%s,\"hz_configures\":%s,"
             "\"gpio_sda\":%d,\"gpio_scl\":%d,\"gpio12_configure_bas\":%s,"
             "\"sda_repos\":%d,\"scl_repos\":%d,\"numero\":%lu,\"fin_ms_depuis_demarrage\":%lu,"
             "\"sda_avant_wire\":%d,\"scl_avant_wire\":%d,"
             "\"duree_ms\":%lu",
             inside, intake, roof, waiting ? "true" : "false", panel, outside, supply, rail,
             panelC, outsideC, supplyV, supplySenseMv, mainDividerRatio > 0 ? "true" : "false",
             railV, railPinMv, railDividerRatio > 0 ? "true" : "false",
             speed, gpio25, motorIdleConfigured && !motorBusy ? "true" : "false",
             stockPowerLow(supply, gpio25 == HIGH) ? "true" : "false",
             motorBusy ? "true" : "false", motorPercent.load(), secondsLeft(), motorStatus.load(),
             unsigned(frequency), result44.last().status, result45.last().status, age, unsigned(sensorTimeoutMs),
             busInitialized ? "true" : "false", configuredHz,
             int(profile.sda), int(profile.scl), sensorPowerPinConfigured ? "true" : "false",
             sda, scl, sequence, measured, releasedSda, releasedScl, duration);
    if (length < 0 || size_t(length) >= sizeof(json))
        return sendText(request, "500 Internal Server Error", "Mesures trop longues.");
    if (httpd_resp_sendstr_chunk(request, json) != ESP_OK) return ESP_FAIL;
    if (!dashboard) {
        if (httpd_resp_sendstr_chunk(request, ",\"detail\":{\"0x44\":") != ESP_OK) return ESP_FAIL;
        formatSensorDiagnostic(json, sizeof(json), result44);
        if (httpd_resp_sendstr_chunk(request, json) != ESP_OK ||
            httpd_resp_sendstr_chunk(request, ",\"0x45\":") != ESP_OK) return ESP_FAIL;
        formatSensorDiagnostic(json, sizeof(json), result45);
        if (httpd_resp_sendstr_chunk(request, json) != ESP_OK ||
            httpd_resp_sendstr_chunk(request, "},\"initialisation_sht\":{\"0x44\":") != ESP_OK) return ESP_FAIL;
        formatSensorInitialization(json, sizeof(json), init44);
        if (httpd_resp_sendstr_chunk(request, json) != ESP_OK ||
            httpd_resp_sendstr_chunk(request, ",\"0x45\":") != ESP_OK) return ESP_FAIL;
        formatSensorInitialization(json, sizeof(json), init45);
        if (httpd_resp_sendstr_chunk(request, json) != ESP_OK ||
            httpd_resp_sendstr_chunk(request, "},\"profils\":") != ESP_OK) return ESP_FAIL;
        formatSensorBusRuns(json, sizeof(json), busRuns);
        if (httpd_resp_sendstr_chunk(request, json) != ESP_OK ||
            httpd_resp_sendstr_chunk(request, "},\"journal_moteur\":") != ESP_OK) return ESP_FAIL;
        formatMotorLog(json, sizeof(json));
        if (httpd_resp_sendstr_chunk(request, json) != ESP_OK) return ESP_FAIL;
    } else if (httpd_resp_sendstr_chunk(request, "}") != ESP_OK) return ESP_FAIL;
    if (httpd_resp_sendstr_chunk(request, ",\"radio\":") != ESP_OK) return ESP_FAIL;
    formatRadioStatus(json, sizeof(json));
    if (httpd_resp_sendstr_chunk(request, json) != ESP_OK ||
        httpd_resp_sendstr_chunk(request, ",\"probe\":") != ESP_OK) return ESP_FAIL;
    formatProbeStatus(json, sizeof(json));
    if (httpd_resp_sendstr_chunk(request, json) != ESP_OK ||
        httpd_resp_sendstr_chunk(request, ",\"regulation\":") != ESP_OK) return ESP_FAIL;
    formatRegulation(json, sizeof(json));
    if (httpd_resp_sendstr_chunk(request, json) != ESP_OK ||
        httpd_resp_sendstr_chunk(request, "}") != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
#else
    return httpd_resp_sendstr(request,
        "{\"interieur\":null,\"air_entrant\":null,\"exterieur\":null,\"adc_brut_12_bits\":null,"
        "\"ventilateur_tr_min\":null,\"etat_gpio25\":null}");
#endif
}

static esp_err_t partitions(httpd_req_t *request) {
    OtaLock lock;
    if (!lock) return sendText(request, "409 Conflict", "Retour en cours.");
    httpd_resp_set_type(request, "text/plain; charset=utf-8");
    const auto *running = esp_ota_get_running_partition();
    const auto *next = esp_ota_get_next_update_partition(nullptr);
    auto iterator = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr);
    while (iterator) {
        const auto *entry = esp_partition_get(iterator);
        char line[132];
        const int length = snprintf(line, sizeof(line), "%s | type %02x:%02x | adresse 0x%08lx | %lu octets%s%s\n",
                                    entry->label, unsigned(entry->type), unsigned(entry->subtype),
                                    static_cast<unsigned long>(entry->address), static_cast<unsigned long>(entry->size),
                                    entry == running ? " | application active" : "",
                                    entry == next ? " | destination OTA" : "");
        if (httpd_resp_send_chunk(request, line, length) != ESP_OK) {
            esp_partition_iterator_release(iterator);
            return ESP_FAIL;
        }
        iterator = esp_partition_next(iterator);
    }
    const esp_partition_t *copy = nullptr;
    const bool readable = findReference(&copy) == ESP_OK;
    char report[192];
    snprintf(report, sizeof(report), "reference=%s\nessai=%s\nretour_sdk=%s\ntaille_reference=%u\nretour_arme=non\nmode_retour=aucun\nvalidation=automatique\n",
             !readable ? "erreur" : copy ? copy->label : "absente", pendingVerification() ? "oui" : "non",
             esp_ota_check_rollback_is_possible() ? "oui" : "non", unsigned(referenceSize));
    if (httpd_resp_sendstr_chunk(request, report) != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(request, nullptr, 0);
}

void setup() {
    Serial.begin(115200);
    Serial.printf("VentiDiagnostic %s - reset %d\n", VENTI_VERSION, int(esp_reset_reason()));
#if CONFIG_IDF_TARGET_ESP32
    motorIdleConfigured = configureMotorIdle();
    pinMode(25, INPUT);
    sensorPowerPinConfigured = setIdleOutput(GPIO_NUM_12, 0);
    sensorPowerOn = millis();
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);
    sampleDashboardAnalog();
    tachometerReady = startTachometer();
    prepareMotorTest();
    readRadioName();
    loadProbeSettings();
    loadTemperatureTarget();
#endif

    WiFi.persistent(false);
#if VENTI_DHCP
    if (!WiFi.mode(WIFI_STA)) return;
    WiFi.setAutoReconnect(true);
    WiFi.begin(VENTI_WIFI_SSID, VENTI_WIFI_PASSWORD);
#else
    if (!WiFi.mode(WIFI_AP) || !WiFi.softAP(networkName, VENTI_ACCESS_KEY, 6, false, 2)) return;
#endif
#if CONFIG_IDF_TARGET_ESP32
    configTzTime("UTC0", "pool.ntp.org");
    if (xTaskCreate(probeWorker, "venti-probe", 6144, nullptr, 1, &probeTask) != pdPASS)
        probeState.status = "memoire";
#endif
    snprintf(otaBootId, sizeof(otaBootId), "%08lx", static_cast<unsigned long>(esp_random()));
    const esp_timer_create_args_t timerConfig = {
        .callback = [](void *) { ESP.restart(); },
        .name = "venti-restart",
    };
    if (esp_timer_create(&timerConfig, &restartTimer) != ESP_OK) return;

    const httpd_uri_t routes[] = {
        {"/", HTTP_GET, [](httpd_req_t *request) { return sendLocalPage(request, "/", homePage); }, nullptr},
        {"/mesures", HTTP_GET, measures, nullptr},
        {"/mesure", HTTP_GET, measures, nullptr},
        {"/api/mesures", HTTP_GET, measures, nullptr},
        {"/api/mesures/details", HTTP_GET, detailedMeasures, nullptr},
        {"/reboot", HTTP_GET, [](httpd_req_t *request) { return sendLocalPage(request, "/reboot", rebootPage); }, nullptr},
        {"/reboot", HTTP_POST, rebootDevice, nullptr},
#if CONFIG_IDF_TARGET_ESP32
        {"/reglages/probe", HTTP_POST, saveProbeSettings, nullptr},
        {"/reglages/consigne", HTTP_POST, saveTemperatureTarget, nullptr},
        {"/api/probe/series", HTTP_GET, probeSeriesStatus, nullptr},
        {"/historique", HTTP_GET, [](httpd_req_t *request) { return sendLocalPage(request, "/historique", historyPage); }, nullptr},
        {"/api/historique/venti", HTTP_GET, localHistoryResponse, nullptr},
        {"/api/historique/probe", HTTP_GET, probeHistoryResponse, nullptr},
#endif
        {"/moteur", HTTP_POST, manualMotor, nullptr},
        {"/partitions", HTTP_GET, partitions, nullptr},
        {"/api/update/status", HTTP_GET, updateStatus, nullptr},
        {"/update", HTTP_GET, [](httpd_req_t *request) { return sendLocalPage(request, "/update", installPage); }, nullptr},
        {"/update", HTTP_POST, uploadFirmware, nullptr},
        {"/update/check", HTTP_POST, githubUpdate, nullptr},
        {"/update/github", HTTP_POST, githubUpdate, nullptr},
        {"/firmware", HTTP_GET, [](httpd_req_t *request) { return sendLocalPage(request, "/firmware", installPage); }, nullptr},
        {"/firmware", HTTP_POST, uploadFirmware, nullptr},
        {"/verification", HTTP_POST, verifyReferenceFile, nullptr},
        {"/boisurel", HTTP_POST, uploadFirmware, nullptr},
        {"/revenir", HTTP_POST, restorePrevious, nullptr},
    };
    httpd_handle_t server = nullptr;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = sizeof(routes) / sizeof(routes[0]);
    config.stack_size = 8192;
    config.recv_wait_timeout = 5;
    config.send_wait_timeout = 5;
    config.lru_purge_enable = true;
    if (httpd_start(&server, &config) != ESP_OK) return;
    for (const auto &route : routes) {
        if (httpd_register_uri_handler(server, &route) != ESP_OK) {
            httpd_stop(server);
            return;
        }
    }
    otaRoutesReady = true;
    Serial.printf("Serveur HTTP pret - RAM libre %u octets\n", unsigned(esp_get_free_heap_size()));
    acceptBootWhenReady();
#if CONFIG_IDF_TARGET_ESP32
    sensorTaskStarted = xTaskCreate(sensorWorker, "venti-i2c", 4096, nullptr, 1, nullptr) == pdPASS;
#endif
#if CONFIG_IDF_TARGET_ESP32S3
    Serial.println("VentiDiagnostic prêt. Commande USB i pour afficher l’adresse IPv4.");
#endif
}

#if CONFIG_IDF_TARGET_ESP32S3
// USB-only bench commands exercise the same HTTP handlers as the browser.
static void benchRequest(char command, size_t imageLength) {
    const bool upload = command == 'u';
    const char *path = upload ? "/firmware" : command == 'p' ? "/partitions" : "/";
    const auto *image = upload ? esp_ota_get_running_partition() : nullptr;
    if (upload && (!image || imageLength == 0 || imageLength > image->size)) {
        Serial.println("BENCH: image indisponible");
        return;
    }
    WiFiClient client;
    const IPAddress address = webAddress();
    if (!address || !client.connect(address, 80, 3000)) {
        if (!client.connect(IPAddress(127, 0, 0, 1), 80, 3000)) {
            Serial.println("BENCH: serveur inaccessible");
            return;
        }
    }
    const String host = address.toString();
    client.printf("%s %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n",
                  upload ? "POST" : "GET", path, host.c_str());
    if (upload) {
        client.printf("Origin: http://%s\r\nX-Venti-Replace: oui\r\nContent-Type: application/octet-stream\r\n"
                      "Content-Length: %u\r\n", host.c_str(), unsigned(imageLength));
    }
    client.print("\r\n");
    for (size_t offset = 0; upload && offset < imageLength;) {
        uint8_t bytes[1024];
        const size_t count = min(imageLength - offset, sizeof(bytes));
        if (esp_partition_read(image, offset, bytes, count) != ESP_OK || client.write(bytes, count) != count) {
            Serial.println("BENCH: erreur d'envoi");
            return;
        }
        offset += count;
    }
    const unsigned long start = millis();
    while (millis() - start < 10000 && (client.connected() || client.available())) {
        while (client.available()) {
            const int byte = client.read();
            if (byte >= 0) Serial.write(static_cast<uint8_t>(byte));
        }
        delay(10);
    }
    Serial.println("\nBENCH: fin");
}
#endif

void loop() {
    acceptBootWhenReady();
#if CONFIG_IDF_TARGET_ESP32
    static unsigned long lastAnalogAt, wifiReadyAt;
    static bool radioStarted;
    const unsigned long now = millis();
    if (now - lastAnalogAt >= 1000) {
        lastAnalogAt = now;
        sampleDashboardAnalog();
    }
    if (!radioStarted) {
        if (!webAddress()) wifiReadyAt = 0;
        else if (!wifiReadyAt) wifiReadyAt = now;
        else if (now - wifiReadyAt >= 10000) {
            radioStarted = true;
            Serial.printf("Demarrage BLE - RAM libre %u octets\n", unsigned(esp_get_free_heap_size()));
            startRadioReceiver();
            Serial.printf("Retour initialisation BLE - RAM libre %u octets\n", unsigned(esp_get_free_heap_size()));
        }
    }
    pollRadioReceiver();
    sampleLocalHistory();
#endif
#if VENTI_DHCP
    static unsigned long lastRetry = 0;
    if (WiFi.status() != WL_CONNECTED && millis() - lastRetry >= 20000UL) {
        lastRetry = millis();
        if (WiFi.mode(WIFI_STA)) WiFi.begin(VENTI_WIFI_SSID, VENTI_WIFI_PASSWORD);
    }
#endif
#if CONFIG_IDF_TARGET_ESP32S3
    if (Serial.available()) {
        const char command = Serial.read();
        if (command == 'i') Serial.println(webAddress());
        if (command == 'g' || command == 'p') benchRequest(command, 0);
        if (command == 'u') benchRequest(command, Serial.parseInt());
    }
#endif
    delay(20);
}
