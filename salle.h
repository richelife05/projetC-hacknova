/*
 * ============================================================================
 * FICHIER D'EN-TÊTE : salle.h
 * ============================================================================
 * OBJECTIF :
 *   Déclare les structures de données métier, les limites dimensionnelles des
 *   salles et la classe principale "salle" (QMainWindow) qui orchestre
 *   l'interface utilisateur Qt Widgets, la persistance Oracle et la supervision
 *   temps réel du module SMART ROOM via liaison série avec l'Arduino UNO.
 *
 * INPUT (ENTRÉES) :
 *   - Types et classes de la bibliothèque standard C++17 et de Qt (Core, Gui,
 *     Widgets, Sql, SerialPort).
 *   - Déclaration anticipée de la classe d'interface générée "Ui::salle".
 *
 * PROCESSING (TRAITEMENT) :
 *   - Définit les constantes LimitesSalle::ETAGES_MAX et SALLES_PAR_ETAGE.
 *   - Définit les structures PeriodeReservation, EntreeHistoriqueSalle, Salle,
 *     ResultatValidation, CriteresTri et OptionsExportPDF.
 *   - Déclare les slots de navigation, CRUD salles, historique, affectation,
 *     export PDF et pilotage/réception série SMART ROOM, ainsi que les membres
 *     d'état et méthodes privées correspondantes.
 *
 * OUTPUT (SORTIES) :
 *   - Interface déclarative complète de la classe "salle" et de ses structures
 *     associées, consommée par main.cpp et implémentée dans salle.cpp.
 *
 * RELATIONS :
 *   - Inclus dans main.cpp et salle.cpp ; s'appuie sur "ui_salle.h" (généré
 *     depuis salle.ui), QSqlDatabase/QSqlQuery (Oracle) et QSerialPort (Arduino).
 * ============================================================================
 */

#ifndef SALLE_H
#define SALLE_H

#include <QByteArray>
#include <QCloseEvent>
#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QLabel>
#include <QMainWindow>
#include <QMap>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSet>
#include <QSqlError>
#include <QString>
#include <QStringList>
#include <QTextEdit>
#include <QTimer>
#include <QVector>
#include <optional>

QT_BEGIN_NAMESPACE
namespace Ui { class salle; }
QT_END_NAMESPACE

/*
 * ============================================================================
 * ESPACE DE NOMS : LimitesSalle
 * ============================================================================
 * OBJECTIF :
 *   Centralise les bornes structurelles d'organisation des salles par bâtiment/
 *   bloc et étage.
 *
 * INPUT (ENTRÉES) :
 *   - Constantes compilées à la compilation (constexpr int).
 *
 * PROCESSING (TRAITEMENT) :
 *   - Fixe le nombre maximal d'étages (3) et le nombre maximal de salles par
 *     étage (15).
 *
 * OUTPUT (SORTIES) :
 *   - Constantes utilisables pour peupler les sélecteurs et valider la saisie
 *     ou la modification des salles dans salle.cpp.
 *
 * RELATIONS :
 *   - Utilisé par salle::configurerSelecteursEtageEtNumero(),
 *     salle::validerSaisieSalle() et salle::ouvrirModificationSalle().
 * ============================================================================
 */
namespace LimitesSalle {
constexpr int ETAGES_MAX       = 3;
constexpr int SALLES_PAR_ETAGE = 15;
}

