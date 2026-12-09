param(
    [ValidateSet('ESP32', 'ESP32-S3')]
    [string]$Carte = 'ESP32',
    [switch]$PointAcces,
    [ValidatePattern('\.bin$')]
    [string]$FichierSortie
)

$ErrorActionPreference = 'Stop'
$dossierOutils = Join-Path (Split-Path -Parent $PSScriptRoot) '.venti-build'
$cli = Join-Path $dossierOutils 'cli\arduino-cli.exe'
if (-not (Test-Path -LiteralPath $cli)) {
    throw 'Arduino CLI est attendu dans .venti-build\cli.'
}

$env:ARDUINO_DIRECTORIES_DATA = Join-Path $dossierOutils 'data'
$env:ARDUINO_DIRECTORIES_DOWNLOADS = Join-Path $dossierOutils 'downloads'
$env:ARDUINO_DIRECTORIES_USER = Join-Path $dossierOutils 'sketchbook'
$env:ARDUINO_BOARD_MANAGER_ADDITIONAL_URLS = 'https://espressif.github.io/arduino-esp32/package_esp32_index.json'

$accesWifi = Join-Path $PSScriptRoot 'AccesWifi.local.txt'
$configuration = Join-Path $PSScriptRoot 'AccesWifi.local.h'
$cleDistribution = Join-Path $PSScriptRoot 'Distribution.local.h'
if (-not (Test-Path -LiteralPath $cleDistribution)) {
    $octets = [byte[]]::new(32)
    $rng = [Security.Cryptography.RandomNumberGenerator]::Create()
    try { $rng.GetBytes($octets) } finally { $rng.Dispose() }
    $secret = -join ($octets | ForEach-Object { '\x' + $_.ToString('x2') })
    Set-Content -LiteralPath $cleDistribution -Encoding ascii -Value ('#define VENTI_BUNDLE_KEY "' + $secret + '"')
}
if ($PointAcces) {
if (-not (Test-Path -LiteralPath $accesWifi)) {
    $octets = [byte[]]::new(16)
    $generateur = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    try {
        $generateur.GetBytes($octets)
    } finally {
        $generateur.Dispose()
    }
    $motDePasse = -join ($octets | ForEach-Object { $_.ToString('x2') })
    Set-Content -LiteralPath $accesWifi -Value $motDePasse -Encoding ascii
}
$motDePasse = (Get-Content -LiteralPath $accesWifi -Raw).Trim()
if ($motDePasse -cnotmatch '^[0-9a-f]{32}$') {
    throw 'Le fichier AccesWifi.local.txt doit contenir 32 chiffres hexadécimaux.'
}
}
function ConvertTo-CString([string]$Valeur) {
    $octets = [Text.Encoding]::UTF8.GetBytes($Valeur)
    $encode = -join ($octets | ForEach-Object { '\x' + $_.ToString('x2') })
    return '"' + $encode + '"'
}

$directives = @('#pragma once')
if ($PointAcces) {
    $directives += '#define VENTI_DHCP 0', ('#define VENTI_ACCESS_KEY ' + (ConvertTo-CString $motDePasse))
} else {
    $reseau = Join-Path $PSScriptRoot 'Reseau.local.txt'
    if (-not (Test-Path -LiteralPath $reseau)) {
        throw 'Créer Reseau.local.txt avec le nom du Wi-Fi sur la première ligne et la clé sur la deuxième.'
    }
    $lignes = [IO.File]::ReadAllLines($reseau)
    if ($lignes.Count -ne 2 -or $lignes[0] -eq 'RESEAU_A_COMPLETER' -or $lignes[1] -eq 'CLE_A_COMPLETER') {
        throw 'Renseigner le nom du Wi-Fi et la clé dans Reseau.local.txt.'
    }
    $longueurNom = [Text.Encoding]::UTF8.GetByteCount($lignes[0])
    if ($longueurNom -lt 1 -or $longueurNom -gt 32 -or $lignes[1] -cnotmatch '^[\x20-\x7e]{8,63}$') {
        throw 'Le nom du Wi-Fi doit tenir dans 32 octets et sa clé WPA doit compter de 8 à 63 caractères imprimables.'
    }
    $directives += '#define VENTI_DHCP 1',
        ('#define VENTI_WIFI_SSID ' + (ConvertTo-CString $lignes[0])),
        ('#define VENTI_WIFI_PASSWORD ' + (ConvertTo-CString $lignes[1]))
}
Set-Content -LiteralPath $configuration -Value $directives -Encoding ascii

