#pragma once

#if CONFIG_IDF_TARGET_ESP32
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

static unsigned long sensorPowerOn;
static bool sensorPowerPinConfigured;

struct SensorBusProfile {
    gpio_num_t sda, scl;
    uint32_t hz;
};

static constexpr SensorBusProfile sensorProfiles[] = {
    {GPIO_NUM_21, GPIO_NUM_22, 100000}, {GPIO_NUM_21, GPIO_NUM_22, 50000},
    {GPIO_NUM_22, GPIO_NUM_21, 100000}, {GPIO_NUM_22, GPIO_NUM_21, 50000},
};
static constexpr size_t sensorProfileCount = sizeof(sensorProfiles) / sizeof(sensorProfiles[0]);
static constexpr uint16_t sensorTimeoutMs = 50;
static constexpr unsigned long sensorStaleMs = 45000UL;

static void readReleasedBus(const SensorBusProfile &profile, int &sda, int &scl) {
    gpio_config_t lines = {};
    lines.pin_bit_mask = (1ULL << profile.sda) | (1ULL << profile.scl);
    lines.mode = GPIO_MODE_INPUT;
    lines.pull_up_en = GPIO_PULLUP_ENABLE;
    if (gpio_config(&lines) != ESP_OK) {
        sda = scl = -1;
        return;
    }
    delay(2);
    sda = gpio_get_level(profile.sda);
    scl = gpio_get_level(profile.scl);
}

// Open drain throughout: a high output releases the line to the pull-up.
static int clearSensorBus(const SensorBusProfile &profile) {
    if (gpio_set_level(profile.scl, 1) != ESP_OK ||
        gpio_set_direction(profile.scl, GPIO_MODE_INPUT_OUTPUT_OD) != ESP_OK) return 0;
    int pulses = 0;
    for (; pulses < 9 && !gpio_get_level(profile.sda) && gpio_get_level(profile.scl); ++pulses) {
        gpio_set_level(profile.scl, 0);
        delayMicroseconds(10);
        gpio_set_level(profile.scl, 1);
        delayMicroseconds(10);
    }
    if (gpio_get_level(profile.scl) && gpio_get_level(profile.sda)) {
        // Generate a STOP after SDA has been released by the target.
        gpio_set_level(profile.scl, 0);
        gpio_set_level(profile.sda, 0);
        gpio_set_direction(profile.sda, GPIO_MODE_INPUT_OUTPUT_OD);
        delayMicroseconds(10);
        gpio_set_level(profile.scl, 1);
        delayMicroseconds(10);
        gpio_set_level(profile.sda, 1);
    }
    return pulses;
}

struct SensorAttempt {
    const char *status = "attente";
    const char *phase = "attente";
    const char *command = "";
    int writeCode = -1;
    int bytesRead = 0;
    unsigned long writeMs = 0;
    unsigned long readMs = 0;
    int temperatureCrc = -1;
    int humidityCrc = -1;
};

struct SensorDiagnostic {
    SensorAttempt attempts[2];
    unsigned count = 0;

    const SensorAttempt &last() const { return attempts[count ? count - 1 : 0]; }
};

enum class SensorFamily { Unknown, Sht3, Sht4 };

struct SensorInitialization {
    int probeCode = -1;
    int resetCode = -1;
    int statusCode = -1;
    int statusBytes = 0;
    int statusCrc = -1;
    int statusWord = -1;
};

struct SensorState {
    SensorFamily family = SensorFamily::Unknown;
    SensorInitialization init;
};

struct SensorBusRun {
    unsigned long sequence = 0;
    int sdaBefore = -1, sclBefore = -1;
    int sda = -1, scl = -1;
    int clearPulses = -1;
    int ack44 = -1, ack45 = -1;
    const char *status44 = "attente", *status45 = "attente";
    bool read44 = false, read45 = false;
};

static const char *sensorWriteStatus(int code) {
    switch (code) {
        case 0: return "ok";
        case 2: return "nack";
        case 5: return "timeout";
        default: return "erreur_bus";
    }
}

static int writeSensorCommand(uint8_t address, const uint8_t *command = nullptr, size_t count = 0) {
    Wire.beginTransmission(address);
    if (count) Wire.write(command, count);
    return Wire.endTransmission();
}

