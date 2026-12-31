#ifndef PROJETDAO_H
#define PROJETDAO_H
#include <QList>
#include <QString>
#include "Projet.h"

class ProjetDAO
{
public:
    bool ouvrir();
    QString derniereErreur() const;
    bool ajouter(const Projet &p);
    bool modifier(const Projet &p);
    bool supprimer(const QString &id);
    QList<Projet> tous(const QString &recherche = QString(), const QString &tri = QString());
    bool existeNom(const QString &nom, const QString &saufId = QString());
private:
    QString m_erreur;
};
#endif
