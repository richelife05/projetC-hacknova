#include "CalendrierManager.h"

#include <QDateTime>
#include <QLocale>
#include <algorithm>

namespace {
const QString TERMINE = QStringLiteral("Terminé");
const QString PREPARATION = QStringLiteral("En préparation");
const QString ATTENTE = QStringLiteral("En attente");

bool actif(const Projet &p) { return p.statut() != TERMINE && p.deadline().isValid(); }
QString fmt(const QDate &d) { return d.toString("dd/MM/yyyy"); }

QString escIcs(QString s)
{
    s.replace("\\", "\\\\");
    s.replace(";", "\\;");
    s.replace(",", "\\,");
    s.replace("\r", "");
    s.replace("\n", "\\n");
    return s;
}
}

// ---------------------------------------------------------------- Urgence / score

Urgence CalendrierManager::urgence(const Projet &p, const QDate &today)
{
    if (p.statut() == TERMINE) return Urgence::Termine;
    if (!p.deadline().isValid()) return Urgence::Normale;
    const int d = today.daysTo(p.deadline());
    if (d < 0) return Urgence::Retard;
    if (d <= 3) return Urgence::Critique;
    if (d <= 7) return Urgence::Surveillance;
    return Urgence::Normale;
}

QString CalendrierManager::libelleUrgence(Urgence u)
{
    switch (u) {
    case Urgence::Retard: return QStringLiteral("En retard");
    case Urgence::Critique: return QStringLiteral("Critique (≤ 3 jours)");
    case Urgence::Surveillance: return QStringLiteral("À surveiller (≤ 7 jours)");
    case Urgence::Normale: return QStringLiteral("Dans les temps");
    case Urgence::Termine: return QStringLiteral("Terminé");
    }
    return QString();
}

QString CalendrierManager::couleurUrgence(Urgence u)
{
    switch (u) {
    case Urgence::Retard: return QStringLiteral("#B91C1C");
    case Urgence::Critique: return QStringLiteral("#EA580C");
    case Urgence::Surveillance: return QStringLiteral("#CA8A04");
    case Urgence::Normale: return QStringLiteral("#15803D");
    case Urgence::Termine: return QStringLiteral("#475569");
    }
    return QStringLiteral("#475569");
}

int CalendrierManager::score(const Projet &p, const QDate &today)
{
    if (p.statut() == TERMINE) return 0;
    if (!p.deadline().isValid()) return 25;
    const int d = today.daysTo(p.deadline());
    int s;
    if (d < 0) s = 100 + std::min(-d, 30);
    else if (d == 0) s = 90;
    else if (d == 1) s = 80;
    else if (d <= 3) s = 60;
    else if (d <= 7) s = 40;
    else if (d <= 14) s = 20;
    else s = 5;
    if (!p.estComplet()) s += 15;
    if (p.statut() == PREPARATION && d <= 7) s += 15;
    if (p.statut() == ATTENTE && d <= 7) s += 10;
    return s;
}

// ---------------------------------------------------------------- Jours ouvrés

bool CalendrierManager::estJourOuvre(const QDate &d)
{
    const int w = d.dayOfWeek();
    return w != Qt::Saturday && w != Qt::Sunday;
}

QDate CalendrierManager::jourOuvrePrecedent(const QDate &d)
{
    QDate r = d;
    while (r.isValid() && !estJourOuvre(r)) r = r.addDays(-1);
    return r;
}

QDate CalendrierManager::jourOuvreSuivant(const QDate &d)
{
    QDate r = d;
    while (r.isValid() && !estJourOuvre(r)) r = r.addDays(1);
    return r;
}

QString CalendrierManager::nomJour(const QDate &d)
{
    return QLocale(QLocale::French).dayName(d.dayOfWeek());
}

// ---------------------------------------------------------------- Priorités

QList<ProjetPriorite> CalendrierManager::prioriser(const QList<Projet> &projets, const QDate &today) const
{
    QList<ProjetPriorite> res;
    for (const Projet &p : projets) {
        if (p.statut() == TERMINE) continue;
        ProjetPriorite pp;
        pp.projet = p;
        pp.score = score(p, today);
        pp.urgence = urgence(p, today);
        pp.joursRestants = p.deadline().isValid() ? today.daysTo(p.deadline()) : 9999;

        QStringList raisons;
        if (p.deadline().isValid()) {
            if (pp.joursRestants < 0) raisons << QString("en retard de %1 jour(s)").arg(-pp.joursRestants);
            else if (pp.joursRestants == 0) raisons << QStringLiteral("échéance aujourd'hui");
            else if (pp.joursRestants == 1) raisons << QStringLiteral("échéance demain");
            else raisons << QString("échéance dans %1 jours").arg(pp.joursRestants);
        } else {
            raisons << QStringLiteral("aucune date limite");
        }
        if (!p.estComplet()) raisons << QStringLiteral("dossier incomplet");
        if (p.statut() == PREPARATION && pp.joursRestants <= 7) raisons << QStringLiteral("toujours en préparation");
        if (p.statut() == ATTENTE && pp.joursRestants <= 7) raisons << QStringLiteral("bloqué en attente");
        pp.raison = raisons.join(", ");
        res.append(pp);
    }
    std::stable_sort(res.begin(), res.end(), [](const ProjetPriorite &a, const ProjetPriorite &b) {
        if (a.score != b.score) return a.score > b.score;
        return a.joursRestants < b.joursRestants;
    });
    return res;
}

