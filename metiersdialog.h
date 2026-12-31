#ifndef METIERSDIALOG_H
#define METIERSDIALOG_H

#include "sponsor.h"
#include "sponsorportailqr.h"
#include <QDialog>
#include <QList>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QSpinBox;
class QTableWidget;
class SignatureWidget;

class MetiersDialog : public QDialog
{
    Q_OBJECT
public:
    explicit MetiersDialog(int budgetInitial = 2500, QWidget *parent = nullptr);

public slots:
    void rafraichirDonnees();

private slots:
    void surIpChangee(int index);
    void mettreAJourPortailQR();
    void afficherQRHorsLigne();
    void copierUrlQR();
    void ouvrirPortailNavigateur();
    void calculerMixBudgetCible();

    void surSponsorContratChange(int index);
    void afficherQRPassSponsor();
    void genererContratPDF();
    void afficherQRContratSelectionne();

private:
    SponsorPortailQR *m_portailQR = nullptr;

    // Onglet 1 : QR Bons Sponsors & Bon Budget
    QComboBox *m_comboIp = nullptr;
    QSpinBox *m_spinBudgetMin = nullptr;
    QSpinBox *m_spinBudgetMax = nullptr;
    QSpinBox *m_spinScoreMin = nullptr;
    QComboBox *m_comboPackFiltre = nullptr;
    QCheckBox *m_chkActifsSeulement = nullptr;
    QLabel *m_labelResumeBudget = nullptr;
    QTableWidget *m_tableBonsSponsors = nullptr;
    QLabel *m_labelQR = nullptr;
    QLabel *m_labelInfoQR = nullptr;
    QString m_urlCourante;

    // Optimiseur de budget cible
    QSpinBox *m_spinObjectifBudget = nullptr;
    QLabel *m_labelResultatMix = nullptr;

    // Onglet 2 : Pass Hybride RFID + Contrat Scellé SHA-256
    QComboBox *m_comboSponsors = nullptr;
    QDoubleSpinBox *m_spinMontantContrat = nullptr;
    QLabel *m_labelInfosRfidSponsor = nullptr;
    QLabel *m_labelQRPass = nullptr;
    QLabel *m_labelInfoQRPass = nullptr;
    SignatureWidget *m_signaturePad = nullptr;
    QTableWidget *m_tableContrats = nullptr;

    QList<SponsorRecord> m_sponsors;

    CritereBudgetQR lireCriteresActuels() const;
    void chargerInterfacesIp();
    void chargerSponsorsDepuisSQL();
    void chargerContratsDepuisSQL();
};

#endif // METIERSDIALOG_H
