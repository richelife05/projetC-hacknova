-- ============================================================================
-- HACKNOVA : données de démonstration cohérentes (remplace les données de test)
-- Exécuté le 21/12/2026 avec l'accord du propriétaire de la base.
-- Sauvegarde complète préalable : export Oracle « exp » (hors du dossier du projet).
--
-- Toutes les personnes, entreprises, adresses e-mail et numéros sont FICTIFS.
-- Les dates sont relatives au jour d'exécution (SYSDATE) : le hackathon commence
-- le jour où le script est lancé et dure trois jours.
--
-- À lancer avec NLS_LANG=FRENCH_FRANCE.AL32UTF8 (fichier encodé en UTF-8).
-- Les comptes de connexion de la table UTILISATEURS existants sont conservés.
-- ============================================================================
SET DEFINE OFF
SET SERVEROUTPUT ON

-- 1) Compte d'essai gratuit (45 minutes par session) -------------------------
DECLARE
    n NUMBER;
BEGIN
    SELECT COUNT(*) INTO n FROM USER_TABLES WHERE TABLE_NAME = 'ESSAI_GRATUIT';
    IF n = 0 THEN
        EXECUTE IMMEDIATE '
            CREATE TABLE ESSAI_GRATUIT (
                NOM_UTILISATEUR VARCHAR2(50) NOT NULL,
                DUREE_MIN       NUMBER(4)    DEFAULT 45 NOT NULL,
                NB_SESSIONS     NUMBER(6)    DEFAULT 0  NOT NULL,
                DERNIER_DEBUT   TIMESTAMP,
                DATE_CREATION   TIMESTAMP    DEFAULT SYSTIMESTAMP NOT NULL,
                CONSTRAINT PK_ESSAI_GRATUIT PRIMARY KEY (NOM_UTILISATEUR),
                CONSTRAINT FK_ESSAI_UTILISATEUR FOREIGN KEY (NOM_UTILISATEUR)
                    REFERENCES UTILISATEURS (NOM_UTILISATEUR) ON DELETE CASCADE,
                CONSTRAINT CK_ESSAI_DUREE CHECK (DUREE_MIN BETWEEN 1 AND 1440)
            )';
    END IF;
END;
/

-- 2) Suppression des anciennes données métier (ordre des clés étrangères) -----
DELETE FROM CONTRATS_SCELLES;
DELETE FROM AFFECTATION_EQUIPE_PROJET;
DELETE FROM PROFIL_UTILISATEUR;
DELETE FROM REALISER;
DELETE FROM EVALUER;
DELETE FROM FINANCIER;
DELETE FROM PROJET;
DELETE FROM PARTICIPANT;
DELETE FROM EVALUATEUR;
DELETE FROM SPONSOR;
DELETE FROM HISTORIQUE_SALLE;
DELETE FROM AFFECTATION_SALLE;
DELETE FROM EMPLOYE;
DELETE FROM SALLE;

