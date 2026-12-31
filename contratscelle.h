#ifndef CONTRATSCELLE_H
#define CONTRATSCELLE_H

#include "sponsor.h"
#include <QImage>
#include <QList>
#include <QString>

class SponsorPortailQR;

struct ContratScelleInfo {
    QString hashSha256;
    QString idSponsor;
    QString nomEntreprise;
    double montant = 0.0;
    QString typeSponsor;
    QString rfidUid;
    QString dateSignature;
    QString statutSceau;
};

class ContratScelle
{
public:
    static bool scellerEtExporterPDF(const SponsorRecord &sponsor,
                                     double montantEngagement,
                                     const QImage &signature,
                                     const SponsorPortailQR &portail,
                                     const QString &cheminPdf,
                                     QString &hashGenereOut,
                                     QString *erreurSqlOut = nullptr);

    static QList<ContratScelleInfo> listerContrats(QString *erreurSqlOut = nullptr);
};

#endif // CONTRATSCELLE_H
