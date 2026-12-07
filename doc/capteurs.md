# Capteurs et bus I²C

[Schéma et GPIO](README.md) · [Ventilateur et tension](ventilateur.md) · [Comparaison des firmwares Boisurel](comparaison-boisurel.md)

## Où sont les capteurs ?

| Emplacement | Liaison | Identification |
|---|---|---|
| Intérieur de l’habitation, sonde filaire à environ 10 m | I²C `0x44` | Réponse SHT3x observée. La référence exacte reste inconnue. Le logiciel d’origine prévoit aussi une branche SHT4x. |
| Près du ventilateur, dans l’air entrant | I²C `0x45` | Réponse SHT3x observée. Cette mesure représente l’air au niveau du moteur, pas la température du bobinage. |
| Panneau, sous les tuiles | ADC1, GPIO 32 | Thermistance associée à `TempThermi` et `TV` dans le logiciel d’origine. Elle alimente la tuile « Sous les tuiles » depuis la 0.4.14. |
| Extérieur, au bout d’un câble d’environ 1,5 m | ADC1, GPIO 35 | Thermistance extérieure optionnelle. L’affectation de la prise reste à contrôler. |
| Sonde intérieure sans fil | Voie radio distincte | Le logiciel constructeur contient un chemin Bluetooth Low Energy. Aucun relevé radio validé dans cette version. |

Les adresses I²C sont exprimées sur **7 bits**. Avec Arduino Wire, passer directement `0x44` ou `0x45`. Boisurel utilise un seul bus `Wire`, avec SDA sur GPIO 21 et SCL sur GPIO 22. Le démarrage met GPIO 12 en sortie au niveau bas, attend 3 000 ms, puis appelle l’équivalent de `Wire.begin(21, 22, 0)`. Le pilote choisit alors sa fréquence par défaut de 100 kHz. L’objet Wire initialise son délai de transaction à 50 ms.

Dans la branche SHT3x, le pilote Boisurel vérifie que le périphérique répond, envoie une réinitialisation logicielle `30 A2`, attend 10 ms, puis demande le registre d’état avec `F3 2D`. Cette initialisation est utilisée pour le SHT à `0x45` et pour la branche SHT3x à `0x44`. Le diagnostic 0.4.10 reprend cette séquence pour les deux adresses et contrôle le CRC du registre d’état avant d’utiliser les commandes de mesure SHT3x.

