-- ============================================================================
--  GESTION DES EVALUATEURS : TOUTES LES REQUETES SQL UTILISEES PAR L'APPLICATION
--  A executer dans SQL Developer (connexion « projet »), « Executer le script » (F5).
--  Table : EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE)
--  Le code C++ (evaluateur.cpp) contient exactement ces requetes.
-- ============================================================================

-- ----------------------------------------------------------------------------
-- 0) PREPARATION DE LA TABLE (relancable sans erreur)
-- ----------------------------------------------------------------------------
-- DUREE = emploi du temps (texte) : colonne agrandie a 4000 caracteres
ALTER TABLE EVALUATEUR MODIFY (DUREE VARCHAR2(4000));

-- SPECIALITE : creee seulement si elle n'existe pas
DECLARE
    n NUMBER;
BEGIN
    SELECT COUNT(*) INTO n FROM user_tab_columns
     WHERE table_name = 'EVALUATEUR' AND column_name = 'SPECIALITE';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE EVALUATEUR ADD (SPECIALITE VARCHAR2(200))';
    END IF;
END;
/

-- ----------------------------------------------------------------------------
-- 1) CRUD
-- ----------------------------------------------------------------------------
-- Prochain identifiant libre
SELECT NVL(MAX(ID_EVALUATEUR), 0) + 1 FROM EVALUATEUR;

-- L'identifiant existe-t-il deja ?
SELECT COUNT(*) FROM EVALUATEUR WHERE ID_EVALUATEUR = 8;

-- INSERT (bouton « Ajouter »)
INSERT INTO EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE)
VALUES (8, 'ben', 'ali', NULL, NULL);

-- UPDATE (bouton « Modifier » puis « Enregistrer ») : l'ID sert de WHERE
UPDATE EVALUATEUR SET NOM = 'bensalem', PRENOM = 'ali', DUREE = NULL WHERE ID_EVALUATEUR = 8;

-- UPDATE de l'emploi du temps seul (bouton « Duree » > « Enregistrer »)
UPDATE EVALUATEUR SET DUREE = '0|0800|1300||FinTech%20Junior' WHERE ID_EVALUATEUR = 8;

-- UPDATE de la specialite seule (Metier 2)
UPDATE EVALUATEUR SET SPECIALITE = 'Green City' WHERE ID_EVALUATEUR = 8;

-- DELETE (bouton « Supprimer »)
DELETE FROM EVALUATEUR WHERE ID_EVALUATEUR = 8;

COMMIT;

-- ----------------------------------------------------------------------------
-- 2) STATUT ACTIF / INACTIF CALCULE EN SQL
--    DUREE = « jour|HHmm|HHmm|classe|module » separes par « ; » (jour 0 = Lundi ... 5 = Samedi)
--    ACTIF = 1 si l'evaluateur a un emploi du temps ET, un jour au moins, 4 heures libres
--    consecutives entre 08:00 et 17:00 ; sinon ACTIF = 0.
--    La meme requete est utilisee pour : la liste, la recherche, le tri, les statistiques, le Metier 2.
-- ----------------------------------------------------------------------------
WITH n   AS (SELECT LEVEL AS k FROM DUAL CONNECT BY LEVEL <= 60),
tok AS (                                   -- un creneau par ligne
    SELECT e.ID_EVALUATEUR AS id, REGEXP_SUBSTR(e.DUREE, '[^;]+', 1, n.k) AS t
      FROM EVALUATEUR e JOIN n ON n.k <= REGEXP_COUNT(e.DUREE, ';') + 1
     WHERE e.DUREE IS NOT NULL),
cv AS (                                    -- creneaux valides (fin plafonnee a 17:00)
    SELECT id, jour, dn, fn FROM (
        SELECT id,
               CASE WHEN ok = 1 THEN TO_NUMBER(REGEXP_SUBSTR(t, '[^|]+', 1, 1)) END AS jour,
               CASE WHEN ok = 1 THEN TO_NUMBER(REGEXP_SUBSTR(t, '[^|]+', 1, 2)) END AS dn,
               CASE WHEN ok = 1 THEN LEAST(TO_NUMBER(REGEXP_SUBSTR(t, '[^|]+', 1, 3)), 1700) END AS fn
          FROM (SELECT id, t,
                       CASE WHEN REGEXP_LIKE(t,
                         '^[0-5]\|([01][0-9]|2[0-3])[0-5][0-9]\|([01][0-9]|2[0-3])[0-5][0-9]\|[^|]*\|[^|]*$')
                            THEN 1 ELSE 0 END AS ok
                  FROM tok))
     WHERE dn >= 800 AND dn < 1700 AND dn < fn),
