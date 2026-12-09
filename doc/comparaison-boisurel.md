# Comparaison des applications Boisurel 251216 et 260311

Les deux images reçues sont des applications pour ESP32 classique au format QOUT, 40 MHz, 8 Mio. Leurs sommes de contrôle et leurs empreintes internes sont valides. Les marqueurs ci-dessous sont référencés par le code de l’application.

| Marqueur | Fichier de référence | Taille | SHA-256 |
|---|---|---:|---|
| `251216` | `Sauvegarde-Boisurel/boisurel-avant-sonde-sans-fil.esp32.bin` | 1 605 536 octets | `9e935aafe7f271a13d15e62b351cefaa4bca49a52ed569ad83deb3c9c85b736a` |
| `260311` | `distribution/boisurel.esp32.bin` | 1 608 832 octets | `37750d386629e05edb9528a5afbac1ead57f741afaf2e4c5e99a1458c13aa6bf` |

## Bus et choix de la sonde intérieure

| Point vérifié | 251216 | 260311 |
|---|---|---|
| Démarrage I²C | GPIO 12 en sortie basse, attente de 3 000 ms, `Wire.begin(21, 22, 0)` à `0x400e0e32–0x400e0e65`. | Même séquence à `0x400e19a6–0x400e19d9`. |
| Paramètres de Wire | Fréquence par défaut de 100 kHz et délai de transaction de 50 ms. | Mêmes paramètres. |
| Bus utilisé par les deux objets SHT3x | Même objet Wire passé aux deux constructeurs à `0x400ddef6–0x400ddf06`. | Même objet Wire passé aux deux constructeurs à `0x400de422–0x400de432`. |
| Sélection « Radio » ou « Interne » | Comparaisons des chaînes à `0x400e078e` et `0x400e07a8`. Le mode Radio saute l’initialisation SHT3x à `0x44` à `0x400daa31–0x400daa46`. Le chemin `0x45` suit à `0x400daa54`. | Même règle à `0x400e1036`, `0x400e1050` et `0x400daacd–0x400daaf0`. |
| Procédure SHT3x | Probe d’adresse, commande de reset `30 A2`, attente de 10 ms, registre d’état `F3 2D`. Mesure `24 00`, attente de 20 ms, lecture de six octets et vérification des deux CRC. Voir `0x400f1720–0x400f1820`. | Même procédure à `0x400f208c–0x400f218a`. |
| Autre chemin à `0x44` | Le chemin SHT3x est présent. La routine `HDIS` avec la commande `FD` n’a pas été retrouvée. | Routine `HDIS` qui transmet `FD` à `0x44`, attend 10 ms et lit six octets à `0x400de510–0x400de55f`, avec appel à `0x400de810–0x400de813`. Cette commande correspond au chemin SHT4x. |

Le 251216 contient déjà l’option Radio, la pile BLE et les champs `LastTemp` et `ExtBatt`. L’analyse confirme que le choix Radio/Interne agit dans les deux firmwares. Le chemin de réception décrit ci-dessous a été vérifié dans le 260311.

Sur les chemins SHT étudiés, chaque transaction sélectionne un capteur par son adresse sur le même bus. Aucun changement de GPIO 12, commutateur de bus ni coupure d’alimentation entre les deux lectures n’a été repéré. Les seuls appels directs trouvés sur GPIO 12 sont sa configuration en sortie et sa mise à zéro au démarrage. Sa fonction électrique externe reste à identifier.

## Comparaison avec VentiDiagnostic 0.4.10

VentiDiagnostic maintient GPIO 12 bas, attend au moins trois secondes et commence par SDA 21, SCL 22 à 100 kHz. Il teste `0x44` et `0x45`, sans sélection Radio/Interne. Pour une sonde qui acquitte, il reprend `30 A2`, l’attente de 10 ms puis `F3 2D`. Il ajoute une attente de 2 ms, lit les trois octets et vérifie le CRC des deux octets d’état. La lecture d’état Boisurel utilise les deux octets de données. Le chemin de mesure normal reste `24 00`, suivi de 20 ms et du contrôle des deux CRC de mesure.