-- 3) Salles, employés, affectations et historique ---------------------------
DECLARE
    TYPE t_ids IS TABLE OF NUMBER INDEX BY VARCHAR2(20);
    ids t_ids;

    PROCEDURE salle(p_nom VARCHAR2, p_cap NUMBER, p_type VARCHAR2, p_pres NUMBER, p_age NUMBER) IS
        v_id NUMBER; v_etat VARCHAR2(20); v_dispo VARCHAR2(20);
    BEGIN
        SELECT SEQ_SALLE.NEXTVAL INTO v_id FROM DUAL;
        v_etat  := CASE WHEN p_pres > p_cap THEN 'DEPASSE' WHEN p_pres = p_cap THEN 'COMPLET' ELSE 'EN COURS' END;
        v_dispo := CASE WHEN p_pres > 0 THEN 'Indisponible' ELSE 'Disponible' END;
        INSERT INTO SALLE (ID_SALLE, NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE, DATE_AJOUT, NOMBRE_PRESENTS, ETAT)
        VALUES (v_id, p_nom, p_cap, p_type, v_dispo, SYSTIMESTAMP - NUMTODSINTERVAL(p_age, 'DAY'), p_pres, v_etat);
        ids(p_nom) := v_id;
        INSERT INTO HISTORIQUE_SALLE (ID_HISTORIQUE, ID_SALLE, DATE_HEURE, CATEGORIE, DETAIL, ENGAGEMENT)
        VALUES (SEQ_HISTORIQUE_SALLE.NEXTVAL, v_id, SYSTIMESTAMP - NUMTODSINTERVAL(p_age, 'DAY'), 'AJOUT',
                'Création officielle de la salle <b>' || p_nom || '</b> (' || p_type || ' · ' || p_cap
                || ' places · État : <b>Disponible</b>).',
                'Je, administrateur HACKNOVA, engage ma responsabilité sur l''utilisation conforme de la salle « '
                || p_nom || ' » (ID ' || v_id || ', type ' || p_type || ', capacité ' || p_cap || ').');
    END;

    PROCEDURE affecter(p_nom VARCHAR2, p_debut NUMBER, p_jours NUMBER, p_eff NUMBER,
                       p_projet VARCHAR2, p_emp VARCHAR2, p_statut VARCHAR2) IS
    BEGIN
        INSERT INTO AFFECTATION_SALLE (ID_AFFECTATION, ID_SALLE, DATE_DEBUT, DUREE_JOURS, DATE_FIN, EFFECTIF,
                                       PROJET, EMPLOYES, STATUT, DATE_CREATION)
        VALUES (SEQ_AFFECTATION_SALLE.NEXTVAL, ids(p_nom), TRUNC(SYSDATE) + p_debut, p_jours,
                TRUNC(SYSDATE) + p_debut + p_jours - 1, p_eff, p_projet, p_emp, p_statut,
                SYSTIMESTAMP - NUMTODSINTERVAL(2, 'DAY'));
        INSERT INTO HISTORIQUE_SALLE (ID_HISTORIQUE, ID_SALLE, DATE_HEURE, CATEGORIE, DETAIL, ENGAGEMENT)
        VALUES (SEQ_HISTORIQUE_SALLE.NEXTVAL, ids(p_nom), SYSTIMESTAMP - NUMTODSINTERVAL(2, 'DAY'), 'AFFECTATION',
                'Affectation officielle enregistrée : la salle <b>' || p_nom || '</b> est attribuée au projet <b>« '
                || p_projet || ' »</b> pour ' || p_jours || ' jour(s), effectif ' || p_eff || '.',
                'Responsables : ' || p_emp || '.');
    END;

    PROCEDURE historique(p_nom VARCHAR2, p_cat VARCHAR2, p_detail VARCHAR2, p_minutes NUMBER) IS
    BEGIN
        INSERT INTO HISTORIQUE_SALLE (ID_HISTORIQUE, ID_SALLE, DATE_HEURE, CATEGORIE, DETAIL, ENGAGEMENT)
        VALUES (SEQ_HISTORIQUE_SALLE.NEXTVAL, ids(p_nom), SYSTIMESTAMP - NUMTODSINTERVAL(p_minutes, 'MINUTE'),
                p_cat, p_detail, NULL);
    END;

    PROCEDURE employe(p_id VARCHAR2, p_nom VARCHAR2, p_prenom VARCHAR2, p_role VARCHAR2,
                      p_statut VARCHAR2, p_salle VARCHAR2, p_mail VARCHAR2) IS
        v_salle VARCHAR2(20);
    BEGIN
        IF p_salle IS NOT NULL THEN v_salle := TO_CHAR(ids(p_salle)); END IF;
        INSERT INTO EMPLOYE (IDEMPLOYE, NOM, PRENOM, MDP, ROLE, STATUT, IDSALLE, EMAIL)
        VALUES (p_id, p_nom, p_prenom, 'Hacknova2026', p_role, p_statut,
                v_salle, p_mail);
    END;
