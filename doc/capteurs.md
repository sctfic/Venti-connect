# Capteurs et bus I²C

[Schéma et GPIO](README.md) · [Ventilateur et tension](ventilateur.md)

## Où sont les capteurs ?

| Emplacement | Liaison | Identification |
|---|---|---|
| Intérieur de l’habitation, sonde filaire à environ 10 m | I²C `0x44` | Réponse SHT3x observée. La référence exacte reste inconnue. Le logiciel d’origine prévoit aussi une branche SHT4x. |
| Près du ventilateur, dans l’air entrant | I²C `0x45` | Réponse SHT3x observée. Cette mesure représente l’air au niveau du moteur, pas la température du bobinage. |
| Panneau ou circuit d’air | ADC1, GPIO 32 | Thermistance associée à `TempThermi` et `TV` dans le logiciel d’origine. |
| Extérieur, au bout d’un câble d’environ 1,5 m | ADC1, GPIO 35 | Thermistance extérieure optionnelle. L’affectation de la prise et le point de mesure sous les tuiles restent à contrôler. |
| Sonde intérieure sans fil | Voie radio distincte | Le logiciel constructeur contient un chemin Bluetooth Low Energy. Aucun relevé radio validé dans cette version. |

Les adresses I²C sont exprimées sur **7 bits**. Avec Arduino Wire, passer directement `0x44` ou `0x45`. Le bus est commun aux capteurs, avec SDA sur GPIO 21 et SCL sur GPIO 22. L’initialisation d’origine met GPIO 12 à zéro puis attend environ trois secondes avant le bus. Le diagnostic utilise 100 kHz.

Le marquage rapporté sur la sonde distante concorde avec le [prolongateur I²C P82B715 de Texas Instruments](https://www.ti.com/lit/ds/symlink/p82b715.pdf). Ce composant est transparent pour l’adressage. La longueur du câble à elle seule ne permet pas de déduire une liaison RS-485. La fonction de chaque conducteur et la tension sur le câble ne sont pas établies.

## Lire température et humidité

1. Envoyer la commande de mesure à l’adresse choisie, octet de poids fort en premier, puis terminer la transmission.
2. Attendre 20 ms dans cette implémentation et demander six octets de réponse.
3. Contrôler les deux CRC séparément. En cas d’échec ou de réponse incomplète, signaler une mesure indisponible.
4. Convertir uniquement après validation, avec la formule de la famille interrogée.

| Chemin | Octets envoyés | Usage |
|---|---|---|
| SHT3x sur `0x45` | `24 00` | Mesure unique haute répétabilité sans étirement de l’horloge. |
| SHT3x sur `0x44` | `2C 06` | Variante haute répétabilité avec étirement de l’horloge. Utilisée en repli par la 0.3.0. |
| SHT4x sur `0x44` | `FD` | Première tentative de la 0.3.0 pour la variante intérieure. Une adresse seule ne suffit pas à reconnaître la famille. |

Sur une sonde de famille inconnue, éviter d’envoyer `24` seul. Cette commande a une autre fonction sur des SHT4x et peut activer leur chauffage.

| Octets reçus | Contenu |
|---|---|
| 0 et 1 | Température brute `T = 256 × octet0 + octet1` |
| 2 | CRC des octets 0 et 1 |
| 3 et 4 | Humidité brute `H = 256 × octet3 + octet4` |
| 5 | CRC des octets 3 et 4 |

Le CRC-8 utilise le polynôme `0x31`, une initialisation à `0xFF`, sans réflexion ni XOR final. Réinitialiser le calcul pour chaque paire. Le vecteur `BE EF` doit produire `92`.

| Grandeur | Conversion |
|---|---|
| Température, deux familles | `−45 + 175 × T / 65535` °C |
| Humidité SHT3x | `100 × H / 65535` % HR |
| Humidité SHT4x | `−6 + 125 × H / 65535` % HR, ramenée entre 0 et 100 pour l’affichage |

Sources techniques · [Sensirion SHT3x-DIS](https://sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf) · [Sensirion SHT4x](https://sensirion.com/media/documents/33FD6951/6555C40E/Sensirion_Datasheet_SHT4x.pdf)

## Thermistances et autres périphériques

La 0.3.0 conserve des valeurs brutes sur 12 bits de 0 à 4 095. Elle élimine une première lecture et moyenne les 16 suivantes. Pour convertir en degrés, il faut retrouver le sens du pont diviseur, sa résistance fixe, la loi de la thermistance et l’étalonnage ADC. Une entrée saturée, à zéro ou débranchée ne doit pas devenir une température plausible par défaut.

| Adresse | Rôle probable | Indice |
|---|---|---|
| `0x51` | Horloge temps réel compatible [PCF8563](https://www.nxp.com/docs/en/data-sheet/PCF8563.pdf) | Lecture à partir du registre 0. Le modèle exact est à confirmer. |
| `0x20` | PIC auxiliaire associé à Quiétude’elec | Écriture d’un octet puis lecture d’un octet. Résultat exposé par le constructeur dans `QE`. La signification des commandes reste incomplète. Éviter les écritures exploratoires. |

## Repères dans l’application constructeur

| Fonction | Adresse d’instruction |
|---|---|
| GPIO 12, attente et initialisation du bus | `0x400e19a6–0x400e19d9` |
| Affectations des sondes à `0x44` et `0x45` | `0x400daad3–0x400dab04` |
| Chemin intérieur alternatif | `0x400de510`, `0x400de810` |
| Commande SHT3x et traitement de réponse | `0x400f2144–0x400f2179` |
| Thermistance GPIO 32 et entrée extérieure GPIO 35 | `0x400dae34–0x400dae46`, `0x400db13c–0x400db155` |
| Horloge et PIC | `0x400f1cfa`, `0x400de81c–0x400de8b0` |

Les deux sondes ont fourni des lectures SHT3x valides puis des réponses intermittentes. Pour isoler l’origine, relever séparément les erreurs de transmission, le nombre d’octets et les deux CRC, puis comparer les tensions, la cadence et la qualité du signal. La cause matérielle reste à établir.
