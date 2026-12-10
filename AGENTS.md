# Workflow du projet

- L’utilisateur appelle **deploy** l’opération complète : incrémenter la version, compiler l’ESP32 de la centrale, créer le paquet chiffré, mettre à jour le Venti’Connect, vérifier son redémarrage avec la version attendue et ses API, puis faire le commit et le push.
- Après toute compilation réussie demandée dans ce projet, effectuer automatiquement la suite du deploy. Cette instruction autorise la mise à jour de la centrale et le commit/push ; ne pas redemander une confirmation de principe.
- Incrémenter `VENTI_VERSION` avant chaque nouvelle compilation. Conserver le format `0.5.03` et créer le dossier et le fichier correspondants, par exemple `VentiConnect-0.5.03/VentiDiagnostic-0.5.03.esp32.bin`.
- Si une compilation vient déjà de réussir pour les mêmes sources, utiliser son image sans la recompiler ni modifier son numéro.
- La centrale ESP32 est accessible à `http://10.0.0.178`. Utiliser son API de mise à jour par blocs avec `VentiDiagnostic/Installer.ps1`. Préserver le mode pause/automatique existant ; un forçage actif peut être quitté pour permettre la mise à jour.
- Publier les sources et `distribution/esp32.vcu`, jamais les fichiers de configuration privés ni les images personnalisées brutes qui contiennent les accès locaux. Laisser les fichiers locaux sans rapport hors du commit.
- Vérifier le succès de chaque étape et signaler précisément toute étape qui échoue. Ne pas annoncer un deploy réussi si la version active de la centrale ou le push n’est pas confirmé.