Le marquage rapporté sur la sonde distante concorde avec le [prolongateur I²C P82B715 de Texas Instruments](https://www.ti.com/lit/ds/symlink/p82b715.pdf). Ce composant est transparent pour l’adressage. La longueur du câble à elle seule ne permet pas de déduire une liaison RS-485. La fonction de chaque conducteur et la tension sur le câble ne sont pas établies.

## Lire température et humidité

1. Envoyer la commande de mesure à l’adresse choisie, octet de poids fort en premier, puis terminer la transmission.
2. Attendre 20 ms pour le SHT3x ou 10 ms pour le SHT4x, comme dans le binaire Boisurel, puis demander six octets.
3. Contrôler les deux CRC séparément. En cas d’échec ou de réponse incomplète, signaler une mesure indisponible.
4. Convertir uniquement après validation, avec la formule de la famille interrogée.

| Chemin | Octets envoyés | Usage |
|---|---|---|
| SHT3x identifié | `24 00` | Mesure unique haute répétabilité sans étirement de l’horloge. |
| SHT3x identifié, en repli | `2C 06` | Variante haute répétabilité avec étirement de l’horloge, tentée si l’écriture de `24 00` a réussi et que la réponse ne peut pas être validée. |
| Sonde qui acquitte sans statut SHT3x valide | `FD` | Commande de mesure SHT4x conservée en repli. La réponse doit passer les deux CRC. |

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
| Fréquence par défaut de 100 kHz | `0x4010f1e5–0x4010f1f1`, constante à `0x400d2c60` |
| Affectations des sondes à `0x44` et `0x45` | `0x400daad3–0x400dab04` |
| Initialisation du SHT3x et lecture de son état | `0x400f208c–0x400f212f`, constantes `0xF32D` et `0x30A2` à `0x400d1c5c` et `0x400d1c64` |
| Chemin intérieur alternatif | `0x400de510`, `0x400de810` |
| Commande SHT3x et traitement de réponse | `0x400f2144–0x400f218a`, constante `0x2400` à `0x400d1c74` |
| Délai de transaction de 50 ms | Initialisé à `0x400f14af–0x400f14c5`, passé au pilote d’écriture à `0x400f19f7–0x400f1a02` |
| Thermistance GPIO 32 et entrée extérieure GPIO 35 | `0x400dae34–0x400dae46`, `0x400db13c–0x400db155` |
| Horloge et PIC | `0x400f1cfa`, `0x400de81c–0x400de8b0` |

## Diagnostic depuis la 0.4.2

Sur une centrale en 0.4.1, cinq relevés consécutifs ont donné `timeout` aux deux adresses à 50 et 100 kHz. Ce code est produit par Wire au moment d’envoyer la commande. Il est donc antérieur à la lecture des six octets et à leur contrôle CRC. Les sondes avaient fourni auparavant des relevés ponctuels valides. Une cause commune au bus reste à vérifier.

La 0.4.2 reprend le délai de transaction de 50 ms. Elle conserve les champs `i2c.0x44` et `i2c.0x45` de `/api/mesures`. Les champs `sda_repos` et `scl_repos` donnent les niveaux logiques échantillonnés avant les transactions. La valeur `-1` indique un bus non initialisé. Le détail par adresse précise la commande, la phase atteinte, le code rendu par Wire à l’écriture et le nombre d’octets reçus. Deux lignes hautes au repos laissent ouverte la possibilité d’un problème qui survient uniquement pendant la transmission.

Depuis la 0.4.3, `/api/mesures`, `/mesures` et `/mesure` renvoient le même JSON. La section `i2c` contient le numéro et l’horodatage du dernier échantillonnage, sa durée, les niveaux au repos et les étapes de chaque tentative. Les temps sont mesurés en millisecondes depuis le démarrage ou sous forme de durée. Pour chaque commande, le journal indique le résultat de l’écriture, sa durée, la durée de lecture, le nombre d’octets reçus et le résultat des deux CRC. Pour un CRC, `-1` indique l’absence de contrôle, `0` un échec et `1` une réussite.

Depuis la 0.4.5, `i2c.initialise` indique si le bus était ouvert pour le dernier cycle. `i2c.hz` donne la fréquence demandée et `i2c.hz_configures` celle rapportée par le pilote. Cette dernière vaut `null` avant la première lecture ou en cas d’échec de l’initialisation. Le diagnostic demandait 100 kHz au démarrage et alternait entre 100 et 50 kHz après deux échecs des deux sondes. La 0.4.10 élargit ces essais aux deux affectations de broches.

Sur la centrale, le relevé du 7 décembre a donné SDA à 1 et SCL à 0 avant les transactions. Les deux écritures ont échoué après environ une seconde, sans atteindre la lecture ni le contrôle CRC. Une horloge basse au repos dirige le diagnostic vers le bus commun. Ce relevé ne permet pas de localiser l’origine du niveau bas.

Depuis la 0.4.6, `sda_avant_wire` et `scl_avant_wire` donnent les derniers niveaux mesurés avant l’ouverture de Wire, avec les broches de l’ESP32 en entrée et leurs rappels internes activés. Un niveau bas au repos interrompt le cycle avant l’envoi des commandes et donne `scl_bas` ou `sda_bas` sur les deux adresses. L’accueil affiche alors la ligne concernée. La valeur `-1` indique un niveau indisponible.

## Protocole de test depuis la 0.4.10

1. Au démarrage, le diagnostic configure GPIO 12 en sortie basse comme Boisurel et attend au moins trois secondes. `i2c.gpio12_configure_bas` indique le résultat de la configuration logicielle. La recherche d’appels directs dans Boisurel n’a trouvé que la configuration à `0x400e19ad` et la mise à zéro à `0x400e19c1`. La fonction matérielle de la broche reste à identifier. Elle peut fixer une entrée de la carte, éventuellement `ADDR` si cette piste existe. Identifier la piste et mesurer `VDD` par rapport à `VSS` sur chaque sonde permet de vérifier le lien avec leur alimentation. [Broches de démarrage de l’ESP32](https://docs.espressif.com/projects/esptool/en/latest/esp32/advanced-topics/boot-mode-selection.html)
2. À chaque nouveau profil, le diagnostic mesure les lignes avec les sorties relâchées. Si SDA est basse et SCL haute, il tente une seule récupération par profil au cours du démarrage, avec au plus neuf impulsions en drain ouvert, puis mesure à nouveau. Quand SCL reste basse, aucune impulsion n’est possible et le profil s’arrête avant l’envoi de l’adresse. [Spécification I²C de NXP, § 3.1.16](https://www.nxp.com/docs/en/user-guide/UM10204.pdf)
3. Le diagnostic commence avec SDA 21 et SCL 22 à 100 kHz. Après deux cycles consécutifs où les deux sondes sont indisponibles, il essaie le même brochage à 50 kHz, puis SDA 22 et SCL 21 à 100 et 50 kHz. Une lecture valide suffit à conserver le profil et à poursuivre les essais sur l’autre adresse. Sensirion prévoit `0x44` avec `ADDR` bas et `0x45` avec `ADDR` haut. [Fiche Sensirion SHT3x-DIS](https://sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf)
4. Pour chaque adresse le diagnostic vérifie d’abord l’acquittement avec une écriture sans données, puis tente le reset et le registre d’état SHT3x. `i2c.initialisation_sht` donne les codes et le nombre d’octets du statut. Pour `code_adresse`, `0` indique un acquittement, `2` un refus, `5` un délai dépassé et `-1` un essai non lancé. Le champ `i2c.detail` décrit ensuite les commandes de mesure et leurs CRC.
5. Attendre la fin du balayage si les deux sondes restent silencieuses, puis lire `i2c.profils` dans `/api/mesures/details` à partir de la 0.4.19. Chaque profil conserve les niveaux avant et après récupération, le nombre d’impulsions et le dernier résultat par adresse. `lu_44` et `lu_45` indiquent qu’une lecture avec CRC valide a réussi au moins une fois avec ce profil. Si une seule adresse acquitte, isoler les sondes une par une hors tension permet de vérifier si elles partagent par erreur la même adresse. Si la même broche physique reste basse dans les deux affectations, le relevé situe la ligne à contrôler sans localiser le composant en cause.
