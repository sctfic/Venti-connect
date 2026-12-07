# Venti-connect

VentiDiagnostic est un firmware expérimental indépendant pour une centrale Venti’Connect à ESP32 classique. Le banc ESP32-S3 utilise sa propre image. Les deux cibles sont incompatibles.

## Comprendre la carte

- [Schéma fonctionnel, broches et partitions](doc/README.md)
- [Sondes, adresses I²C et décodage des mesures](doc/capteurs.md)
- [Ventilateur, compte-tours et surveillance de l’alimentation](doc/ventilateur.md)

## Version 0.3.0

Cette version de diagnostic maintient la ventilation à l’arrêt. Elle affiche les mesures filaires sur `/mesures`, la mémoire sur `/partitions` et les commandes de mise à jour et de récupération sur `/firmware`. Les valeurs ADC sont brutes. Les sondes I²C peuvent répondre de façon intermittente. Une mesure manquante vaut `null`.

Le logiciel attend une confirmation manuelle du premier démarrage si un essai est armé. Ouvrir `/firmware` avec la clé OTA locale dans les 120 secondes et vérifier ensuite l’état sur `/partitions`. La récupération dépend du chargeur et des images encore disponibles. Une deuxième mise à jour peut écraser l’ancienne application dès le début du transfert. Prévoir une voie de récupération matérielle avant tout essai.

## Compilation locale

1. Installer Arduino CLI et le cœur Arduino ESP32 2.0.17. Le script PowerShell attend l’exécutable dans `.venti-build/cli/arduino-cli.exe` et les plateformes dans `.venti-build/data`.
2. Créer `VentiDiagnostic/Reseau.local.txt` avec deux lignes, le SSID puis la clé Wi-Fi. La connexion utilise DHCP.
3. Exécuter `./VentiDiagnostic/Compiler.ps1 -Carte ESP32` dans PowerShell. Le script génère la clé OTA dans `VentiDiagnostic/AccesWifi.local.txt` si elle manque. Pour le banc USB, utiliser `-Carte ESP32-S3`.
4. L’application ESP32 seule se trouve dans `.venti-build/ESP32-DHCP/VentiDiagnostic.esp32.bin`. Conserver le chargeur, la table de partitions et les données d’origine.

Les fichiers compilés contiennent les identifiants configurés localement. Garder ces fichiers hors du dépôt public. Les images d’origine du constructeur ne sont pas distribuées ici. Le vérificateur hors ligne compare l’application d’origine fournie localement avec la référence attendue.
