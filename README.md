# Venti-connect

VentiDiagnostic est un firmware expérimental indépendant pour une centrale Venti’Connect à ESP32 classique. Le banc ESP32-S3 utilise sa propre image. Les deux cibles sont incompatibles.

## Comprendre la carte

- [Schéma fonctionnel, broches et partitions](doc/README.md)
- [Sondes, adresses I²C et décodage des mesures](doc/capteurs.md)
- [Ventilateur, compte-tours et surveillance de l’alimentation](doc/ventilateur.md)
- [Format de `/RecupInfo` dans le firmware Boisurel](doc/recupinfo.md)

## Version 0.5.09

Un encart sous la maison estime le débit d’air en m³/min à partir du régime mesuré et la puissance thermique sensible en watts. La référence à l’air libre est de 5,142 m³/min à 5 000 tr/min, issue du tableau CGFAN de la variante CGD12038HH12X de même tension et courant que le ventilateur installé. Le débit réel dans les gaines reste à mesurer. L’apport à la pièce utilise l’écart air entrant − intérieur ; le gain par rapport à l’air extérieur utilise l’écart air entrant − extérieur Probe, disponible depuis moins de trois minutes. L’écart intérieur/extérieur est également affiché. Une valeur négative pour la pièce est présentée comme une chaleur retirée. Les lectures absentes ou la perte de connexion ne produisent pas de valeur estimée fictive.

## Version 0.5.08

Le ΔT de pilotage utilise la température intérieure sélectionnée : collecteur − intérieur en chauffage, intérieur − collecteur en rafraîchissement. Les pentes restent respectivement de 5 % et 15 % du régime nominal par °C. La consigne conserve son rôle pour les seuils intérieurs de ±2 °C et le mode saisonnier. Le simulateur et l’équation affichée utilisent le même ΔT ; un échange utile peut démarrer même si le collecteur n’a pas franchi la consigne.

## Version 0.5.07

Les alertes de tension sous 23 V sont confirmées par trois mesures fraîches consécutives à 0, 5 et 10 secondes. Une mesure normale ou indisponible annule la confirmation. Le nombre d’alertes, la date de la dernière et le minimum daté sont sauvegardés en mémoire persistante, avec des synthèses de trois heures sur les dix derniers jours. La tension pulse en rouge pour les nouvelles alertes. Un clic ouvre une modale détaillée ; sa fermeture acquitte uniquement les alertes affichées, sans supprimer les données. La tension redevient normale et reste cliquable. Les synthèses sorties de la fenêtre de dix jours ne sont plus comptées.

## Version 0.5.06

Le mode saisonnier est recalculé après chaque récupération d’un historique extérieur exploitable sur trois jours. Une récupération est lancée au démarrage, même si la précédente tentative conservée en mémoire est récente. Les récupérations réussies restent espacées d’une heure ; un échec ou un historique incomplet est réessayé après environ une minute. Le dernier mode valide est enregistré en mémoire persistante et reste actif si une récupération échoue, si l’historique devient ancien ou après un redémarrage sans réseau. Les contrôles de température et les protections du moteur restent applicables.

## Version 0.5.05

La consigne se règle avec un curseur gradué au dixième de degré et s’enregistre automatiquement au relâchement. Le simulateur suit la saisie sans écriture pendant le déplacement. Le menu en haut à droite regroupe l’historique, la mise à jour, le redémarrage et les deux liens JSON. L’heure du dernier relevé est affichée à côté de la tension, sous la maison.

La maison reste à droite sur ordinateur. À gauche se suivent le mode, Auto/Pause, la consigne et la vitesse. La tension change de couleur sous 23 V. Une alerte sur l’accueil et l’historique indique le minimum, sa date, le dernier relevé faible et le nombre de relevés sous le seuil. Le suivi de tension commence au démarrage et conserve au maximum 72 h en mémoire ; il repart après un redémarrage, sans modifier l’historique de température conservé. Son résumé est disponible dans `alimentation_historique` sur les API de mesures détaillées et d’historique.

## Version 0.5.04

L’accueil regroupe l’interrupteur Auto/Pause, le mode saisonnier préfixé par « Mode : » et le réglage de consigne sur la première ligne de la zone principale. La tension d’alimentation apparaît sous la maison. Les volets « Forcer la vitesse » et « Météo Probe » sont repliés par défaut. Le simulateur repère la température intérieure actuellement mesurée par une ligne verticale, même lorsqu’une autre température est simulée.