BEGIN
    --     nom       cap  type                 présents  ajoutée il y a (jours)
    salle('A-1-01',  30, 'Salle informatique',  18, 40);
    salle('A-1-02',  30, 'Salle informatique',   0, 40);
    salle('A-2-01',  24, 'Salle TP',              0, 35);
    salle('B-1-01',  80, 'Espace Hackathon',     54, 30);
    salle('B-1-02',  60, 'Espace Hackathon',     47, 30);
    salle('B-2-04',  12, 'Salle de réunion',      0, 28);
    salle('C-1-01', 120, 'Salle conference',      0, 25);
    salle('C-2-03',  16, 'Laboratoire',          17, 21);
    salle('D-1-02',  10, 'Salle de réunion',      4, 20);
    salle('D-2-01',  20, 'Salle TP',              0, 18);
    salle('E-1-01',  50, 'Espace Hackathon',     50, 15);
    salle('E-3-02',  18, 'Laboratoire',           0, 12);

    employe('EMP-001', 'Ben Romdhane', 'Yassine',  'Administrateur', 'Actif',   'B-2-04', 'yassine.benromdhane@hacknova.tn');
    employe('EMP-002', 'Gharbi',       'Nesrine',  'Administrateur', 'Actif',   'D-1-02', 'nesrine.gharbi@hacknova.tn');
    employe('EMP-003', 'Ouerghemmi',   'Rayen',    'Responsable RH', 'Actif',   'B-1-01', 'drayen001@gmail.com');
    employe('EMP-004', 'Chaabane',     'Ines',     'Responsable RH', 'Actif',   'B-1-02', 'ines.chaabane@hacknova.tn');
    employe('EMP-005', 'Ferchichi',    'Walid',    'Responsable RH', 'Actif',   'E-1-01', 'walid.ferchichi@hacknova.tn');
    employe('EMP-006', 'Zouari',       'Mariem',   'Administrateur', 'Inactif', NULL,     'mariem.zouari@hacknova.tn');
    employe('EMP-007', 'Hammami',      'Skander',  'Responsable RH', 'Actif',   'C-2-03', 'skander.hammami@hacknova.tn');
    employe('EMP-008', 'Bouazizi',     'Rim',      'Responsable RH', 'Inactif', NULL,     'rim.bouazizi@hacknova.tn');
    employe('EMP-009', 'Jlassi',       'Oussama',  'Responsable RH', 'Actif',   'A-1-01', 'oussama.jlassi@hacknova.tn');
    employe('EMP-010', 'Kefi',         'Emna',     'Responsable RH', 'Actif',   'C-1-01', 'emna.kefi@hacknova.tn');

    affecter('B-1-01', 0, 3, 8,   'Smart Campus Energy', 'EMP-003, EMP-009', 'EN_COURS');
    affecter('B-1-02', 0, 3, 8,   'MediScan IA',         'EMP-004',          'EN_COURS');
    affecter('E-1-01', 0, 3, 8,   'Medina Pay',          'EMP-005',          'EN_COURS');
    affecter('C-2-03', 0, 3, 4,   'Agri Drone Sahara',   'EMP-007',          'EN_COURS');
    affecter('A-1-01', 0, 2, 8,   'Souk Connect',        'EMP-009',          'EN_COURS');
    affecter('D-1-02', 1, 1, 6,   'Phénix Learn',        'EMP-002',          'ACTIF');
    affecter('C-1-01', 2, 1, 110, 'Cérémonie de clôture et délibération', 'EMP-001, EMP-010', 'ACTIF');

    historique('C-2-03', 'DISPONIBILITE', 'Alerte Smart Room : <b>17 présents</b> pour <b>16 places</b> dans la salle <b>C-2-03</b>.', 25);
    historique('E-1-01', 'DISPONIBILITE', 'Salle <b>E-1-01</b> complète : <b>50 / 50</b> présents.', 70);
    historique('B-1-01', 'CONSULTATION',  'Consultation officielle de la fiche salle <b>B-1-01</b> (état : <b>Indisponible</b>).', 140);
    historique('C-1-01', 'MODIFICATION',  'Mise à jour de la salle <b>C-1-01</b> : capacité portée à <b>120 places</b>.', 400);