static bool initializeSht3(uint8_t address, SensorInitialization &init) {
    constexpr uint8_t reset[] = {0x30, 0xa2};
    constexpr uint8_t status[] = {0xf3, 0x2d};
    init.resetCode = writeSensorCommand(address, reset, sizeof(reset));
    if (init.resetCode) return false;
    delay(10);
    init.statusCode = writeSensorCommand(address, status, sizeof(status));
    if (init.statusCode) return false;
    delay(2);
    init.statusBytes = Wire.requestFrom(address, uint8_t{3});
    if (init.statusBytes != 3) return false;
    uint8_t reply[3];
    for (auto &byte : reply) byte = Wire.read();
    init.statusCrc = crc8(reply) == reply[2];
    if (!init.statusCrc) return false;
    init.statusWord = (reply[0] << 8) | reply[1];
    return true;
}

static bool readSensor(uint8_t address, const uint8_t *command, size_t count,
                       uint8_t *reply, SensorAttempt &diagnostic) {
    diagnostic.command = count == 1 ? "FD" : command[0] == 0x24 ? "2400" : "2C06";
    diagnostic.phase = "ecriture";
    const unsigned long writeStart = millis();
    diagnostic.writeCode = writeSensorCommand(address, command, count);
    diagnostic.writeMs = millis() - writeStart;
    if (diagnostic.writeCode) {
        diagnostic.status = sensorWriteStatus(diagnostic.writeCode);
        return false;
    }
    delay(count == 1 ? 10 : 20);
    diagnostic.phase = "lecture";
    const unsigned long readStart = millis();
    diagnostic.bytesRead = Wire.requestFrom(address, uint8_t{6});
    diagnostic.readMs = millis() - readStart;
    if (diagnostic.bytesRead != 6) { diagnostic.status = "lecture_incomplete"; return false; }
    for (size_t index = 0; index < 6; ++index) reply[index] = Wire.read();
    diagnostic.phase = "crc";
    diagnostic.temperatureCrc = crc8(reply) == reply[2];
    diagnostic.humidityCrc = crc8(reply + 3) == reply[5];
    if (!diagnostic.temperatureCrc || !diagnostic.humidityCrc) {
        diagnostic.status = "crc";
        return false;
    }
    diagnostic.phase = "termine";
    diagnostic.status = "ok";
    return true;
}

struct SensorValues {
    float temperature = NAN;
    float humidity = NAN;
    SensorFamily family = SensorFamily::Unknown;
};

static SensorValues measureSensor(uint8_t address, SensorState &sensor,
                                  SensorDiagnostic &diagnostic, const char *busError) {
    if (busError) {
        diagnostic.attempts[0].status = busError;
        return {};
    }
    constexpr uint8_t measureSht4[] = {0xfd};
    constexpr uint8_t measureSht3[] = {0x24, 0x00};
    constexpr uint8_t measureSht3Stretch[] = {0x2c, 0x06};
    if (sensor.family == SensorFamily::Unknown) {
        sensor.init = SensorInitialization{};
        sensor.init.probeCode = writeSensorCommand(address);
        if (sensor.init.probeCode) {
            diagnostic.attempts[0].status = sensorWriteStatus(sensor.init.probeCode);
            return {};
        }
        if (initializeSht3(address, sensor.init)) sensor.family = SensorFamily::Sht3;
        else if (sensor.init.resetCode == 5 || sensor.init.statusCode == 5) {
            diagnostic.attempts[0].status = "timeout";
            return {};
        }
    }
    uint8_t reply[6];
    const bool sht4 = sensor.family != SensorFamily::Sht3;
    if (sht4) {
        if (!readSensor(address, measureSht4, sizeof(measureSht4), reply, diagnostic.attempts[diagnostic.count++])) return {};
        sensor.family = SensorFamily::Sht4;
    } else if (!readSensor(address, measureSht3, sizeof(measureSht3), reply, diagnostic.attempts[diagnostic.count++])) {
        if (diagnostic.last().writeCode ||
            !readSensor(address, measureSht3Stretch, sizeof(measureSht3Stretch), reply, diagnostic.attempts[diagnostic.count++])) return {};
    }
    const float rawTemperature = (reply[0] << 8) | reply[1];
    const float rawHumidity = (reply[3] << 8) | reply[4];
    const float temperature = -45.0f + 175.0f * rawTemperature / 65535.0f;
    const float humidity = sht4 ? -6.0f + 125.0f * rawHumidity / 65535.0f
                               : 100.0f * rawHumidity / 65535.0f;
    SensorValues sample;
    sample.temperature = temperature;
    sample.humidity = constrain(humidity, 0.0f, 100.0f);
    sample.family = sensor.family;
    return sample;
}