jr  AS (SELECT LEVEL - 1 AS jour  FROM DUAL CONNECT BY LEVEL <= 6),   -- 0..5  (Lundi..Samedi)
hd  AS (SELECT LEVEL + 7 AS heure FROM DUAL CONNECT BY LEVEL <= 6),   -- 8..13 (debut d'une fenetre de 4 h)
fen AS (                                   -- fenetres de 4 h entierement libres
    SELECT p.id, jr.jour, hd.heure
      FROM (SELECT DISTINCT id FROM cv) p CROSS JOIN jr CROSS JOIN hd
     WHERE NOT EXISTS (SELECT 1 FROM cv x
                        WHERE x.id = p.id AND x.jour = jr.jour
                          AND FLOOR(x.dn / 100) < hd.heure + 4
                          AND FLOOR(x.fn / 100) > hd.heure)),
act AS (SELECT DISTINCT id FROM fen)
SELECT e.ID_EVALUATEUR, e.NOM, e.PRENOM, e.DUREE, e.SPECIALITE,
       CASE WHEN act.id IS NULL THEN 0 ELSE 1 END AS ACTIF
  FROM EVALUATEUR e LEFT JOIN act ON act.id = e.ID_EVALUATEUR
 ORDER BY e.ID_EVALUATEUR;
-- Pour la suite, on peut en faire une vue (facultatif, l'application n'en a pas besoin) :
--   CREATE OR REPLACE VIEW V_EVALUATEUR_ACTIF AS  <la requete ci-dessus sans ORDER BY>;

-- Exemples :
--   cours 08:00-13:00            -> libre 13:00-17:00 (4 h)                 => ACTIF = 1
--   cours 09:00-14:00 (tous les jours) -> libre 08-09 + 14-17 (3 h max)     => ACTIF = 0
--   DUREE vide / NULL            -> pas d'emploi du temps                   => ACTIF = 0

-- ----------------------------------------------------------------------------
-- 3) RECHERCHE (bouton « Rechercher ») : meme requete que 2) avec, avant ORDER BY :
--      WHERE (TO_CHAR(e.ID_EVALUATEUR) LIKE UPPER('%sal%') ESCAPE '\'
--          OR UPPER(e.NOM)    LIKE UPPER('%sal%') ESCAPE '\'
--          OR UPPER(e.PRENOM) LIKE UPPER('%sal%') ESCAPE '\')
--    TRI (bouton « Trier », alterne a chaque clic) :
--      ORDER BY UPPER(e.NOM) ASC,  e.ID_EVALUATEUR      -- ou DESC
-- ----------------------------------------------------------------------------

-- ----------------------------------------------------------------------------
-- 4) STATISTIQUES (cartes + camembert) : total et actifs en UNE requete
--    (meme clause WITH que dans 2), a placer devant)
-- ----------------------------------------------------------------------------
--   SELECT COUNT(*) AS total,
--          NVL(SUM(CASE WHEN act.id IS NULL THEN 0 ELSE 1 END), 0) AS actifs
--     FROM EVALUATEUR e LEFT JOIN act ON act.id = e.ID_EVALUATEUR;
--   inactifs = total - actifs

-- ----------------------------------------------------------------------------
-- 5) METIER 2 : affectation d'un evaluateur ACTIF dont la specialite correspond
--    (specialite demandee en minuscules ; liste de specialites separee par « , » ou « ; »)
--    (meme clause WITH que dans 2), a placer devant)
-- ----------------------------------------------------------------------------
--   SELECT e.ID_EVALUATEUR
--     FROM EVALUATEUR e JOIN act ON act.id = e.ID_EVALUATEUR
--    WHERE e.SPECIALITE IS NOT NULL
--      AND INSTR(';' || REGEXP_REPLACE(REGEXP_REPLACE(LOWER(TRIM(e.SPECIALITE)), '[[:space:]]+', ' '),
--                                      ' ?[,;] ?', ';') || ';',
--                ';' || 'green city' || ';') > 0
--    ORDER BY e.ID_EVALUATEUR;          -- le premier est l'evaluateur affecte
--  L'application ne garde que le premier : SELECT ... FROM ( <requete ci-dessus> ) WHERE ROWNUM = 1;