// ---------------------------------------------------------------- Jalons

QList<Jalon> CalendrierManager::jalons(const Projet &p, const QDate &today) const
{
    QList<Jalon> res;
    if (!actif(p)) return res;
    const QDate dl = p.deadline();
    const int total = today.daysTo(dl);

    auto add = [&](const QDate &d, const QString &titre) {
        if (d.isValid() && d >= today) res.append(Jalon{d, titre, p.nom()});
    };

    if (total < 0) {
        add(today, QStringLiteral("Plan de rattrapage : renégocier la date ou livrer une version minimale"));
        add(jourOuvreSuivant(today.addDays(2)), QStringLiteral("Livraison de la version minimale"));
    } else {
        if (p.statut() == PREPARATION && total <= 14)
            add(today, QStringLiteral("Démarrer le projet (passer le statut à « En cours »)"));
        if (!p.estComplet()) {
            QDate d = jourOuvreSuivant(today.addDays(1));
            if (d > dl) d = dl;
            add(d, QStringLiteral("Compléter les informations manquantes (documentation, code, démo)"));
        }
        if (total >= 6)
            add(jourOuvrePrecedent(today.addDays(total / 2)), QStringLiteral("Point d'avancement avec l'équipe"));
        if (total >= 4)
            add(jourOuvrePrecedent(dl.addDays(-std::max(3, total / 4))), QStringLiteral("Gel du code : plus de nouvelles fonctionnalités"));
        if (total >= 3)
            add(jourOuvrePrecedent(dl.addDays(-2)), QStringLiteral("Documentation et liens finalisés"));
        if (total >= 1)
            add(jourOuvrePrecedent(dl.addDays(-1)), QStringLiteral("Répétition de la démonstration"));
        add(dl, QStringLiteral("Livraison du projet"));
    }
    std::stable_sort(res.begin(), res.end(), [](const Jalon &a, const Jalon &b) { return a.date < b.date; });
    return res;
}

// ---------------------------------------------------------------- Conflits

QStringList CalendrierManager::conflits(const QList<Projet> &projets, const QDate &today) const
{
    QStringList res;
    QMap<QDate, QStringList> parJour;
    QMap<QString, QList<Projet>> parEquipe;
    QList<Projet> futurs;

    for (const Projet &p : projets) {
        if (!actif(p) || p.deadline() < today) continue;
        futurs.append(p);
        parJour[p.deadline()].append(p.nom());
        parEquipe[p.equipe().trimmed().toLower()].append(p);
    }

    for (auto it = parJour.cbegin(); it != parJour.cend(); ++it) {
        if (it.value().size() >= 3)
            res << QString("Surcharge le %1 (%2) : %3 échéances le même jour (%4)")
                       .arg(fmt(it.key()), nomJour(it.key())).arg(it.value().size()).arg(it.value().join(", "));
    }

    QStringList weekend;
    for (const Projet &p : futurs) {
        if (!estJourOuvre(p.deadline()))
            weekend << QString("%1 (%2 %3, livrer dès le %4)")
                           .arg(p.nom(), nomJour(p.deadline()), p.deadline().toString("dd/MM"),
                                jourOuvrePrecedent(p.deadline()).toString("dd/MM"));
    }
    if (!weekend.isEmpty())
        res << QString("%1 échéance(s) un week-end (jour non ouvré) : %2.").arg(weekend.size()).arg(weekend.join(" ; "));

    for (auto it = parEquipe.begin(); it != parEquipe.end(); ++it) {
        QList<Projet> &liste = it.value();
        std::sort(liste.begin(), liste.end(), [](const Projet &a, const Projet &b) { return a.deadline() < b.deadline(); });
        for (int i = 0; i + 1 < liste.size(); ++i) {
            if (liste[i].deadline().daysTo(liste[i + 1].deadline()) <= 2)
                res << QString("Équipe « %1 » : « %2 » (%3) et « %4 » (%5) sont à moins de 2 jours d'intervalle.")
                           .arg(liste[i].equipe().trimmed(), liste[i].nom(), fmt(liste[i].deadline()),
                                liste[i + 1].nom(), fmt(liste[i + 1].deadline()));
        }
    }
    return res;
}