END;
/

-- 4) Évaluateurs : emploi du temps « jour|début|fin|salle|module » (0 = lundi) ----
INSERT INTO EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, STATUT, DUREE, SPECIALITE, RFID_UID, STATUT_ACCES, DISPONIBILITE)
VALUES ('EV001', 'Ben Salem', 'Ahmed', 'Actif',
        '0|0800|1000|A-1-01|Architecture logicielle;2|1400|1600|A-1-02|Revue de code;4|0800|1200|B-2-04|Jury',
        'Architecture logicielle', NULL, 'ACTIF', 'PRESENT');
INSERT INTO EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, STATUT, DUREE, SPECIALITE, RFID_UID, STATUT_ACCES, DISPONIBILITE)
VALUES ('EV002', 'Trabelsi', 'Mariem', 'Actif',
        '1|0900|1100|C-2-03|Intelligence artificielle;3|1300|1500|C-2-03|Data science',
        'Intelligence artificielle', NULL, 'ACTIF', 'PRESENT');
INSERT INTO EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, STATUT, DUREE, SPECIALITE, RFID_UID, STATUT_ACCES, DISPONIBILITE)
VALUES ('EV003', 'Mansouri', 'Youssef', 'Actif',
        '0|1400|1700|E-3-02|Systèmes embarqués;2|0800|1000|E-3-02|IoT',
        'Internet des objets', NULL, 'ACTIF', 'PRESENT');
INSERT INTO EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, STATUT, DUREE, SPECIALITE, RFID_UID, STATUT_ACCES, DISPONIBILITE)
VALUES ('EV004', 'Khelifi', 'Sonia', 'Actif',
        '1|0800|1000|B-2-04|Expérience utilisateur;4|1400|1600|B-2-04|Design produit',
        'Design UX/UI', NULL, 'ACTIF', 'ABSENT');
INSERT INTO EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, STATUT, DUREE, SPECIALITE, RFID_UID, STATUT_ACCES, DISPONIBILITE)
VALUES ('EV005', 'Aloui', 'Fares', 'Actif',
        '0|0800|1200|D-2-01|Cybersécurité;0|1300|1700|D-2-01|Audit;1|0800|1200|D-2-01|Cybersécurité;1|1300|1700|D-2-01|Audit;'
        || '2|0800|1200|D-2-01|Cybersécurité;2|1300|1700|D-2-01|Audit;3|0800|1200|D-2-01|Cybersécurité;3|1300|1700|D-2-01|Audit;'
        || '4|0800|1200|D-2-01|Cybersécurité;4|1300|1700|D-2-01|Audit;5|0800|1200|D-2-01|Cybersécurité;5|1300|1700|D-2-01|Audit',
        'Cybersécurité', NULL, 'INACTIF', 'ABSENT');
INSERT INTO EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, STATUT, DUREE, SPECIALITE, RFID_UID, STATUT_ACCES, DISPONIBILITE)
VALUES ('EV006', 'Dhaouadi', 'Leila', 'Actif',
        '3|0900|1100|A-2-01|Entrepreneuriat;4|1000|1200|C-1-01|Pitch',
        'Business et entrepreneuriat', NULL, 'ACTIF', 'ABSENT');

