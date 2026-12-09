#pragma once

static std::atomic<bool> motorBusy{false};
static std::atomic<unsigned> motorTargetRpm{0};
static std::atomic<const char *> motorStatus{"arrêt"};
enum class MotorMode : uint8_t { Automatic, Paused, ForcedWaiting, ForcedCycle };
static std::atomic<MotorMode> motorMode{MotorMode::Automatic};
static constexpr bool isMotorForced(MotorMode mode) {
    return mode == MotorMode::ForcedWaiting || mode == MotorMode::ForcedCycle;
}
static constexpr MotorMode afterThermalDemand(MotorMode mode, bool demand) {
    return mode == MotorMode::ForcedWaiting && demand ? MotorMode::ForcedCycle :
           mode == MotorMode::ForcedCycle && !demand ? MotorMode::Automatic : mode;
}
static_assert(afterThermalDemand(MotorMode::ForcedWaiting, false) == MotorMode::ForcedWaiting &&
              afterThermalDemand(MotorMode::ForcedWaiting, true) == MotorMode::ForcedCycle &&
              afterThermalDemand(MotorMode::ForcedCycle, true) == MotorMode::ForcedCycle &&
              afterThermalDemand(MotorMode::ForcedCycle, false) == MotorMode::Automatic, "Forced cycle");
static bool motorForced() {
    return isMotorForced(motorMode.load());
}
static const char *motorModeName(MotorMode mode) {
    switch (mode) {
        case MotorMode::Paused: return "pause";
        case MotorMode::ForcedWaiting: return "force_attente_cycle";
        case MotorMode::ForcedCycle: return "force_cycle";
        default: return "auto";
    }
}
static constexpr unsigned fanRatedRpm = 5000; // CGD12038HH12, 12 V / 1.3 A
static constexpr unsigned minRunningRpm = 100;
static constexpr unsigned maxMotorDuty = 2047;
static constexpr unsigned startMotorDuty = 300;
static constexpr int motorOverspeedRpm = 5500;
static constexpr bool railOK(unsigned value) { return value > 700 && value < 1350; }
static_assert(!railOK(700) && railOK(701) && railOK(1349) && !railOK(1350), "12 V input");
static constexpr unsigned forcedRpm(unsigned percent) {
    return !percent ? 0 : percent * fanRatedRpm / 100 < minRunningRpm ? minRunningRpm : percent * fanRatedRpm / 100;
}
static_assert(forcedRpm(0) == 0 && forcedRpm(1) == 100 && forcedRpm(50) == 2500 && forcedRpm(100) == 5000,
              "Forced speed limits");
static std::atomic<unsigned> forcedPercent{0};

#if CONFIG_IDF_TARGET_ESP32
static SemaphoreHandle_t motorMutex;
static bool motorAvailable;
static bool motorMaintenance;
static bool savedMotorPaused;
static const char *automaticFault;
static unsigned long automaticHoldUntil;
static unsigned automaticRpm();
static unsigned long motorStart, lastControlSample, lastRotationAt;
static bool rotationSeen;
static unsigned actualDuty;
static bool powered;
struct MotorEvent {
    const char *reason;
    unsigned long timeMs;
    int target, duty, mainAdc, railAdc, gpio25, rpm;
    unsigned httpStatus;

    MotorEvent(const char *reason = "aucun", unsigned long timeMs = 0,
               int target = -1, int duty = -1, int mainAdc = -1, int railAdc = -1,
               int gpio25 = -1, int rpm = -1, unsigned httpStatus = 0)
        : reason(reason), timeMs(timeMs), target(target), duty(duty), mainAdc(mainAdc),
          railAdc(railAdc), gpio25(gpio25), rpm(rpm), httpStatus(httpStatus) {}
};
static portMUX_TYPE motorLogLock = portMUX_INITIALIZER_UNLOCKED;
static MotorEvent motorRequestLog, motorPwmLog, motorStopLog;
struct AutomaticMotorDiagnostic {
    const char *blocker = "Commande indisponible";
    const char *lastFault = nullptr;
    unsigned appliedDuty = 0;
};
static AutomaticMotorDiagnostic automaticMotorDiagnostic;
static int motorMainAdc = -1, motorRailAdc = -1, motorInput25 = -1;

static void saveMotorEvent(MotorEvent &slot, MotorEvent event) {
    portENTER_CRITICAL(&motorLogLock);
    slot = event;
    portEXIT_CRITICAL(&motorLogLock);
}

static MotorEvent motorHardwareEvent(const char *reason) {
    return {reason, millis(), int(motorTargetRpm.load()), int(actualDuty),
            motorMainAdc, motorRailAdc, motorInput25, fanRpm.load(), 0};
}