static void formatSensor(char *text, size_t capacity, const SensorValues &sample) {
    if (sample.family == SensorFamily::Unknown) {
        strcpy(text, "null");
        return;
    }
    snprintf(text, capacity, "{\"temperature_C\":%.2f,\"humidite_pct\":%.2f,\"famille\":\"%s\"}",
             sample.temperature, sample.humidity, sample.family == SensorFamily::Sht4 ? "SHT4x" : "SHT3x");
}

// The sensor task owns Wire. A stalled I2C peripheral must never block OTA.
static portMUX_TYPE sampleLock = portMUX_INITIALIZER_UNLOCKED;
static SensorValues lastInside, lastIntake;
static SensorDiagnostic last44, last45;
static SensorInitialization lastInit44, lastInit45;
static SensorBusRun lastBusRuns[sensorProfileCount];
static size_t lastProfile;
static int lastSda = -1, lastScl = -1;
static int lastReleasedSda = -1, lastReleasedScl = -1;
static uint32_t lastFrequency, lastConfiguredFrequency;
static bool lastBusInitialized;
static unsigned long lastSampleTime, sampleSequence, lastSampleDuration;
static bool sensorTaskStarted;

static void sensorWorker(void *) {
    while (millis() - sensorPowerOn < 3000UL) delay(100);
    unsigned failed = 0;
    size_t profileIndex = 0;
    bool sensorsReady = false;
    uint32_t configuredFrequency = 0;
    SensorBusRun runs[sensorProfileCount];
    SensorState insideSensor, intakeSensor;
    for (;;) {
        const unsigned long sampleStarted = millis();
        const auto &profile = sensorProfiles[profileIndex];
        auto &run = runs[profileIndex];
        if (!sensorsReady) {
            // Sample with the ESP32 outputs released, before handing the pins to the driver.
            readReleasedBus(profile, run.sdaBefore, run.sclBefore);
            run.sda = run.sdaBefore;
            run.scl = run.sclBefore;
            if (run.sda == 0 && run.scl == 1 && run.clearPulses < 0) {
                run.clearPulses = clearSensorBus(profile);
                readReleasedBus(profile, run.sda, run.scl);
            }
            if (run.sda == 1 && run.scl == 1)
                sensorsReady = Wire.begin(profile.sda, profile.scl, profile.hz);
            if (sensorsReady) {
                Wire.setTimeOut(sensorTimeoutMs);
                configuredFrequency = Wire.getClock();
            }
        }
        if (sensorsReady) {
            run.sda = gpio_get_level(profile.sda);
            run.scl = gpio_get_level(profile.scl);
        }
        const char *busError = run.scl == 0 ? "scl_bas" : run.sda == 0 ? "sda_bas" :
                               !sensorsReady ? "initialisation" : nullptr;
        SensorDiagnostic result44, result45;
        const auto inside = measureSensor(0x44, insideSensor, result44, busError);
        const auto intake = measureSensor(0x45, intakeSensor, result45, busError);
        const unsigned long measured = millis();
        const bool insideValid = inside.family != SensorFamily::Unknown, intakeValid = intake.family != SensorFamily::Unknown;
        run.status44 = result44.last().status;
        run.status45 = result45.last().status;
        run.ack44 = insideSensor.init.probeCode;
        run.ack45 = intakeSensor.init.probeCode;
        run.read44 |= insideValid;
        run.read45 |= intakeValid;
        portENTER_CRITICAL(&sampleLock);
        lastInside = inside;
        lastIntake = intake;
        lastSampleTime = measured;
        ++sampleSequence;
        lastSampleDuration = measured - sampleStarted;
        last44 = result44;
        last45 = result45;
        lastInit44 = insideSensor.init;
        lastInit45 = intakeSensor.init;
        run.sequence = sampleSequence;
        lastBusRuns[profileIndex] = run;
        lastProfile = profileIndex;
        lastSda = run.sda;
        lastScl = run.scl;
        lastReleasedSda = run.sdaBefore;
        lastReleasedScl = run.sclBefore;
        lastFrequency = profile.hz;
        lastConfiguredFrequency = configuredFrequency;
        lastBusInitialized = sensorsReady;
        portEXIT_CRITICAL(&sampleLock);
        if (!insideValid && !intakeValid) {
            if (++failed >= 2 && (!sensorsReady || Wire.end())) {
                sensorsReady = false;
                configuredFrequency = 0;
                insideSensor = SensorState{};
                intakeSensor = SensorState{};
                profileIndex = (profileIndex + 1) % sensorProfileCount;
                failed = 0;
            }
        } else failed = 0;
        const bool sweeping = !insideValid && !intakeValid && run.sequence < 2 * sensorProfileCount;
        delay(sweeping ? 2500 : 15000);
    }
}

