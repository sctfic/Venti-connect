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

Les adresses I²C sont exprimées sur **7 bits**. Avec Arduino Wire, passer directement `0x44` ou `0x45`. Le bus est commun aux capteurs, avec SDA sur GPIO 21 et SCL sur GPIO 22. L’initialisation d’origine met GPIO 12 à zéro puis attend environ trois secondes avant le bus. Boisurel laisse le pilote choisir la fréquence par défaut et configure un délai de transaction de 50 ms. Le diagnostic commence à 100 kHz.

Le marquage rapporté sur la sonde distante concorde avec le [prolongateur I²C P82B715 de Texas Instruments](https://www.ti.com/lit/ds/symlink/p82b715.pdf). Ce composant est transparent pour l’adressage. La longueur du câble à elle seule ne permet pas de déduire une liaison RS-485. La fonction de chaque conducteur et la tension sur le câble ne sont pas établies.

## Lire température et humidité

1. Envoyer la commande de mesure à l’adresse choisie, octet de poids fort en premier, puis terminer la transmission.
2. Attendre 20 ms pour le SHT3x ou 10 ms pour le SHT4x, comme dans le binaire Boisurel, puis demander six octets.
3. Contrôler les deux CRC séparément. En cas d’échec ou de réponse incomplète, signaler une mesure indisponible.
4. Convertir uniquement après validation, avec la formule de la famille interrogée.

| Chemin | Octets envoyés | Usage |
|---|---|---|
| SHT3x identifié | `24 00` | Mesure unique haute répétabilité sans étirement de l’horloge. En 0.4.2, utilisée sur `0x45` et sur `0x44` après identification SHT3x. |
| SHT3x sur `0x44` | `2C 06` | Variante haute répétabilité avec étirement de l’horloge. Utilisée en repli pour reconnaître le SHT3x intérieur. |
| SHT4x sur `0x44` | `FD` | Première tentative tant que la famille de la sonde intérieure est inconnue. Une adresse seule ne suffit pas à reconnaître la famille. |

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

Les mesures ADC restent visibles sur 12 bits. Les routines Boisurel aux adresses `0x400dae2c` et `0x400db13c` convertissent les deux thermistances avec les mêmes constantes. Pour une lecture brute `a`, la forme du calcul est la suivante.

```text
rapport = 0,9900000095 × (4096 / (a + 160) − 1)
température = 1 / (0,0002958579862 × ln(rapport) + 0,003354016459) − 273,15
```

Le firmware 0.4.3 garde une mesure absente si l’ADC vaut zéro, si le logarithme est hors domaine ou si la température sort de la plage de validité déduite de Boisurel. Les plages sont de −15 à 135 °C pour le panneau et de −25 à 60 °C pour la thermistance extérieure, bornes exclues. Ces conversions reproduisent la courbe du binaire, sans étalonnage individuel de la carte. Elles ne couvrent que les thermistances et ne remplacent pas les sondes I²C.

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
| Commande SHT3x et traitement de réponse | `0x400f2144–0x400f218a`, constante `0x2400` à `0x400d1c74` |
| Délai de transaction de 50 ms | Initialisé à `0x400f14af–0x400f14c5`, passé au pilote d’écriture à `0x400f19f7–0x400f1a02` |
| Thermistance GPIO 32 et entrée extérieure GPIO 35 | `0x400dae34–0x400dae46`, `0x400db13c–0x400db155` |
| Horloge et PIC | `0x400f1cfa`, `0x400de81c–0x400de8b0` |

## Diagnostic depuis la 0.4.2

Sur une centrale en 0.4.1, cinq relevés consécutifs ont donné `timeout` aux deux adresses à 50 et 100 kHz. Ce code est produit par Wire au moment d’envoyer la commande. Il est donc antérieur à la lecture des six octets et à leur contrôle CRC. Les sondes avaient fourni auparavant des relevés ponctuels valides. Une cause commune au bus reste à vérifier.

La 0.4.2 reprend le délai de transaction de 50 ms. Elle conserve les champs `i2c.0x44` et `i2c.0x45` de `/api/mesures`. Les champs `sda_repos` et `scl_repos` donnent les niveaux logiques échantillonnés avant les transactions. La valeur `-1` indique un bus non initialisé. Le détail par adresse précise la commande, la phase atteinte, le code rendu par Wire à l’écriture et le nombre d’octets reçus. Deux lignes hautes au repos laissent ouverte la possibilité d’un problème qui survient uniquement pendant la transmission.

Depuis la 0.4.3, `/api/mesures`, `/mesures` et `/mesure` renvoient le même JSON. La section `i2c` contient le numéro et l’horodatage du dernier échantillonnage, sa durée, les niveaux au repos et les étapes de chaque tentative. Les temps sont mesurés en millisecondes depuis le démarrage ou sous forme de durée. Pour chaque commande, le journal indique le résultat de l’écriture, sa durée, la durée de lecture, le nombre d’octets reçus et le résultat des deux CRC. Pour un CRC, `-1` indique l’absence de contrôle, `0` un échec et `1` une réussite.