-- 5) Sponsors (contact : lettres uniquement, budget en dinars) ----------------
INSERT INTO SPONSOR (IDSPONSOR, NOM_ENTREPRISE, COLUMN1, STATUT, TYPE_SPONSOR, BUDGET_DT) VALUES ('SPO-101', 'Carthage Digital',   'Salma Trabelsi',  'Actif',   'Gold',   12000);
INSERT INTO SPONSOR (IDSPONSOR, NOM_ENTREPRISE, COLUMN1, STATUT, TYPE_SPONSOR, BUDGET_DT) VALUES ('SPO-102', 'Atlas Fintech',      'Mehdi Ben Salah', 'Actif',   'Gold',    9000);
INSERT INTO SPONSOR (IDSPONSOR, NOM_ENTREPRISE, COLUMN1, STATUT, TYPE_SPONSOR, BUDGET_DT) VALUES ('SPO-103', 'Djerba Data Labs',   'Amel Kanzari',    'Actif',   'Silver',  4500);
INSERT INTO SPONSOR (IDSPONSOR, NOM_ENTREPRISE, COLUMN1, STATUT, TYPE_SPONSOR, BUDGET_DT) VALUES ('SPO-104', 'Sfax Cloud Systems', 'Karim Ellouze',   'Actif',   'Silver',  3500);
INSERT INTO SPONSOR (IDSPONSOR, NOM_ENTREPRISE, COLUMN1, STATUT, TYPE_SPONSOR, BUDGET_DT) VALUES ('SPO-105', 'Kairouan Robotics',  'Hana Mansour',    'Actif',   'Bronze',  1500);
INSERT INTO SPONSOR (IDSPONSOR, NOM_ENTREPRISE, COLUMN1, STATUT, TYPE_SPONSOR, BUDGET_DT) VALUES ('SPO-106', 'Medina Ventures',    'Nabil Dridi',     'Inactif', 'Bronze',  1200);

-- 6) Participants : 6 équipes de 4 ------------------------------------------
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-001','Haddad','Mohamed','mohamed.haddad@etudiant.hacknova.tn','21456789',NULL,'Team Atlas','IoT et systèmes embarqués');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-002','Saidi','Asma','asma.saidi@etudiant.hacknova.tn','22567890',NULL,'Team Atlas','Développement web');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-003','Bouslama','Khalil','khalil.bouslama@etudiant.hacknova.tn','23678901',NULL,'Team Atlas','Data science');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-004','Rekik','Yosra','yosra.rekik@etudiant.hacknova.tn','24789012',NULL,'Team Atlas','Design UX/UI');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-005','Masmoudi','Aziz','aziz.masmoudi@etudiant.hacknova.tn','25890123',NULL,'Team Carthage','Intelligence artificielle');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-006','Ayari','Rania','rania.ayari@etudiant.hacknova.tn','26901234',NULL,'Team Carthage','Intelligence artificielle');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-007','Toumi','Hamza','hamza.toumi@etudiant.hacknova.tn','27012345',NULL,'Team Carthage','Développement mobile');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-008','Guesmi','Molka','molka.guesmi@etudiant.hacknova.tn','28123456',NULL,'Team Carthage','Data science');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-009','Ben Amor','Ghassen','ghassen.benamor@etudiant.hacknova.tn','29234567',NULL,'Team Jasmin','Développement web');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-010','Chouchane','Eya','eya.chouchane@etudiant.hacknova.tn','50345678',NULL,'Team Jasmin','Design UX/UI');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-011','Sassi','Firas','firas.sassi@etudiant.hacknova.tn','51456789',NULL,'Team Jasmin','Cybersécurité');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-012','Fourati','Lina','lina.fourati@etudiant.hacknova.tn','52567890',NULL,'Team Jasmin','Développement web');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-013','Labidi','Seif','seif.labidi@etudiant.hacknova.tn','53678901',NULL,'Team Sahara','IoT et systèmes embarqués');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-014','Mbarek','Nour','nour.mbarek@etudiant.hacknova.tn','54789012',NULL,'Team Sahara','Robotique');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-015','Jebali','Omar','omar.jebali@etudiant.hacknova.tn','55890123',NULL,'Team Sahara','Intelligence artificielle');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-016','Karray','Dorra','dorra.karray@etudiant.hacknova.tn','56901234',NULL,'Team Sahara','Data science');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-017','Hamdi','Wassim','wassim.hamdi@etudiant.hacknova.tn','58012345',NULL,'Team Médina','Développement mobile');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-018','Nasri','Cyrine','cyrine.nasri@etudiant.hacknova.tn','59123456',NULL,'Team Médina','Finance et blockchain');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-019','Dridi','Bilel','bilel.dridi@etudiant.hacknova.tn','90234567',NULL,'Team Médina','Cybersécurité');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-020','Zribi','Malek','malek.zribi@etudiant.hacknova.tn','92345678',NULL,'Team Médina','Design UX/UI');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-021','Baccouche','Selim','selim.baccouche@etudiant.hacknova.tn','93456789',NULL,'Team Phénix','Développement web');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-022','Ghanmi','Imen','imen.ghanmi@etudiant.hacknova.tn','94567890',NULL,'Team Phénix','Intelligence artificielle');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-023','Ouni','Ayoub','ayoub.ouni@etudiant.hacknova.tn','95678901',NULL,'Team Phénix','Développement mobile');
INSERT INTO PARTICIPANT (ID_PARTICIPANT,NOM,PRENOM,EMAIL,TELEPHONE,CV_PATH,EQUIPE,SPECIALITE) VALUES ('PAR-024','Belhaj','Sana','sana.belhaj@etudiant.hacknova.tn','97789012',NULL,'Team Phénix','Pédagogie numérique');

