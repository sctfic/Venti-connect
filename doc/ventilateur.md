# Ventilateur et alimentation

[Schéma et GPIO](README.md) · [Capteurs](capteurs.md)

La 0.3.0 conserve les sorties au repos. Les séquences ci-dessous proviennent de l’analyse de l’application Boisurel. Le schéma de puissance et les caractéristiques des entrées restent à confirmer.

## Régime nominal du ventilateur

L’étiquette de la VentiConnect indique **CGD12038HH12B**, **12 V CC**, **1,3 A**. Le tableau CGFAN donne **5 000 tr/min** pour la variante `CGD12038HH12X` de mêmes tension et courant. Le tableau public emploie le suffixe `X`. L’accueil prend ce régime comme référence pour la vitesse mesurée et publie la référence en tr/min dans `ventilateur_nominal_tr_min` dans le JSON détaillé. Ainsi, 2 500 tr/min s’affichent à 50 % du nominal. [Tableau CGFAN 12038](https://rdfans.com/wp-content/uploads/2024/10/12038E_data.jpg)

## Estimation de débit et de puissance (0.5.09)

Le [tableau CGFAN 12038E](https://rdfans.com/wp-content/uploads/2024/10/12038E_data.jpg) indique 5,142 m³/min (181,61 CFM) à 5 000 tr/min pour `CGD12038HH12X`, à 12 V / 1,3 A, contre le suffixe `B` sur l’étiquette installée. Cette valeur est un débit maximal à l’air libre ; les pertes de charge des gaines, du collecteur et des filtres ne sont pas connues. Le diamètre de 120 mm seul ne permet pas de déduire le débit. L’interface donne une estimation de référence, non une mesure du débit installé : `Q = 5,142 × régime mesuré / 5 000` en m³/min.

La puissance thermique sensible vaut `P = ρ × cp × Q / 60 × ΔT`, avec `ρ = 1,2 kg/m³` et `cp = 1 005 J/(kg·K)`, soit `P = 20,1 × Q × ΔT` en W. Cette relation débit massique / différence de température est celle du bilan thermique de ventilation décrit par le [NIST](https://tsapps.nist.gov/publication/get_pdf.cfm?pub_id=906045). À 5 000 tr/min et pour 10 °C d’écart, la référence donne environ 1 034 W.

L’apport à la pièce utilise `T_air_entrant − T_intérieur`. L’air entrant mesuré près du moteur sert d’approximation de l’air insufflé dans la pièce ; les pertes en aval ne sont pas mesurées. Un résultat négatif est une chaleur retirée à la pièce. Le gain sur l’air extérieur utilise `T_air_entrant − T_extérieur_Probe`, avec un relevé Probe de moins de trois minutes. Le bilan s’écrit aussi `P_pièce = P_gain_extérieur − 20,1 × Q × (T_intérieur − T_extérieur)`. L’encart affiche l’écart intérieur/extérieur. Il n’intègre ni humidité, ni consommation électrique du ventilateur, ni cumul d’énergie en Wh. Sans mesure disponible, le résultat correspondant reste absent ; à régime nul, le débit forcé et sa puissance sont nuls.

## Signaux de commande

| Signal | Observation dans le logiciel constructeur |
|---|---|
| GPIO 15 | Signal actif au niveau bas, associé à la mise sous tension. Niveau haut préchargé avant le passage en sortie. |
| GPIO 4 | PWM au repos à zéro, fréquence de 25 kHz, 11 bits, canal LEDC 5. Valeurs numériques de 0 à 2 047. |
| GPIO 13 | Entrée du compteur matériel PCNT, unité 0, canal 0. Le diagnostic compte les fronts montants. |
| GPIO 25 | Entrée consultée avant la mise en marche. Son rôle électrique exact reste à déterminer. |
| GPIO 33 | ADC principal utilisé pour surveiller l’alimentation. |
| GPIO 34 | ADC associé au rail désigné « 12 V ». Une mesure nulle peut suivre la désactivation de ce rail. |

Le constructeur initialise la sortie d’alimentation et le PWM vers `0x400e1932–0x400e197b`. La séquence observée à `0x400e1510–0x400e15fb` vérifie GPIO 25, active la commande puis surveille la tension pendant environ 500 ms. Elle désactive la commande si l’alimentation s’effondre. La fonction de réglage à `0x400d4b28–0x400d4b78` limite la hausse à 150 points par appel et applique un minimum de 300 pour une consigne non nulle. La fréquence des appels est déterminante pour la pente réelle.

La fonction d’arrêt à `0x400dea20–0x400dea50` passe par le PIC, remet la consigne et le PWM à zéro, attend 20 ms, puis place GPIO 15 au niveau haut. L’effet précis sur les accessoires associés au PIC est à vérifier. Un rapport cyclique de 50 % ne garantit pas la moitié du régime mécanique.

## Retour de rotation

Le calcul observé à `0x400e383e–0x400e3884` est cohérent avec deux impulsions par tour. Pour une fenêtre réelle de `dt_ms` millisecondes et `N` fronts comptés, le régime estimé vaut `30 000 × N / dt_ms` en tr/min. Ainsi, 40 impulsions en une seconde donnent 1 200 tr/min. Le nombre de fronts par tour doit être vérifié sur le modèle de ventilateur présent.

Le diagnostic distingue une mesure de zéro tour d’une absence de mesure. En cas d’erreur du compteur, le champ `ventilateur_tr_min` vaut `null`. Le comptage seul ne prouve pas que le débit d’air est suffisant.

Dans Boisurel 260311, `M` dans `/JsonConf.json` fixe le seuil de réduction en survitesse. La valeur de démarrage compilée et celle du fichier de configuration archivé sont toutes deux de **8 000 tr/min**. À partir de ce seuil, le chemin observé réduit le PWM de 35 points bruts par contrôle. Le meilleur régime relevé dans les trames fournies est de **5 160 tr/min** pour `RM1650`, soit environ **81 % PWM**. Voir `0x400defcc–0x400defea` pour le chargement du réglage et `0x400e387c–0x400e38bd` pour la réduction. [Relevés Boisurel](recupinfo.md)

En pilotage automatique, la cible augmente de 250 tr/min par degré d’écart utile entre le collecteur et l’intérieur en chauffage (5 % du régime nominal par °C) et de 750 tr/min par degré en rafraîchissement (15 % par °C). En chauffage, cet écart vaut collecteur − intérieur ; en rafraîchissement, intérieur − collecteur. Le collecteur doit aussi permettre un échange utile avec l’intérieur, et les seuils intérieurs de ±2 °C continuent de s’appliquer. La cible vaut zéro quand la régulation demande l’arrêt. En marche, les cibles automatique et forcée sont limitées à 100–5 000 tr/min. Le firmware ajuste le PWM à chaque mesure du compte-tours. Il coupe la commande à partir de 5 500 tr/min mesurés ou en cas de perte du retour de rotation. Le régime stable minimal du ventilateur installé reste à vérifier sur la centrale.

La simulation de l’accueil, dans le mode saisonnier replié par défaut, permet de choisir les conditions actuelles, le chauffage ou le rafraîchissement. Les deux aperçus utilisent un curseur de température intérieure par pas de 0,5 °C, initialisé à 20 °C en chauffage et 25 °C en rafraîchissement. Le graphique représente la vitesse cible lorsque la température du collecteur varie de 5 à 50 °C, avec la même pente saisonnière et les mêmes seuils que le calcul automatique. Ces réglages d’aperçu n’envoient aucune commande moteur.

## Seuils bruts rencontrés

| Situation | Valeurs et comportement observés | Repère mémoire |
|---|---|---|
| Démarrage général | Si GPIO 25 est bas et l’ADC 33 inférieur à 1 000, le logiciel d’origine attend une remontée à au moins 1 000. | `0x400e1a1c–0x400e1a6e` |
| Mise sous tension moteur | Une lecture sur GPIO 33 inférieure à 400 pendant les premières 500 ms, ou inférieure à 1 000 à la fin, entraîne une désactivation sur le chemin étudié. | `0x400e1545–0x400e15b4` |
| Surveillance en marche | Réduction de la commande en sous-tension, signalement d’une valeur supérieure à 2 800 sur la voie principale. | `0x400e332a–0x400e349d` |
| Rail 12 V | Le logiciel teste une plage autour de 700 à 1 350 points sur GPIO 34 et compte les écarts répétés. | `0x400e32d9–0x400e3324` |

Ces nombres correspondent à des lectures ADC sur l’exemplaire étudié. Ils ne constituent ni des tensions exprimées en volts ni une spécification constructeur. Avant toute commande en charge, vérifier les niveaux au reset, la polarité, la tension réelle du rail, le fonctionnement du PIC, le retour de rotation et les effets d’une perte de communication.

Documentation technique · [LEDC Arduino-ESP32 2.0.17](https://github.com/espressif/arduino-esp32/blob/2.0.17/cores/esp32/esp32-hal-ledc.c) · [Compteur PCNT Espressif](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/peripherals/pcnt.html)

## Conversion et diagnostic depuis la 0.4.3

Dans Boisurel 260311, la supervision stocke directement la lecture de GPIO 33 à `0x400e3347–0x400e335e` et suit son minimum entre deux réponses `/RecupInfo`. Le firmware assemble `V` et `VM` à `0x400d9888–0x400d98ad`. La page `debug.html` de Boisurel retire le préfixe `V` et affiche le nombre publié. La note rédigée à partir d’un échange téléphonique indique l’échelle `volts × 100` pour ces deux champs. Ainsi, `V2462` représente 2 462 points ADC, lus comme 24,62 V selon cette convention. [Format de `/RecupInfo`](recupinfo.md)

Depuis la 0.4.5, l’écran « Capteurs et alimentation » distingue la mesure sur GPIO 33, en points ADC et en volts sur la broche, de la tension d’alimentation avant le pont diviseur. Le brut est une moyenne de 16 lectures. La mesure en millivolts provient d’une lecture séparée, convertie avec l’étalonnage ADC du pilote Arduino. Pour obtenir la tension d’alimentation, relever le rapport du pont ou mesurer simultanément la tension d’alimentation et celle sur l’entrée ESP32. Créer ensuite `VentiDiagnostic/Alimentation.local.h` avec une définition `#define VENTI_MAIN_DIVIDER_RATIO` suivie du rapport observé. La tension affichée vaut `gpio33_mV × rapport / 1000`. Sans rapport connu, `alimentation_V` reste à `null`. La protection moteur continue d’utiliser les seuils en points ADC. [API ADC d’Espressif](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html)

Depuis la 0.4.9, le diagnostic convertit aussi la moyenne de 16 lectures du GPIO 34 en millivolts sur la broche. La 0.4.10 applique par défaut la convention `points / 100` pour le rail. Ainsi `1151` se lit `11,51 V`. Cette lecture reste estimée tant que le rail n’a pas été mesuré au multimètre. Pour étalonner la ligne, mesurer sa tension réelle et la diviser par la tension correspondante du GPIO 34 publiée dans `analogique.gpio34_mV`, exprimée en volts. Renseigner le rapport sous `#define VENTI_12V_DIVIDER_RATIO` dans `VentiDiagnostic/Alimentation.local.h`. L’API publie le résultat dans `analogique.ligne_12V_V` et indique si le rapport a été configuré dans `analogique.ligne_12V_etalonnage`. [Conversion ADC Espressif](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/peripherals/adc.html#adc-calibration)

Sur la centrale étalonnée, le multimètre a donné 23,9 V pour une lecture de 2 205 mV sur GPIO 33, soit un rapport de 10,839. Le rapport est configuré dans `Alimentation.local.h` pour cette centrale. L’accueil et `/api/mesures` affichent la tension en volts. `/api/mesures/details` conserve aussi le brut ADC et les millivolts de GPIO 33.

Le champ `journal_moteur` contient la dernière commande significative ou refusée, le dernier PWM appliqué et le dernier motif d’arrêt. Un arrêt côté firmware fournit les dernières valeurs contrôlées de GPIO 25, des ADC 33 et 34, le régime et le PWM précédant l’arrêt. La valeur `-1` signale un contrôle indisponible ou jamais effectué. Les renouvellements à consigne inchangée n’effacent pas le compte rendu du démarrage.

La 0.4.1 affichait 30 secondes dès le déplacement du curseur. Depuis la 0.4.3, le compteur vient uniquement de la carte. Un refus HTTP reste affiché dans la section d’essai, et l’état moteur rend visible un arrêt précoce déclenché par le firmware.
