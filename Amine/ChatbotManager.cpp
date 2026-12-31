#include "ChatbotManager.h"

#include <QMap>
#include <QSet>
#include <algorithm>

namespace {
const QString TERMINE = QStringLiteral("Terminé");

// minuscules, sans accents, ponctuation -> espaces (on garde '/' pour « IA/ML »)
QString norm(const QString &s)
{
    const QString d = s.toLower().normalized(QString::NormalizationForm_D);
    QString out;
    for (const QChar c : d) {
        if (c.category() == QChar::Mark_NonSpacing) continue;
        out += (c.isLetterOrNumber() || c == QLatin1Char('/')) ? c : QLatin1Char(' ');
    }
    return out.simplified();
}

// Mot entier ; une clé finissant par '*' accepte n'importe quelle fin (retard* -> retards).
bool hasAny(const QString &padded, const QStringList &keys)
{
    for (const QString &k : keys) {
        if (k.endsWith('*')) {
            if (padded.contains(" " + k.chopped(1))) return true;
        } else if (padded.contains(" " + k + " ")) {
            return true;
        }
    }
    return false;
}

int levenshtein(const QString &a, const QString &b)
{
    QVector<int> prev(b.size() + 1), cur(b.size() + 1);
    for (int j = 0; j <= b.size(); ++j) prev[j] = j;
    for (int i = 1; i <= a.size(); ++i) {
        cur[0] = i;
        for (int j = 1; j <= b.size(); ++j)
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1)});
        std::swap(prev, cur);
    }
    return prev[b.size()];
}

bool memeMot(const QString &a, const QString &b)
{
    if (a == b) return true;
    return a.size() >= 5 && b.size() >= 5 && levenshtein(a, b) <= 1;
}

const QStringList STOP = {"le", "la", "les", "de", "du", "des", "un", "une", "et", "en", "au", "aux", "a", "l", "d",
                          "projet", "projets", "equipe", "the", "of", "pour", "sur", "dans", "est", "quel", "quelle",
                          "que", "qui", "statut", "deadline", "date", "etat", "ce", "cet", "cette", "son", "sa", "ses"};
// Mots qui désignent une catégorie ou un statut : jamais pris pour un nom de projet.
const QStringList MOTS_FILTRE = {"ia", "ml", "ia/ml", "web", "mobile", "iot", "autre", "autres", "cours", "attente",
                                 "preparation", "termine", "termines", "retard"};

QString fmt(const QDate &d) { return d.toString("dd/MM/yyyy"); }

QString relatif(int jours)
{
    if (jours < 0) return QString("en retard de %1 j").arg(-jours);
    if (jours == 0) return QStringLiteral("aujourd'hui");
    if (jours == 1) return QStringLiteral("demain");
    return QString("dans %1 j").arg(jours);
}

QString ligne(const Projet &p, const QDate &today)
{
    QString fin = p.statut() == TERMINE ? QStringLiteral("terminé")
                  : (p.deadline().isValid() ? relatif(today.daysTo(p.deadline())) : QStringLiteral("sans date"));
    return QString("• %1 [%2 · %3] · équipe %4 · %5 (%6)")
        .arg(p.nom(), p.categorie(), p.statut(), p.equipe(), fmt(p.deadline()), fin);
}
}

// ------------------------------------------------------------------ API publique

void ChatbotManager::reinitialiserContexte() { m_dernierProjetId.clear(); }

QStringList ChatbotManager::suggestions() const
{
    return {"Projets en retard", "Échéances de la semaine", "Quelles sont les priorités ?",
            "Conflits de planning", "Statistiques", "Aide"};
}

QString ChatbotManager::messageBienvenue(const QList<Projet> &projets, const QDate &today) const
{
    int actifs = 0, retard = 0;
    for (const Projet &p : projets) {
        if (p.statut() != TERMINE) ++actifs;
        if (p.estEnRetard()) ++retard;
    }
    Q_UNUSED(today)
    QString s = QStringLiteral("Bonjour, je suis l'assistant HackNova. ");
    if (projets.isEmpty()) s += QStringLiteral("Aucun projet n'est enregistré pour l'instant.");
    else s += QString("Je suis au courant de vos %1 projets : %2 actif(s), %3 en retard.")
                  .arg(projets.size()).arg(actifs).arg(retard);
    s += QStringLiteral("\nPosez-moi une question (ex. « quels projets sont en retard ? ») ou tapez « aide ».");
    return s;
}