## Version 0.5.03

La pente automatique est de 5 % du régime nominal par °C en chauffage (250 tr/min par °C) et de 15 % en rafraîchissement (750 tr/min par °C). Le simulateur reprend la pente du mode choisi et propose un curseur de température intérieure par pas de 0,5 °C.

L’accueil affiche les températures au dixième dans les cercles de la maison, un interrupteur Auto/Pause et la section « Forcer la vitesse ». Le titre « Ventilation de la maison », le texte d’arrêt et la mention de pilotage moteur sont retirés. Le mode saisonnier est replié à l’ouverture, avec un accès direct à l’historique.

Dans le JSON simplifié, `interieur.source` vaut `sonde sans fil`, `sonde filaire`, `probe:<identifiant de station>` ou `aucune`. La station est celle du relevé sélectionné pour la température intérieure.

## Version 0.5.02

L’historique permet de sélectionner une plage en glissant sur le graphique pour zoomer, jusqu’à une durée minimale d’une heure. Un double-clic ou le bouton « Vue complète » rétablit la vue de −72 h à +24 h. Le zoom est conservé pendant les actualisations des relevés.

## Version 0.5.01

La vitesse cible automatique varie de 15 % du régime nominal par degré d’écart utile à la consigne, soit 750 tr/min par °C, en chauffage comme en rafraîchissement. Elle reste limitée à 5 000 tr/min. La simulation propose les conditions actuelles ou un aperçu en chauffage et en rafraîchissement, avec une température intérieure réglable (25 °C par défaut en rafraîchissement).

Le curseur de vitesse forcée suit le régime mesuré jusqu’à ce qu’une vitesse soit choisie ; le bouton de forçage ne s’active qu’après cette sélection. La section Météo Probe conserve le délai depuis la dernière mesure, regroupe le nom DNS et la station sur une ligne et place les liens de diagnostic en bas à droite. La zone de la sonde sans fil est repliée en bas de page.

## Version 0.4.41

La commande automatique progresse de 5 points de PWM par degré entre le collecteur et la consigne intérieure. En chauffage, le collecteur doit être au-dessus de la consigne et plus chaud que l’intérieur. En rafraîchissement, il doit être sous la consigne et plus frais que l’intérieur. Les seuils intérieurs de ±2 °C continuent de s’appliquer.

L’accueil affiche le mode actif et permet de mettre la ventilation en pause, de revenir en automatique ou de forcer une vitesse de 0 à 100 % du nominal. Le forçage dure jusqu’à la fin du cycle automatique en cours ou, en l’absence de demande, jusqu’à la fin du prochain cycle. Le bouton Stop arrête le moteur et le laisse en pause. La pause est conservée au redémarrage. Un forçage en cours est annulé au redémarrage. Le graphique à côté de la consigne montre la vitesse cible entre 5 et 50 °C au collecteur, pour la température intérieure sélectionnée et le mode saisonnier actif. Il se recalcule pendant la saisie. Les données détaillées des capteurs et de l’alimentation sont disponibles via les liens JSON.

## Version 0.4.40

L’accueil explique le calcul de pilotage et affiche la demande thermique à 10 % par degré, la cible automatique dans la plage PWM, le PWM appliqué, le régime mesuré et le motif de blocage. Le dernier défaut automatique reste visible après l’utilisation du mode manuel, jusqu’au redémarrage.

## Version 0.4.39

La température et l’humidité de la sonde sans fil restent utilisables pendant 45 minutes après le dernier relevé. Pour le pilotage, passé ce délai, la centrale sélectionne la prochaine source disponible selon l’ordre configuré.

## Version 0.4.38

L’accueil affiche la tension estimée de la pile CR123A de la sonde sans fil. Le facteur est étalonné sur 3,04 V pour une valeur brute de 1 651, soit environ 1,84 mV par unité. L’API conserve la valeur brute pour le diagnostic.

Le repère 1 est intitulé « Sonde collecteur thermique ». Lorsque le repère 3 utilise Probe, il affiche le nom de la station sous la forme « Sonde VP2 Serramoune ».

## Version 0.4.37

Le journal de liaison Bluetooth conserve les 24 derniers événements en RAM. Il aide à suivre les connexions, écritures, abonnements et notifications de la sonde sans fil. Dès qu’un client s’abonne aux notifications, la centrale rend le retour de mesures immédiatement disponible.

