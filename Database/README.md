# HACKNOVA – Base de données

- Base unique : **Oracle XE de Rayen** (module SALLE), accédée par la source ODBC utilisateur `HACKNOVA`.
- Aucun identifiant n'est écrit dans cette documentation. Pour changer la source ou le compte sans toucher au code :
  variables d'environnement `HACKNOVA_DSN`, `HACKNOVA_USER`, `HACKNOVA_PASSWORD`.

## Migration d'intégration (appliquée le 21/12/2026)
Script : `migration_integration.sql` — uniquement des ajouts et des renommages, aucun DROP.
Sauvegarde préalable (données + structure) : `sauvegarde_2026-12-21/`.

| Table | Changement | Pour |
|---|---|---|
| PARTICIPANT | IDPARTICIPANT→ID_PARTICIPANT, TEL→TELEPHONE, CV→CV_PATH, + PRENOM, SPECIALITE, colonnes élargies | Module Participants (Aziz) |
| EVALUATEUR | IDEVALUATEUR→ID_EVALUATEUR, NOM/PRENOM élargis (+ colonnes RFID/planning déjà présentes) | Module Évaluateurs (Chahd) |
| PROJET | + CATEGORIE, EQUIPE, DOCUMENTATION, CODE_SOURCE, DEMO, DEADLINE, colonnes élargies | Module Projets (Amine) |
| SPONSOR | colonnes élargies (+ RFID_UID, DATE_SORTIE, BUDGET_DT déjà présentes) | Module Sponsors (Fatma) |
| PROFIL_UTILISATEUR | **nouvelle table** : informations complémentaires et photo (BLOB) du profil | Page Profil |

Les clés étrangères (EVALUER, REALISER, FINANCIER) suivent automatiquement les renommages.

## Correction de code liée
Le module Employés (Lina) joignait `SALLE.IDSALLE / NOMSALLE` ; la table de Rayen utilise
`ID_SALLE / NOM_SALLE`. Les requêtes de `employe.cpp` ont été adaptées.

Les autres fichiers `.sql` sont les scripts d'origine des membres, conservés pour référence.

## Migration v2 (appliquée le 21/12/2026)
Script : `migration_v2_equipes.sql` — ajout d'une table, aucune suppression.

| Table | Changement | Pour |
|---|---|---|
| AFFECTATION_EQUIPE_PROJET | **nouvelle table** : numéro de projet (1 à 5) tiré une seule fois par équipe | Borne Arduino du module Participants : l'affectation était enregistrée localement sur le PC (QSettings), elle est désormais dans Oracle et partagée par tous les postes |

## Migration v3 : toutes les tables reliées (appliquée le 23/12/2026)
Script : `migration_v3_relations.sql`. Sauvegarde préalable : `Sauvegardes/avant_liaisons_2026-12-23/rayen_complet.dmp` (exp).

| Changement | Pour |
|---|---|
| **EQUIPE** (nouvelle table) + FK depuis PARTICIPANT, PROJET, AFFECTATION_EQUIPE_PROJET | Une équipe = une ligne, partagée par Participants, Projets et la borne Arduino. Des triggers créent l'équipe automatiquement. |
| EMPLOYE.IDSALLE passe en NUMBER + FK vers SALLE (ON DELETE SET NULL) | Lien Employés ↔ Salles |
| CONTRATS_SCELLES.IDSPONSOR → SPONSOR (ON DELETE SET NULL) | Le contrat scellé reste prouvable si le sponsor est supprimé |
| AFFECTATION_SALLE.IDPROJET (nouvelle colonne, remplie par trigger d'après le nom) → PROJET | Lien Salles ↔ Projets |
| **AFFECTATION_EMPLOYE** (nouvelle table, tenue par trigger depuis la colonne texte EMPLOYES) | Lien Affectations ↔ Employés |
| REALISER, EVALUER, FINANCIER : FK en ON DELETE CASCADE | Supprimer un projet / participant / évaluateur / sponsor ne bloque plus (ORA-02292) |
| Vues V_EQUIPE_SYNTHESE, V_PROJET_COMPLET, V_SALLE_OCCUPATION | Données croisées entre modules |

Total : 18 tables, 17 clés étrangères, 7 triggers, 3 vues. Le code Qt n'a pas besoin de changer
(seule la borne Arduino des participants enregistre maintenant le nom exact de l'équipe).

Export complet à coller dans SQL Developer (F5) : `HACKNOVA_base_complete.sql`.

## Session unique
Un compte de la table UTILISATEURS (administrateur) ouvre désormais aussi le module Employés :
l'écran de connexion commun authentifie une seule fois pour toute l'application.

## Données de démonstration et compte d'essai (21/12/2026)

- `donnees_demo_hacknova.sql` remplace les anciennes données de test par un jeu cohérent et fictif :
  10 employés, 12 salles, 7 affectations, 24 participants (6 équipes), 6 projets, 6 évaluateurs,
  6 sponsors et tous les liens (REALISER, EVALUER, FINANCIER). Les dates sont relatives au jour d'exécution.
  À lancer avec `NLS_LANG=FRENCH_FRANCE.AL32UTF8` (fichier en UTF-8). Les comptes UTILISATEURS existants sont conservés.
- Le script crée la table `ESSAI_GRATUIT` (NOM_UTILISATEUR → UTILISATEURS, DUREE_MIN, NB_SESSIONS, DERNIER_DEBUT)
  et le compte d'essai `admin` (45 minutes par session). L'application affiche le compte à rebours et ferme
  la session automatiquement à la fin.
- Une sauvegarde complète de la base précédente (export Oracle `exp`) est conservée hors du projet,
  dans `Sauvegardes/` (elle contient des mots de passe : ne pas la publier). Restauration : `imp`.
- `nettoyage_donnees_test_PROPOSITION.sql` est devenu inutile : les lignes qu'il visait n'existent plus.
