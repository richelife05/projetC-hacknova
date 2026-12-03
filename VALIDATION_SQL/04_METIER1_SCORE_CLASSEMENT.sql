-- VALIDATION SQL - METIER 1 : TECH CHALLENGE ANALYST
-- Formule implementee dans Evaluateur::scoresGroupes() :
-- Base = Technique*50% + Innovation*20% + Faisabilite*20% + Presentation*10%
-- Bonus : 2h=20%, 3h=15%, 4h=10%, 5h=0%
-- Score final = LEAST(20, Base*(1+Bonus))
-- Compatibilite = Score final / 20 * 100
-- Recommande si score >= 14 et compatibilite >= 75%
-- Rang : score decroissant, puis duree croissante, puis membres croissants.
--
-- Valeurs ci-dessous : exemples de demonstration. Remplacer par les notes saisies.

WITH saisie AS (
    SELECT 'CA' AS groupe, 15 AS technique, 14 AS innovation,
           13 AS faisabilite, 16 AS presentation, 3 AS heures, 5 AS membres
    FROM DUAL
    UNION ALL
    SELECT 'EST', 15, 14, 13, 16, 5, 3 FROM DUAL
    UNION ALL
    SELECT 'CSS', 12, 18, 10, 9, 2, 4 FROM DUAL
    UNION ALL
    SELECT 'JSO', 10, 10, 10, 10, 4, 5 FROM DUAL
    UNION ALL
    SELECT 'CAB', 19, 17, 18, 20, 2, 2 FROM DUAL
),
calcul_base AS (
    SELECT groupe, heures, membres,
           technique * 0.50
         + innovation * 0.20
         + faisabilite * 0.20
         + presentation * 0.10 AS score_base,
           CASE heures
             WHEN 2 THEN 0.20
             WHEN 3 THEN 0.15
             WHEN 4 THEN 0.10
             ELSE 0
           END AS bonus
    FROM saisie
),
calcul_final AS (
    SELECT groupe, heures, membres, score_base, bonus,
           LEAST(20, score_base * (1 + bonus)) AS score_final
    FROM calcul_base
)
SELECT groupe,
       ROUND(score_base, 2) AS SCORE_BASE,
       bonus AS BONUS_DUREE,
       ROUND(score_final, 2) AS SCORE_FINAL,
       ROUND(score_final / 20 * 100, 1) AS COMPATIBILITE,
       CASE
         WHEN score_final >= 14 AND score_final / 20 * 100 >= 75
         THEN 'RECOMMANDE'
         ELSE 'A EXAMINER'
       END AS RECOMMANDATION,
       RANK() OVER (
           ORDER BY ROUND(score_final * 100) DESC,
                    heures ASC,
                    membres ASC
       ) AS RANG
FROM calcul_final
ORDER BY RANG, groupe;

-- Nombre reel de participants par equipe (table PARTICIPANT)
SELECT UPPER(TRIM(EQUIPE)) AS GROUPE, COUNT(*) AS NB_MEMBRES
FROM PARTICIPANT
GROUP BY UPPER(TRIM(EQUIPE))
ORDER BY GROUPE;
