# Dossier de validation — Gestion des évaluateurs (Hacknova)

## Ce que contient le dossier

Le projet Qt/C++ complet d'origine est conserve : fichiers `.cpp`, `.h`, `.ui`, `.pro`, connexion Oracle et emploi du temps. Le dossier `VALIDATION_SQL` ajoute les requêtes SQL Oracle à ouvrir dans SQL Developer pour la validation des métiers.

## Point essentiel à expliquer au professeur

- `evaluateur.cpp` est la couche d'accès aux données : il contient les instructions SQL exécutées par Qt via `QSqlQuery` (INSERT, UPDATE, DELETE, SELECT, WITH, RANK, etc.).
- `gestion_evaluateurs.cpp` est la couche interface : elle gère les fenêtres, les boutons et l'affichage. Elle appelle les méthodes de `Evaluateur`. Ce fichier ne peut pas être du SQL pur et rester compilable en C++.
- Les règles métier doivent être réalisées par Oracle. Les scripts du dossier `VALIDATION_SQL` permettent de montrer et exécuter ces requêtes indépendamment de l'interface.

## Correspondance entre les méthodes C++ et SQL

| Méthode / action | SQL exécuté |
|---|---|
| `Evaluateur::ajouter()` | `INSERT INTO EVALUATEUR ...` |
| `Evaluateur::modifier()` | `UPDATE EVALUATEUR ... WHERE ID_EVALUATEUR = ?` |
| `Evaluateur::supprimer()` | `DELETE FROM EVALUATEUR ...` |
| `Evaluateur::lister()` | `SELECT ... FROM EVALUATEUR` avec `WHERE`, `LIKE`, `ORDER BY` |
| `Evaluateur::existe()` | `SELECT COUNT(*) ...` |
| `Evaluateur::statistiques()` | `WITH ... SELECT COUNT(*), SUM(ACTIF)` |
| `Evaluateur::affecter()` | `WITH ... SELECT ... WHERE specialite ... AND ROWNUM = 1` |
| `Evaluateur::scoresGroupes()` | `WITH ... SELECT`, calcul du score, `CASE`, `LEAST`, `RANK() OVER` |
| `Evaluateur::enregistrerDuree()` | `UPDATE EVALUATEUR SET DUREE = ?` |
| `Evaluateur::enregistrerSpecialite()` | `UPDATE EVALUATEUR SET SPECIALITE = ?` |

## Ordre conseillé pour la démonstration

1. Ouvrir `VALIDATION_SQL/01_CRUD_EVALUATEUR.sql` : montrer SELECT, INSERT, UPDATE, DELETE et recherche. Les opérations qui modifient les données sont commentées pour éviter une modification accidentelle.
2. Ouvrir `VALIDATION_SQL/02_DISPONIBILITE_STATISTIQUES.sql` : exécuter la requête qui calcule ACTIF/INACTIF et les statistiques.
3. Ouvrir `VALIDATION_SQL/03_METIER2_AFFECTATION.sql` : vérifier qu'un projet Smart Campus reçoit un seul évaluateur actif de spécialité Smart Campus. Remplacer le texte du projet pour tester une autre spécialité.
4. Ouvrir `VALIDATION_SQL/04_METIER1_SCORE_CLASSEMENT.sql` : montrer le calcul du score, le bonus, la compatibilité, la recommandation et le classement.

## Avant la validation

- Vérifier que la connexion Oracle pointe vers le bon schéma.
- Vérifier les colonnes `EVALUATEUR(ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE)`.
- La requête du nombre de membres suppose `PARTICIPANT(EQUIPE)`.
- Les notes du Métier 1 sont des données d'exemple : utiliser les vraies notes si l'enseignant demande les résultats réels.
- Ne pas lancer des exemples INSERT/UPDATE/DELETE sans adapter les valeurs et vérifier l'impact.
- Le format de `DUREE` doit respecter celui utilisé par l'application : `jour|HHmm|HHmm|classe|module`, plusieurs créneaux séparés par `;`.

## Phrase simple à dire à l'oral

« La partie C++ gère l'interface et appelle les méthodes de la classe Evaluateur. Les traitements de la base et les règles métier sont exprimés en SQL Oracle : CRUD, disponibilité, statistiques, affectation par spécialité et calcul/classement des scores. J'ai séparé les requêtes dans des scripts SQL pour pouvoir les exécuter et les expliquer directement dans SQL Developer. »