/*
 * ============================================================================
 * STRUCTURE : PeriodeReservation
 * ============================================================================
 * OBJECTIF :
 *   Représente une plage temporelle de réservation/affectation d'une salle
 *   (date de début, durée en jours, projet, référence, responsables) et fournit
 *   des helpers de calcul de fin, d'activité à une date et de chevauchement.
 *
 * INPUT (ENTRÉES) :
 *   - dateDebut : date de début de la réservation.
 *   - dureeJours : durée en jours (0 si non définie).
 *   - projet, reference, employes : métadonnées associées à la réservation.
 *   - jour, debutAutre, dureeAutre : paramètres des méthodes utilitaires.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Calcule dateFin() comme dateDebut + (dureeJours - 1) jours lorsque la
 *     durée est strictement positive.
 *   - Vérifie estActiveLe() et chevauche() sur les intervalles de dates.
 *
 * OUTPUT (SORTIES) :
 *   - Date de fin calculée ou booléen indiquant l'activité / le conflit.
 *
 * RELATIONS :
 *   - Structure utilitaire de période déclarée dans l'en-tête du module salle.
 * ============================================================================
 */
struct PeriodeReservation
{
    QDate       dateDebut;
    int         dureeJours = 0;
    QString     projet;
    QString     reference;
    QStringList employes;

    QDate dateFin() const
    {
        if (!dateDebut.isValid() || dureeJours <= 0) return dateDebut;
        return dateDebut.addDays(dureeJours - 1);
    }

    bool estActiveLe(const QDate &jour) const
    {
        if (!dateDebut.isValid() || dureeJours <= 0 || !jour.isValid()) return false;
        return (jour >= dateDebut && jour <= dateFin());
    }

    bool chevauche(const QDate &debutAutre, int dureeAutre) const
    {
        if (!dateDebut.isValid() || dureeJours <= 0 || !debutAutre.isValid() || dureeAutre <= 0)
            return false;
        const QDate finAutre = debutAutre.addDays(dureeAutre - 1);
        return !(finAutre < dateDebut || debutAutre > dateFin());
    }
};

/*
 * ============================================================================
 * STRUCTURE : EntreeHistoriqueSalle
 * ============================================================================
 * OBJECTIF :
 *   Modélise un enregistrement issu de la table Oracle HISTORIQUE_SALLE
 *   (journalisation des créations, consultations, modifications, affectations
 *   et événements SMART ROOM).
 *
 * INPUT (ENTRÉES) :
 *   - Colonnes lues depuis HISTORIQUE_SALLE : idHistorique, dateHeure,
 *     categorie, detail et engagement.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Stocke les champs d'une entrée d'historique pour l'affichage dans les
 *     dialogues d'historique et l'export PDF.
 *
 * OUTPUT (SORTIES) :
 *   - Objet structuré représentant une ligne d'historique d'une salle.
 *
 * RELATIONS :
 *   - Produit par salle::chargerHistoriqueSQL() et consommé par
 *     salle::ouvrirHistoriqueSalle() et salle::exporterHistoriqueSallePDF().
 * ============================================================================
 */
struct EntreeHistoriqueSalle
{
    qint64    idHistorique = 0;
    QDateTime dateHeure;
    QString   categorie;
    QString   detail;
    QString   engagement;
};

/*
 * ============================================================================
 * STRUCTURE : Salle
 * ============================================================================
 * OBJECTIF :
 *   Représente l'état complet d'une salle en mémoire : identité, capacité,
 *   type, disponibilité, découpage bloc/étage/numéro, compteur de personnes
 *   présentes (nombrePresents) et état d'occupation SMART ROOM (etatSalle),
 *   ainsi que les métadonnées d'affectation et d'historique.
 *
 * INPUT (ENTRÉES) :
 *   - Données issues des requêtes SQL sur SALLE et AFFECTATION_SALLE.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Conserve les propriétés de la salle et expose estDisponible() retournant
 *     la disponibilité calculée automatiquement (disponibleAuto).
 *
 * OUTPUT (SORTIES) :
 *   - Structure métier utilisée par les tableaux, fiches, affectations,
 *     exports PDF et la supervision SMART ROOM.
 *
 * RELATIONS :
 *   - Manipulée par la majorité des méthodes d'accès données et d'IHM de
 *     la classe "salle" dans salle.cpp.
 * ============================================================================
 */
