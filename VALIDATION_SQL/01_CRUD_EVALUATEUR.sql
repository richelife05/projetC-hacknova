-- VALIDATION SQL - GESTION DES EVALUATEURS
-- Oracle SQL Developer | Table : EVALUATEUR
-- Colonnes attendues : ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE
--
-- IMPORTANT : les INSERT / UPDATE / DELETE d'exemple sont commentes.
-- Remplacer les valeurs d'exemple par les valeurs voulues avant execution.

-- 1. Consulter tous les evaluateurs
SELECT ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE
FROM EVALUATEUR
ORDER BY ID_EVALUATEUR;

-- 2. Prochain identifiant numerique disponible
SELECT NVL(MAX(ID_EVALUATEUR), 0) + 1 AS PROCHAIN_ID
FROM EVALUATEUR;

-- 3. Verifier l'existence d'un evaluateur
SELECT COUNT(*) AS EXISTE
FROM EVALUATEUR
WHERE ID_EVALUATEUR = 8;

-- 4. Ajouter un evaluateur (exemple)
-- INSERT INTO EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE)
-- VALUES (8, 'Ben Ali', 'Sami', NULL, 'Reseaux');
-- COMMIT;

-- 5. Modifier un evaluateur (exemple)
-- UPDATE EVALUATEUR
-- SET NOM = 'Ben Salem', PRENOM = 'Sami'
-- WHERE ID_EVALUATEUR = 8;
-- COMMIT;

-- 6. Modifier la specialite (Metier 2)
-- UPDATE EVALUATEUR
-- SET SPECIALITE = 'Smart Campus'
-- WHERE ID_EVALUATEUR = 8;
-- COMMIT;

-- 7. Modifier l'emploi du temps (colonne DUREE)
-- UPDATE EVALUATEUR
-- SET DUREE = '0|0800|1300||Smart%20Campus'
-- WHERE ID_EVALUATEUR = 8;
-- COMMIT;

-- 8. Rechercher par ID, nom ou prenom
SELECT ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE
FROM EVALUATEUR
WHERE TO_CHAR(ID_EVALUATEUR) LIKE '%8%'
   OR UPPER(NOM) LIKE UPPER('%ALI%')
   OR UPPER(PRENOM) LIKE UPPER('%ALI%')
ORDER BY ID_EVALUATEUR;

-- 9. Trier par nom
SELECT ID_EVALUATEUR, NOM, PRENOM, SPECIALITE
FROM EVALUATEUR
ORDER BY UPPER(NOM) ASC, ID_EVALUATEUR;

-- 10. Supprimer un evaluateur (exemple, operation irreversible)
-- DELETE FROM EVALUATEUR WHERE ID_EVALUATEUR = 8;
-- COMMIT;
