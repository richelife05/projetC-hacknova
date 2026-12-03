#ifndef SALLE_H
#define SALLE_H

#include <QMainWindow>
#include <QSqlError>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QPixmap>
#include <QSet>
#include <QMap>
#include <QTimer>
#include <QDate>
#include <QDateTime>
#include <QComboBox>
#include <QLabel>
#include <QFrame>
#include <QEvent>
#include <optional>

QT_BEGIN_NAMESPACE
namespace Ui { class salle; }
QT_END_NAMESPACE

// ==============================================================================
// CONSTANTES METIER - LIMITES D'ETAGES ET DE SALLES PAR ETAGE
// ==============================================================================
namespace LimitesSalle {
constexpr int ETAGES_MAX       = 3;
constexpr int SALLES_PAR_ETAGE = 15;
}

// ==============================================================================
// MODELES DE DONNEES - MODULE SALLE
// ==============================================================================

// Represente une periode d'occupation / reservation associee a une salle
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

// Represente une entree dans le journal d'historique d'une salle
struct EntreeHistoriqueSalle
{
    qint64    idHistorique = 0;
    QDateTime dateHeure;
    QString   categorie;
    QString   detail;
    QString   engagement;
};

// Represente une salle complete avec metadonnees et disponibilite calculee
struct Salle
{
    qint64    id           = 0;
    QString   nom;
    int       capacite     = 0;
    QString   type;
    QString   disponibilite;
    QString   bloc;
    int       etage        = 1;
    int       numeroSalle  = 1;

    QDate       dateDebut;
    int         dureeJours   = 0;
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

// Resultat de validation des champs d'une salle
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

// Criteres de filtrage et de tri SQL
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

// Options d'exportation PDF du tableau des salles
struct OptionsExportPDF
{
    enum Portee { ToutesLesDonnees, ResultatsFiltres, SelectionSeule };
    Portee  portee           = ToutesLesDonnees;
    QString titre            = "Liste des salles HACKNOVA";
    QString sousTitre        = "Rapport genere automatiquement";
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

// ==============================================================================
// CLASSE PRINCIPALE - GESTION DES SALLES
// ==============================================================================
class salle : public QMainWindow
{
    Q_OBJECT

public:
    explicit salle(QWidget *parent = nullptr);
    ~salle() override;

    // Helpers de style visuel partages
    static QString styleBouton(const QString &couleur, const QString &hover,
                               const QString &texte = "color:#FFFFFF;");
    static QString styleCarte();
    static QString styleChamp();
    static QString styleTitreSection();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    // --- Navigation & authentification ---
    void allerPage(int index);
    void goLogin();
    void goSalles();
    void onConnexion();
    void onNotifications();
    void onProfil();
    void onDeconnexion();
    void onEnvoyerQuestion();

    // --- Recherche & tri ---
    void onRechercherSalle();
    void onRechercheDynamiqueSalle();
    void onTriRapideChange();

    // --- Formulaire & cycle de vie CRUD ---
    void rafraichirSallesEtStats();
    void onAnnulerSalle();
    void onAjouterSalle();
    void onChoixDisponibiliteFormChange(int index);
    void ouvrirModificationSalle(qint64 idSalle);
    void ouvrirSuppressionSalle(qint64 idSalle, const QString &nomSalle);
    void ouvrirConsultationSalle(qint64 idSalle);

    // --- Historique, affectation & export PDF ---
    void ouvrirHistoriqueSalle(qint64 idSalle);
    void ouvrirCentreHistoriqueSalles();
    void ouvrirEspaceMetierAffectation();
    void ouvrirDialogueExport();

private:
    Ui::salle *ui;

    // Temporisateur de recherche dynamique (anti-rebond)
    QTimer *m_debounceRechercheSalle = nullptr;

    // Selecteurs liste deroulante pour Etage (1..3) et Numero (1..15)
    QComboBox *m_comboEtageForm  = nullptr;
    QComboBox *m_comboNumeroForm = nullptr;
    int        m_dernierIndexDispoForm = 0;