## Version 0.4.36

La lecture et les notifications Bluetooth transmettent exactement la longueur du message JSON.

## Version 0.4.35

La sonde sans fil utilise NimBLE-Arduino 2.3.9 avec une seule connexion BLE. Le démarrage reste manuel et l’API conserve la trace Bluetooth en flash. Les diagnostics Probe restent disponibles. `/api/update/status` indique aussi la RAM interne libre, le plus grand bloc interne disponible et la marge minimale de la pile de la tâche Probe.

## Version 0.4.34

Le diagnostic Bluetooth sauvegarde le dernier essai manuel en mémoire flash avant chaque étape d’initialisation. La trace reste consultable après une coupure d’alimentation et indique la RAM interne libre et la taille du plus grand bloc libre à chaque étape.

## Version 0.4.33

Sur l’accueil, le repère 3 indique également l’humidité relative de la source utilisée pour le pilotage du moteur.

## Version 0.4.32

Le repère 3 indique la sonde utilisée par le moteur, avec l’identifiant de la station quand la mesure vient de Probe. Le lien « Requêtes et réponses Probe » affiche la dernière requête pour les stations, les mesures actuelles et l’historique, avec le code HTTP et jusqu’à 1 024 octets du corps reçu pour chaque réponse. Les mesures actuelles sont décodées au fil de la réception.

## Version 0.4.31

Sur l’accueil, le repère 3 indique la source de température intérieure retenue pour le pilotage du moteur et la valeur utilisée.

## Version 0.4.30

Le Bluetooth est à l’arrêt à chaque démarrage, y compris après un plantage. Il se lance uniquement via le bouton « Démarrer le Bluetooth » sur l’accueil. Les traces du dernier essai restent consultables après un redémarrage logiciel.

## Version 0.4.29

L’historique local couvre 72 heures avec un point par minute sur la dernière heure, un point toutes les cinq minutes jusqu’à 24 heures et un point par heure au-delà. La consigne est enregistrée à chaque changement et tracée en escalier. Les récapitulatifs et les changements récents sont conservés en mémoire RTC lors d’un redémarrage logiciel.

L’accueil permet de choisir l’ordre des sources de température intérieure pour le moteur. Par défaut, la centrale essaie la sonde sans fil, puis la filaire, puis Probe. Elle utilise la première mesure disponible et récente et affiche la source retenue.

La centrale libère la mémoire du contrôleur Bluetooth classique pour le mode BLE. Le démarrage de la pile radio s’exécute dans une tâche séparée. Si cette initialisation reste bloquée pendant 15 secondes, la centrale attend la fin de toute opération moteur ou mise à jour avant de redémarrer en suspendant la radio.