$optionsFlash = @('--build-property', 'compiler.c.elf.extra_flags=-Wl,--wrap=nvs_flash_init')
if ($Carte -eq 'ESP32-S3') {
    $carteArduino = 'esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=default'
    $nomImage = 'VentiDiagnostic-banc.esp32s3.bin'
} else {
    $nimbleVersion = '2.3.9'
    $nimbleManifest = Join-Path $env:ARDUINO_DIRECTORIES_USER 'libraries\NimBLE-Arduino\library.properties'
    if (!(Test-Path -LiteralPath $nimbleManifest) -or
        !(Select-String -LiteralPath $nimbleManifest -Pattern "^version=$([regex]::Escape($nimbleVersion))$" -Quiet)) {
        & $cli lib install "NimBLE-Arduino@$nimbleVersion"
        if ($LASTEXITCODE -ne 0) { throw 'Installation de NimBLE-Arduino impossible.' }
    }
    $nimbleFlags = '-DCONFIG_BT_NIMBLE_MAX_CONNECTIONS=1 -DCONFIG_BT_NIMBLE_ROLE_CENTRAL_DISABLED -DCONFIG_BT_NIMBLE_ROLE_OBSERVER_DISABLED'
    $optionsFlash += @('--build-property', "compiler.c.extra_flags=$nimbleFlags",
                       '--build-property', "compiler.cpp.extra_flags=$nimbleFlags")
    $carteArduino = 'esp32:esp32:esp32:FlashSize=8M,PartitionScheme=default,FlashMode=qout,FlashFreq=40'
    # The Arduino 2.0.17 QOUT menu otherwise emits a DOUT application.
    $capaciteApplication = 0x200000
    # Arduino CLI can recreate the build directory before running its prebuild hooks.
    $partitionsNatives = 'recipe.hooks.prebuild.1.pattern.windows=cmd /c copy /y "{build.source.path}\Partitions-Centrale.csv" "{build.path}\partitions.csv"'
    $optionsFlash += @('--build-property', 'build.flash_mode=qout',
                       '--build-property', "upload.maximum_size=$capaciteApplication",
                       '--build-property', $partitionsNatives)
    $nomImage = 'VentiDiagnostic.esp32.bin'
}

$variant = if ($PointAcces) { $Carte + '-PointAcces' } else { $Carte + '-DHCP' }
$sortie = Join-Path $dossierOutils $variant
$compilation = Join-Path $dossierOutils ('compile-' + $variant)
New-Item -ItemType Directory -Force -Path $sortie | Out-Null
& $cli compile --fqbn $carteArduino @optionsFlash --build-path $compilation --output-dir $sortie $PSScriptRoot
if ($LASTEXITCODE -ne 0) { throw 'Échec de la compilation.' }

$image = if ($FichierSortie) {
    $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($FichierSortie)
} else {
    Join-Path $sortie $nomImage
}
$bytes = [IO.File]::ReadAllBytes((Join-Path $sortie 'VentiDiagnostic.ino.bin'))
# Keep the manual installer embedded even when LittleFS or GitHub is unavailable.
$contenu = [Text.Encoding]::ASCII.GetString($bytes)
foreach ($motif in @('/update', 'id="firmware-form"', 'id="image"', "install('/update'", '/update/github', '/api/mesures', '/reboot')) {
    if (-not $contenu.Contains($motif)) { throw "Formulaire de mise à jour local absent de l’image." }
}
$code = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'VentiDiagnostic.ino')
if ($code -notmatch '\{"/update",\s*HTTP_GET,' -or $code -notmatch '\{"/update",\s*HTTP_POST,\s*uploadFirmware,') {
    throw 'La page /update et son traitement POST sont obligatoires.'
}
if ($Carte -eq 'ESP32') {
    if ($bytes.Length -gt $capaciteApplication) {
        throw 'Image trop grande pour un emplacement OTA de la centrale.'
    }
    if ($bytes[0] -ne 0xe9 -or $bytes[2] -ne 1 -or $bytes[3] -ne 0x30 -or [BitConverter]::ToUInt16($bytes, 12) -ne 0) {
        throw 'En-tête inattendu pour la centrale ESP32 QOUT 40 MHz 8 Mio.'
    }
}
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $image) | Out-Null
[IO.File]::WriteAllBytes($image, $bytes)
Get-Item -LiteralPath $image | Select-Object FullName, Length
Get-FileHash -LiteralPath $image -Algorithm SHA256 | Select-Object Hash
