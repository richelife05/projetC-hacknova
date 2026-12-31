#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "sponsor.h"
#include <QList>
#include <QMainWindow>

class ArduinoLink;
class CustomChart;
class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTableWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

private slots:
    void chargerSponsors();
    void basculerTri();
    void exporterListeCsv();

    void soumettreFormulaire();
    void annulerEdition();
    void chargerSponsorPourEdition(int row);
    void supprimerSponsorLigne(int row);

    void mettreAJourPackRecommande(int budgetDt);
    void genererContratSmartPack();

    void rafraichirPortsArduino();
    void basculerConnexionArduino();
    void activerModeAffectationRfid();
    void surMessageArduino(const QString &ligne);
    void surErreurArduino(const QString &msg);

    void ouvrirMetiersInnovants();

private:
    SponsorManager m_manager;
    QList<SponsorRecord> m_sponsors;
    bool m_trier = false;
    QString m_idEnEdition;

    // Barre recherche & Arduino
    QLineEdit *m_editRecherche = nullptr;
    QComboBox *m_comboPorts = nullptr;
    QPushButton *m_btnConnecterArduino = nullptr;
    QPushButton *m_btnAffecterRfid = nullptr;
    QLabel *m_labelStatutArduino = nullptr;
    QTableWidget *m_table = nullptr;

    // Formulaire droite (Ajouter / Modifier un sponsor)
    QLabel *m_labelTitreForm = nullptr;
    QLineEdit *m_editId = nullptr;
    QLineEdit *m_editNom = nullptr;
    QLineEdit *m_editContact = nullptr;
    QComboBox *m_comboType = nullptr;
    QComboBox *m_comboStatut = nullptr;
    QPushButton *m_btnValiderForm = nullptr;

    // Bas gauche : Smart Pack Builder Contrat PDF
    QSpinBox *m_spinBudgetPack = nullptr;
    QLabel *m_labelPackRecommande = nullptr;

    // Bas centre : Dashboard Objectifs Sponsoring
    QLabel *m_labelObjFinancier = nullptr;
    QProgressBar *m_barObjFinancier = nullptr;
    QLabel *m_labelTauxConv = nullptr;
    QProgressBar *m_barTauxConv = nullptr;

    // Bas droite : Statistiques
    CustomChart *m_chart = nullptr;

    // RFID Arduino
    ArduinoLink *m_arduino = nullptr;
    QString m_idEnAttenteRfid;

    void appliquerStyle();
    void mettreAJourDashboard();
    SponsorRecord sponsorSelectionneOuPremier() const;
};

#endif // MAINWINDOW_H
