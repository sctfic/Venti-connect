# Venti-connect

VentiDiagnostic est un firmware expérimental indépendant pour une centrale Venti’Connect à ESP32 classique. Le banc ESP32-S3 utilise sa propre image. Les deux cibles sont incompatibles.

## Comprendre la carte

- [Schéma fonctionnel, broches et partitions](doc/README.md)
- [Sondes, adresses I²C et décodage des mesures](doc/capteurs.md)
- [Ventilateur, compte-tours et surveillance de l’alimentation](doc/ventilateur.md)
- [Format de `/RecupInfo` dans le firmware Boisurel](doc/recupinfo.md)

## Version 0.4.10

Le diagnostic SHT31 teste `0x44` et `0x45`, initialise chaque sonde qui répond et montre le résultat de chaque étape. Il compare le brochage d’origine et la permutation de SDA/SCL à 100 et 50 kHz si les deux sondes restent indisponibles. Voir le [protocole de test](doc/capteurs.md#protocole-de-test-depuis-la-0410). Le rail 12 V est lu en centièmes de volt tant que son rapport de pont n’est pas renseigné.

## Version 0.4.9

La ligne 12 V affiche sa tension en volts à côté des points ADC. La valeur est estimée à partir du rail nominal tant que le rapport du pont diviseur est inconnu. L’animation du ventilateur varie en proportion de la consigne PWM reçue par la carte. Voir les [détails de la mesure](doc/ventilateur.md).

## Version 0.4.8

Après confirmation d’une mise à jour, la page commence à vérifier le retour de la centrale au bout d’environ dix secondes. Elle se recharge automatiquement dès que le transfert a abouti et que la centrale a redémarré.

## Version 0.4.7

Ouvre la centrale en HTTP avec son adresse IP ou avec le nom DNS de ton choix qui pointe vers elle. En passant par un nom, la page s’ouvre automatiquement à l’adresse IP actuelle de la centrale et les formulaires utilisent cette adresse. Pour installer la 0.4.7 depuis une version antérieure, ouvre d’abord `/update` à l’adresse IP.

## Version 0.4.6

Le diagnostic I²C vérifie les niveaux des lignes avant de les confier au pilote. L’accueil indique si l’horloge SCL ou les données SDA restent au niveau bas, et `/api/mesures` indique les niveaux avant l’ouverture de Wire.

## Version 0.4.5

Les commandes locales indiquent la cause d’un refus HTTP 403. Pour l’essai PWM, ouvre la page directement en HTTP à l’adresse IP de la centrale. La carte accepte aussi le port HTTP par défaut `:80` explicite dans l’origine. Le motif d’un refus PWM est enregistré dans `journal_moteur.commande.motif` sur `/api/mesures`.

Le tableau de bord affiche séparément la tension d’alimentation et la mesure à l’entrée GPIO 33. Les volts d’alimentation nécessitent le rapport du pont diviseur. Le JSON I²C précise si l’initialisation a réussi et à quelle fréquence le pilote a configuré le bus pour le dernier relevé.

## Version 0.4.4

La page `/update` réunit la dernière version GitHub, le sélecteur d’application locale et la récupération Boisurel. L’ancienne adresse `/firmware` ouvre la même page. Le firmware reconnaît l’image Boisurel de référence à son empreinte et contrôle la restauration. Les options de basculement entre applications restent disponibles dans le volet « Applications déjà en mémoire ». Voir les [détails de la récupération](doc/mise-a-jour.md).

## Version 0.4.3

L’écran affiche les degrés Celsius des thermistances à côté des lectures brutes. La mesure en volts de l’alimentation demande le rapport du pont diviseur. Le JSON des mesures contient le détail du dernier cycle I²C et des dernières opérations du moteur.

Le bouton de redémarrage envoie un POST standard sans clé ni contrôle d’origine. Un GET affiche la page. Le POST conserve les contrôles d’état du moteur, de la mise à jour et de l’alimentation.

## Version 0.4.1

L’accueil affiche les températures, l’humidité, le régime et les mesures électriques. Les SHT sont interrogés en arrière-plan. Les thermistances restent en valeurs brutes tant que leur étalonnage manque. **Déplacer le curseur PWM démarre le moteur.** Chaque changement de consigne relance un essai de 30 secondes. Le tableau affiche le régime et le temps restant. Il n’assure aucune régulation automatique.

**Réseau local de confiance uniquement.** Les commandes et l’installation manuelle sont accessibles sans mot de passe en HTTP. Tout client ayant accès à la carte peut agir sur le moteur, la redémarrer ou remplacer le firmware. Ne pas exposer ce service à Internet.

| Chemin | Utilisation |
|---|---|
| `/` | Tableau de bord et essai moteur |
| `/api/mesures` et `/mesures` | Mesures JSON et état du bus I²C |
| `/update` | Envoi d’un fichier local ou téléchargement depuis GitHub |
| `/firmware` et `/partitions` | Récupération et état de la mémoire |
| `/reboot` | Page de redémarrage en GET, redémarrage effectif en POST |

Le démarrage se valide automatiquement une fois les routes enregistrées et l’alimentation jugée suffisante. Il n’y a plus de confirmation à saisir ni de basculement programmé après 120 secondes. Une panne réseau peut laisser une carte inaccessible. Voir les [précautions et le format de distribution](doc/mise-a-jour.md).

## Version 0.3.0

Cette version de diagnostic maintient la ventilation à l’arrêt. Elle affiche les mesures filaires sur `/mesures`, la mémoire sur `/partitions` et les commandes de mise à jour et de récupération sur `/firmware`. Les valeurs ADC sont brutes. Les sondes I²C peuvent répondre de façon intermittente. Une mesure manquante vaut `null`.

Le logiciel attend une confirmation manuelle du premier démarrage si un essai est armé. Ouvrir `/firmware` avec la clé OTA locale dans les 120 secondes et vérifier ensuite l’état sur `/partitions`. La récupération dépend du chargeur et des images encore disponibles. Une deuxième mise à jour peut écraser l’ancienne application dès le début du transfert. Prévoir une voie de récupération matérielle avant tout essai.

## Compilation locale

1. Installer Arduino CLI et le cœur Arduino ESP32 2.0.17. Le script PowerShell attend l’exécutable dans `.venti-build/cli/arduino-cli.exe` et les plateformes dans `.venti-build/data`.
2. Créer `VentiDiagnostic/Reseau.local.txt` avec deux lignes, le SSID puis la clé Wi-Fi. La connexion utilise DHCP.
3. Exécuter `./VentiDiagnostic/Compiler.ps1 -Carte ESP32` dans PowerShell. Depuis la 0.4.0, le script génère le fichier privé `VentiDiagnostic/Distribution.local.h` au premier lancement. Le conserver pour les futures mises à jour. La 0.3.0 utilisait une clé OTA distincte.
4. L’application ESP32 seule se trouve dans `.venti-build/ESP32-DHCP/VentiDiagnostic.esp32.bin`. Conserver le chargeur, la table de partitions et les données d’origine.

Les fichiers compilés contiennent les identifiants configurés localement. Garder ces fichiers hors du dépôt public. Les images d’origine du constructeur ne sont pas distribuées ici. Le vérificateur hors ligne compare l’application d’origine fournie localement avec la référence attendue.