En cas d’échec des deux sondes, VentiDiagnostic essaie notamment 50 kHz et la permutation de SDA/SCL. Les deux firmwares Boisurel démarrent avec leur affectation fixe. Les mesures sur la centrale, après retrait de la branche intérieure, ont confirmé que `0x45` répond avec le brochage et la fréquence d’origine. Lorsque la branche était branchée, GPIO 22 était déjà bas avant l’ouverture de Wire dans le diagnostic. Ce relevé est antérieur à la sélection d’une adresse ou à l’envoi d’une commande de mesure. [Protocole I²C](capteurs.md#protocole-de-test-depuis-la-0410)

## Réception de la sonde intérieure radio dans le 260311

La centrale héberge le service BLE GATT `0x180D`. Les caractéristiques `0x2A3B` et `0x2A3C` sont inscriptibles et enregistrent le même traitement à l’écriture. Ce traitement verse les octets reçus dans une file et ajoute un saut de ligne. La boucle principale récupère le message et le désérialise en JSON. Voir `0x400d47bc–0x400d480d`, `0x400d492d–0x400d4a09` et `0x400e4b7c–0x400e4bc7`.

Le chemin de mesure sélectionne `T = 1`, puis `ID = 1`. Il lit `TI` pour la température intérieure, `H` pour l’humidité, `V` pour la lecture de pile publiée sous `ExtBatt` et `R` pour l’état signalé par la sonde. L’API HTTP renomme l’humidité intérieure `HI`. Voir `0x400e4c61–0x400e4fe8`. Les valeurs ci-dessous proviennent des deux API HTTP et les écritures GATT restent à relever sur la liaison réelle.

Le 7 décembre 2026 à 20 h 57 min 59 s, avec **3,15 V mesurés sur la carte de la sonde**, `/InfoAPI` est passé de `14 °C` et `50 %` à `11,8 °C` et `71,2 %`. `/RecupInfo` est passé de `ExtBatt4096` à `ExtBatt1738`. La valeur `1738` est conservée brute. Sa conversion et le comportement de `LastTemp`, qui a continué à augmenter sur ces relevés, restent à vérifier.

Boisurel ouvre l’espace NVS `sauvegarde`, puis utilise la clé `HOST` pour le nom annoncé en Bluetooth. Voir `0x400e1b44–0x400e1c29` et `0x400d48a9–0x400d48c7`. VentiDiagnostic 0.4.11 lit cette clé sans écrire dans l’espace de configuration du constructeur. Si elle est absente ou si sa valeur ne tient pas dans l’annonce, le récepteur annonce `boisurel`. Le nom effectivement annoncé se trouve dans `radio.nom` sur `/api/mesures`.

### Retour de la centrale après réception

Les deux images Boisurel exposent aussi la caractéristique `0x2A38` en lecture et notification. La centrale y publie notamment un JSON de type `T = 1` avec `TI`, `TE`, `HI` et `HE`. Le chemin qui accepte une mesure repositionne le temporisateur d’émission de la centrale pour rendre cet envoi éligible au cycle suivant si l’appareil est toujours connecté. Voir `0x400e2dbd–0x400e2de9` et `0x400e47d0–0x400e47de` dans le 251216, puis `0x400e35a3–0x400e3675` et `0x400e505f–0x400e506a` dans le 260311.

VentiDiagnostic 0.4.12 à 0.4.14 expose les caractéristiques d’écriture `0x2A3B` et `0x2A3C`. La pile BLE répond aux écritures GATT qui demandent un acquittement. La 0.4.15 ajoute la lecture et les notifications sur `0x2A38`. Elle publie le JSON de type `T = 1` après une mesure valide et le renouvelle toutes les quatre secondes pendant la connexion. Le retour utilise la dernière mesure intérieure radio, ou la filaire si elle est disponible, et les mesures de l’air entrant pour `TE` et `HE`. La cadence de la sonde reste à mesurer sur le matériel.

Depuis la 0.4.37, `/api/debug/bluetooth/liaison` permet de rapprocher les écritures, lectures de `0x2A38`, abonnements, notifications et déconnexions. Une écriture indique la caractéristique et sa longueur. Un rejet indique le motif dans `code` (1 tampon invalide, 2 JSON invalide, 3 autre type de message, 4 mesures absentes, 5 file pleine). Le début du dernier contenu rejeté est disponible en hexadécimal. Le journal reste consultable après la déconnexion et repart à zéro au redémarrage. La trace d’initialisation conserve sa sauvegarde en flash.

### Appairage et chiffrement BLE

Boisurel configure NimBLE pour accepter le bonding (conservation des clés), la protection contre l’interception active et LE Secure Connections. Le firmware configure aussi la capacité d’entrée-sortie `DisplayYesNo`. Le traitement de fin d’authentification déconnecte le client si le lien n’a pas été chiffré. Voir `0x400d4a0c–0x400d4a22`, les paramètres NimBLE à `0x400f3960–0x400f39c3` et le traitement d’authentification à `0x400d3d54–0x400d3e09`. [Configuration de sécurité NimBLE](https://github.com/h2zero/NimBLE-Arduino/blob/master/src/NimBLEDevice.cpp)

Les caractéristiques `0x2A3B` et `0x2A3C` sont toutes deux créées avec le seul droit `WRITE` (`0x08`), sans droit `WRITE_ENC` ou `WRITE_AUTHEN`. Le traitement d’ouverture de connexion règle les paramètres de connexion et ne lance pas de procédure de sécurité. Le traitement d’écriture dépose les données dans la file sans vérifier le chiffrement. Ces chemins ne rendent donc pas l’appairage obligatoire côté centrale. La sonde peut néanmoins le déclencher de sa propre initiative. Le JSON est décodé directement par l’application, que le transport BLE chiffre la liaison ou non. Voir `0x400d4991–0x400d49ca`, `0x400d3ebc–0x400d3ff1` et `0x400d47bc–0x400d480d`. [Droits des caractéristiques NimBLE](https://github.com/h2zero/NimBLE-Arduino/blob/master/docs/New_user_guide.md)

Pour valider la compatibilité dans VentiDiagnostic sur l’ESP32 natif, relever le nom annoncé, la caractéristique écrite et la présence éventuelle d’un échange d’appairage ou d’un changement d’état du chiffrement avant la première écriture. Comparer ensuite la mesure reçue par Bluetooth avec la température et l’humidité affichées par l’API. Les températures observées via HTTP ne renseignent pas sur l’état de chiffrement du lien.

La notice Boisurel de mise à jour V6, transmise par Néo Sol’air le 2 février 2026, indique à la page 4 que la température radio revient après un délai après mise à jour des fichiers. Elle recommande le bouton **Reset** de la sonde pour accélérer ce retour. Cette consigne concerne une installation existante. Les FAQ Varmalab décrivent la liaison Bluetooth entre le téléphone et le Venti’Connect et le code d’association de la centrale au compte distant. Le rôle éventuel de l’application lors de la première mise en service d’une sonde neuve reste à confirmer. [FAQ de l’application](https://varmalab.fr/faq-application/) · [Association du boîtier au compte Varmalab](https://varmalab.fr/faq-connexion-varmalab/)

### Essai sur l’ESP32 natif avec VentiDiagnostic 0.4.12

Le 7 décembre 2026 vers 21 h 45 min 39 s, après retrait et remise de la pile, `/api/mesures` a enregistré une connexion et une trame valide sur `0x2A3C`. La mesure était de **11,0 °C** et **72,5 %**, avec une valeur brute de pile de `1738`. La sonde avait **3,13 V** mesurés sur sa carte. Aucun événement d’authentification BLE n’a été observé pour cet échange. Le récepteur a aussi compté une écriture rejetée dont le contenu reste indéterminé.

Le dernier relevé, dix minutes et cinquante-cinq secondes après la réception, indiquait toujours une connexion et une seule mesure valide. Aucune deuxième mesure ne permettait de calculer la cadence.
