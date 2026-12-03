-- VALIDATION SQL - METIER 2 : AFFECTATION PAR SPECIALITE
-- Un evaluateur doit etre ACTIF et avoir la specialite du projet.
-- La requete retourne une seule personne : le plus petit ID parmi les compatibles.
-- Utilise la meme CTE de disponibilite que 02_DISPONIBILITE_STATISTIQUES.sql.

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
SELECT ID_EVALUATEUR, NOM, PRENOM, SPECIALITE
FROM (
    SELECT e.ID_EVALUATEUR, e.NOM, e.PRENOM, e.SPECIALITE
    FROM EVALUATEUR e
    JOIN act ON act.id = e.ID_EVALUATEUR
    WHERE e.SPECIALITE IS NOT NULL
      AND INSTR(
            ';' || REGEXP_REPLACE(
                    REGEXP_REPLACE(LOWER(TRIM(e.SPECIALITE)), '[[:space:]]+', ' '),
                    ' ?[,;] ?', ';'
                  ) || ';',
            ';' || LOWER(TRIM('Smart Campus')) || ';'
          ) > 0
    ORDER BY e.ID_EVALUATEUR
)
WHERE ROWNUM = 1;

-- Pour tester un autre projet, remplacer 'Smart Campus' par :
-- 'Reseaux', 'Green City', 'FinTech Junior', 'Developpement logiciel'.
-- Si aucune ligne n'est retournee : aucun evaluateur actif compatible.
