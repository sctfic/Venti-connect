# Réponse `/RecupInfo` de Boisurel

Les exemples transmis comptent **27 champs CSV**, numérotés à partir de 1. Le champ 11 est vide et compte dans la numérotation. Le tableau initial a été rédigé par le propriétaire à partir d’un échange téléphonique et contient des interprétations. L’ordre ci-dessous correspond aux relevés et, pour les champs utilisés par l’interface, à `index.js` et `debug.html` de Boisurel 260311.

| N° | Exemple | Signification |
|---:|---|---|
| 1 | `20` | Température intérieure affichée, en °C |
| 2 | `15` | Température du collecteur, en °C |
| 3 | `25` | Consigne solaire, en °C |
| 4 | `Rapide` | Mode de fonctionnement |
| 5 | `14h46 - ip 192.168.1.101` | Heure et information de connexion réseau |
| 6 | `19` | Consigne Quiétude |
| 7 | `0` | Indicateur de présence de Quiétude utilisé par l’interface |
| 8 | `0` | Réponse Quiétude d’après la documentation transmise, de 0 à 255 |
| 9 | `CM2047` | Consigne moteur, de 0 à 2 047 |
| 10 | `RM600` | Niveau de commande moteur, de 0 à 2 047 |
| 11 | `""` | Champ vide |
| 12 | `V2477` | Alimentation principale, 24,77 V selon l’échelle notée lors de l’échange |
| 13 | `VM2441` | Minimum de l’alimentation principale, 24,41 V selon la même échelle |
| 14 | `12V1151` | Lecture du rail 12 V du ventilateur sur GPIO 34 |
| 15 | `LastTemp188` | Temps écoulé depuis la dernière réception radio, unité à confirmer |
| 16 | `ExtBatt4096` | Tension de la pile de la sonde radio en mV d’après la documentation, avec `4096` pour une valeur indisponible |
| 17 | `TMax17` | Température maximale côté ventilateur, selon la documentation transmise |
| 18 | `TMin14` | Température minimale côté ventilateur, selon la documentation transmise |
| 19 | `RPM2880` | Vitesse de rotation mesurée, en tr/min |
| 20 | `TempThermi15` | Température de la thermistance du collecteur |
| 21 | `TempSHT16` | Température du SHT côté ventilateur |
| 22 | `deltaTemp-5.11` | Écart entre la température du collecteur et celle de l’intérieur |
| 23 | `DeltaSHTThermi0` | Écart entre la sonde côté ventilateur et la thermistance du collecteur, documenté en ventilation |
| 24 | `SHT11` | Deux indicateurs de présence des sondes SHT. Leur ordre reste à vérifier avec une sonde absente. |
| 25 | `Firm1` | État de la mise à jour, `0` en cours et `1` terminée d’après la documentation |
| 26 | `testinprogress0` | Indicateur de mesure de test en cours |
| 27 | `QE0` | Valeur issue de l’échange avec le PIC associé à Quiétude |

Dans la page d’origine, la première température alimente l’affichage « T° Intérieure » et la troisième alimente « Consigne solaire ». Sur les sept trames en marche, `CM` reste à `2047`, `RM` passe de `600` à `1650` et `RPM` de `2880` à `5160`.

## Échelles des tensions

La note issue de l’appel indique l’échelle `volts × 100` pour `V` et `VM`. Selon cette convention, la lecture en volts s’obtient en divisant le nombre publié par `100`. Dans Boisurel 260311, le logiciel lit GPIO 33 à `0x400e3347–0x400e335e` et publie directement ces valeurs ADC à `0x400d9888–0x400d98ad`. Les millivolts mesurés à la broche dans VentiDiagnostic représentent la tension en aval du pont diviseur. La correspondance avec la tension d’alimentation peut être vérifiée par une mesure simultanée.

Depuis la 0.4.15, VentiDiagnostic affiche l’alimentation principale avec la convention `points / 100` par défaut. Une lecture de `2462` est donc affichée comme environ `24,62 V`. L’interface conserve la tension en millivolts mesurée sur la broche. Si le rapport de pont a été étalonné dans `Alimentation.local.h`, la conversion étalonnée reste prioritaire.

Après avoir incorporé `VM` dans une réponse, Boisurel remet son accumulateur à `4096` à `0x400d9ac8–0x400d9ace`. Le champ représente le minimum recueilli depuis la réponse précédente. `VM4096` indique que l’accumulateur est encore à sa valeur initiale, par exemple si aucun nouveau relevé du minimum n’a été effectué.

Pour `12V`, le logiciel publie la lecture brute du GPIO 34. Les sept relevés en marche vont de `1147` à `1158`, avec une médiane de `1151`. Le relevé à l’arrêt donne `12V0`. Le champ 14 n’a pas été abordé lors de l’appel. VentiDiagnostic applique à partir de la 0.4.10 la même convention `volts × 100` que celle notée pour `V` et `VM`. Les sept relevés correspondent avec cette hypothèse à `11,47–11,58 V` et `12V1151` se lit `11,51 V`. Une mesure simultanée du rail et de l’ADC en marche permettra de vérifier cette échelle sur le matériel. [Conversion du rail dans VentiDiagnostic](ventilateur.md#conversion-et-diagnostic-depuis-la-043)