struct Salle
{
    qint64      id             = 0;
    QString     nom;
    int         capacite       = 0;
    QString     type;
    QString     disponibilite;
    QString     bloc;
    int         etage          = 1;
    int         numeroSalle    = 1;
    int         nombrePresents = 0;
    QString     etatSalle      = "EN COURS";

    QDate       dateDebut;
    int         dureeJours     = 0;
    QDate       dateFin;
    QString     projetAssocie;
    bool        disponibleAuto = true;

    QDateTime   dateAjout;
    QDateTime   dateModif;
    QStringList projetsRealises;
    QStringList employesAssocies;

    bool estDisponible() const
    {
        return disponibleAuto;
    }
};

/*
 * ============================================================================
 * STRUCTURE : ResultatValidation
 * ============================================================================
 * OBJECTIF :
 *   Encapsule le résultat d'une règle de validation de formulaire (valide,
 *   message d'erreur et identifiant du champ fautif pour focus).
 *
 * INPUT (ENTRÉES) :
 *   - msg : message explicatif en cas d'erreur.
 *   - champ : code numérique identifiant le widget à focaliser.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Fournit les fabriques statiques ok() et erreur().
 *
 * OUTPUT (SORTIES) :
 *   - Instance ResultatValidation évaluée lors de l'ajout d'une salle.
 *
 * RELATIONS :
 *   - Retournée par salle::validerSaisieSalle() et utilisée dans
 *     salle::onAjouterSalle() avec salle::focusChampFautif().
 * ============================================================================
 */
struct ResultatValidation
{
    bool    valide      = true;
    QString message;
    int     champFautif = -1;

    static ResultatValidation ok() { return ResultatValidation(); }

    static ResultatValidation erreur(const QString &msg, int champ = -1)
    {
        ResultatValidation r;
        r.valide      = false;
        r.message     = msg;
        r.champFautif = champ;
        return r;
    }
};

/*
 * ============================================================================
 * STRUCTURE : CriteresTri
 * ============================================================================
 * OBJECTIF :
 *   Définit les critères de filtrage (capacités min/max, motif texte) et de
 *   tri (champTri, ordreCroissant) appliqués aux requêtes sur la table SALLE.
 *
 * INPUT (ENTRÉES) :
 *   - capaciteMin, capaciteMax, nomContient, champTri, ordreCroissant.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Indique via estVide() si aucun filtre de capacité ou de nom n'est actif.
 *
 * OUTPUT (SORTIES) :
 *   - Paramètre de filtrage et d'ordonnancement transmis aux méthodes SQL.
 *
 * RELATIONS :
 *   - Utilisé par clauseOrderBySecurisee(), chargerSallesFiltrees(),
 *     rechercherSallesSQL() et onTriRapideChange().
 * ============================================================================
 */
struct CriteresTri
{
    int     capaciteMin    = 0;
    int     capaciteMax    = 0;
    QString nomContient;
    QString champTri       = "ID";
    bool    ordreCroissant = true;

    bool estVide() const
    {
        return capaciteMin == 0 && capaciteMax == 0 && nomContient.trimmed().isEmpty();
    }
};

/*
 * ============================================================================
 * STRUCTURE : OptionsExportPDF
 * ============================================================================
 * OBJECTIF :
 *   Regroupe les paramètres choisis par l'utilisateur dans la boîte de
 *   dialogue d'export PDF des salles (portée, titres, orientation, colonnes,
 *   numérotation des pages).
 *
 * INPUT (ENTRÉES) :
 *   - Sélection de portée (Portee), libellés, orientation paysage/portrait et
 *     cases à cocher des colonnes / pagination.
 *
 * PROCESSING (TRAITEMENT) :
 *   - Conserve la configuration d'export avant la génération HTML/QTextDocument
 *     et l'impression via QPrinter.
 *
 * OUTPUT (SORTIES) :
 *   - Structure de configuration consommée dans salle::ouvrirDialogueExport().
 *
 * RELATIONS :
 *   - Instanciée et lue dans salle::ouvrirDialogueExport().
 * ============================================================================
 */