static void formatSensorDiagnostic(char *text, size_t capacity, const SensorDiagnostic &sensor) {
    size_t used = 0;
    text[used++] = '[';
    for (unsigned i = 0; i < sensor.count; ++i) {
        const auto &attempt = sensor.attempts[i];
        const int length = snprintf(text + used, capacity - used,
            "%s{\"commande\":\"%s\",\"etat\":\"%s\",\"phase\":\"%s\","
            "\"code_ecriture\":%d,\"ecriture_ms\":%lu,\"lecture_ms\":%lu,\"octets_lus\":%d,"
            "\"crc_temperature\":%d,\"crc_humidite\":%d}",
            i ? "," : "", attempt.command, attempt.status, attempt.phase, attempt.writeCode,
            attempt.writeMs, attempt.readMs, attempt.bytesRead, attempt.temperatureCrc, attempt.humidityCrc);
        if (length < 0 || size_t(length) >= capacity - used - 1) {
            strcpy(text, "[]");
            return;
        }
        used += length;
    }
    text[used++] = ']';
    text[used] = '\0';
}

static void formatSensorInitialization(char *text, size_t capacity, const SensorInitialization &sensor) {
    snprintf(text, capacity,
             "{\"code_adresse\":%d,\"code_reset\":%d,\"code_statut\":%d,\"octets_statut\":%d,"
             "\"crc_statut\":%d,\"valeur_statut\":%d}",
             sensor.probeCode, sensor.resetCode, sensor.statusCode, sensor.statusBytes,
             sensor.statusCrc, sensor.statusWord);
}

static void formatSensorBusRuns(char *text, size_t capacity, const SensorBusRun *runs) {
    size_t used = 0;
    text[used++] = '[';
    for (size_t i = 0; i < sensorProfileCount; ++i) {
        const auto &profile = sensorProfiles[i];
        const auto &run = runs[i];
        const int length = snprintf(text + used, capacity - used,
            "%s{\"sda\":%d,\"scl\":%d,\"hz\":%u,\"numero\":%lu,"
            "\"sda_avant\":%d,\"scl_avant\":%d,\"sda_repos\":%d,\"scl_repos\":%d,"
            "\"impulsions_recuperation\":%d,\"0x44\":\"%s\",\"0x45\":\"%s\","
            "\"code_adresse_44\":%d,\"code_adresse_45\":%d,\"lu_44\":%s,\"lu_45\":%s}",
            i ? "," : "", int(profile.sda), int(profile.scl), unsigned(profile.hz), run.sequence,
            run.sdaBefore, run.sclBefore, run.sda, run.scl, run.clearPulses,
            run.status44, run.status45, run.ack44, run.ack45,
            run.read44 ? "true" : "false", run.read45 ? "true" : "false");
        if (length < 0 || size_t(length) >= capacity - used - 1) {
            strcpy(text, "[]");
            return;
        }
        used += length;
    }
    text[used++] = ']';
    text[used] = '\0';
}
#endif
