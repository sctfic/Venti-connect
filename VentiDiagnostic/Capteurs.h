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
static bool sensorsReady;

static constexpr gpio_num_t sensorSda = GPIO_NUM_21;
static constexpr gpio_num_t sensorScl = GPIO_NUM_22;
static constexpr uint16_t sensorTimeoutMs = 50;

static void readReleasedBus(int &sda, int &scl) {
    gpio_config_t lines = {};
    lines.pin_bit_mask = (1ULL << sensorSda) | (1ULL << sensorScl);
    lines.mode = GPIO_MODE_INPUT;
    lines.pull_up_en = GPIO_PULLUP_ENABLE;
    if (gpio_config(&lines) != ESP_OK) {
        sda = scl = -1;
        return;
    }
    delay(2);
    sda = gpio_get_level(sensorSda);
    scl = gpio_get_level(sensorScl);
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

static bool readSensor(uint8_t address, const uint8_t *command, size_t count,
                       uint8_t *reply, SensorAttempt &diagnostic) {
    diagnostic.command = count == 1 ? "FD" : command[0] == 0x24 ? "2400" : "2C06";
    diagnostic.phase = "ecriture";
    Wire.beginTransmission(address);
    Wire.write(command, count);
    const unsigned long writeStart = millis();
    diagnostic.writeCode = Wire.endTransmission();
    diagnostic.writeMs = millis() - writeStart;
    switch (diagnostic.writeCode) {
        case 0: break;
        case 2: diagnostic.status = "nack"; return false;
        case 5: diagnostic.status = "timeout"; return false;
        default: diagnostic.status = "erreur_bus"; return false;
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

static void formatSensor(char *text, size_t capacity, uint8_t address,
                         SensorFamily &family, SensorDiagnostic &diagnostic, const char *busError) {
    strcpy(text, "null");
    if (busError) {
        diagnostic.attempts[0].status = busError;
        return;
    }
    constexpr uint8_t measureSht4[] = {0xfd};
    constexpr uint8_t measureStockSht3[] = {0x24, 0x00};
    // Keep the existing fallback while the indoor family is unknown.
    constexpr uint8_t measureIndoorSht3[] = {0x2c, 0x06};
    uint8_t reply[6];
    bool sht4 = false;
    if (family != SensorFamily::Sht3) {
        sht4 = readSensor(address, measureSht4, sizeof(measureSht4), reply, diagnostic.attempts[diagnostic.count++]);
        if (!sht4 && (family == SensorFamily::Sht4 || diagnostic.last().writeCode == 5)) return;
    }
    if (!sht4) {
        const auto *command = family == SensorFamily::Sht3 ? measureStockSht3 : measureIndoorSht3;
        if (!readSensor(address, command, sizeof(measureStockSht3), reply, diagnostic.attempts[diagnostic.count++])) return;
    }
    family = sht4 ? SensorFamily::Sht4 : SensorFamily::Sht3;
    const float rawTemperature = (reply[0] << 8) | reply[1];
    const float rawHumidity = (reply[3] << 8) | reply[4];
    const float temperature = -45.0f + 175.0f * rawTemperature / 65535.0f;
    const float humidity = sht4 ? -6.0f + 125.0f * rawHumidity / 65535.0f
                               : 100.0f * rawHumidity / 65535.0f;
    snprintf(text, capacity, "{\"temperature_C\":%.2f,\"humidite_pct\":%.2f,\"famille\":\"%s\"}",
             temperature, constrain(humidity, 0.0f, 100.0f), sht4 ? "SHT4x" : "SHT3x");
}

// The sensor task owns Wire. A stalled I2C peripheral must never block OTA.
static portMUX_TYPE sampleLock = portMUX_INITIALIZER_UNLOCKED;
static char lastInside[96] = "null", lastIntake[96] = "null";
static SensorDiagnostic last44, last45;
static int lastSda = -1, lastScl = -1;
static int lastReleasedSda = -1, lastReleasedScl = -1;
static uint32_t lastFrequency, lastConfiguredFrequency;
static bool lastBusInitialized;
static unsigned long lastSampleTime, sampleSequence, lastSampleDuration;
static bool sensorTaskStarted;

static void sensorWorker(void *) {
    while (millis() - sensorPowerOn < 3000UL) delay(100);
    unsigned failed = 0;
    uint32_t busFrequency = 100000;
    uint32_t configuredFrequency = 0;
    int releasedSda = -1, releasedScl = -1;
    SensorFamily insideFamily = SensorFamily::Unknown, intakeFamily = SensorFamily::Sht3;
    for (;;) {
        const unsigned long sampleStarted = millis();
        if (!sensorsReady) {
            // Sample with the ESP32 outputs released, before handing the pins to the driver.
            readReleasedBus(releasedSda, releasedScl);
            if (releasedSda == 1 && releasedScl == 1)
                sensorsReady = Wire.begin(sensorSda, sensorScl, busFrequency);
            if (sensorsReady) {
                Wire.setTimeOut(sensorTimeoutMs);
                configuredFrequency = Wire.getClock();
            }
        }
        char inside[96], intake[96];
        const int sda = sensorsReady ? gpio_get_level(sensorSda) : releasedSda;
        const int scl = sensorsReady ? gpio_get_level(sensorScl) : releasedScl;
        const char *busError = scl == 0 ? "scl_bas" : sda == 0 ? "sda_bas" :
                               !sensorsReady ? "initialisation" : nullptr;
        SensorDiagnostic result44, result45;
        formatSensor(inside, sizeof(inside), 0x44, insideFamily, result44, busError);
        formatSensor(intake, sizeof(intake), 0x45, intakeFamily, result45, busError);
        const unsigned long measured = millis();
        portENTER_CRITICAL(&sampleLock);
        strcpy(lastInside, inside);
        strcpy(lastIntake, intake);
        lastSampleTime = measured;
        ++sampleSequence;
        lastSampleDuration = measured - sampleStarted;
        last44 = result44;
        last45 = result45;
        lastSda = sda;
        lastScl = scl;
        lastReleasedSda = releasedSda;
        lastReleasedScl = releasedScl;
        lastFrequency = busFrequency;
        lastConfiguredFrequency = configuredFrequency;
        lastBusInitialized = sensorsReady;
        portEXIT_CRITICAL(&sampleLock);
        if (inside[0] == 'n' && intake[0] == 'n') {
            if (++failed >= 2) {
                if (sensorsReady) Wire.end();
                sensorsReady = false;
                configuredFrequency = 0;
                busFrequency = busFrequency == 100000 ? 50000 : 100000;
                failed = 0;
            }
        } else failed = 0;
        delay(15000);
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
#endif
