#ifndef CALENDRIERMANAGER_H
#define CALENDRIERMANAGER_H

#include <QDate>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include "Projet.h"

// Niveaux d'urgence : l'ordre est important (Retard est le plus grave).
enum class Urgence { Termine = 0, Normale, Surveillance, Critique, Retard };

// Étape conseillée dans le calendrier d'un projet.
struct Jalon {
    QDate date;
    QString titre;
    QString projetNom;
};

// Projet + score de priorité calculé automatiquement.
struct ProjetPriorite {
    Projet projet;
    int score = 0;
    int joursRestants = 0;
    Urgence urgence = Urgence::Normale;
    QString raison;
};

// Métier "Calendrier intelligent" : aucune dépendance à Oracle ni à l'interface.
// Toutes les méthodes travaillent sur une liste de projets déjà chargée.
class CalendrierManager
{
public:
    static Urgence urgence(const Projet &p, const QDate &today = QDate::currentDate());
    static QString libelleUrgence(Urgence u);
    static QString couleurUrgence(Urgence u);
    static int score(const Projet &p, const QDate &today = QDate::currentDate());

    static bool estJourOuvre(const QDate &d);              // lundi–vendredi
    static QDate jourOuvrePrecedent(const QDate &d);
    static QDate jourOuvreSuivant(const QDate &d);
    static QString nomJour(const QDate &d);                // « lundi », « mardi »…

    // Projets actifs (non terminés) triés du plus prioritaire au moins prioritaire.
    QList<ProjetPriorite> prioriser(const QList<Projet> &projets,
                                    const QDate &today = QDate::currentDate()) const;

    // Plan inversé : étapes conseillées entre aujourd'hui et la deadline.
    QList<Jalon> jalons(const Projet &p, const QDate &today = QDate::currentDate()) const;

    // Surcharges, deadlines en week-end, équipes avec deadlines trop proches.
    QStringList conflits(const QList<Projet> &projets,
                         const QDate &today = QDate::currentDate()) const;

    // Date ouvrée la plus proche de « souhaitee » qui n'est pas déjà chargée.
    QDate prochaineDateLibre(const QList<Projet> &projets, const QDate &souhaitee,
                             const QDate &today = QDate::currentDate(),
                             int capaciteParJour = 2) const;

    // Conseils lisibles (priorités, conflits, dossiers à compléter, semaine chargée).
    QStringList recommandations(const QList<Projet> &projets,
                                const QDate &today = QDate::currentDate()) const;

    // Fichier iCalendar (.ics) importable dans Google Calendar / Outlook.
    QString exporterIcs(const QList<Projet> &projets, bool avecJalons,
                        const QDate &today = QDate::currentDate()) const;
};

#endif
