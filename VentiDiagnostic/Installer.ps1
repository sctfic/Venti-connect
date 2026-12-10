param(
    [string]$Adresse = '10.0.0.178',
    [Parameter(Mandatory)]
    [ValidatePattern('^\d{1,3}\.\d{1,3}\.\d{1,3}$')]
    [string]$Version,
    [Parameter(Mandatory)]
    [string]$Application
)

$ErrorActionPreference = 'Stop'
$base = "http://$Adresse"
$image = [IO.File]::ReadAllBytes($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Application))
if ($image.Length -lt 4096 -or $image.Length -gt 2097152 -or $image[0] -ne 0xe9 -or
    $image[2] -ne 1 -or $image[3] -ne 0x30 -or [BitConverter]::ToUInt16($image, 12) -ne 0 -or
    -not [Text.Encoding]::ASCII.GetString($image).Contains("version='$Version'")) {
    throw 'Image ESP32 QOUT ou version incorrecte.'
}

function Lire-Etat {
    Invoke-RestMethod -Uri "$base/api/update/status" -TimeoutSec 5
}
function Verifier-Transfert($Etat) {
    if ($Etat.erreur) { throw "Échec de la centrale : $($Etat.erreur)" }
    if ($Etat.id -ne $script:identifiantTransfert) { throw 'Le transfert a changé sur la centrale.' }
}

$avant = Lire-Etat
if (-not $avant.demarrage -or $avant.redemarrage) { throw 'La centrale est indisponible ou redémarre.' }
if ($avant.version -eq $Version) { throw 'Cette version est déjà active. Incrémenter la version avant une nouvelle compilation.' }
$mesures = Invoke-RestMethod -Uri "$base/api/mesures/details?vue=accueil" -TimeoutSec 8
if ($mesures.mode_pilotage -in @('force_attente_cycle', 'force_cycle')) {
    Invoke-RestMethod -Uri "$base/moteur" -Method Post -Headers @{
        Origin = $base; 'X-Venti-Motor' = 'auto'
    } -TimeoutSec 8 | Out-Null
    Write-Output 'Forçage quitté pour la mise à jour.'
}
Write-Output "Installation $($avant.version) -> $Version."
$etat = Invoke-RestMethod -Uri "$base/api/update/transfer" -Method Post -Headers @{
    Origin = $base; 'X-Venti-Image' = 'application'; 'X-Venti-Replace' = 'oui';
    'X-Venti-Length' = [string]$image.Length
} -TimeoutSec 10
$script:identifiantTransfert = $etat.id
if (-not $etat.id -or $etat.bloc -le 0 -or $etat.bloc -gt 65536 -or $etat.demarrage -ne $avant.demarrage) {
    throw 'Réponse de préparation incorrecte.'
}
$tailleBloc = [int]$etat.bloc
$echeance = [DateTime]::UtcNow.AddSeconds(35)
Verifier-Transfert $etat
while ($etat.pret -eq $false) {
    if ($etat.termine -or [DateTime]::UtcNow -gt $echeance) { throw 'La préparation du transfert a échoué.' }
    Start-Sleep -Milliseconds 300
    $etat = Invoke-RestMethod -Uri "$base/api/update/transfer" -TimeoutSec 5
    Verifier-Transfert $etat
}
$dernierPourcentage = -10
for ($position = 0; $position -lt $image.Length; $position += $tailleBloc) {
    $longueur = [Math]::Min($tailleBloc, $image.Length - $position)
    $bloc = [byte[]]::new($longueur)
    [Array]::Copy($image, $position, $bloc, 0, $longueur)
    try {
        $etat = Invoke-RestMethod -Uri "$base/api/update/block" -Method Post -Headers @{
            Origin = $base; 'X-Venti-Transfer' = [string]$identifiantTransfert; 'X-Venti-Offset' = [string]$position
        } -ContentType 'application/octet-stream' -Body $bloc -TimeoutSec 20
    } catch {
        if ($position + $longueur -lt $image.Length) { throw }
        Write-Output 'Dernier bloc envoyé ; contrôle du redémarrage.'
        break
    }
    Verifier-Transfert $etat
    $pourcentage = [int](100 * ($position + $longueur) / $image.Length)
    if ($pourcentage -ge $dernierPourcentage + 10 -or $pourcentage -eq 100) {
        Write-Output "Envoi : $pourcentage %."
        $dernierPourcentage = $pourcentage
    }
}

$echeance = [DateTime]::UtcNow.AddSeconds(90)
while ([DateTime]::UtcNow -lt $echeance) {
    Start-Sleep -Milliseconds 1200
    try { $apres = Lire-Etat } catch { continue }
    if ($apres.demarrage -eq $avant.demarrage) {
        try { $suivi = Invoke-RestMethod -Uri "$base/api/update/transfer" -TimeoutSec 5 } catch { continue }
        Verifier-Transfert $suivi
        if ($suivi.termine -and $suivi.phase -ne 'redemarrage') { throw "La centrale n’a pas sélectionné la nouvelle image." }
        continue
    }
    if ($apres.version -ne $Version) { throw "Version démarrée inattendue : $($apres.version)." }
    if ($apres.redemarrage) { continue }
    try {
        $controle = Invoke-RestMethod -Uri "$base/api/mesures" -TimeoutSec 6
        $details = Invoke-RestMethod -Uri "$base/api/mesures/details?vue=accueil" -TimeoutSec 8
    } catch { continue }
    if (-not $controle.PSObject.Properties['interieur'] -or -not $details.mode_pilotage) { continue }
    Write-Output "Centrale vérifiée : V$Version, démarrage $($apres.demarrage), mode $($details.mode_pilotage)."
    return
}
throw "La centrale n’a pas confirmé le démarrage de la version attendue dans le délai prévu."