-- 7) Projets (un par équipe) -------------------------------------------------
INSERT INTO PROJET (IDPROJET, NOM, DESCRIPTION, STATUT, CATEGORIE, EQUIPE, DOCUMENTATION, CODE_SOURCE, DEMO, DEADLINE)
VALUES ('1766300000001', 'Smart Campus Energy',
        'Capteurs connectés qui mesurent la consommation électrique des salles et coupent les équipements inutilisés.',
        'En cours', 'IoT', 'Team Atlas', 'https://docs.hacknova.tn/atlas', 'https://code.hacknova.tn/atlas', 'https://demo.hacknova.tn/atlas', TRUNC(SYSDATE) + 2);
INSERT INTO PROJET (IDPROJET, NOM, DESCRIPTION, STATUT, CATEGORIE, EQUIPE, DOCUMENTATION, CODE_SOURCE, DEMO, DEADLINE)
VALUES ('1766300000002', 'MediScan IA',
        'Pré-tri des radiographies pulmonaires par apprentissage profond pour accélérer le diagnostic en centre de santé.',
        'En cours', 'IA/ML', 'Team Carthage', 'https://docs.hacknova.tn/carthage', 'https://code.hacknova.tn/carthage', 'https://demo.hacknova.tn/carthage', TRUNC(SYSDATE) + 2);
INSERT INTO PROJET (IDPROJET, NOM, DESCRIPTION, STATUT, CATEGORIE, EQUIPE, DOCUMENTATION, CODE_SOURCE, DEMO, DEADLINE)
VALUES ('1766300000003', 'Souk Connect',
        'Place de marché en ligne qui relie les artisans de la médina aux acheteurs, avec paiement à la livraison.',
        'Terminé', 'Web', 'Team Jasmin', 'https://docs.hacknova.tn/jasmin', 'https://code.hacknova.tn/jasmin', 'https://demo.hacknova.tn/jasmin', TRUNC(SYSDATE) + 1);