Le relevé de la table des partitions est [conservé dans la documentation](doc/README.md#mémoire-observée-sur-la-centrale). Les vérifications de mémoire utilisées pour la mise à jour et la récupération restent intégrées à ces opérations.

## Version 0.4.28

L’historique local enregistre les mesures disponibles dans chaque créneau de cinq minutes dès leur réception. La centrale conserve les 16 derniers créneaux lors d’un redémarrage logiciel et peut accumuler jusqu’à 72 heures en fonctionnement continu.

Le formulaire Probe consulte `/api/stations` sur le serveur saisi et propose les identifiants dans un menu déroulant. La centrale effectue cette recherche en arrière-plan.

Le délai de contrôle du compte-tours démarre à l’application du PWM demandé, avec un arrêt au plus tard huit secondes après la mise sous tension en l’absence de rotation. Les défauts d’alimentation et la perte de liaison restent surveillés pendant l’essai.

Le diagnostic Bluetooth détaille le démarrage du contrôleur et de Bluedroid, avec un relevé de mémoire avant l’initialisation. Après un plantage pendant cette initialisation, la centrale suspend le Bluetooth au redémarrage suivant. L’accueil permet de relancer un essai à l’arrêt du moteur.

## Version 0.4.27

Le mode saisonnier est calculé à 19 h, heure de Paris. Si la centrale ou les données sont indisponibles à 19 h, le calcul est effectué dès que possible avant minuit. Le ventilateur reste au repos en mode équilibre lorsque la moyenne extérieure des 72 dernières heures est à ±0,6 °C de la consigne intérieure, bornes comprises. Les dates des requêtes Probe restent en UTC.

## Version 0.4.26

La centrale espace les tentatives de récupération de l’historique Probe d’au moins une heure, y compris après un redémarrage logiciel. Elle remplace le graphique après une réponse complète de la station contenant des mesures passées utilisables. Le dernier historique valide et l’heure de tentative sont conservés en mémoire RTC lors d’un redémarrage logiciel. La première récupération alimente de nouveau l’historique après une coupure d’alimentation.

Le mode saisonnier est calculé dès que la consigne et les trois tranches de 24 h de température extérieure sont disponibles, puis au plus une fois toutes les 24 h. La décision et les valeurs utilisées sont enregistrées avec les réglages. La consigne courante continue à régler le déclenchement du ventilateur. Si le dernier historique a plus de trois heures, la régulation automatique attend le retour de données récentes.

## Version 0.4.25

L’écran de mise à jour affiche une seule barre pour les étapes successives. Pendant l’installation, son pourcentage suit les octets écrits en mémoire par la centrale.

## Version 0.4.24

Chaque requête d’historique Probe fournit `startDate`, `endDate` et `stepCount=200` pour la fenêtre de −72 h à +24 h. Le tableau accepte aussi le cas où Probe renvoie les deux bornes. Le plafond de taille de l’historique lu en continu passe à 64 Kio.

## Version 0.4.23

L’historique Probe est décodé au fil de la réception dans son tableau numérique. La centrale conserve le dernier historique valide jusqu’à ce qu’elle ait reçu et validé la réponse complète de la station.

L’horloge UTC utilise `probe.lan` comme serveur NTP principal et `pool.ntp.org` en secours. Tant qu’elle n’est pas à l’heure, l’historique s’appuie sur la date du relevé Probe le plus récent.

Pendant un transfert de firmware, le mode maintenance garde les routes d’envoi et de suivi accessibles. Il laisse la requête Probe en cours terminer avant d’allouer le tampon de transfert. Les autres pages répondent « Mise à jour en cours ». En cas d’échec ou d’interruption, les pages et la collecte Probe reprennent automatiquement.

## Version 0.4.22

Le Bluetooth attend au moins 30 secondes après l’obtention d’une adresse IP. Un transfert de firmware en cours ou un redémarrage prévu diffère son lancement. `/api/debug/bluetooth` affiche les étapes d’initialisation Bluetooth enregistrées pendant le démarrage précédent.

## Version 0.4.21

La régulation reprend le mode saisonnier calculé avec Probe. En chauffage, le ventilateur utilise l’air sous les tuiles quand il est plus chaud que l’intérieur et que l’intérieur est sous la consigne +2 °C. En rafraîchissement, il l’utilise quand il est plus frais et que l’intérieur est au-dessus de la consigne −2 °C. La commande augmente de 10 points de PWM par degré d’écart, dans la plage validée de 15 à 50 %. L’essai manuel prend temporairement la main.

L’écran de mise à jour affiche l’avancement de l’envoi et le pourcentage réellement écrit en mémoire. L’installation s’exécute dans une tâche dédiée et l’interface revient à l’accueil dès qu’elle détecte le nouveau démarrage.

`/historique` réunit sur un graphique les 72 dernières heures et les 24 prochaines. Vitesse moteur, irradiance, température sous les tuiles, température intérieure de la centrale et consigne sont cochées à l’ouverture. Les relevés de la centrale démarrent au redémarrage. La partie future affiche les prévisions disponibles de Probe et prolonge la consigne courante.

## Version 0.4.20

L’accueil utilise `/api/mesures/details?vue=accueil`, qui omet les journaux lourds et lit les entrées analogiques échantillonnées en arrière-plan. Après des erreurs de lecture, la page conserve les dernières valeurs avec l’indication « Connexion interrompue » et espace les nouvelles tentatives hors essai moteur. Le diagnostic complet reste sur `/api/mesures/details`.

Le serveur HTTP est lancé avant l’initialisation Bluetooth. Sur l’ESP32 natif, le Bluetooth démarre après dix secondes avec une adresse IP disponible. `/api/update/status` expose l’identifiant du démarrage, sa durée, la raison du dernier redémarrage ESP-IDF, la mémoire et la marge de pile HTTP. Les messages du port série à 115 200 bauds permettent de situer une panne entre le démarrage du serveur et l’initialisation BLE.

## Version 0.4.19

La page `/historique` aligne sur 72 h les séries météo de Probe et celles de la centrale. La centrale enregistre en mémoire les températures, les humidités disponibles et le régime maximal mesuré par tranche de cinq minutes. Son historique commence à l’installation et repart à zéro au redémarrage. Le graphique Probe utilise le dernier appel groupé et permet d’ouvrir les graphiques de la station.

La consigne intérieure se règle dans « Mode saisonnier » et reste enregistrée après redémarrage. La moyenne extérieure de Probe sur 72 h donne le mode rafraîchissement si elle est supérieure à la consigne, chauffage si elle est inférieure et équilibre si elles sont égales au centième de degré. Le calcul du mode requiert au moins une mesure extérieure dans chacune des trois tranches de 24 h. Le moteur reste piloté par l’essai manuel dans cette version.

`/api/mesures` contient la température et l’humidité intérieures et extérieures, la température de la thermistance sous les tuiles, le régime moteur instantané, le mode calculé et la tension d’alimentation en volts (`alimentation_V`). `interieur.source` suit la priorité des sondes réglée pour le pilotage moteur. Ce champ vaut `wireless` pour la sonde sans fil, `filaire` pour la sonde filaire, `probe` pour Probe ou `aucune` si aucune température intérieure n’est disponible. La température et l’humidité intérieures viennent de cette même source. Les mesures extérieures viennent de la sonde d’air entrant côté moteur. Un relevé indisponible vaut `null`. `/api/mesures/details` contient aussi les valeurs brutes et l’objet `regulation`.

## Version 0.4.18

La centrale interroge `Raws` sur la station Probe avec un seul appel groupé de −72 h à +24 h, au plus une fois toutes les cinq minutes. Elle vérifie les températures sur 72 h d’historique, les humidités et la pluie sur 24 h d’historique, et les six mesures sur 24 h de prévisions. L’irradiance est prise uniquement sur la partie future. La fenêtre s’appuie sur l’heure UTC synchronisée ou sur l’heure du dernier relevé de la station en attendant la synchronisation. Les séries sont libérées après lecture. Le lien « Suivi des séries Probe » affiche l’état de la dernière requête et le nombre de points dans chaque fenêtre. `/api/mesures` continue d’exposer le relevé actuel. Les séries sont disponibles pour une future logique de commande du moteur.

## Version 0.4.17

L’objet `probe` du JSON global `/api/mesures` contient les températures intérieure et extérieure en °C, les humidités intérieure et extérieure en %, l’irradiance en W/m² et le cumul quotidien de pluie en mm. Les mesures manquantes valent `null`. Les anciens champs `temperature_C` et `humidite_pct` portent toujours les mesures extérieures. La console du navigateur affiche les six champs à chaque nouveau relevé reçu par la centrale.

## Version 0.4.16

La page `/update` affiche l’envoi mesuré du fichier, la vérification par la centrale, puis le redémarrage. Le téléchargement GitHub affiche aussi un pourcentage quand la taille est connue. Dès que la nouvelle session répond et que la version attendue est confirmée, le navigateur revient à l’accueil.

## Version 0.4.15

L’alimentation principale utilise par défaut la lecture du GPIO 33 divisée par 100. La rubrique GPIO 33 conserve la valeur brute et la tension mesurée à la broche. Pour tester la cadence de la sonde sans fil, le firmware publie maintenant le retour d’état Boisurel sur la caractéristique Bluetooth `0x2A38`. L’objet `radio` de `/api/mesures` indique combien de notifications la pile a envoyées et combien d’essais ont eu lieu sans abonné.

## Version 0.4.14

La tuile « Sous les tuiles » affiche la thermistance du panneau lue sur le GPIO 32. La mesure du rail moteur porte le libellé « Tension d’alim moteur ». Pour la météo, la centrale essaie `probe.lan` au premier démarrage sans configuration Probe enregistrée. Un réglage sauvegardé, y compris un nom vide pour désactiver la collecte, est repris au démarrage.

## Version 0.4.13

La rubrique « Météo Probe » permet d’enregistrer le nom DNS du serveur, avec un port HTTP facultatif. Si le serveur expose une seule station, la centrale la détecte automatiquement. Pour plusieurs stations, renseigne l’identifiant voulu. Le firmware interroge `GET /api/station/<id>/current-conditions` toutes les minutes et affiche la température et l’humidité extérieures, également disponibles dans l’objet `probe` de `/api/mesures`. La température Probe exprimée en kelvins est convertie en degrés Celsius. Vider le champ du serveur et enregistrer désactive cette lecture.

## Version 0.4.12

Nouvelle compilation du récepteur radio de la 0.4.11 pour installation manuelle sur l’ESP32 natif.

## Version 0.4.11

L’ESP32 natif peut recevoir les mesures de la sonde intérieure sans fil par Bluetooth Low Energy. Le récepteur n’exige pas d’appairage. La rubrique « Sonde intérieure sans fil » affiche la température, l’humidité, la lecture brute de la pile, l’âge du relevé et le nombre de trames valides. L’objet `radio` de `/api/mesures` indique aussi l’état du Bluetooth, les connexions, les trames rejetées ou perdues et les événements d’authentification observés. La lecture intérieure filaire reste disponible à `0x44`. [Protocole vérifié dans Boisurel](doc/comparaison-boisurel.md#réception-de-la-sonde-intérieure-radio-dans-le-260311)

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
| `/api/mesures`, `/mesures` et `/mesure` | Mesures instantanées et mode |
| `/api/mesures/details` | Diagnostic complet, dont les objets `i2c`, `radio`, `probe` et `regulation` |
| `/historique` | Graphique des relevés et prévisions, de −72 h à +24 h |
| `/update` | Envoi d’un fichier local ou téléchargement depuis GitHub |
| `/firmware` | Mise à jour et récupération |
| `/reboot` | Page de redémarrage en GET, redémarrage effectif en POST |

Le démarrage se valide automatiquement une fois les routes enregistrées et l’alimentation jugée suffisante. Il n’y a plus de confirmation à saisir ni de basculement programmé après 120 secondes. Une panne réseau peut laisser une carte inaccessible. Voir les [précautions et le format de distribution](doc/mise-a-jour.md).

## Version 0.3.0

Cette version de diagnostic maintient la ventilation à l’arrêt. Elle affiche les mesures filaires sur `/mesures`, la mémoire sur `/partitions` et les commandes de mise à jour et de récupération sur `/firmware`. Les valeurs ADC sont brutes. Les sondes I²C peuvent répondre de façon intermittente. Une mesure manquante vaut `null`.

Le logiciel attend une confirmation manuelle du premier démarrage si un essai est armé. Ouvrir `/firmware` avec la clé OTA locale dans les 120 secondes et vérifier ensuite l’état sur `/partitions`. La récupération dépend du chargeur et des images encore disponibles. Une deuxième mise à jour peut écraser l’ancienne application dès le début du transfert. Prévoir une voie de récupération matérielle avant tout essai.

## Compilation locale

L’opération **deploy** comprend la compilation, la mise à jour du Venti’Connect avec contrôle du redémarrage, puis le commit et le push. Après une compilation réussie, exécuter ces étapes sans nouvelle demande de confirmation. Le script `VentiDiagnostic/Installer.ps1 -Version x.y.zz -Application VentiConnect-x.y.zz/VentiDiagnostic-x.y.zz.esp32.bin` installe l’image sur la centrale et vérifie la version et les API après redémarrage.

Avant chaque compilation, incrémenter le numéro `VENTI_VERSION` dans `VentiDiagnostic/VentiDiagnostic.ino` et utiliser ce même numéro pour le dossier `VentiConnect-x.y.zz`, le fichier compilé et le paquet chiffré.

1. Installer Arduino CLI et le cœur Arduino ESP32 2.0.17. Le script PowerShell attend l’exécutable dans `.venti-build/cli/arduino-cli.exe` et les plateformes dans `.venti-build/data`.
2. Créer `VentiDiagnostic/Reseau.local.txt` avec deux lignes, le SSID puis la clé Wi-Fi. La connexion utilise DHCP.
3. Exécuter `./VentiDiagnostic/Compiler.ps1 -Carte ESP32` dans PowerShell. Depuis la 0.4.0, le script génère le fichier privé `VentiDiagnostic/Distribution.local.h` au premier lancement. Le conserver pour les futures mises à jour. La 0.3.0 utilisait une clé OTA distincte.
4. L’application ESP32 seule se trouve dans `.venti-build/ESP32-DHCP/VentiDiagnostic.esp32.bin`. Conserver le chargeur, la table de partitions et les données d’origine.

Les fichiers compilés contiennent les identifiants configurés localement. Garder ces fichiers hors du dépôt public. Les images d’origine du constructeur ne sont pas distribuées ici. Le vérificateur hors ligne compare l’application d’origine fournie localement avec la référence attendue.
