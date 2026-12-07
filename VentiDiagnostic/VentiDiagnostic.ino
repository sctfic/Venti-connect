#include <WiFi.h>
#include <Wire.h>
#include <atomic>
#include <driver/pcnt.h>
#include <esp_app_format.h>
#include <esp_http_server.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#include "AccesWifi.local.h"
#include "Retour.h"
#include "Centrale.h"

#ifndef VENTI_VERSION
#define VENTI_VERSION "0.4.1"
#endif

#if CONFIG_IDF_TARGET_ESP32S3
#define REFERENCE_INFO "Banc S3 uniquement. La référence est VentiDiagnostic S3 0.1.0."
constexpr char networkName[] = "VentiDiagnostic-S3";
constexpr esp_chip_id_t targetChip = ESP_CHIP_ID_ESP32S3;
#else
#define REFERENCE_INFO "Référence Boisurel 260311. Les fichiers de données et réglages ne sont pas restaurés."
constexpr char networkName[] = "VentiDiagnostic";
constexpr esp_chip_id_t targetChip = ESP_CHIP_ID_ESP32;
#endif



static esp_timer_handle_t restartTimer;
static std::atomic<bool> restartScheduled{false};
static bool otaRoutesReady;
static int64_t receiveDeadline;
#if CONFIG_IDF_TARGET_ESP32
static unsigned long sensorPowerOn;
#endif
static int64_t verifiedUntil;
// Auto-accept after the local OTA routes have been registered. No user action or countdown.
extern "C" bool verifyRollbackLater(void) { return true; }
static bool sensorsReady;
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
#endif

#include "Interface.h"

static const char updatePage[] = R"HTML(<!doctype html>
<html lang="fr"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Mise à jour VentiDiagnostic</title>
<h1>Mise à jour du firmware</h1>
<p><a href="/">Accueil</a> · <a href="/update">Envoi rapide</a></p>
<p>Choisis une image d’application pour cette carte. La mise à jour réécrit l’emplacement de l’application précédente.</p>
<p id="trial">Vérification de l’état du démarrage…</p>
<form id="firmware-form">
  <input id="image" type="file" accept=".bin" required aria-label="Image du firmware">
  <p><label><input id="replace" type="checkbox" autocomplete="off" required> J’autorise le remplacement de l’ancienne application.</label></p>
  <button>Installer</button>
</form>
<p><button id="rollback">Démarrer sur l’application précédente</button></p>
<h2>Restaurer la version de référence</h2>
<p>)HTML" REFERENCE_INFO R"HTML(</p>
<p><a href="/partitions">Vérifier les emplacements et l’état d’essai</a></p>
<p><button id="stock">Réutiliser la copie en mémoire</button></p>
<p>Si la copie est absente, choisis le fichier d’application d’origine. Il sera contrôlé avant l’écriture puis relu en mémoire.</p>
<input id="original" type="file" accept=".bin" aria-label="Application d’origine">
<button id="restore">Vérifier et restaurer le fichier</button>
<p id="status" role="status"></p>
<script>
  const status = document.querySelector('#status');
  const buttons = Array.from(document.querySelectorAll('button'));
  fetch('/partitions', {cache:'no-store'}).then(r => r.text()).then(t => {
    document.querySelector('#trial').textContent = t.includes('essai=oui') ?
      'Validation automatique en attente. Vérifie l’alimentation.' : 'Aucune confirmation manuelle requise.';
  }).catch(() => { document.querySelector('#trial').textContent = 'État du démarrage inconnu.'; });
  async function action(path, body) {
    buttons.forEach(button => button.disabled = true);
    status.textContent = 'Opération en cours…';
    let rebooting = false;
    try {
      const headers = {'Content-Type': 'application/octet-stream'};
      if (path === '/firmware' && document.querySelector('#replace').checked) {
        document.querySelector('#replace').checked = false;
        if (!confirm('Même un transfert interrompu peut détruire l’ancienne application. Continuer ?')) {
          status.textContent = 'Mise à jour annulée.'; return;
        }
        headers['X-Venti-Replace'] = 'oui';
      }
      if (path === '/boisurel' && body) {
        status.textContent = 'Vérification du fichier sans écriture…';
        const check = await fetch('/verification', {method: 'POST', headers, body});
        if (!check.ok) { status.textContent = await check.text(); return; }
        if (!confirm('Fichier reconnu. Restaurer cette version et redémarrer ?')) {
          status.textContent = 'Restauration annulée.'; return;
        }
        status.textContent = 'Restauration en cours. Maintiens l’alimentation.';
      }
      const result = await fetch(path, {
        method: 'POST',
        headers,
        body
      });
      status.textContent = await result.text();
      rebooting = result.ok;
    } catch (error) {
      status.textContent = 'Connexion interrompue. Vérifie la version après reconnexion au Wi-Fi.';
    } finally {
      if (!rebooting) buttons.forEach(button => button.disabled = false);
    }
  }
  document.querySelector('#firmware-form').onsubmit = (event) => {
    event.preventDefault();
    const file = document.querySelector('#image').files[0];
    if (file && confirm('Réécrire l’emplacement de l’application précédente ?')) action('/firmware', file);
  };
  document.querySelector('#stock').onclick = () => {
    if (confirm('Démarrer sur la copie de référence si elle est intacte ?')) action('/boisurel');
  };
  document.querySelector('#restore').onclick = () => {
    const file = document.querySelector('#original').files[0];
    if (file) action('/boisurel', file);
    else status.textContent = 'Choisis le fichier d’origine.';
  };
  document.querySelector('#rollback').onclick = () => {
    if (confirm('Redémarrer sur l’application précédente ?')) action('/revenir');
  };
</script></html>)HTML";