INSERT INTO PROJET (IDPROJET, NOM, DESCRIPTION, STATUT, CATEGORIE, EQUIPE, DOCUMENTATION, CODE_SOURCE, DEMO, DEADLINE)
VALUES ('1766300000004', 'Agri Drone Sahara',
        'Drone et capteurs d''humidité pour planifier l''irrigation des oasis et économiser l''eau.',
        'En préparation', 'IoT', 'Team Sahara', 'https://docs.hacknova.tn/sahara', 'https://code.hacknova.tn/sahara', NULL, TRUNC(SYSDATE) + 3);
INSERT INTO PROJET (IDPROJET, NOM, DESCRIPTION, STATUT, CATEGORIE, EQUIPE, DOCUMENTATION, CODE_SOURCE, DEMO, DEADLINE)
VALUES ('1766300000005', 'Medina Pay',
        'Portefeuille mobile pour les petits commerçants : encaissement par QR code et suivi des ventes du jour.',
        'En cours', 'Mobile', 'Team Médina', 'https://docs.hacknova.tn/medina', 'https://code.hacknova.tn/medina', 'https://demo.hacknova.tn/medina', TRUNC(SYSDATE) - 1);
INSERT INTO PROJET (IDPROJET, NOM, DESCRIPTION, STATUT, CATEGORIE, EQUIPE, DOCUMENTATION, CODE_SOURCE, DEMO, DEADLINE)
VALUES ('1766300000006', 'Phénix Learn',
        'Plateforme de révision adaptative qui propose des exercices selon les erreurs de chaque élève.',
        'En attente', 'Web', 'Team Phénix', 'https://docs.hacknova.tn/phenix', NULL, NULL, TRUNC(SYSDATE) + 5);

-- 8) Liens : réalisation, évaluation, financement ------------------------------
INSERT INTO REALISER (IDPARTICIPANT, IDPROJET)
SELECT p.ID_PARTICIPANT, j.IDPROJET FROM PARTICIPANT p JOIN PROJET j ON j.EQUIPE = p.EQUIPE;

INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000001', 'EV001');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000001', 'EV003');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000002', 'EV002');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000002', 'EV006');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000003', 'EV001');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000003', 'EV004');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000004', 'EV003');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000004', 'EV002');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000005', 'EV005');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000005', 'EV006');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000006', 'EV004');
INSERT INTO EVALUER (IDPROJET, IDEVALUATEUR) VALUES ('1766300000006', 'EV002');

INSERT INTO FINANCIER (IDSPONSOR, IDPROJET) VALUES ('SPO-101', '1766300000001');
INSERT INTO FINANCIER (IDSPONSOR, IDPROJET) VALUES ('SPO-101', '1766300000002');
INSERT INTO FINANCIER (IDSPONSOR, IDPROJET) VALUES ('SPO-102', '1766300000005');
INSERT INTO FINANCIER (IDSPONSOR, IDPROJET) VALUES ('SPO-103', '1766300000002');
INSERT INTO FINANCIER (IDSPONSOR, IDPROJET) VALUES ('SPO-104', '1766300000003');
INSERT INTO FINANCIER (IDSPONSOR, IDPROJET) VALUES ('SPO-105', '1766300000004');

-- 9) Compte d'essai admin / admin (45 minutes) --------------------------------
MERGE INTO UTILISATEURS u
USING (SELECT 'admin' AS NOM FROM DUAL) s ON (UPPER(u.NOM_UTILISATEUR) = UPPER(s.NOM))
WHEN NOT MATCHED THEN INSERT (NOM_UTILISATEUR, MOT_DE_PASSE_HASH, ACTIF) VALUES ('admin', 'admin', 'O');
MERGE INTO ESSAI_GRATUIT e
USING (SELECT NOM_UTILISATEUR FROM UTILISATEURS WHERE UPPER(NOM_UTILISATEUR) = 'ADMIN') s
ON (e.NOM_UTILISATEUR = s.NOM_UTILISATEUR)
WHEN NOT MATCHED THEN INSERT (NOM_UTILISATEUR, DUREE_MIN) VALUES (s.NOM_UTILISATEUR, 45);

COMMIT;