struct OptionsExportPDF
{
    enum Portee { ToutesLesDonnees, ResultatsFiltres, SelectionSeule };
    Portee  portee           = ToutesLesDonnees;
    QString titre            = "Liste des salles HACKNOVA";
    QString sousTitre        = "Rapport généré automatiquement";
    QString enTete           = "HACKNOVA — Smart Hackathon Management";
    QString piedDePage       = "Document confidentiel — HACKNOVA";
    bool    numeroterPages   = true;
    bool    paysage          = false;
    bool    afficherID       = true;
    bool    afficherNom      = true;
    bool    afficherCapacite = true;
    bool    afficherType     = true;
    bool    afficherDispo    = true;
    bool    afficherBloc     = true;
    bool    afficherEtage    = true;
};

/*
 * ============================================================================
 * CLASSE : salle (QMainWindow)
 * ============================================================================
 * OBJECTIF :
 *   Fenêtre principale de l'application HACKNOVA : gère l'authentification,
 *   la gestion des salles (CRUD, recherche, tri, historique, affectation,
 *   statistiques, export PDF) et le module SMART ROOM (liaison série avec
 *   l'Arduino UNO, comptage des présences, états de salle et persistance
 *   Oracle).
 *
 * INPUT (ENTRÉES) :
 *   - Événements utilisateur Qt (clics, saisies, changements d'index, survol,
 *     fermeture de fenêtre).
 *   - Trames texte reçues sur le port série depuis l'Arduino (SMART_ROOM_READY,
 *     HEARTBEAT, ENTRY, EXIT).
 *   - Résultats des requêtes SQL exécutées sur la connexion Oracle
 *     "hacknova_connection".
 *
 * PROCESSING (TRAITEMENT) :
 *   - Coordonne les vues du QStackedWidget, les dialogues secondaires (fiche,
 *     modification, historique, affectation, export PDF, fenêtre SMART ROOM),
 *     les timers (heartbeat série, timeout, clignotement, pulsation UI,
 *     anti-rebond de recherche) et la synchronisation compteur/état/capacité.
 *
 * OUTPUT (SORTIES) :
 *   - Mise à jour de l'interface graphique, des graphiques statistiques, des
 *     tables Oracle (SALLE, HISTORIQUE_SALLE, AFFECTATION_SALLE, UTILISATEURS)
 *     et des commandes série envoyées à l'Arduino (PING, HEARTBEAT, START,
 *     STOP, RESET, COUNT:, CAPACITY:, STATE:).
 *
 * RELATIONS :
 *   - Instanciée dans main.cpp ; utilise ui (Ui::salle), QSqlDatabase/QSqlQuery
 *     et QSerialPort ; communique avec le croquis Arduino smart_room_hacknova.ino.
 * ============================================================================
 */
class salle : public QMainWindow
{
    Q_OBJECT

public:
    /* État logique de la liaison série avec la carte Arduino UNO */
    enum EtatConnexionArduino {
        ArduinoDeconnecte,
        ArduinoConnexion,
        ArduinoConnecte
    };

    explicit salle(QWidget *parent = nullptr);
    ~salle() override;

    static QString styleBouton(const QString &couleur, const QString &hover,
                               const QString &texte = "color:#FFFFFF;");
    static QString styleCarte();
    static QString styleChamp();
    static QString styleTitreSection();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    /* Navigation entre pages et ouverture des espaces dédiés */
    void allerPage(int index);
    void goLogin();
    void goSalles();
    void ouvrirEspaceSmartRoom();
    void onConnexion();
    void onNotifications();
    void onProfil();
    void onDeconnexion();
    void onEnvoyerQuestion();

    /* Recherche et tri des salles */
    void onRechercherSalle();
    void onRechercheDynamiqueSalle();
    void onTriRapideChange();