static esp_err_t sendText(httpd_req_t *request, const char *status, const char *message) {
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "text/plain; charset=utf-8");
    return httpd_resp_sendstr(request, message);
}

static esp_err_t sendHtml(httpd_req_t *request, const char *body) {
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

static bool localAction(httpd_req_t *request) {
    const IPAddress address = webAddress();
    if (!address) return false;
    const String host = address.toString();
    const String origin = String("http://") + host;
    // Browsers must stay same-origin. Direct API clients may omit Origin.
    return (headerEquals(request, "Host", host.c_str()) || headerEquals(request, "Host", (host + ":80").c_str())) &&
           !headerEquals(request, "Sec-Fetch-Site", "cross-site") &&
           (!httpd_req_get_hdr_value_len(request, "Origin") || headerEquals(request, "Origin", origin.c_str()));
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

static esp_err_t queueRestart(httpd_req_t *request) {
    restartScheduled = true;
    const auto result = sendText(request, "200 OK", "Image sélectionnée. Reconnecte-toi au Wi-Fi après le redémarrage.");
    if (esp_timer_start_once(restartTimer, 1500000) != ESP_OK) {
        delay(1500);
        ESP.restart();
    }
    return result;
}

#include "Moteur.h"

static esp_err_t rebootDevice(httpd_req_t *request) {
    if (!localAction(request)) return sendText(request, "403 Forbidden", "Origine refusée.");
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
    if (!localAction(request)) return sendText(request, "403 Forbidden", "Action réservée à l’interface Wi-Fi locale.");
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
    if (!localAction(request)) return sendText(request, "403 Forbidden", "Origine refusée.");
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
    if (!sha.matches()) return sendText(request, "400 Bad Request", "Empreinte incorrecte. Aucune écriture.");
    verifiedUntil = esp_timer_get_time() + 120000000LL;
    return sendText(request, "200 OK", "Fichier de référence vérifié. Aucune écriture.");
}

static esp_err_t uploadFirmware(httpd_req_t *request) {
    if (motorBusy) return sendText(request, "409 Conflict", "Arrête le test moteur avant une mise à jour.");
    if (!localAction(request)) return sendText(request, "403 Forbidden", "Action réservée à l’interface Wi-Fi locale.");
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

static uint8_t crc8(const uint8_t *bytes) {
    uint8_t crc = 0xff;
    for (size_t byte = 0; byte < 2; ++byte) {
        crc ^= bytes[byte];
        for (size_t bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1;
        }
    }
    return crc;
}

static const char *sensorResult = "attente";
static bool readSensor(uint8_t address, const uint8_t *command, size_t count, uint8_t *reply) {
    Wire.beginTransmission(address);
    Wire.write(command, count);
    const uint8_t result = Wire.endTransmission();
    if (result != 0) {
        sensorResult = result == 2 ? "nack" : result == 5 ? "timeout" : "erreur_bus";
        return false;
    }
    delay(20);
    if (Wire.requestFrom(address, uint8_t{6}) != 6) { sensorResult = "lecture_incomplete"; return false; }
    for (size_t index = 0; index < 6; ++index) reply[index] = Wire.read();
    if (crc8(reply) != reply[2] || crc8(reply + 3) != reply[5]) { sensorResult = "crc"; return false; }
    sensorResult = "ok";
    return true;
}

static void formatSensor(char *text, size_t capacity, uint8_t address, bool detectSht4) {
    strcpy(text, "null");
    if (!sensorsReady) { sensorResult = "initialisation"; return; }
    constexpr uint8_t measureSht4[] = {0xfd};
    constexpr uint8_t measureSht3[] = {0x24, 0x00};
    // On the unknown indoor variant, 0x24 alone is a heater command on SHT4x.
    constexpr uint8_t measureIndoorSht3[] = {0x2c, 0x06};
    uint8_t reply[6];
    const bool sht4 = detectSht4 && readSensor(address, measureSht4, sizeof(measureSht4), reply);
    if (!sht4 && !readSensor(address, detectSht4 ? measureIndoorSht3 : measureSht3, 2, reply)) return;

    const float rawTemperature = (reply[0] << 8) | reply[1];
    const float rawHumidity = (reply[3] << 8) | reply[4];
    const float temperature = -45.0f + 175.0f * rawTemperature / 65535.0f;
    const float humidity = sht4 ? -6.0f + 125.0f * rawHumidity / 65535.0f
                               : 100.0f * rawHumidity / 65535.0f;
    snprintf(text, capacity, "{\"temperature_C\":%.2f,\"humidite_pct\":%.2f,\"famille\":\"%s\"}",
             temperature, constrain(humidity, 0.0f, 100.0f), sht4 ? "SHT4x" : "SHT3x");
}

#if CONFIG_IDF_TARGET_ESP32
// The sensor task owns Wire. A stalled I2C peripheral must never block OTA.
static portMUX_TYPE sampleLock = portMUX_INITIALIZER_UNLOCKED;
static char lastInside[96] = "null", lastIntake[96] = "null";
static const char *last44 = "attente", *last45 = "attente";
static uint32_t lastFrequency;
static unsigned long lastSampleTime;
static bool sensorTaskStarted;

static void sensorWorker(void *) {
    while (millis() - sensorPowerOn < 3000UL) delay(100);
    unsigned failed = 0;
    uint32_t busFrequency = 100000;
    for (;;) {
        if (!sensorsReady) {
            sensorsReady = Wire.begin(21, 22, busFrequency);
            if (sensorsReady) Wire.setTimeOut(40);
        }
        char inside[96], intake[96];
        formatSensor(inside, sizeof(inside), 0x44, true);
        const char *result44 = sensorResult;
        formatSensor(intake, sizeof(intake), 0x45, false);
        const unsigned long measured = millis();
        portENTER_CRITICAL(&sampleLock);
        strcpy(lastInside, inside);
        strcpy(lastIntake, intake);
        lastSampleTime = measured;
        last44 = result44;
        last45 = sensorResult;
        lastFrequency = busFrequency;
        portEXIT_CRITICAL(&sampleLock);
        if (inside[0] == 'n' && intake[0] == 'n') {
            if (++failed >= 2) {
                if (sensorsReady) Wire.end();
                sensorsReady = false;
                busFrequency = busFrequency == 100000 ? 50000 : 100000;
                failed = 0;
            }
        } else failed = 0;
        delay(15000);
    }
}
#endif

static esp_err_t measures(httpd_req_t *request) {
    char inside[96] = "null", intake[96] = "null", json[768];
#if CONFIG_IDF_TARGET_ESP32
    portENTER_CRITICAL(&sampleLock);
    const unsigned long measured = lastSampleTime;
    const char *result44 = last44, *result45 = last45;
    const uint32_t frequency = lastFrequency;
    strcpy(inside, lastInside);
    strcpy(intake, lastIntake);
    portEXIT_CRITICAL(&sampleLock);
    const unsigned long age = millis() - measured;
    if (!measured || age > 45000UL) {
        strcpy(inside, "null");
        strcpy(intake, "null");
    }
    const bool waiting = sensorTaskStarted && !measured && millis() - sensorPowerOn < 15000UL;
    char speed[16] = "null";
    const int rpm = fanRpm.load();
    if (rpm >= 0) snprintf(speed, sizeof(speed), "%d", rpm);
    snprintf(json, sizeof(json),
             "{\"interieur\":%s,\"air_entrant\":%s,\"exterieur\":null,\"lecture_en_cours\":%s,"
             "\"adc_brut_12_bits\":{\"thermistance_panneau\":%u,"
             "\"thermistance_exterieure\":%u,\"alimentation_principale\":%u,\"ligne_12V\":%u},"
             "\"ventilateur_tr_min\":%s,\"etat_gpio25\":%d,\"repos_moteur_configure\":%s,\"sous_tension_detectee\":%s,"
             "\"essai_moteur\":%s,\"consigne_pct\":%u,\"reste_essai_s\":%u,\"etat_moteur\":\"%s\","
             "\"i2c\":{\"hz\":%u,\"0x44\":\"%s\",\"0x45\":\"%s\",\"age_ms\":%lu}}",
             inside, intake, waiting ? "true" : "false", readingAdc(32), readingAdc(35), readingAdc(33), readingAdc(34), speed, digitalRead(25),
             motorIdleConfigured && !motorBusy ? "true" : "false", powerSampleOK() ? "false" : "true",
             motorBusy ? "true" : "false", motorPercent.load(), secondsLeft(), motorStatus.load(),
             unsigned(frequency), result44, result45, age);
#else
    snprintf(json, sizeof(json), "{\"interieur\":%s,\"air_entrant\":%s,\"exterieur\":null,\"adc_brut_12_bits\":null,"
             "\"ventilateur_tr_min\":null,\"etat_gpio25\":null}", inside, intake);
#endif
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_sendstr(request, json);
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
#if CONFIG_IDF_TARGET_ESP32S3
    Serial.begin(115200);
#else
    motorIdleConfigured = configureMotorIdle();
    pinMode(25, INPUT);
    setIdleOutput(GPIO_NUM_12, 0);
    sensorPowerOn = millis();
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);
    tachometerReady = startTachometer();
    prepareMotorTest();
#endif

    WiFi.persistent(false);
#if VENTI_DHCP
    if (!WiFi.mode(WIFI_STA)) return;
    WiFi.setAutoReconnect(true);
    WiFi.begin(VENTI_WIFI_SSID, VENTI_WIFI_PASSWORD);
#else
    if (!WiFi.mode(WIFI_AP) || !WiFi.softAP(networkName, VENTI_ACCESS_KEY, 6, false, 2)) return;
#endif
    const esp_timer_create_args_t timerConfig = {
        .callback = [](void *) { ESP.restart(); },
        .name = "venti-restart",
    };
    if (esp_timer_create(&timerConfig, &restartTimer) != ESP_OK) return;

    httpd_handle_t server = nullptr;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 18;
    config.stack_size = 8192;
    config.recv_wait_timeout = 5;
    config.send_wait_timeout = 5;
    config.lru_purge_enable = true;
    if (httpd_start(&server, &config) != ESP_OK) return;
    const httpd_uri_t routes[] = {
        {"/", HTTP_GET, [](httpd_req_t *request) { return sendHtml(request, homePage); }, nullptr},
        {"/mesures", HTTP_GET, measures, nullptr},
        {"/api/mesures", HTTP_GET, measures, nullptr},
        {"/reboot", HTTP_GET, [](httpd_req_t *request) { return sendHtml(request, rebootPage); }, nullptr},
        {"/reboot", HTTP_POST, rebootDevice, nullptr},
        {"/moteur", HTTP_POST, manualMotor, nullptr},
        {"/partitions", HTTP_GET, partitions, nullptr},
        {"/update", HTTP_GET, [](httpd_req_t *request) { return sendHtml(request, installPage); }, nullptr},
        {"/update", HTTP_POST, uploadFirmware, nullptr},
        {"/update/check", HTTP_POST, githubUpdate, nullptr},
        {"/update/github", HTTP_POST, githubUpdate, nullptr},
        {"/firmware", HTTP_GET, [](httpd_req_t *request) { return sendHtml(request, updatePage); }, nullptr},
        {"/firmware", HTTP_POST, uploadFirmware, nullptr},
        {"/verification", HTTP_POST, verifyReferenceFile, nullptr},
        {"/boisurel", HTTP_POST, uploadFirmware, nullptr},
        {"/revenir", HTTP_POST, restorePrevious, nullptr},
    };
    for (const auto &route : routes) {
        if (httpd_register_uri_handler(server, &route) != ESP_OK) {
            httpd_stop(server);
            return;
        }
    }
    otaRoutesReady = true;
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