// ---------------------------------------------------------------- Date libre

QDate CalendrierManager::prochaineDateLibre(const QList<Projet> &projets, const QDate &souhaitee,
                                            const QDate &today, int capaciteParJour) const
{
    QMap<QDate, int> charge;
    for (const Projet &p : projets)
        if (actif(p)) charge[p.deadline()]++;

    for (int k = 0; k <= 60; ++k) {
        for (int sens : {1, -1}) {
            if (k == 0 && sens == -1) continue;
            const QDate d = souhaitee.addDays(sens * k);
            if (d < today || !estJourOuvre(d)) continue;
            if (charge.value(d, 0) < capaciteParJour) return d;
        }
    }
    return QDate();
}

// ---------------------------------------------------------------- Recommandations

QStringList CalendrierManager::recommandations(const QList<Projet> &projets, const QDate &today) const
{
    QStringList res;
    const QList<ProjetPriorite> prio = prioriser(projets, today);
    if (prio.isEmpty()) {
        res << QStringLiteral("Aucun projet actif : rien à planifier pour le moment.");
        return res;
    }

    for (int i = 0; i < std::min<int>(3, prio.size()); ++i) {
        const ProjetPriorite &pp = prio[i];
        res << QString("Priorité n°%1 : %2 (équipe %3) — %4.")
                   .arg(i + 1).arg(pp.projet.nom(), pp.projet.equipe(), pp.raison);
    }

    for (const QString &c : conflits(projets, today)) res << c;

    int cetteSemaine = 0;
    for (const ProjetPriorite &pp : prio)
        if (pp.joursRestants >= 0 && pp.joursRestants <= 7) ++cetteSemaine;
    if (cetteSemaine >= 3)
        res << QString("Semaine chargée : %1 échéances dans les 7 prochains jours. Étalez le travail dès aujourd'hui.").arg(cetteSemaine);

    for (const ProjetPriorite &pp : prio) {
        if (!pp.projet.estComplet() && pp.joursRestants <= 7)
            res << QString("%1 : %2 avant la deadline.").arg(pp.projet.nom(), pp.projet.verifier());
    }

    if (prio.first().urgence <= Urgence::Normale)
        res << QStringLiteral("Aucune urgence : tous les projets actifs ont une bonne marge.");
    return res;
}

// ---------------------------------------------------------------- Export .ics

QString CalendrierManager::exporterIcs(const QList<Projet> &projets, bool avecJalons, const QDate &today) const
{
    QStringList l;
    l << "BEGIN:VCALENDAR" << "VERSION:2.0" << "PRODID:-//HackNova//Calendrier intelligent//FR"
      << "CALSCALE:GREGORIAN" << "METHOD:PUBLISH";
    const QString stamp = QDateTime::currentDateTimeUtc().toString("yyyyMMdd'T'HHmmss'Z'");

    auto evenement = [&](const QString &uid, const QDate &d, const QString &resume,
                         const QString &description, bool alarme) {
        l << "BEGIN:VEVENT" << "UID:" + uid << "DTSTAMP:" + stamp
          << "DTSTART;VALUE=DATE:" + d.toString("yyyyMMdd")
          << "DTEND;VALUE=DATE:" + d.addDays(1).toString("yyyyMMdd")
          << "SUMMARY:" + escIcs(resume) << "DESCRIPTION:" + escIcs(description);
        if (alarme)
            l << "BEGIN:VALARM" << "ACTION:DISPLAY" << "DESCRIPTION:" + escIcs(resume) << "TRIGGER:-P1D" << "END:VALARM";
        l << "END:VEVENT";
    };

    for (const Projet &p : projets) {
        if (!p.deadline().isValid()) continue;
        const QString infos = QString("Projet : %1\nCatégorie : %2\nStatut : %3\nÉquipe : %4")
                                  .arg(p.nom(), p.categorie(), p.statut(), p.equipe());
        evenement(QString("hacknova-%1-deadline@hacknova.local").arg(p.id()), p.deadline(),
                  "Deadline : " + p.nom(), infos, p.statut() != TERMINE);
        if (!avecJalons) continue;
        int n = 0;
        for (const Jalon &j : jalons(p, today))
            if (j.titre != "Livraison du projet")
                evenement(QString("hacknova-%1-jalon%2@hacknova.local").arg(p.id()).arg(++n), j.date,
                          j.titre + " — " + p.nom(), infos, false);
    }
    l << "END:VCALENDAR";
    return l.join("\r\n") + "\r\n";
}