    /* Opérations CRUD et affichage des salles */
    void rafraichirSallesEtStats();
    void onAnnulerSalle();
    void onAjouterSalle();
    void onChoixDisponibiliteFormChange(int index);
    void ouvrirModificationSalle(qint64 idSalle);
    void ouvrirSuppressionSalle(qint64 idSalle, const QString &nomSalle);
    void ouvrirConsultationSalle(qint64 idSalle);

    /* Historique, affectation intelligente et export PDF */
    void ouvrirHistoriqueSalle(qint64 idSalle);
    void ouvrirCentreHistoriqueSalles();
    void ouvrirEspaceMetierAffectation();
    void ouvrirDialogueExport();

    /* Slots événementiels et de supervision du module SMART ROOM / Série */
    void onSeriePretALire();
    void onErreurSerie(QSerialPort::SerialPortError error);
    void onTickHeartbeatSerie();
    void onTimeoutConnexionSerie();
    void onTickClignotementComplet();
    void onTickPulseDynamiqueSmartRoom();
    void onDemarrerSurveillanceSmartRoom();
    void onResetSmartRoomUI();
    void onStopSmartRoomUI();
    void onRafraichirSalleSmartRoomUI();
    void onConnecterPortManuelSmartRoom();

private:
    /* Finalisation du démarrage de surveillance une fois l'Arduino prêt */
    void finaliserDemarrageSurveillanceSmartRoom();

    /* Pointeur vers l'interface générée depuis salle.ui */
    Ui::salle *ui;

    /* Timer d'anti-rebond (debounce) pour la recherche dynamique */
    QTimer *m_debounceRechercheSalle = nullptr;

    /* Sélecteurs dynamiques d'étage et de numéro de salle dans le formulaire */
    QComboBox *m_comboEtageForm      = nullptr;
    QComboBox *m_comboNumeroForm     = nullptr;
    int        m_dernierIndexDispoForm = 0;

    /* Contrôles dynamiques de tri, boutons d'action, statistiques et tableau de bord */
    QComboBox   *m_comboChampTri        = nullptr;
    QComboBox   *m_comboSensTri         = nullptr;
    QPushButton *m_btnHistoriqueGlobal  = nullptr;
    QPushButton *m_btnMetierAffectation = nullptr;
    QPushButton *m_btnSmartRoomNav      = nullptr;
    QLabel      *m_lblStatsResume       = nullptr;
    QLabel      *m_lblCamembertStats    = nullptr;
    QLabel      *m_lblBarVerticale      = nullptr;
    QFrame      *m_frameBottomDashboard = nullptr;
    QLabel      *m_lblDashTotal         = nullptr;
    QLabel      *m_lblDashDispo         = nullptr;
    QLabel      *m_lblDashOccupe        = nullptr;
    QLabel      *m_lblDashTaux          = nullptr;
    QLabel      *m_lblDashMaj           = nullptr;

    /* Info-bulle / navigation flottante au survol du graphique circulaire */
    QFrame *m_navFlottanteStats = nullptr;
    QLabel *m_lblNavFlottante   = nullptr;
    int     m_statsTotal        = 0;
    int     m_statsDispo        = 0;
    int     m_statsOccupe       = 0;
    int     m_statsCapTotale    = 0;

    /* Critères actifs de tri/filtrage */
    CriteresTri m_triCourant;

    /* État, timers et buffers de la communication série SMART ROOM */
    QSerialPort          *m_serialPort          = nullptr;
    QByteArray            m_bufferSerie;
    QTimer               *m_timerHeartbeat      = nullptr;
    QTimer               *m_timerTimeoutSerie   = nullptr;
    QTimer               *m_timerClignoComplet  = nullptr;
    QTimer               *m_timerPulseSr        = nullptr;
    EtatConnexionArduino  m_etatArduino         = ArduinoDeconnecte;
    QString               m_portActif;
    QString               m_portForceManuel; // Port explicitement choisi dans l’interface Smart Room
    QString               m_etatCommSerie       = "Inactif";
    QDateTime             m_derniereReception;
    bool                  m_surveillanceActive  = false;
    bool                  m_demarrageSmartRoomEnAttente = false;
    qint64                m_idSalleEnAttente = 0;
    qint64                m_idSalleSurveillee   = 0;
    int                   m_entreesSession      = 0;
    int                   m_sortiesSession      = 0;
    QString               m_dernierEtatNotifie;
    bool                  m_clignotementComplet = false;
    bool                  m_phasePulseSr        = false;
    qint64                m_dernierEvtMs        = 0;
    QString               m_dernierEvtType;
    qint64                m_prochainEssaiPortMs = 0;

