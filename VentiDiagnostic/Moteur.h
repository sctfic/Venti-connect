#pragma once

// Manual test only. Never restore a setpoint from NVS or an earlier session.
static std::atomic<bool> motorBusy{false};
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
static unsigned long lastContact, motorStart, rampTick;
static std::atomic<unsigned long> changedAt{0};
static constexpr unsigned long testDuration = 30000UL;
static unsigned secondsLeft() {
    const unsigned long elapsed = millis() - changedAt.load();
    return !motorBusy || elapsed >= testDuration ? 0 : (testDuration - elapsed + 999UL) / 1000UL;
}
static unsigned actualDuty;
static bool powered;
static bool setMotorDuty(unsigned duty) {
    return duty <= dutyFor(maxTestPercent) &&
           ledc_set_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_5, duty) == ESP_OK &&
           ledc_update_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_5) == ESP_OK;
}

static void stopMotor(const char *reason) {
    const bool zero = setMotorDuty(0);
    delay(20);
    const bool off = gpio_set_level(GPIO_NUM_15, 1) == ESP_OK;
    powered = false;
    actualDuty = 0;
    motorPercent = 0;
    stopRequested = false;
    motorStatus = zero && off ? reason : "défaut de sortie";
    if (!zero || !off) motorAvailable = false;
    motorBusy = !off; // keep retrying a failed power-off and block OTA
}

static void stepMotor() {
    const unsigned long now = millis();
    if (stopRequested || !motorAvailable) { stopMotor("arrêt manuel"); return; }
    if (now - lastContact >= 6000UL || WiFi.status() != WL_CONNECTED) { stopMotor("liaison perdue"); return; }
    if (now - changedAt.load() >= testDuration) { stopMotor("fin de l’essai"); return; }
    const int rpm = fanRpm.load();
    if (!tachometerReady || rpm < 0) { stopMotor("compte-tours indisponible"); return; }
    if (digitalRead(25) != HIGH) { stopMotor("entrée 25 inactive"); return; }
    const unsigned input = analogRead(33);
    if (input < 1000 || input > 2800) { stopMotor("alimentation hors plage"); return; }
    if (!powered) {
        if (!setMotorDuty(0) || gpio_set_level(GPIO_NUM_15, 0) != ESP_OK) {
            stopMotor("défaut de commande"); return;
        }
        powered = true;
        motorStart = now;
        motorStatus = "alimentation en cours";
        return;
    }
    const unsigned long elapsed = now - motorStart;
    if (elapsed < 500UL) return;
    if (!railOK(analogRead(34))) { stopMotor("ligne 12 V hors plage"); return; }
    if (elapsed >= 5000UL && rpm == 0) { stopMotor("aucun retour de rotation"); return; }
    if (actualDuty != 0 && now - rampTick < 250UL) return;
    const unsigned target = dutyFor(motorPercent.load());
    // Stock software starts at 300 counts and limits upward increments to 150.
    unsigned next = actualDuty == 0 ? 300U : (target < actualDuty + 150U ? target : actualDuty + 150U);
    if (next != actualDuty && !setMotorDuty(next)) { stopMotor("défaut PWM"); return; }
    actualDuty = next;
    rampTick = now;
    motorStatus = elapsed < 5000UL && rpm == 0 ? "démarrage" : "essai manuel";
}

static void motorWorker(void *) {
    for (;;) {
        sampleTachometer();
        if (xSemaphoreTake(motorMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
            if (motorBusy) stepMotor();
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

static esp_err_t manualMotor(httpd_req_t *request) {
    if (!localAction(request)) return sendText(request, "403 Forbidden", "Origine refusée.");
#if CONFIG_IDF_TARGET_ESP32S3
    return sendText(request, "409 Conflict", "Banc S3 sans moteur.");
#else
    char command[12] = {};
    if (request->content_len || httpd_req_get_hdr_value_str(request, "X-Venti-Motor", command, sizeof(command)) != ESP_OK)
        return sendText(request, "400 Bad Request", "Commande invalide.");
    const bool stop = strcmp(command, "stop") == 0;
    const bool start = strncmp(command, "start:", 6) == 0;
    const bool adjust = strncmp(command, "set:", 4) == 0;
    unsigned target = 0;
    if (!stop) {
        if (!start && !adjust) return sendText(request, "400 Bad Request", "Commande inconnue.");
        const char *digits = command + (start ? 6 : 4);
        if (strlen(digits) != 2 || !isdigit(digits[0]) || !isdigit(digits[1]))
            return sendText(request, "400 Bad Request", "Consigne incorrecte.");
        target = 10U * (digits[0] - '0') + digits[1] - '0';
        if (!validSetpoint(target)) return sendText(request, "400 Bad Request", "Plage admise de 15 à 50 %.");
        if (restartScheduled || pendingVerification() || !selectedIsRunning())
            return sendText(request, "409 Conflict", "Démarrage en cours ou sélection incertaine.");
    }
    if (!motorMutex || xSemaphoreTake(motorMutex, pdMS_TO_TICKS(100)) != pdTRUE)
        return sendText(request, "503 Service Unavailable", "Commande indisponible.");
    const char *error = nullptr;
    if (stop) {
        if (motorBusy) stopRequested = true;
    } else if (!motorAvailable || !tachometerReady || fanRpm.load() < 0) error = "Compte-tours ou commande indisponible.";
    else if (start && (motorBusy || fanRpm.load() > 0)) error = "Le moteur doit être arrêté.";
    else if (adjust && (!motorBusy || stopRequested || millis() - lastContact >= 6000UL || !secondsLeft())) error = motorStatus.load();
    else {
        lastContact = millis();
        // An unchanged heartbeat keeps the link alive without extending the test.
        // The tachometer start-up grace period always uses the first start time.
        if (start || target != motorPercent.load()) changedAt = lastContact;
        if (start) {
            motorStart = lastContact;
            stopRequested = false;
            motorStatus = "essai demandé";
        }
        motorPercent = target;
        motorBusy = true;
    }
    xSemaphoreGive(motorMutex);
    if (error) return sendText(request, "409 Conflict", error);
    return sendText(request, "202 Accepted", stop ? "Arrêt demandé." : "Consigne reçue.");
#endif
}
