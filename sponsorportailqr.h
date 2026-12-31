#ifndef SPONSORPORTAILQR_H
#define SPONSORPORTAILQR_H

#include <QImage>
#include <QList>
#include <QObject>
#include <QPair>
#include <QTcpServer>

struct CritereBudgetQR {
    double budgetMin = 0.0;
    double budgetMax = 0.0; // 0 = sans plafond
    int scoreMin = 50;      // Score minimal pour être considéré "Bon Sponsor"
    QString packFiltre;     // "", "Gold", "Silver", "Bronze"
    bool actifsSeulement = true;
};

struct BonSponsorItem {
    QString id;
    QString nom;
    QString contact;
    QString statut;
    QString typeSponsor;
    double budgetDt = 0.0;
    int score = 0;          // 0 à 100
    QString badge;          // "VIP", "GOLD", "SILVER", "BRONZE"
    QString packRecommande;
    QString recommandation;
    QString rfidUid;
    QString dateSortie;
};

struct ResultatMixBudget {
    QList<BonSponsorItem> selection;
    double budgetAtteint = 0.0;
    double budgetObjectif = 0.0;
    int scoreMoyen = 0;
};

struct InterfaceIpOption {
    QString ip;
    QString label;
    bool estWifiOuLan = false;
};

class SponsorPortailQR : public QObject
{
    Q_OBJECT
public:
    explicit SponsorPortailQR(QObject *parent = nullptr);

    bool demarrerServeur(quint16 port = 8080);
    quint16 portActif() const { return m_port; }
    bool serveurActif() const;

    void definirIpManuelle(const QString &ip);
    QString ipActive() const;
    static QList<InterfaceIpOption> listerIpsDisponibles();

    QString urlBonsSponsors(const CritereBudgetQR &criteres = CritereBudgetQR()) const;
    QString urlVerificationContrat(const QString &hashSha256) const;
    QString urlPassSponsor(const QString &idSponsor) const;

    static QList<BonSponsorItem> chargerBonsSponsors(const CritereBudgetQR &criteres = CritereBudgetQR(),
                                                     QString *erreurSqlOut = nullptr);
    static ResultatMixBudget optimiserMixPourBudgetCible(double budgetObjectif,
                                                           int scoreMin = 50);
    static QString genererTexteHorsLigne(const CritereBudgetQR &criteres = CritereBudgetQR(),
                                         int topN = 5);
    static QImage genererQRCodeImage(const QString &contenu, int taillePixels = 280);

private slots:
    void surNouvelleConnexion();

private:
    QTcpServer *m_serveur = nullptr;
    quint16 m_port = 8080;
    QString m_ipManuelle;

    static QString trouverIpLocale();
    QByteArray construirePageHtmlBonsSponsors(const CritereBudgetQR &criteres) const;
    QByteArray construirePageHtmlVerification(const QString &hash) const;
    QByteArray construirePageHtmlPassSponsor(const QString &idSponsor) const;
};

#endif // SPONSORPORTAILQR_H