    /* Widgets de la fenêtre modale de supervision SMART ROOM */
    QDialog      *m_dlgSmartRoom        = nullptr;
    QComboBox    *m_cbSmartSalle        = nullptr;
    QComboBox    *m_cbPortComSmart      = nullptr;
    QLabel       *m_lblSrNom            = nullptr;
    QLabel       *m_lblSrId             = nullptr;
    QLabel       *m_lblSrCapacite       = nullptr;
    QLabel       *m_lblSrPresents       = nullptr;
    QLabel       *m_lblSrEntrees        = nullptr;
    QLabel       *m_lblSrSorties        = nullptr;
    QLabel       *m_lblSrEtatSalle      = nullptr;
    QLabel       *m_lblSrArduinoEtat    = nullptr;
    QLabel       *m_lblSrPortCom        = nullptr;
    QLabel       *m_lblSrOracleEtat     = nullptr;
    QLabel       *m_lblSrCommSerie      = nullptr;
    QLabel       *m_lblSrDerniereRec    = nullptr;
    QLabel       *m_lblSrAlerteVisuelle = nullptr;
    QLabel       *m_lblSrPctOccupation  = nullptr;
    QLabel       *m_lblSrLedVerte       = nullptr;
    QLabel       *m_lblSrLedRouge       = nullptr;
    QLabel       *m_lblSrBuzzer         = nullptr;
    QProgressBar *m_progSrOccupation    = nullptr;
    QTextEdit    *m_txtSrConsoleLog     = nullptr;
    QPushButton  *m_btnSrDemarrer       = nullptr;
    QPushButton  *m_btnSrReset          = nullptr;
    QPushButton  *m_btnSrStop           = nullptr;
    QPushButton  *m_btnSrConnectPort    = nullptr;

    /* Méthodes d'initialisation et de mise en page de l'IHM */
    void appliquerThemeSombre();
    void connecterLogin();
    void connecterNavigation();
    void connecterChatbot();
    void connecterActions();
    void organiserPageSalles();
    void configurerSelecteursEtageEtNumero();
    void mettreAJourNavFlottanteStats(const QPoint &posDansCamembert);

    /* Requêtes SQL de lecture, recherche et filtrage des salles */
    QString        clauseOrderBySecurisee(const CriteresTri &c) const;
    QVector<Salle> chargerSallesFiltrees(const CriteresTri &c) const;
    QVector<Salle> rechercherSallesSQL(const QString &terme, const CriteresTri &tri) const;

    /* Remplissage du tableau et dessin des graphiques statistiques */
    void     remplirTableSalles();
    void     viderTableSalles();
    void     insererLigneSalle(int row, const Salle &s);
    QWidget *creerWidgetDisponibilite(bool disponible);
    QWidget *creerWidgetActions(qint64 idSalle, const QString &nomSalle);
    void     dessinerStatistiquesSalles();
    QPixmap  dessinerGraphiqueCirculaire(int dispo, int occupe, int total) const;
    QPixmap  dessinerGraphiqueCapacites(const QMap<QString, int> &parCapacite) const;
    void     mettreAJourTableauDeBordBas();

