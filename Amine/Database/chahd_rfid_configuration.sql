-- CONFIGURATION DU CONTROLE D'ACCES RFID (Oracle SQL Developer)
-- Executer apres que le module Qt ait cree/verifie les colonnes RFID_UID et STATUT_ACCES.

-- 1) Associer un UID physique lu par Qt au bon evaluateur.
-- Remplacer UID_REEL et 1 par les vraies valeurs, puis executer :
-- UPDATE EVALUATEUR
-- SET RFID_UID = 'UID_REEL', STATUT_ACCES = 'INACTIF'
-- WHERE ID_EVALUATEUR = 1;
-- COMMIT;

-- 2) Verifier les associations et les statuts
SELECT ID_EVALUATEUR, NOM, PRENOM, RFID_UID, STATUT_ACCES
FROM EVALUATEUR ORDER BY ID_EVALUATEUR;

-- 3) Rechercher les UID attribues plusieurs fois (le resultat doit etre vide)
SELECT RFID_UID, COUNT(*) AS NB
FROM EVALUATEUR
WHERE RFID_UID IS NOT NULL
GROUP BY RFID_UID
HAVING COUNT(*) > 1;

-- 4) Reinitialiser tous les evaluateurs avant une nouvelle demonstration
-- UPDATE EVALUATEUR SET STATUT_ACCES = 'INACTIF';
-- COMMIT;

-- 5) Retirer l'association d'un badge
-- UPDATE EVALUATEUR
-- SET RFID_UID = NULL, STATUT_ACCES = 'INACTIF'
-- WHERE ID_EVALUATEUR = 1;
-- COMMIT;

-- ============================================================
-- PRESENCE RFID (independante de la disponibilite du planning)
-- A executer une seule fois si vous souhaitez preparer la colonne
-- manuellement dans Oracle SQL Developer.
-- Le programme Qt ajoute aussi cette colonne automatiquement.
-- ============================================================
DECLARE
    v_count NUMBER;
BEGIN
    SELECT COUNT(*) INTO v_count
      FROM USER_TAB_COLUMNS
     WHERE TABLE_NAME = 'EVALUATEUR'
       AND COLUMN_NAME = 'DISPONIBILITE';
    IF v_count = 0 THEN
        EXECUTE IMMEDIATE
            'ALTER TABLE EVALUATEUR ADD (DISPONIBILITE VARCHAR2(10) DEFAULT ''ABSENT'' NOT NULL)';
    END IF;
END;
/

-- La présence est conservée dans Oracle : aucun reset automatique au lancement.
-- Un badge RFID reconnu met uniquement l'évaluateur concerné à PRESENT.
SELECT ID_EVALUATEUR, NOM, PRENOM, STATUT_ACCES, DISPONIBILITE
FROM EVALUATEUR
ORDER BY ID_EVALUATEUR;
