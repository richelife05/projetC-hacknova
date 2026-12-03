# Gestion des évaluateurs — connexion Oracle ↔ Qt

Chaîne : `Qt (QSqlDatabase / QODBC)` → `DSN ODBC source_projet_2a` → `Oracle`.

## Fichiers
| Fichier | Rôle |
|---------|------|
| `connection.cpp/.h` | Connexion Oracle (DSN, utilisateur, mot de passe). Ouverte au démarrage (`main.cpp`). |
| `evaluateur.cpp/.h` | **Toutes les requêtes SQL** de la table `EVALUATEUR` (INSERT, UPDATE, DELETE, SELECT, recherche, tri, statistiques, statut Actif, Métier 1, Métier 2). |
| `gestion_evaluateurs.cpp/.h/.ui` | Interface : elle appelle uniquement les fonctions de `Evaluateur`. |
| `emploidutemps.cpp/.h` | Fenêtre « Durée » (emploi du temps) ; l'enregistrement passe par `Evaluateur::enregistrerDuree` (UPDATE). |
| `evaluateur_requetes.sql` | Script SQL Developer : **toutes les requêtes**, à montrer au professeur. |

## Ce qui est calculé en SQL
- Statut **Actif / Inactif** (4 h libres consécutives dans la semaine) : requête `WITH ... REGEXP_SUBSTR ...` → colonne `ACTIF`.
- **Statistiques** : `COUNT(*)` et `SUM(ACTIF)` en une requête.
- **Métier 1** : score, compatibilité, recommandation et rang (`RANK() OVER ...`) en une requête.
- **Métier 2** : `SELECT ... WHERE ACTIF = 1 AND INSTR(...)` (premier évaluateur actif de la spécialité).

## À vérifier avant de lancer
1. `connection.cpp` : utilisateur / mot de passe Oracle (ou variables d'environnement `ORACLE_USER`, `ORACLE_PASSWORD`, `ORACLE_DSN`).
2. DSN `source_projet_2a` : test de connexion ODBC réussi (64 bits si Qt 64 bits).
3. La table `EVALUATEUR` (colonnes `ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE`) et la table `PARTICIPANT` (colonne `EQUIPE`) existent.

## Erreurs fréquentes
| Message | Solution |
|---------|----------|
| `QODBC driver not available` | Plugin `qsqlodbc` absent de l'installation Qt. |
| `Data source name not found…` | DSN absent ou ODBC 32/64 bits ≠ kit Qt. |
| `ORA-01017` | Mauvais utilisateur / mot de passe. |
| `ORA-02292` | Évaluateur utilisé dans une autre table : l'application propose de supprimer aussi les lignes liées. |
