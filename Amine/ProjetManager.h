#ifndef PROJETMANAGER_H
#define PROJETMANAGER_H
#include "ProjetDAO.h"
class ProjetManager
{
public:
    bool initialiser();
    QString erreur() const;
    bool ajouter(const Projet &p);
    bool modifier(const Projet &p);
    bool supprimer(const QString &id);
    QList<Projet> lister(const QString &recherche=QString(), const QString &tri=QString());
    QString verifier(const Projet &p, const QString &idIgnore=QString());
    QStringList alertes(const QList<Projet> &projets) const;
private:
    bool valider(const Projet &p, const QString &idIgnore, bool creation);
    bool transitionStatutValide(const QString &ancien, const QString &nouveau) const;
    ProjetDAO dao;
    QString m_erreur;
};
#endif
