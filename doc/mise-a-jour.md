# Mise à jour et récupération

[Projet](../README.md) · [Schéma matériel](README.md)

## Page unifiée depuis la 0.4.4

| Action | Fichier et contrôle |
|---|---|
| Mettre à jour depuis GitHub | `distribution/esp32.vcu`. La carte vérifie le paquet et sa version avant de proposer l’installation. |
| Installer un fichier | Un fichier d’application ESP32 `.bin` sur le PC. Si la taille correspond à la référence, la carte contrôle son empreinte pour choisir la procédure. |
| Restaurer Boisurel depuis GitHub | `distribution/boisurel.esp32.bin` sur la branche `main`. Le téléchargement, la taille et l’empreinte sont contrôlés avant la confirmation de l’utilisateur. |

Le fichier Boisurel attendu est l’application de référence 260311 de 1 608 832 octets. L’empreinte est `37750d386629e05edb9528a5afbac1ead57f741afaf2e4c5e99a1458c13aa6bf`. Le nom d’origine `firmware.esp32.bin` est également accepté par le sélecteur local. La restauration concerne l’application. Elle conserve les partitions de données existantes. Si le téléchargement échoue ou que le fichier est absent du dépôt, le sélecteur local reste utilisable.

Les fichiers `.bin` sont exclus par défaut du suivi Git. La procédure GitHub de restauration exige que l’image constructeur exacte soit disponible à l’emplacement indiqué. Sa copie locale reste indépendante du paquet chiffré des mises à jour VentiDiagnostic.

## Passer de la 0.3.0 à la 0.4.1

La première installation de la 0.4.1 passe par la page `/firmware` de la version précédente, avec sa clé locale et un fichier d’application ESP32 `.bin` compilé pour cette installation. Le bouton GitHub est disponible dès la 0.4.0. On peut passer directement de la 0.3.0 à la 0.4.1. La mise à jour réécrit l’emplacement inactif, qui peut encore contenir l’application du constructeur. Conserver une solution de récupération et vérifier la stabilité de l’alimentation avant de continuer.

La 0.4.1 ne demande plus de confirmation de démarrage. Le chargeur peut néanmoins rejeter une application qui plante avant sa validation. La page « Récupération » (`/firmware`) conserve le retour à une application précédente et la restauration de l’image constructeur connue. La présence d’un fichier sur le PC ne suffit pas si le réseau devient inaccessible.

## Deux méthodes depuis /update

Pour passer à la 0.4.7, ouvre `/update` à l’adresse IP de la centrale. Ensuite, tout nom DNS qui pointe vers la centrale ouvre la même page à son adresse IP actuelle. Les formulaires fonctionnent à cette adresse et demandent uniquement les confirmations propres à l’opération choisie.

- **Fichier local** — choisir le fichier d’application ESP32, autoriser le remplacement de l’application précédente et lancer l’envoi. Le fichier brut contient les accès Wi-Fi et la clé de distribution. Le conserver dans un emplacement privé.
- **GitHub** — le bouton lance une recherche à la demande. Le navigateur télécharge le paquet de la carte depuis le dossier `distribution` de la branche `main`. À version identique ou plus ancienne, il s’arrête sans écriture. Pour une version supérieure, la carte vérifie le paquet complet avant de demander l’accord de remplacement dans le navigateur. Après accord elle reçoit à nouveau les blocs, les contrôle et écrit l’application inactive. Le programme redémarre si la sélection de la nouvelle image réussit. Le navigateur doit rester ouvert et connecté à Internet et au réseau local. Aucun identifiant GitHub n’est requis.

Le paquet `.vcu` est destiné au bouton GitHub. Il ne se charge jamais directement dans le formulaire manuel. Seules les cartes compilées avec la même clé de distribution peuvent l’utiliser. Pour une autre installation, configurer son propre dépôt dans `Interface.h`, compiler une première image avec ses propres réglages puis publier ses paquets sous sa propre clé.

## Suivre l’installation

Depuis la 0.4.16, le navigateur mesure les octets téléchargés et envoyés. La centrale écrit les blocs pendant leur réception, puis valide l’image avant de sélectionner la nouvelle application. La barre représente le transfert et passe à un état d’attente pendant la finalisation et le redémarrage. `GET /api/update/status` donne l’identifiant du démarrage, la version active et l’état de redémarrage. Le navigateur vérifie également que l’API de mesures de VentiDiagnostic répond avant d’ouvrir l’accueil. Avec Boisurel ou une version plus ancienne, il vérifie la page d’accueil.

