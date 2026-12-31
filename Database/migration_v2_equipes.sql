-- HACKNOVA : migration v2 (21/12/2026)
-- Affectation équipe -> projet du clavier Arduino (Participants), auparavant
-- enregistrée localement sur le PC (QSettings) : désormais dans Oracle.
CREATE TABLE AFFECTATION_EQUIPE_PROJET (
    EQUIPE            VARCHAR2(50)  NOT NULL,
    NUM_PROJET        NUMBER(1)     NOT NULL,
    DATE_AFFECTATION  DATE          DEFAULT SYSDATE NOT NULL,
    CONSTRAINT PK_AFFECTATION_EQUIPE PRIMARY KEY (EQUIPE),
    CONSTRAINT CK_AFFECTATION_EQUIPE_NUM CHECK (NUM_PROJET BETWEEN 1 AND 5)
);
COMMIT;