    /* Validation, disponibilité et accès aux données de salle */
    void                 viderFormulaireSalle();
    void                 calculerDisponibiliteAutomatique(Salle &s) const;
    void                 enrichirMetadonneesSQL(Salle &s) const;
    ResultatValidation   validerSaisieSalle(const Salle &s, const QString &typeAutre) const;
    int                  compterSallesSurEtage(const QString &bloc, int etage, qint64 idExclu = -1) const;
    void                 focusChampFautif(int champFautif);
    std::optional<Salle> chargerSalle(qint64 idSalle) const;
    bool                 nomSalleExiste(const QString &nom, qint64 idExclu = -1) const;
    QStringList          typesSalleDisponibles() const;
    QVector<Salle>       chargerSallesSelectionnees(const QVector<qint64> &ids) const;
    QVector<qint64>      idsSallesAffichees() const;

    /* Persistance SQL de l'historique et des affectations de salles */
    bool                           enregistrerHistoriqueSQL(qint64 idSalle, const QString &categorie,
                                  const QString &detail,
                                  const QString &engagement = QString()) const;
    QVector<EntreeHistoriqueSalle> chargerHistoriqueSQL(qint64 idSalle) const;
    int                            compterHistoriqueSQL(qint64 idSalle) const;
    bool                           aChevauchementAffectationSQL(qint64 idSalle, const QDate &dDeb,
                                      int duree, QDate *conflitDebut = nullptr,
                                      QDate *conflitFin = nullptr) const;
    bool                           upsertAffectationActiveSQL(qint64 idSalle, const QDate &dDeb, int duree,
                                    int effectif, const QString &projet,
                                    const QString &employesCsv) const;
    bool                           supprimerAffectationsSQL(qint64 idSalle) const;

    /* Génération de messages officiels, rapports et export PDF */
    QString genererMessageAutoConsultation(const Salle &s) const;
    QString genererMessageAutoAffectation(const Salle &s, const QDate &dDeb,
                                          const QDate &dFin, int duree,
                                          int effectif, const QString &projet) const;
    QString genererRemarqueAuto(const Salle &s) const;
    QString genererEngagementAdmin(const Salle &s) const;
    QString genererMessageAdministratif(const Salle &s, const QString &contexte) const;
    void    exporterHistoriqueSallePDF(qint64 idSalle, const QString &nomSalle,
                                    const QString &syntheseCorps,
                                    const QVector<EntreeHistoriqueSalle> &entries,
                                    QWidget *parentDlg);

    bool affecterSalleSpecifique(const Salle &s, const QDate &dDeb, int duree,
                                 int effectif, const QString &projet,
                                 QWidget *parentDlg, QString *messageSortie = nullptr,
                                 const QStringList &employes = QStringList());

    /* Fonctions internes du module SMART ROOM (Série, comptage, état, Oracle, UI) */
    void    initialiserSmartRoom();
    void    mettreAJourIndicateurNavigationArduino();
    void    tenterConnexionSerieAuto(const QString &portForce = QString());
    void    envoyerCommandeSerie(const QString &cmd);
    void    traiterLigneSerieRecue(const QString &ligne);
    QString calculerEtatSalle(int presents, int capacite) const;
    QString etatVersProtocole(const QString &etatAffichage) const;
    bool    mettreAJourCompteurEtEtatOracle(qint64 idSalle, int nouveauPresents, const QString &nouvelEtat);
    void    traiterEvenementPassage(const QString &typeEvt);
    void    executerReinitialisationSmartRoom(bool depuisBoutonPhysique);
    void    executerArretSmartRoom();
    void    actualiserAffichageSmartRoom();
    void    peuplerComboSallesSmartRoom();
    void    peuplerComboPortsSmartRoom();
    void    ajouterLogSmartRoom(const QString &badge, const QString &message, const QString &couleurHex);

    /* Centralisation du journal et de l'affichage des erreurs SQL */
    void signalerErreurSQL(const QString &contexte, const QSqlError &err,
                           QWidget *parent = nullptr) const;
};

#endif // SALLE_H