## Lire le diagnostic Bluetooth après un redémarrage

Depuis la 0.4.30, le Bluetooth reste à l’arrêt à chaque démarrage. Il se lance sur demande depuis l’accueil, lorsque le moteur et la mise à jour sont au repos.

Sur l’ESP32 natif, `/api/debug/bluetooth` affiche le dernier essai Bluetooth, l’identifiant de son démarrage et le temps écoulé à chaque étape. Depuis la 0.4.34, la centrale sauvegarde la trace avant chaque étape d’initialisation et à la fin de l’essai. Elle relit le dernier point sauvegardé après une coupure d’alimentation. Un repère `avant` sans repère `apres` ni `echec` indique que le firmware a atteint l’étape sans en avoir conservé la fin. La trace indique aussi la RAM interne libre et le plus grand bloc disponible. Le champ `etapes_sauvees_flash` indique le nombre d’étapes écrites en flash, et `erreur_flash` donne le code d’erreur d’écriture ou de lecture, ou zéro.

## Préparer la distribution

Le script `VentiDiagnostic/Distribuer.py` utilise Python et le module `cryptography`. Depuis la racine du projet, après compilation locale de la 0.4.1, exécuter la commande suivante.

```powershell
python VentiDiagnostic/Distribuer.py esp32 0.4.1 .venti-build/ESP32-DHCP/VentiDiagnostic.esp32.bin
```

Publier le seul paquet chiffré `distribution/esp32.vcu` avec les sources. Ne jamais publier `Distribution.local.h`, les fichiers de réseau, la sauvegarde du constructeur ou une image brute personnalisée. Une perte de la clé imposera une nouvelle installation manuelle. La protection des paquets ne protège pas les routes HTTP locales non authentifiées.

Le format VNT1 commence par 20 octets. Les quatre premiers codent la chaîne ASCII `VNT1`. Viennent ensuite la cible sur un octet, la version sur trois octets, la longueur de l’image sur quatre octets en ordre réseau, puis huit octets aléatoires. Chaque bloc de 4 096 octets au maximum utilise AES-256-GCM avec cet en-tête comme données associées et une étiquette de 16 octets. Le nonce de 12 octets combine le préfixe aléatoire et l’indice du bloc sur quatre octets en ordre réseau. Le fichier final doit avoir exactement la taille annoncée, étiquettes comprises.

## Essais locaux

Le curseur indique un rapport cyclique PWM. Il est limité ici à 15–50 % pour les premiers essais. **Déplacer le curseur démarre l’essai sans autre validation.** Après un redémarrage, le moteur reste au repos. Chaque nouvelle valeur acceptée relance un délai de 30 secondes sur la carte. Les messages réguliers à consigne identique ne prolongent pas ce délai. La page indique le régime en tr/min et le temps restant (`reste_essai_s` dans le JSON). Le bouton « Arrêter » permet d’interrompre l’essai. La carte demande aussi l’arrêt après 6 secondes sans contact avec la page. La perte du signal de vitesse, une entrée 25 inactive ou une tension hors plage entraînent une demande d’arrêt. L’essai bloque le redémarrage et les écritures OTA. Les limites de temps et la plage du curseur sont des choix du prototype, sans qualification sur le moteur réel.

Les lectures I²C sont séparées du serveur web et normalement espacées d’environ 15 secondes. Le champ `i2c` de `/api/mesures/details` expose la fréquence, l’âge en millisecondes et le résultat du dernier essai par adresse. Une valeur `null` indique une lecture indisponible. Voir le [protocole de test des sondes](capteurs.md#protocole-de-test-depuis-la-0410) pour le détail des adressages, des fréquences et du brochage testés.

Les vérifications de cette version portent sur la compilation ESP32, le contrôle de l’image, la simulation des requêtes du bouton dans le navigateur et le déchiffrement sur PC. Les essais de cette version sur la carte réelle, les niveaux électriques en charge et la mise à jour depuis GitHub sur le matériel restent à réaliser.