QString ChatbotManager::repondre(const QString &question, const QList<Projet> &projets, const QDate &today)
{
    const QString n = norm(question);
    const QString pad = " " + n + " ";
    if (n.isEmpty())
        return QStringLiteral("Posez-moi une question, par exemple : « quels projets sont en retard ? »");

    // --- conversation courante
    const QStringList mots = n.split(' ', Qt::SkipEmptyParts);
    static const QStringList SALUTS = {"bonjour", "salut", "bonsoir", "hello", "hi", "hey", "coucou", "salam", "ahla", "marhba"};
    if (mots.size() <= 3 && SALUTS.contains(mots.first()))
        return messageBienvenue(projets, today);
    if (hasAny(pad, {"merci*", "thanks", "thank"}))
        return QStringLiteral("Avec plaisir ! N'hésitez pas si vous avez d'autres questions sur vos projets.");
    if (hasAny(pad, {"au revoir", "bye", "a plus", "ciao"}))
        return QStringLiteral("À bientôt ! Bon courage pour vos projets.");
    if (hasAny(pad, {"aide", "help", "que peux tu", "que sais tu", "fonctionnalite*", "commande*", "exemple*",
                     "qui es tu", "tu fais quoi", "tu peux quoi"}))
        return aide();

    if (projets.isEmpty())
        return QStringLiteral("Aucun projet n'est enregistré pour l'instant : ajoutez-en dans l'onglet Projets, puis reposez-moi la question.");

    // --- question sur un projet précis ?
    const QStringList K_PLAN = {"planning", "jalon*", "etape*", "organis*", "calendrier", "que faire", "quoi faire",
                                "comment livrer", "plan"};
    const QStringList K_DOSSIER = {"conforme*", "complet*", "manqu*", "lien*", "documentation", "code", "demo*", "dossier"};
    const QStringList K_EQUIPE = {"equipe*", "membre*"};
    const QStringList K_STATUT = {"statut*", "etat", "avancement", "ou en est*"};
    const QStringList K_DATE = {"deadline*", "date*", "echeance*", "quand", "delai*", "reste*", "jours"};
    const bool intentProjet = hasAny(pad, K_PLAN + K_DOSSIER + K_EQUIPE + K_STATUT + K_DATE + QStringList{"fiche", "detail*", "info*", "parle*"});

    int idx = trouverProjet(n, projets);
    if (idx < 0 && intentProjet && !m_dernierProjetId.isEmpty()
        && hasAny(pad, {"son", "sa", "ses", "ce projet", "celui*", "lui", "ce dernier"})) {
        for (int i = 0; i < projets.size(); ++i)
            if (projets[i].id() == m_dernierProjetId) { idx = i; break; }
    }
    if (idx >= 0) {
        m_dernierProjetId = projets[idx].id();
        return reponseProjet(projets[idx], pad, today);
    }

    // --- questions globales
    if (hasAny(pad, {"retard*", "depass*"})) {
        QList<Projet> r;
        for (const Projet &p : projets) if (p.estEnRetard()) r << p;
        std::sort(r.begin(), r.end(), [](const Projet &a, const Projet &b) { return a.deadline() < b.deadline(); });
        if (r.isEmpty()) return QStringLiteral("Aucun projet n'est en retard. Bravo !");
        return listeProjets(QString("%1 projet(s) en retard :").arg(r.size()), r, today);
    }

    if (hasAny(pad, {"priorit*", "important*", "urgent*", "commenc*", "conseil*", "recommand*", "que faire", "quoi faire"})) {
        const QStringList reco = m_cal.recommandations(projets, today);
        return QStringLiteral("Voici mes recommandations :\n• ") + reco.join("\n• ");
    }

    if (hasAny(pad, {"conflit*", "surcharge*", "charge", "occupe*", "chevauch*", "trop de"})) {
        const QStringList c = m_cal.conflits(projets, today);
        if (c.isEmpty()) return QStringLiteral("Aucun conflit de planning détecté : pas de surcharge, ni d'échéance en week-end.");
        return QStringLiteral("Conflits de planning détectés :\n• ") + c.join("\n• ");
    }

    if (hasAny(pad, {"libre*", "creneau*"})) {
        const QDate d = m_cal.prochaineDateLibre(projets, today.addDays(7), today);
        if (!d.isValid()) return QStringLiteral("Je n'ai trouvé aucune date libre dans les 60 prochains jours.");
        return QString("Prochaine date libre conseillée pour une nouvelle deadline : %1 %2 (jour ouvré, moins de 2 échéances).")
            .arg(CalendrierManager::nomJour(d), fmt(d));
    }

    if (hasAny(pad, {"deadline*", "echeance*", "alerte*", "bientot", "semaine*", "prochain*", "a venir", "aujourd*", "demain"}))
        return echeances(projets, pad, today);

    const Filtre f = extraireFiltre(pad, projets);
    const bool compter = hasAny(pad, {"combien", "nombre", "total"});

    if (compter && !f.vide()) {
        const QList<Projet> r = appliquer(f, projets);
        return listeProjets(QString("%1 projet(s) correspondent :").arg(r.size()), r, today);
    }
    if (hasAny(pad, {"statistique*", "stat", "stats", "repartition*", "bilan", "resume", "synthese", "tableau de bord"}) || compter)
        return statistiques(projets, today);

    if (hasAny(pad, {"incomplet*", "non conforme*", "a corriger", "conformite"})) {
        QList<Projet> r;
        for (const Projet &p : projets) if (!p.estComplet()) r << p;
        if (r.isEmpty()) return QStringLiteral("Tous les projets sont conformes : documentation, code source et démo renseignés.");
        return listeProjets(QString("%1 projet(s) à compléter :").arg(r.size()), r, today);
    }

    if (!f.vide() || hasAny(pad, {"liste*", "tous", "toutes", "affiche*", "montre*", "projets", "quels", "quelles"})) {
        const QList<Projet> r = appliquer(f, projets);
        if (r.isEmpty()) return QStringLiteral("Aucun projet ne correspond à ce critère.");
        return listeProjets(QString("%1 projet(s) :").arg(r.size()), r, today);
    }

    return QStringLiteral("Je n'ai pas bien compris. Essayez par exemple :\n• « Quels projets sont en retard ? »\n"
                          "• « Quelle est la deadline de <nom du projet> ? »\n• « Que dois-je faire en priorité ? »\n"
                          "Tapez « aide » pour voir toutes mes possibilités.");
}

