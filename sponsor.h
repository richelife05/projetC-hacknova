#ifndef SPONSOR_H
#define SPONSOR_H

#include <QString>
#include <QSqlQuery>
#include <QSqlError>
#include <QList>
#include <QMap>
#include <QDebug>

struct SponsorRecord {
    QString id;
    QString nomEntreprise;
    QString contact;
    QString statut;
    QString typeSponsor;
    double budgetDt = 0.0;
    QString heureSortie;
    QString rfidUid;
    QString dateSortie;
};

struct SponsorInsight {
    int scoreFiabilite = 0;
    QString priorite;
    QString recommandationAction;
    bool risqueDoublon = false;
};

class SponsorManager {
private:
    QString idSponsor;
    QString nomEntreprise;
    QString contact;
    QString statut;
    QString typeSponsor;
    double budgetDt = 0.0;

public:
    SponsorManager() = default;
    SponsorManager(const QString &id,
                   const QString &nomEntreprise,
                   const QString &contact,
                   const QString &statut,
                   const QString &typeSponsor,
                   double budgetDt = 0.0);

    bool ajouter();
    bool modifier();
    bool supprimer(const QString &id);

    bool initialiserColonnesRfid();
    bool initialiserColonnesMetiers();
    bool affecterCarteRfid(const QString &id, const QString &uid);
    QString trouverSponsorParRfid(const QString &uid);
    bool enregistrerDateSortie(const QString &id, const QString &dateHeure);
    bool enregistrerHeureSortie(const QString &id, const QString &heure);

    QList<SponsorRecord> lister(const QString &filtre = "", bool trier = false);
    QString genererProchainId();
    QMap<QString, int> statistiquesParType();

    SponsorInsight analyserSponsor(const SponsorRecord &rec,
                                   const QList<SponsorRecord> &tousLesSponsors) const;

    static double budgetParDefautPourType(const QString &typeSponsor);
    static QString packPourBudget(int budgetDt);
    bool exporterContratPdf(const QString &cheminFichier,
                            const SponsorRecord &sponsor,
                            int budgetDt,
                            const QString &packRecommande) const;
};

#endif // SPONSOR_H
