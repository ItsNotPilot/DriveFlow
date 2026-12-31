# DriveFlow — application complète

Cette application réunit les quatre modules dans une seule fenêtre, avec un tableau de bord et une seule connexion Oracle. Ouvrez `CMakeLists.txt` de ce dossier dans Qt Creator, choisissez un kit Qt 6.8 ou plus récent, puis lancez `DriveFlow`.

Avant le premier lancement sur un autre compte Oracle, exécutez `sql/04_driveflow_users.sql` dans SQL Developer (F5). Au premier démarrage, l'application demande de créer le compte administrateur. Cet administrateur ajoute ensuite les autres utilisateurs et leur donne un rôle.

La connexion se règle dans le fichier `.env` de ce dossier. `.env.example` montre les noms des variables. Ne partagez jamais `.env` : il contient votre mot de passe.

Ce dossier contient tout le projet. Sur un compte Oracle vide, exécutez seulement `sql/driveflow_full_database.sql` : ce script crée les tables, les données d'exemple et les rôles. Avant de partager le dossier, supprimez `.env` et le dossier `build`.