// ------------------------------------------------------------------ Compréhension

int ChatbotManager::trouverProjet(const QString &n, const QList<Projet> &projets) const
{
    const QString pad = " " + n + " ";
    QStringList qTokens;
    for (const QString &t : n.split(' ', Qt::SkipEmptyParts))
        if (!STOP.contains(t)) qTokens << t;

    auto tokensNom = [](const Projet &p) {
        QStringList r;
        for (const QString &t : norm(p.nom()).split(' ', Qt::SkipEmptyParts))
            if (t.size() >= 2 && !STOP.contains(t)) r << t;
        return r;
    };

    // 1) nom complet présent dans la question, ou la plupart de ses mots
    int best = -1; double bestScore = 0; int bestLen = 0;
    for (int i = 0; i < projets.size(); ++i) {
        const QString nn = norm(projets[i].nom());
        if (nn.isEmpty()) continue;
        double score = 0;
        if (pad.contains(" " + nn + " ")) {
            score = 2.0;
        } else {
            const QStringList nt = tokensNom(projets[i]);
            if (nt.isEmpty()) continue;
            int matched = 0;
            for (const QString &t : nt)
                for (const QString &q : qTokens) if (memeMot(q, t)) { ++matched; break; }
            const double ratio = double(matched) / nt.size();
            if (nt.size() == 1) score = matched == 1 ? 1.0 : 0;
            else if (ratio >= 0.6) score = ratio;
        }
        if (score > bestScore || (score == bestScore && score > 0 && nn.size() > bestLen)) {
            best = i; bestScore = score; bestLen = nn.size();
        }
    }
    if (best >= 0) return best;

    // 2) un mot distinctif qui n'appartient qu'à un seul projet
    for (const QString &q : qTokens) {
        if (q.size() < 4 || MOTS_FILTRE.contains(q)) continue;
        int trouve = -1, nb = 0;
        for (int i = 0; i < projets.size(); ++i) {
            bool ok = false;
            for (const QString &t : tokensNom(projets[i])) if (memeMot(q, t)) { ok = true; break; }
            if (ok) { trouve = i; ++nb; }
        }
        if (nb == 1) return trouve;
    }
    return -1;
}

