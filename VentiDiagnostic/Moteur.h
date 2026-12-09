#pragma once

static std::atomic<bool> motorBusy{false};
static std::atomic<bool> motorManual{false};
static std::atomic<unsigned> motorPercent{0};
static std::atomic<const char *> motorStatus{"arrêt"};
static constexpr unsigned minTestPercent = 15, maxTestPercent = 50;
static constexpr unsigned dutyFor(unsigned percent) { return (percent * 2047U + 50U) / 100U; }
static_assert(dutyFor(15) >= 300 && dutyFor(50) == 1024, "PWM range");
static constexpr bool railOK(unsigned value) { return value > 700 && value < 1350; }
static_assert(!railOK(700) && railOK(701) && railOK(1349) && !railOK(1350), "12 V input");
static constexpr bool validSetpoint(unsigned n) { return n >= minTestPercent && n <= maxTestPercent; }
static_assert(!validSetpoint(14) && validSetpoint(15) && validSetpoint(50) && !validSetpoint(51), "Manual limits");

#if CONFIG_IDF_TARGET_ESP32
static SemaphoreHandle_t motorMutex;
static bool motorAvailable;
static bool stopRequested;
static bool motorMaintenance;
static const char *automaticFault;
static unsigned long automaticHoldUntil;
static unsigned automaticPercent();
static unsigned long lastContact, motorStart, rampTick, commandedPwmAt;
static bool rotationSeen;
static std::atomic<unsigned long> changedAt{0};
static constexpr unsigned long testDuration = 30000UL;
static unsigned secondsLeft() {
    const unsigned long elapsed = millis() - changedAt.load();
    return !motorManual || elapsed >= testDuration ? 0 : (testDuration - elapsed + 999UL) / 1000UL;
}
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
    return {reason, millis(), int(motorPercent.load()), int(actualDuty),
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
            "%s\"%s\":{\"motif\":\"%s\",\"ms_depuis_demarrage\":%lu,\"consigne_pct\":%d,"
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
    return duty <= dutyFor(maxTestPercent) &&
           ledc_set_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_5, duty) == ESP_OK &&
           ledc_update_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_5) == ESP_OK;
}

static void stopMotor(const char *reason) {
    auto event = motorHardwareEvent(reason);
    if (motorManual) automaticHoldUntil = millis() + 3000;
    const bool zero = setMotorDuty(0);
    delay(20);
    const bool off = gpio_set_level(GPIO_NUM_15, 1) == ESP_OK;
    powered = false;
    rotationSeen = false;
    commandedPwmAt = 0;
    actualDuty = 0;
    motorPercent = 0;
    motorManual = false;
    stopRequested = false;
    motorStatus = zero && off ? reason : "défaut de sortie";
    event.reason = motorStatus.load();
    saveMotorEvent(motorStopLog, event);
    if (!zero || !off) motorAvailable = false;
    motorBusy = !off; // keep retrying a failed power-off and block OTA
}

static void motorFault(const char *reason) {
    if (!motorManual) {
        automaticFault = reason;
        portENTER_CRITICAL(&motorLogLock);
        automaticMotorDiagnostic.lastFault = reason;
        portEXIT_CRITICAL(&motorLogLock);
    }
    stopMotor(reason);
}

static void motorSupplyStopped(const char *reason) {
    if (!motorManual) automaticHoldUntil = millis() + 15000;
    stopMotor(reason);
}

static void stepMotor() {
    const unsigned long now = millis();
    if (stopRequested || !motorAvailable) { stopMotor("arrêt manuel"); return; }
    if (motorManual) {
        if (now - lastContact >= 6000UL || WiFi.status() != WL_CONNECTED) { stopMotor("liaison perdue"); return; }
        if (now - changedAt.load() >= testDuration) { stopMotor("fin de l’essai"); return; }
    }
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
    if (actualDuty && rpm > 0) rotationSeen = true;
    const bool startupExpired = (commandedPwmAt && now - commandedPwmAt >= 5000UL) || elapsed >= 8000UL;
    if (rpm == 0 && startupExpired) {
        motorFault(rotationSeen ? "perte du retour de rotation" : "aucun retour de rotation");
        return;
    }
    if (actualDuty != 0 && now - rampTick < 250UL) return;
    const unsigned target = max(300U, dutyFor(motorPercent.load()));
    // Stock software starts at 300 counts and limits upward increments to 150.
    unsigned next = actualDuty == 0 ? 300U : (target < actualDuty + 150U ? target : actualDuty + 150U);
    if (next != actualDuty && !setMotorDuty(next)) { motorFault("défaut PWM"); return; }
    if (next != actualDuty) {
        actualDuty = next;
        saveMotorEvent(motorPwmLog, motorHardwareEvent("pwm_applique"));
    }
    rampTick = now;
    if (!commandedPwmAt && actualDuty >= target) commandedPwmAt = now;
    motorStatus = !rotationSeen ? "démarrage" : motorManual ? "essai manuel" : "régulation automatique";
}

