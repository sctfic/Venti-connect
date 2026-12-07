#pragma once

#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <nvs_flash.h>

// Link with --wrap=nvs_flash_init. Do not let initArduino format an unfamiliar
// or full NVS partition. Other SDK errors already bypass the erase branch.
extern "C" esp_err_t __real_nvs_flash_init(void);
extern "C" esp_err_t __wrap_nvs_flash_init(void) {
    const esp_err_t result = __real_nvs_flash_init();
    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND)
        return ESP_FAIL;
    return result;
}

// Serialize manual and timed selection, validation, flash writes and reference scans.
class OtaLock {
    static std::atomic_flag busy;
    bool acquired;
public:
    OtaLock() : acquired(!busy.test_and_set()) {}
    ~OtaLock() { if (acquired) busy.clear(); }
    explicit operator bool() const { return acquired; }
    OtaLock(const OtaLock&) = delete;
    OtaLock& operator=(const OtaLock&) = delete;
};
std::atomic_flag OtaLock::busy = ATOMIC_FLAG_INIT;

// Hash of the complete application file, including its appended ESP digest.
// The test board must never accept the classic ESP32 image.
#if CONFIG_IDF_TARGET_ESP32S3
#define VENTI_REFERENCE_SIZE 719200
constexpr uint8_t referenceHash[32] = {
    0x37,0x34,0x1f,0x3a,0x24,0xf0,0x61,0xdd,0x26,0xad,0x0f,0x68,0x2a,0xf2,0x66,0x8c,
    0x7c,0x23,0xa4,0x1c,0x87,0x44,0xba,0x94,0xb1,0x69,0x23,0x30,0xf4,0xdc,0x68,0xc9
};
#elif CONFIG_IDF_TARGET_ESP32
#define VENTI_REFERENCE_SIZE 1608832
constexpr uint8_t referenceHash[32] = {
    0x37,0x75,0x0d,0x38,0x66,0x29,0xe0,0x5e,0xdb,0x95,0x28,0xa5,0xaf,0xba,0xc1,0xea,
    0xd5,0x7f,0x74,0x1a,0xfa,0xf2,0xe4,0xc5,0xe9,0x9a,0x14,0x58,0xc1,0x3a,0xa6,0xbf
};
#else
#error Unsupported target
#endif

constexpr size_t referenceSize = VENTI_REFERENCE_SIZE;

class ReferenceDigest {
    mbedtls_sha256_context context;
    bool ok;
public:
    ReferenceDigest() {
        mbedtls_sha256_init(&context);
        ok = mbedtls_sha256_starts_ret(&context, 0) == 0;
    }
    ~ReferenceDigest() { mbedtls_sha256_free(&context); }
    ReferenceDigest(const ReferenceDigest&) = delete;
    ReferenceDigest& operator=(const ReferenceDigest&) = delete;
    bool add(const uint8_t *bytes, size_t length) {
        return ok = ok && mbedtls_sha256_update_ret(&context, bytes, length) == 0;
    }
    bool matches() {
        uint8_t digest[32];
        return ok && mbedtls_sha256_finish_ret(&context, digest) == 0 &&
               memcmp(digest, referenceHash, sizeof(digest)) == 0;
    }
};

static bool isOtaApp(const esp_partition_t *p) {
    return p && p->type == ESP_PARTITION_TYPE_APP &&
           p->subtype >= ESP_PARTITION_SUBTYPE_APP_OTA_0 && p->subtype < ESP_PARTITION_SUBTYPE_APP_OTA_MAX;
}

// Called before the server starts or under OtaLock. Read errors block erasure.
static esp_err_t checkReference(const esp_partition_t *p, bool &matches) {
    matches = false;
    if (!isOtaApp(p) || p->size < referenceSize) return ESP_OK;
    ReferenceDigest digest;
    static uint8_t block[4096];
    for (size_t offset = 0; offset < referenceSize;) {
        const size_t n = min(sizeof(block), referenceSize - offset);
        if (esp_partition_read(p, offset, block, n) != ESP_OK || !digest.add(block, n)) return ESP_FAIL;
        offset += n;
    }
    matches = digest.matches();
    return ESP_OK;
}

static esp_err_t findReference(const esp_partition_t **result) {
    *result = nullptr;
    const auto *running = esp_ota_get_running_partition();
    if (!running) return ESP_FAIL;
    for (unsigned i = 0; i < 16; ++i) {
        const auto subtype = static_cast<esp_partition_subtype_t>(ESP_PARTITION_SUBTYPE_APP_OTA_0 + i);
        const auto *p = esp_partition_find_first(ESP_PARTITION_TYPE_APP, subtype, nullptr);
        if (!p || p->address == running->address) continue;
        bool matched;
        if (checkReference(p, matched) != ESP_OK) return ESP_FAIL;
        if (matched) {
            *result = p;
            break;
        }
    }
    return ESP_OK;
}