ChatbotManager::Filtre ChatbotManager::extraireFiltre(const QString &pad, const QList<Projet> &projets) const
{
    Filtre f;
    if (hasAny(pad, {"ia/ml", "ia", "ml", "intelligence artificielle"})) f.categorie = "IA/ML";
    else if (hasAny(pad, {"web"})) f.categorie = "Web";
    else if (hasAny(pad, {"mobile*"})) f.categorie = "Mobile";
    else if (hasAny(pad, {"iot"})) f.categorie = "IoT";
    else if (pad.contains(" categorie autre ")) f.categorie = "Autre";

    if (hasAny(pad, {"en cours"})) f.statut = "En cours";
    else if (hasAny(pad, {"en preparation", "preparation"})) f.statut = QStringLiteral("En préparation");
    else if (hasAny(pad, {"en attente", "attente"})) f.statut = "En attente";
    else if (hasAny(pad, {"termine*", "fini*", "acheve*", "cloture*"})) f.statut = TERMINE;

    int len = 0;
    for (const Projet &p : projets) {
        const QString e = norm(p.equipe());
        if (e.size() >= 2 && e.size() > len && pad.contains(" " + e + " ")) { f.equipe = p.equipe(); len = e.size(); }
    }
    return f;
}

QList<Projet> ChatbotManager::appliquer(const Filtre &f, const QList<Projet> &projets) const
{
    QList<Projet> r;
    for (const Projet &p : projets) {
        if (!f.categorie.isEmpty() && p.categorie() != f.categorie) continue;
        if (!f.statut.isEmpty() && p.statut() != f.statut) continue;
        if (!f.equipe.isEmpty() && p.equipe() != f.equipe) continue;
        r << p;
    }
    return r;
}

// ------------------------------------------------------------------ Réponses

QString ChatbotManager::reponseProjet(const Projet &p, const QString &pad, const QDate &today) const
{
    const int jours = p.deadline().isValid() ? today.daysTo(p.deadline()) : 0;
    const QString dl = p.deadline().isValid() ? QString("%1 (%2)").arg(fmt(p.deadline()), p.statut() == TERMINE ? QStringLiteral("projet terminé") : relatif(jours))
                                              : QStringLiteral("non renseignée");

    if (hasAny(pad, {"planning", "jalon*", "etape*", "organis*", "calendrier", "que faire", "quoi faire", "comment livrer", "plan"})) {
        const QList<Jalon> js = m_cal.jalons(p, today);
        if (js.isEmpty()) return QString("« %1 » est terminé ou n'a pas de date limite : aucun jalon à planifier.").arg(p.nom());
        QStringList l;
        for (const Jalon &j : js)
            l << QString("• %1 %2 — %3").arg(CalendrierManager::nomJour(j.date), fmt(j.date), j.titre);
        return QString("Plan conseillé pour « %1 » :\n%2").arg(p.nom(), l.join("\n"));
    }
    if (hasAny(pad, {"conforme*", "complet*", "manqu*", "lien*", "documentation", "code", "demo*", "dossier"}))
        return QString("« %1 » : %2.").arg(p.nom(), p.verifier());
    if (hasAny(pad, {"equipe*", "membre*"}))
        return QString("L'équipe de « %1 » est : %2.").arg(p.nom(), p.equipe());
    if (hasAny(pad, {"statut*", "etat", "avancement", "ou en est*"}))
        return QString("« %1 » est actuellement « %2 » (catégorie %3).").arg(p.nom(), p.statut(), p.categorie());
    if (hasAny(pad, {"deadline*", "date*", "echeance*", "quand", "delai*", "reste*", "jours"}))
        return QString("La deadline de « %1 » est le %2.").arg(p.nom(), dl);

    return QString("Fiche « %1 » :\n• Catégorie : %2\n• Statut : %3\n• Équipe : %4\n• Deadline : %5\n• Dossier : %6\n• Priorité : %7 (score %8)")
        .arg(p.nom(), p.categorie(), p.statut(), p.equipe(), dl, p.verifier(),
             CalendrierManager::libelleUrgence(CalendrierManager::urgence(p, today)))
        .arg(CalendrierManager::score(p, today));
}