static void motorWorker(void *) {
    unsigned demand = 0;
    unsigned long lastClimate = 0;
    for (;;) {
        sampleTachometer();
        const unsigned long now = millis();
        if (now - lastClimate >= 1000) {
            lastClimate = now;
            demand = automaticReady ? automaticPercent() : 0;
        }
        if (xSemaphoreTake(motorMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
            if (!motorManual && motorAvailable) {
                if (!demand) automaticFault = nullptr;
                if (automaticHoldUntil && static_cast<int32_t>(automaticHoldUntil - now) <= 0) automaticHoldUntil = 0;
                if (!demand || automaticHoldUntil || motorMaintenance || firmwareMaintenance || restartScheduled) {
                    if (motorBusy) stopMotor(motorMaintenance || firmwareMaintenance ? "maintenance" : "arrêt");
                } else if (!automaticFault && fanRpm.load() >= 0) {
                    motorPercent = demand;
                    motorBusy = true;
                }
            }
            if (motorBusy) stepMotor();
            const char *blocker =
                motorManual ? "Essai manuel en cours" :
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

static void prepareMotorTest() {
    if (!motorIdleConfigured || !tachometerReady) { motorStatus = "commande indisponible"; return; }
    motorMutex = xSemaphoreCreateMutex();
    if (!motorMutex) { motorStatus = "commande indisponible"; return; }
    motorAvailable = xTaskCreate(motorWorker, "venti-fan", 4096, nullptr, 3, nullptr) == pdPASS;
    if (!motorAvailable) motorStatus = "commande indisponible";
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
        if (motorManual) ready = false;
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

static esp_err_t manualMotor(httpd_req_t *request) {
#if CONFIG_IDF_TARGET_ESP32S3
    if (const auto *rejection = localActionRejection(request))
        return sendText(request, "403 Forbidden", rejection->message);
    return sendText(request, "409 Conflict", "Banc S3 sans moteur.");
#else
    if (const auto *rejection = localActionRejection(request))
        return motorReply(request, "403 Forbidden", 403, rejection->message, rejection->reason);
    char command[12] = {};
    if (request->content_len || httpd_req_get_hdr_value_str(request, "X-Venti-Motor", command, sizeof(command)) != ESP_OK)
        return motorReply(request, "400 Bad Request", 400, "Commande invalide.", "commande_invalide");
    const bool stop = strcmp(command, "stop") == 0;
    const bool start = strncmp(command, "start:", 6) == 0;
    const bool adjust = strncmp(command, "set:", 4) == 0;
    unsigned target = 0;
    if (!stop) {
        if (!start && !adjust) return motorReply(request, "400 Bad Request", 400, "Commande inconnue.", "commande_inconnue");
        const char *digits = command + (start ? 6 : 4);
        if (strlen(digits) != 2 || !isdigit(digits[0]) || !isdigit(digits[1]))
            return motorReply(request, "400 Bad Request", 400, "Consigne incorrecte.", "consigne_incorrecte");
        target = 10U * (digits[0] - '0') + digits[1] - '0';
        if (!validSetpoint(target)) return motorReply(request, "400 Bad Request", 400, "Plage admise de 15 à 50 %.", "consigne_hors_plage", target);
        if (restartScheduled || pendingVerification() || !selectedIsRunning())
            return motorReply(request, "409 Conflict", 409, "Démarrage en cours ou sélection incertaine.", "validation_ota", target);
    }
    if (!motorMutex || xSemaphoreTake(motorMutex, pdMS_TO_TICKS(100)) != pdTRUE)
        return motorReply(request, "503 Service Unavailable", 503, "Commande indisponible.", "verrou_moteur", target);
    const char *error = nullptr;
    bool changed = false;
    if (stop) {
        if (motorManual) { stopRequested = true; changed = true; }
    } else if (motorMaintenance || restartScheduled) error = "Maintenance en cours.";
    else if (!motorAvailable || !tachometerReady || fanRpm.load() < 0) error = "Compte-tours ou commande indisponible.";
    else if (start && (motorManual || (!motorBusy && fanRpm.load() > 0))) error = "Essai en cours ou moteur encore en rotation.";
    else if (adjust && (!motorManual || stopRequested || millis() - lastContact >= 6000UL || !secondsLeft())) error = motorStatus.load();
    else {
        lastContact = millis();
        // An unchanged heartbeat keeps the link alive without extending the test.
        // The tachometer start-up grace period always uses the first start time.
        changed = start || target != motorPercent.load();
        if (changed) changedAt = lastContact;
        if (start) {
            if (!powered) motorStart = lastContact;
            motorMainAdc = motorRailAdc = motorInput25 = -1;
            saveMotorEvent(motorPwmLog, {});
            saveMotorEvent(motorStopLog, {});
            stopRequested = false;
            motorStatus = "essai demandé";
        }
        motorPercent = target;
        motorManual = true;
        motorBusy = true;
    }
    xSemaphoreGive(motorMutex);
    if (error) return motorReply(request, "409 Conflict", 409, error, error, target);
    if (changed) return motorReply(request, "202 Accepted", 202, stop ? "Arrêt demandé." : "Consigne reçue.",
                                   stop ? "arret_demande" : start ? "demarrage_accepte" : "consigne_acceptee",
                                   stop ? -1 : int(target));
    return sendText(request, "202 Accepted", stop ? "Arrêt demandé." : "Consigne reçue.");
#endif
}
