HACKNOVA - Module autonome : module-projects
Responsable : Amine
Module actif : Projets
Projet Qt : HACKNOVA_Amine_Projets.pro (Qt 6.7.3 MinGW 64-bit)
Arduino : Aucun

BASE DE DONNEES :
- Par defaut, connexion Oracle via QODBC :
    DSN : HACKNOVA
    Utilisateur : rayen
    Mot de passe : rayen
- Surcharges possibles par variables d'environnement :
    HACKNOVA_DSN, HACKNOVA_USER, HACKNOVA_PASSWORD
- Si Oracle n'est pas disponible sur le poste, l'application bascule
  automatiquement sur la base locale SQLite integree (mode hors ligne).
- Les scripts SQL sont dans le dossier Database/.

MENU :
- Tous les autres modules apparaissent dans le menu lateral.
- Un clic sur un autre module affiche : "Indisponible pour le moment...".