QString ChatbotManager::listeProjets(const QString &titre, const QList<Projet> &projets, const QDate &today) const
{
    const int MAX = 12;
    QStringList l;
    for (int i = 0; i < projets.size() && i < MAX; ++i) l << ligne(projets[i], today);
    if (projets.size() > MAX) l << QString("… et %1 autre(s).").arg(projets.size() - MAX);
    if (l.isEmpty()) return titre + QStringLiteral(" aucun.");
    return titre + "\n" + l.join("\n");
}

QString ChatbotManager::echeances(const QList<Projet> &projets, const QString &pad, const QDate &today) const
{
    QList<Projet> actifs;
    for (const Projet &p : projets) if (p.statut() != TERMINE && p.deadline().isValid()) actifs << p;
    std::sort(actifs.begin(), actifs.end(), [](const Projet &a, const Projet &b) { return a.deadline() < b.deadline(); });

    if (hasAny(pad, {"aujourd*", "demain"})) {
        const bool demain = hasAny(pad, {"demain"});
        const QDate cible = demain ? today.addDays(1) : today;
        QList<Projet> r;
        for (const Projet &p : actifs) if (p.deadline() == cible) r << p;
        const QString quand = demain ? QStringLiteral("demain") : QStringLiteral("aujourd'hui");
        if (r.isEmpty()) return QString("Aucune échéance %1 (%2).").arg(quand, fmt(cible));
        return listeProjets(QString("Échéances %1 (%2) :").arg(quand, fmt(cible)), r, today);
    }

    QList<Projet> proches;
    for (const Projet &p : actifs) if (today.daysTo(p.deadline()) <= 7) proches << p;
    if (!proches.isEmpty())
        return listeProjets(QString("%1 échéance(s) à surveiller (retards et 7 prochains jours) :").arg(proches.size()), proches, today);
    if (actifs.isEmpty()) return QStringLiteral("Aucun projet actif avec une date limite.");
    return QString("Aucune échéance dans les 7 prochains jours. La prochaine est :\n%1").arg(ligne(actifs.first(), today));
}

QString ChatbotManager::statistiques(const QList<Projet> &projets, const QDate &today) const
{
    QMap<QString, int> parStatut, parCategorie;
    int retard = 0, complets = 0, semaine = 0;
    for (const Projet &p : projets) {
        parStatut[p.statut()]++;
        parCategorie[p.categorie()]++;
        if (p.estEnRetard()) ++retard;
        if (p.estComplet()) ++complets;
        if (p.statut() != TERMINE && p.deadline().isValid()) {
            const int d = today.daysTo(p.deadline());
            if (d >= 0 && d <= 7) ++semaine;
        }
    }
    QStringList st, ca;
    for (auto it = parStatut.cbegin(); it != parStatut.cend(); ++it) st << QString("%1 : %2").arg(it.key()).arg(it.value());
    for (auto it = parCategorie.cbegin(); it != parCategorie.cend(); ++it) ca << QString("%1 : %2").arg(it.key()).arg(it.value());
    return QString("Statistiques (%1 projets) :\n• Par statut — %2\n• Par catégorie — %3\n• En retard : %4\n"
                   "• Échéances dans les 7 jours : %5\n• Dossiers conformes : %6/%1")
        .arg(projets.size()).arg(st.join(" · "), ca.join(" · ")).arg(retard).arg(semaine).arg(complets);
}

QString ChatbotManager::aide() const
{
    return QStringLiteral(
        "Voici ce que je sais faire :\n"
        "• Retards : « quels projets sont en retard ? »\n"
        "• Échéances : « deadlines de la semaine », « échéances demain »\n"
        "• Un projet : « deadline de <nom> », « statut de <nom> », « équipe de <nom> », « planning de <nom> »\n"
        "• Filtres : « projets IA/ML », « projets en cours », « projets de l'équipe <nom> », « combien de projets web ? »\n"
        "• Conseils : « que faire en priorité ? », « conflits de planning », « date libre »\n"
        "• Qualité : « projets incomplets »\n"
        "• Bilan : « statistiques »\n"
        "Après avoir cité un projet, vous pouvez enchaîner : « et sa deadline ? »");
}
