#ifndef CHATBOTMANAGER_H
#define CHATBOTMANAGER_H

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>
#include "CalendrierManager.h"
#include "Projet.h"

// Métier "Chatbot" : assistant de gestion de projets en langage naturel (français).
// Fonctionne hors ligne : il comprend la question par mots-clés, interroge la liste
// de projets fournie et réutilise le calendrier intelligent pour les priorités.
class ChatbotManager
{
public:
    QString repondre(const QString &question, const QList<Projet> &projets,
                     const QDate &today = QDate::currentDate());
    QString messageBienvenue(const QList<Projet> &projets, const QDate &today = QDate::currentDate()) const;
    QStringList suggestions() const;
    void reinitialiserContexte();

private:
    struct Filtre {
        QString categorie, statut, equipe;
        bool vide() const { return categorie.isEmpty() && statut.isEmpty() && equipe.isEmpty(); }
    };

    int trouverProjet(const QString &texteNormalise, const QList<Projet> &projets) const;
    Filtre extraireFiltre(const QString &padded, const QList<Projet> &projets) const;
    QList<Projet> appliquer(const Filtre &f, const QList<Projet> &projets) const;

    QString reponseProjet(const Projet &p, const QString &padded, const QDate &today) const;
    QString listeProjets(const QString &titre, const QList<Projet> &projets, const QDate &today) const;
    QString echeances(const QList<Projet> &projets, const QString &padded, const QDate &today) const;
    QString statistiques(const QList<Projet> &projets, const QDate &today) const;
    QString aide() const;

    CalendrierManager m_cal;
    QString m_dernierProjetId;
};

#endif