static void formatMotorLog(char *text, size_t capacity) {
    portENTER_CRITICAL(&motorLogLock);
    const MotorEvent events[] = {motorRequestLog, motorPwmLog, motorStopLog};
    portEXIT_CRITICAL(&motorLogLock);
    constexpr const char *names[] = {"commande", "pwm", "arret"};
    size_t used = 0;
    text[used++] = '{';
    for (unsigned i = 0; i < 3; ++i) {
        const auto &event = events[i];
        const int length = snprintf(text + used, capacity - used,
            "%s\"%s\":{\"motif\":\"%s\",\"ms_depuis_demarrage\":%lu,\"consigne_tr_min\":%d,"
            "\"pwm_11_bits\":%d,\"adc_33\":%d,\"adc_34\":%d,\"gpio25\":%d,\"tr_min\":%d,\"http\":%u}",
            i ? "," : "", names[i], event.reason, event.timeMs, event.target,
            event.duty, event.mainAdc, event.railAdc, event.gpio25, event.rpm, event.httpStatus);
        if (length < 0 || size_t(length) >= capacity - used - 1) {
            strcpy(text, "{}");
            return;
        }
        used += length;
    }
    text[used++] = '}';
    text[used] = '\0';
}

static esp_err_t motorReply(httpd_req_t *request, const char *status, unsigned code,
                            const char *message, const char *reason, int target = -1) {
    saveMotorEvent(motorRequestLog, {reason, millis(), target, -1, -1, -1, -1, fanRpm.load(), code});
    return sendText(request, status, message);
}

static bool setMotorDuty(unsigned duty) {
    return duty <= maxMotorDuty &&
           ledc_set_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_5, duty) == ESP_OK &&
           ledc_update_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_5) == ESP_OK;
}

static void stopMotor(const char *reason) {
    auto event = motorHardwareEvent(reason);
    if (motorForced()) motorMode = MotorMode::Automatic;
    const bool zero = setMotorDuty(0);
    delay(20);
    const bool off = gpio_set_level(GPIO_NUM_15, 1) == ESP_OK;
    powered = false;
    rotationSeen = false;
    actualDuty = 0;
    motorTargetRpm = 0;
    motorStatus = zero && off ? reason : "défaut de sortie";
    event.reason = motorStatus.load();
    saveMotorEvent(motorStopLog, event);
    if (!zero || !off) motorAvailable = false;
    motorBusy = !off; // keep retrying a failed power-off and block OTA
}

static void motorFault(const char *reason) {
    automaticFault = reason;
    portENTER_CRITICAL(&motorLogLock);
    automaticMotorDiagnostic.lastFault = reason;
    portEXIT_CRITICAL(&motorLogLock);
    stopMotor(reason);
}

static void motorSupplyStopped(const char *reason) {
    automaticHoldUntil = millis() + 15000;
    stopMotor(reason);
}

static unsigned nextMotorDuty(unsigned duty, unsigned target, int rpm) {
    const int error = int(target) - rpm;
    // At low speeds the one-second tachometer window resolves about 30 RPM per pulse.
    if (rpm >= int(minRunningRpm) && rpm <= int(fanRatedRpm) && abs(error) <= 30) return duty;
    const int correction = error > 0 ? min(150, max(1, error / 12)) : -min(150, max(1, -error / 12));
    return unsigned(max(1, min(int(maxMotorDuty), int(duty) + correction)));
}

static void stepMotor() {
    const unsigned long now = millis();
    if (!motorAvailable) { stopMotor("défaut de sortie"); return; }
    const int rpm = fanRpm.load();
    if (!tachometerReady || rpm < 0) { motorFault("compte-tours indisponible"); return; }
    motorInput25 = digitalRead(25);
    if (motorInput25 != HIGH) { motorSupplyStopped("entrée 25 inactive"); return; }
    const unsigned input = analogRead(33);
    motorMainAdc = input;
    if (input < 1000 || input > 2800) { motorSupplyStopped("alimentation hors plage"); return; }
    if (!powered) {
        if (!setMotorDuty(0) || gpio_set_level(GPIO_NUM_15, 0) != ESP_OK) {
            motorFault("défaut de commande"); return;
        }
        powered = true;
        motorStart = now;
        motorStatus = "alimentation en cours";
        return;
    }
    const unsigned long elapsed = now - motorStart;
    if (elapsed < 500UL) return;
    motorRailAdc = analogRead(34);
    if (!railOK(motorRailAdc)) { motorFault("ligne 12 V hors plage"); return; }
    if (rpm >= motorOverspeedRpm) { motorFault("survitesse moteur"); return; }
    if (actualDuty && lastControlSample == tachometerStarted) return;
    lastControlSample = tachometerStarted;
    const unsigned target = motorTargetRpm.load();
    unsigned next = startMotorDuty;
    if (!actualDuty) lastRotationAt = now;
    else {
        if (rpm > 0) {
            rotationSeen = true;
            lastRotationAt = now;
        } else if (now - lastRotationAt >= (rotationSeen ? 3000UL : 5000UL)) {
            motorFault(rotationSeen ? "perte du retour de rotation" : "aucun retour de rotation");
            return;
        }
        next = nextMotorDuty(actualDuty, target, rpm);
    }
    if (next != actualDuty && !setMotorDuty(next)) { motorFault("défaut PWM"); return; }
    if (next != actualDuty) {
        actualDuty = next;
        saveMotorEvent(motorPwmLog, motorHardwareEvent("pwm_applique"));
    }
    motorStatus = !rotationSeen ? "démarrage" : motorForced() ? "vitesse forcée" : "régulation automatique";
}

