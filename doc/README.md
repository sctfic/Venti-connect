# Carte Venti’Connect

[Accueil du projet](../README.md) · [Capteurs](capteurs.md) · [Ventilateur](ventilateur.md)

Ce relevé concerne un exemplaire à **ESP32 classique**. Il rapproche le code de l’application constructeur marquée `260311`, les observations sur le matériel et les lectures du diagnostic 0.3.0. Il décrit les liaisons fonctionnelles. Les numéros sont ceux des GPIO du microcontrôleur. Les numéros des broches sur les connecteurs, les niveaux de tension et les composants de puissance restent à relever sur la carte.

## Schéma fonctionnel

```mermaid
flowchart LR
    PC["Navigateur sur le réseau local"] <-->|"Wi-Fi · DHCP · HTTP"| ESP["ESP32 classique"]
    ESP <-->|"SDA 21 · SCL 22"| BUS["I²C à 100 kHz"]
    BUS <--> EXT["Prolongateur P82B715 · câble long"]
    EXT <--> H["0x44 · Sonde de la maison"]
    BUS <--> V["0x45 · Air entrant au ventilateur"]
    BUS <--> RTC["0x51 · Horloge probable"]
    BUS <--> PIC["0x20 · PIC auxiliaire"]
    T["Thermistances panneau et extérieur"] -->|"ADC 32 et 35"| ESP
    P["Surveillance de l’alimentation"] -->|"ADC 33 et 34 · état 25"| ESP
    ESP -->|"GPIO 15 · activation au niveau bas"| CMD["Étage de commande"]
    ESP -->|"GPIO 4 · PWM"| CMD
    CMD --> M["Ventilateur"]
    M -->|"GPIO 13 · impulsions"| ESP
    ESP -->|"GPIO 12 · niveau bas"| X["Fonction à confirmer"]
```

## Tableau des broches

| GPIO | Sens côté ESP32 | Signal | Ce que l’on sait |
|---|---|---|---|
| 4 | Sortie | PWM ventilateur | Canal LEDC 5, 25 kHz, 11 bits, rapport cyclique nul au repos. |
| 12 | Sortie | Fonction inconnue | Mise à zéro avant l’I²C. La sélection d’adresse d’un SHT3x reste une hypothèse. |
| 13 | Entrée | Retour de rotation | Comptage de fronts par PCNT, unité 0, canal 0. |
| 15 | Sortie | Commande liée à la puissance | Haut au repos, bas à la mise en marche. Le composant intermédiaire reste inconnu. |
| 21 | Bidirectionnel | SDA | Données du bus partagé. |
| 22 | Horloge I²C | SCL | Horloge du même bus. |
| 25 | Entrée numérique | État de l’alimentation | Oriente les tests de disponibilité et de démarrage. La source du signal reste inconnue. |
| 32 | Entrée ADC1 | Thermistance du panneau | Mesure analogique utilisée pour le circuit d’air. Son emplacement exact reste à confirmer. |
| 33 | Entrée ADC1 | Alimentation principale | Valeur brute surveillée au démarrage et en fonctionnement. |
| 34 | Entrée ADC1 | Ligne appelée 12 V | Mesure en aval liée au fonctionnement du ventilateur. |
| 35 | Entrée ADC1 | Thermistance extérieure optionnelle | Attribution logique à confirmer au connecteur. Une lecture nulle ne vaut pas 0 °C. |

Le constructeur initialise aussi une console série à 115 200 bauds, 8N1. Aucun voyant piloté par une GPIO n’a pu être attribué avec certitude. Les GPIO 12 et 15 participent à la configuration électrique au démarrage. L’état imposé ensuite par le programme ne décrit pas leur niveau pendant un reset. Voir les [broches de démarrage Espressif](https://docs.espressif.com/projects/esptool/en/latest/esp32/advanced-topics/boot-mode-selection.html).

## Mémoire observée sur la centrale

Ce relevé a été obtenu sur la centrale. Les adresses sont des offsets dans les 8 Mio de flash. Lors du relevé fourni, `app0` était l’application active et `app1` la destination OTA. Ces rôles alternent lors des mises à jour.

| Étiquette | Type et sous-type | Début | Taille en octets | Usage |
|---|---|---|---:|---|
| `nvs` | `01:02` | `0x009000` | 20 480 | Paramètres persistants |
| `otadata` | `01:00` | `0x00E000` | 8 192 | Sélection et état des applications |
| `app0` | `00:10` | `0x010000` | 2 097 152 | Première application OTA |
| `app1` | `00:11` | `0x210000` | 2 097 152 | Seconde application OTA |
| `spiffs` | `01:82` | `0x410000` | 4 128 768 | Données LittleFS du constructeur |

Le relevé indiquait également `reference=absente`, `essai=non`, `retour_sdk=oui`, `taille_reference=1608832`, `retour_arme=non`, `mode_retour=aucun` et `validation=automatique`. La route de consultation `/partitions` a été retirée dans la 0.4.29.

Les deux emplacements d’application partagent les paramètres et les fichiers. Une mise à jour applicative utilise la table existante. Un transfert supplémentaire peut écraser la dernière copie de l’application précédente. Le retour après absence de confirmation a fonctionné sur cet exemplaire avec la 0.3.0. La copie laissée par l’installation ne correspondait pas à l’empreinte de l’archive de référence. Le retour fourni par le chargeur et l’identification exacte d’un fichier sont deux contrôles distincts. Voir les [états de démarrage OTA](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/system/ota.html#app-rollback).

## Repères pour reproduire l’analyse

SHA-256 complet du fichier constructeur analysé, de 1 608 832 octets, `37750d386629e05edb9528a5afbac1ead57f741afaf2e4c5e99a1458c13aa6bf`. Les adresses commençant par `0x400…` ou `0x401…` dans les fiches désignent des instructions mappées en mémoire pour ce seul binaire. Elles peuvent changer d’une version à l’autre.

Le [code du diagnostic](../VentiDiagnostic/VentiDiagnostic.ino) montre les lectures et les routes HTTP. Les [sorties au repos](../VentiDiagnostic/Centrale.h) et la [reconnaissance de l’image de référence](../VentiDiagnostic/Retour.h) sont séparées pour faciliter la revue.