    // Controles dynamiques de la page Salles
    QComboBox   *m_comboChampTri        = nullptr;
    QComboBox   *m_comboSensTri         = nullptr;
    QPushButton *m_btnHistoriqueGlobal  = nullptr;
    QPushButton *m_btnMetierAffectation = nullptr;
    QLabel      *m_lblStatsResume       = nullptr;
    QLabel      *m_lblCamembertStats    = nullptr;
    QLabel      *m_lblBarVerticale      = nullptr;
    QFrame      *m_frameBottomDashboard = nullptr;
    QLabel      *m_lblDashTotal         = nullptr;
    QLabel      *m_lblDashDispo         = nullptr;
    QLabel      *m_lblDashOccupe        = nullptr;
    QLabel      *m_lblDashTaux          = nullptr;
    QLabel      *m_lblDashMaj           = nullptr;

    // Info-bulle / navigation flottante au survol du graphique circulaire
    QFrame *m_navFlottanteStats = nullptr;
    QLabel *m_lblNavFlottante   = nullptr;
    int     m_statsTotal        = 0;
    int     m_statsDispo        = 0;
    int     m_statsOccupe       = 0;
    int     m_statsCapTotale    = 0;

    CriteresTri m_triCourant;

    // --- Fonctions d'initialisation & mise en page ---
    void appliquerThemeSombre();
    void connecterLogin();
    void connecterNavigation();
    void connecterChatbot();
    void connecterActions();
    void organiserPageSalles();
    void configurerSelecteursEtageEtNumero();
    void mettreAJourNavFlottanteStats(const QPoint &posDansCamembert);

    // --- Fonctions de requetage, recherche, tri & filtrage SQL ---
    QString        clauseOrderBySecurisee(const CriteresTri &c) const;
    QVector<Salle> chargerSallesFiltrees(const CriteresTri &c) const;
    QVector<Salle> rechercherSallesSQL(const QString &terme, const CriteresTri &tri) const;

    // --- Fonctions d'affichage, tableau & statistiques ---
    void     remplirTableSalles();
    void     viderTableSalles();
    void     insererLigneSalle(int row, const Salle &s);
    QWidget *creerWidgetDisponibilite(bool disponible);
    QWidget *creerWidgetActions(qint64 idSalle, const QString &nomSalle);
    void     dessinerStatistiquesSalles();
    QPixmap  dessinerGraphiqueCirculaire(int dispo, int occupe, int total) const;
    QPixmap  dessinerGraphiqueCapacites(const QMap<QString, int> &parCapacite) const;
    void     mettreAJourTableauDeBordBas();

    // --- Fonctions de validation, etat & lecture base SQL ---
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

    // --- Fonctions d'historique SQL & export PDF ---
    bool                         enregistrerHistoriqueSQL(qint64 idSalle, const QString &categorie,
                                  const QString &detail,
                                  const QString &engagement = QString()) const;
    QVector<EntreeHistoriqueSalle> chargerHistoriqueSQL(qint64 idSalle) const;
    int                          compterHistoriqueSQL(qint64 idSalle) const;
    bool                         aChevauchementAffectationSQL(qint64 idSalle, const QDate &dDeb,
                                      int duree, QDate *conflitDebut = nullptr,
                                      QDate *conflitFin = nullptr) const;
    bool                         upsertAffectationActiveSQL(qint64 idSalle, const QDate &dDeb, int duree,
                                    int effectif, const QString &projet,
                                    const QString &employesCsv) const;
    bool                         supprimerAffectationsSQL(qint64 idSalle) const;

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

    // --- Fonction d'affectation SQL ---
    bool affecterSalleSpecifique(const Salle &s, const QDate &dDeb, int duree,
                                 int effectif, const QString &projet,
                                 QWidget *parentDlg, QString *messageSortie = nullptr,
                                 const QStringList &employes = QStringList());

    // --- Gestion d'erreurs SQL ---
    void signalerErreurSQL(const QString &contexte, const QSqlError &err,
                           QWidget *parent = nullptr) const;
};

#endif // SALLE_H