static void motorWorker(void *) {
    unsigned demand = 0;
    unsigned long lastClimate = 0;
    for (;;) {
        sampleTachometer();
        const unsigned long now = millis();
        if (xSemaphoreTake(motorMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
            if (now - lastClimate >= 1000) {
                lastClimate = now;
                demand = automaticReady ? automaticRpm() : 0;
                const auto mode = motorMode.load();
                const auto nextMode = afterThermalDemand(mode, demand > 0);
                if (nextMode != mode) {
                    motorMode = nextMode;
                    if (nextMode == MotorMode::Automatic && motorBusy) stopMotor("fin du forçage");
                }
            }
            if (!demand && !motorForced()) automaticFault = nullptr;
            if (automaticHoldUntil && static_cast<int32_t>(automaticHoldUntil - now) <= 0) automaticHoldUntil = 0;
            if (motorMode == MotorMode::Paused) {
                if (motorBusy) stopMotor("pause");
            } else if (!motorForced() && motorAvailable) {
                if (!demand || automaticHoldUntil || motorMaintenance || firmwareMaintenance || restartScheduled) {
                    if (motorBusy) stopMotor(motorMaintenance || firmwareMaintenance ? "maintenance" : "arrêt");
                } else if (!automaticFault && fanRpm.load() >= 0) {
                    motorTargetRpm = demand;
                    motorBusy = true;
                }
            }
            if (motorBusy) stepMotor();
            const char *blocker =
                motorMode == MotorMode::Paused ? "Pause" :
                motorForced() ? "Vitesse forcée" :
                !motorAvailable ? "Commande indisponible" :
                !automaticReady ? "Validation du démarrage en attente" :
                !demand ? "Aucune demande thermique" :
                motorMaintenance || firmwareMaintenance || restartScheduled ? "Maintenance" :
                automaticHoldUntil ? "Temporisation avant reprise" :
                automaticFault ? automaticFault :
                fanRpm.load() < 0 ? "Compte-tours indisponible" : nullptr;
            portENTER_CRITICAL(&motorLogLock);
            automaticMotorDiagnostic.blocker = blocker;
            automaticMotorDiagnostic.appliedDuty = actualDuty;
            portEXIT_CRITICAL(&motorLogLock);
            xSemaphoreGive(motorMutex);
        }
        delay(20);
    }
}

static void prepareMotor() {
    nvs_handle_t config;
    if (nvs_open("ventimoteur", NVS_READONLY, &config) == ESP_OK) {
        uint8_t paused = 0;
        if (nvs_get_u8(config, "pause", &paused) == ESP_OK && paused == 1) {
            savedMotorPaused = true;
            motorMode = MotorMode::Paused;
            motorStatus = "pause";
        }
        nvs_close(config);
    }
    if (!motorIdleConfigured || !tachometerReady) { motorStatus = "commande indisponible"; return; }
    motorMutex = xSemaphoreCreateMutex();
    if (!motorMutex) { motorStatus = "commande indisponible"; return; }
    motorAvailable = true;
    if (xTaskCreate(motorWorker, "venti-fan", 4096, nullptr, 3, nullptr) != pdPASS) {
        motorAvailable = false;
        motorStatus = "commande indisponible";
    }
}

static bool saveMotorPause(bool paused) {
    if (paused == savedMotorPaused) return true;
    nvs_handle_t config;
    esp_err_t result = nvs_open("ventimoteur", NVS_READWRITE, &config);
    if (result == ESP_OK) {
        result = nvs_set_u8(config, "pause", paused);
        if (result == ESP_OK) result = nvs_commit(config);
        nvs_close(config);
    }
    if (result == ESP_OK) savedMotorPaused = paused;
    return result == ESP_OK;
}
#endif

// Hold the automatic command off for the duration of a flash or boot selection.
class MotorMaintenance {
    bool ready = true;
#if CONFIG_IDF_TARGET_ESP32
    bool reserved = false;
#endif
public:
    explicit MotorMaintenance(bool suspend = true) {
#if CONFIG_IDF_TARGET_ESP32
        if (!suspend || !motorMutex) return;
        if (!xSemaphoreTake(motorMutex, pdMS_TO_TICKS(100))) { ready = false; return; }
        if (motorForced()) ready = false;
        else {
            motorMaintenance = reserved = true;
            if (motorBusy) stopMotor("maintenance");
            ready = !motorBusy;
        }
        xSemaphoreGive(motorMutex);
#endif
    }
    ~MotorMaintenance() {
#if CONFIG_IDF_TARGET_ESP32
        if (!reserved) return;
        xSemaphoreTake(motorMutex, portMAX_DELAY);
        motorMaintenance = false;
        xSemaphoreGive(motorMutex);
#endif
    }
    explicit operator bool() const { return ready; }
};

static esp_err_t controlMotor(httpd_req_t *request) {
#if CONFIG_IDF_TARGET_ESP32S3
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    return sendText(request, "409 Conflict", "Banc S3 sans moteur.");
#else
    if (const auto *rejection = localActionRejection(request))
        return motorReply(request, "403 Forbidden", 403, rejection->message, rejection->reason);
    char command[16]{};
    if (request->content_len || httpd_req_get_hdr_value_str(request, "X-Venti-Motor", command, sizeof(command)) != ESP_OK)
        return motorReply(request, "400 Bad Request", 400, "Commande invalide.", "commande_invalide");
    const bool pause = strcmp(command, "pause") == 0;
    const bool automatic = strcmp(command, "auto") == 0;
    constexpr char forcePrefix[] = "force-pct:";
    const bool force = strncmp(command, forcePrefix, sizeof(forcePrefix) - 1) == 0;
    if (!pause && !automatic && !force)
        return motorReply(request, "400 Bad Request", 400, "Commande inconnue.", "commande_inconnue");

    unsigned percent = 0, target = 0;
    MotorMode nextMode = pause ? MotorMode::Paused : MotorMode::Automatic;
    if (force) {
        const char *digits = command + sizeof(forcePrefix) - 1;
        const size_t length = strlen(digits);
        if (!length || length > 3 || strspn(digits, "0123456789") != length)
            return motorReply(request, "400 Bad Request", 400, "Consigne incorrecte.", "consigne_incorrecte");
        percent = unsigned(strtoul(digits, nullptr, 10));
        if (percent > 100)
            return motorReply(request, "400 Bad Request", 400, "Plage admise de 0 à 100 %.", "consigne_hors_plage");
        target = forcedRpm(percent);
    }
    if (!pause && (restartScheduled || pendingVerification() || !selectedIsRunning()))
        return motorReply(request, "409 Conflict", 409, "Démarrage en cours ou sélection incertaine.", "validation_ota", target);
    if (!motorMutex || xSemaphoreTake(motorMutex, pdMS_TO_TICKS(100)) != pdTRUE)
        return motorReply(request, "503 Service Unavailable", 503, "Commande indisponible.", "verrou_moteur", target);

    const char *error = nullptr;
    const char *message = "Pilotage automatique.";
    if (pause) {
        motorMode = nextMode;
        if (motorBusy) stopMotor("pause");
        else motorStatus = "pause";
        message = saveMotorPause(true) ? "Ventilation en pause." : "Ventilation en pause pour ce démarrage.";
        if (motorBusy) error = "La coupure du moteur a échoué. La centrale réessaie.";
    } else if (motorMaintenance || firmwareMaintenance || restartScheduled) error = "Maintenance en cours.";
    else if (force && !automaticReady) error = "Validation du démarrage en attente.";
    else if (target && (!motorAvailable || !tachometerReady || fanRpm.load() < 0))
        error = "Compte-tours ou commande indisponible.";
    else if (target && automaticFault) error = automaticFault;
    else if (target && automaticHoldUntil) error = "Temporisation avant reprise.";
    else if (!saveMotorPause(false)) error = "Impossible d’enregistrer la sortie de pause.";
    else if (force) {
        nextMode = motorMode == MotorMode::ForcedCycle || automaticRpm() ? MotorMode::ForcedCycle : MotorMode::ForcedWaiting;
        if (!target && motorBusy) stopMotor("arrêt forcé");
        else if (!target) motorStatus = "arrêt forcé";
        if (!target && motorBusy) error = "La coupure du moteur a échoué.";
        else {
            if (target) motorBusy = true;
            motorTargetRpm = target;
            forcedPercent = percent;
            motorMode = nextMode;
            message = target ? "Vitesse forcée." : "Vitesse forcée à 0 %, moteur à l’arrêt.";
        }
    } else {
        if (motorMode == MotorMode::Paused) motorStatus = "arrêt";
        motorMode = nextMode;
    }
    xSemaphoreGive(motorMutex);
    if (error) return motorReply(request, "409 Conflict", 409, error, error, target);
    return motorReply(request, "202 Accepted", 202, message, motorModeName(nextMode), force ? int(target) : -1);
#endif
}
