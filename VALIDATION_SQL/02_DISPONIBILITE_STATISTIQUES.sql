-- VALIDATION SQL - DISPONIBILITE ET STATISTIQUES
-- La regle du projet : emploi du temps sur Lundi-Samedi, 08h-17h.
-- ACTIF = 1 si au moins une plage de 4 heures consecutives est libre.
-- DUREE est stockee sous forme : jour|HHmm|HHmm|classe|module ; les creneaux sont separes par ;.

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

-- 1. Liste des evaluateurs avec leur statut calcule par SQL
SELECT e.ID_EVALUATEUR, e.NOM, e.PRENOM, e.SPECIALITE,
       CASE WHEN act.id IS NULL THEN 0 ELSE 1 END AS ACTIF,
       CASE WHEN act.id IS NULL THEN 'INACTIF' ELSE 'ACTIF' END AS STATUT
FROM EVALUATEUR e
LEFT JOIN act ON act.id = e.ID_EVALUATEUR
ORDER BY e.ID_EVALUATEUR;

-- 2. Statistiques total / actifs / inactifs
SELECT COUNT(*) AS TOTAL,
       NVL(SUM(CASE WHEN act.id IS NULL THEN 0 ELSE 1 END), 0) AS ACTIFS,
       COUNT(*) - NVL(SUM(CASE WHEN act.id IS NULL THEN 0 ELSE 1 END), 0) AS INACTIFS
FROM EVALUATEUR e
LEFT JOIN act ON act.id = e.ID_EVALUATEUR;
