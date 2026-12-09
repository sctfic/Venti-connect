#pragma once
#include <mbedtls/gcm.h>
#include "Distribution.local.h"

static_assert(sizeof(VENTI_BUNDLE_KEY) == 33, "Private distribution key must contain 32 bytes.");
// Header: VNT1, chip ID, version triplet, big-endian length, 64-bit random prefix.
// Each block has its own AES-GCM tag, nonce prefix + block counter and header AAD.
static esp_err_t githubUpdate(httpd_req_t *req) {
    if (const auto *rejection = localActionRejection(req))
        return sendText(req, "403 Forbidden", rejection->message);
    if (!headerEquals(req, "Content-Type", "application/octet-stream"))
        return sendText(req, "415 Unsupported Media Type", "Un paquet binaire est attendu.");
    ScopedFirmwareMaintenance maintenance;
    if (!maintenance.ready()) return firmwareMaintenanceUnavailable(req);
    FirmwareInput input(req, req->content_len, headerEquals(req, "X-Venti-Replace", "oui"));
    return processPackage(input, strcmp(req->uri, "/update/github") == 0);
}

static esp_err_t processPackage(FirmwareInput &input, bool install) {
    OtaLock lock;
    if (!lock || restartScheduled || pendingVerification() || !selectedIsRunning())
        return input.reply("409 Conflict", "Carte indisponible pour la mise à jour.");
    MotorMaintenance motor(install);
    if (!motor) return input.reply("409 Conflict", "Quitte le forçage moteur avant la mise à jour.");
    constexpr size_t headerBytes = 20;
    static uint8_t approved[headerBytes];
    static int64_t until;
    static uint8_t cipher[4096 + 16];
    uint8_t header[headerBytes], nonce[12];
    if (!install) until = 0;
    if (input.length < 20+4096+16 || !input.receive(header, sizeof(header)))
        return input.reply("400 Bad Request", "Fichier incomplet.");
    const auto *dest = esp_ota_get_next_update_partition(nullptr);
    const uint32_t size = (uint32_t(header[8])<<24)|(uint32_t(header[9])<<16)|(uint32_t(header[10])<<8)|header[11];
    if (memcmp(header,"VNT1",4) || header[4]!=uint8_t(targetChip) || !isOtaApp(dest) ||
        dest->address==esp_ota_get_running_partition()->address || size<4096 || size>dest->size ||
        input.length != sizeof(header)+size+16*((size+4095)/4096))
        return input.reply("400 Bad Request", "Paquet incompatible avec cette carte.");
    unsigned maj,minor,patch;
    if (sscanf(VENTI_VERSION,"%u.%u.%u",&maj,&minor,&patch)!=3 ||
        ((unsigned(header[5])<<16)|(unsigned(header[6])<<8)|header[7]) <= ((maj<<16)|(minor<<8)|patch))
        return input.reply("409 Conflict", "Version déjà installée ou plus récente.");
    if (install && (esp_timer_get_time()>=until || memcmp(header,approved,sizeof(header)) ||
                    !input.replace))
        return input.reply("409 Conflict", "Vérification du paquet requise.");
    until = 0;
    memcpy(nonce,header+12,8);
    mbedtls_gcm_context ctx;
    mbedtls_gcm_init(&ctx);
    bool valid = mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES,
                          reinterpret_cast<const uint8_t *>(VENTI_BUNDLE_KEY),256)==0;
    esp_ota_handle_t handle = 0;
    bool writing = false;
    const char *error = "Paquet incompatible, altéré ou destiné à une autre installation.";
    for (uint32_t offset=0,block=0; valid && offset<size; ++block) {
        const size_t n = min(sizeof(uploadBuffer),size_t(size-offset));
        nonce[8]=block>>24; nonce[9]=block>>16; nonce[10]=block>>8; nonce[11]=block;
        if (!input.receive(cipher, n+16)) {
            error = "Le transfert du paquet a été interrompu.";
            valid = false;
            break;
        }
        valid = mbedtls_gcm_auth_decrypt(&ctx,n,nonce,sizeof(nonce),header,sizeof(header),
                                         cipher+n,16,cipher,uploadBuffer)==0;
        if (!valid) break;
        if (offset==0 && !imageHeaderMatches(uploadBuffer)) { valid=false; break; }
        if (install) {
            if (!(writing ? powerSampleOK() : powerForWrite())) {
                error = "Alimentation trop faible."; valid=false; break;
            }
            if (!writing) writing = esp_ota_begin(dest,OTA_WITH_SEQUENTIAL_WRITES,&handle)==ESP_OK;
            if (!writing || esp_ota_write(handle,uploadBuffer,n)!=ESP_OK) {
                error = "Échec d’écriture."; valid=false; break;
            }
        }
        offset+=n;
        if (install) input.progress("ecriture", offset, size);
    }
    mbedtls_gcm_free(&ctx);
    if (!valid) {
        if (writing) esp_ota_abort(handle);
        return input.reply("400 Bad Request", error);
    }
    if (!install) {
        memcpy(approved,header,sizeof(header));
        until = esp_timer_get_time() + 120000000LL;
        return input.reply("200 OK", "Paquet authentifié.");
    }
    input.progress("verification", size, size);
    if (!writing || esp_ota_end(handle)!=ESP_OK) return input.reply("400 Bad Request", "Image rejetée.");
    if (!powerForWrite()) return input.reply("503 Service Unavailable", "Alimentation trop faible.");
    if (esp_ota_set_boot_partition(dest)!=ESP_OK)
        return input.reply("500 Internal Server Error", "Sélection impossible.");
    return input.restarted();
}