--  Specialites vides : un seul UPDATE (5 valeurs par defaut, attribuees par ordre d'ID)
UPDATE EVALUATEUR e SET e.SPECIALITE = (
    SELECT CASE MOD(x.rn - 1, 5)
             WHEN 0 THEN 'Reseaux' WHEN 1 THEN 'Green City' WHEN 2 THEN 'Smart Campus'
             WHEN 3 THEN 'FinTech Junior' ELSE 'Developpement logiciel' END
      FROM (SELECT ID_EVALUATEUR AS id, ROW_NUMBER() OVER (ORDER BY ID_EVALUATEUR) AS rn FROM EVALUATEUR) x
     WHERE x.id = e.ID_EVALUATEUR)
 WHERE e.SPECIALITE IS NULL OR TRIM(e.SPECIALITE) IS NULL;
COMMIT;

-- ----------------------------------------------------------------------------
-- 6) METIER 1 : score, compatibilite, recommandation et rang des groupes, en SQL
--    Score = (Technique x 50 % + Innovation x 20 % + Faisabilite x 20 % + Presentation x 10 %)
--            x (1 + bonus duree) ; bonus : 2 h = 20 %, 3 h = 15 %, 4 h = 10 %, 5 h = 0 % ; plafond 20
--    Rang  : score (decroissant), puis duree (la plus courte), puis nombre de membres (le plus petit)
--    (les notes ci-dessous sont un exemple ; l'application les remplace par les valeurs saisies)
-- ----------------------------------------------------------------------------
WITH saisie AS (
    SELECT 'CA'  AS groupe, 15.0 AS technique, 14.0 AS innovation, 13.0 AS faisabilite, 16.0 AS presentation, 3 AS heures, 5 AS membres FROM DUAL
    UNION ALL
    SELECT 'EST',           15.0,              14.0,               13.0,                16.0,                 5,           3          FROM DUAL
    UNION ALL
    SELECT 'CSS',           12.0,              18.0,               10.0,                 9.0,                 2,           4          FROM DUAL
    UNION ALL
    SELECT 'JSO',           10.0,              10.0,               10.0,                10.0,                 4,           5          FROM DUAL
    UNION ALL
    SELECT 'CAB',           19.0,              17.0,               18.0,                20.0,                 2,           2          FROM DUAL),
calc AS (
    SELECT groupe, heures, membres,
           technique * 0.5 + innovation * 0.2 + faisabilite * 0.2 + presentation * 0.1 AS base,
           CASE heures WHEN 2 THEN 0.20 WHEN 3 THEN 0.15 WHEN 4 THEN 0.10 ELSE 0 END AS bonus
      FROM saisie),
sc AS (SELECT calc.*, LEAST(20, base * (1 + bonus)) AS score FROM calc)
SELECT groupe, ROUND(base, 2) AS base, bonus, ROUND(score, 2) AS score,
       ROUND(score / 20 * 100, 1) AS compatibilite,
       CASE WHEN score >= 14 AND score / 20 * 100 >= 75 THEN 'Recommande' ELSE 'A examiner' END AS recommandation,
       RANK() OVER (ORDER BY ROUND(score * 100) DESC, heures ASC, membres ASC) AS rang
  FROM sc
 ORDER BY rang, groupe;

-- Nombre de membres par groupe (lu dans la table PARTICIPANT)
SELECT UPPER(TRIM(EQUIPE)), COUNT(*) FROM PARTICIPANT GROUP BY UPPER(TRIM(EQUIPE));

-- ----------------------------------------------------------------------------
-- 7) CONTENU DE LA TABLE
-- ----------------------------------------------------------------------------
SELECT ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE FROM EVALUATEUR ORDER BY ID_EVALUATEUR;
COMMIT;
