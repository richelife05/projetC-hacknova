#include "ProjetManager.h"
#include <QSet>

bool ProjetManager::initialiser()
{
    if (!dao.ouvrir()) { m_erreur=dao.derniereErreur(); return false; }
    return true;
}
QString ProjetManager::erreur() const { return m_erreur; }

bool ProjetManager::valider(const Projet &p, const QString &idIgnore, bool creation)
{
    const QString nom = p.nom().trimmed();
    const QString equipe = p.equipe().trimmed();
    const QStringList categories = {"IA/ML", "Web", "Mobile", "IoT", "Autre"};
    const QStringList statuts = {"En préparation", "En cours", "En attente", "Terminé"};

    if (creation && !p.id().trimmed().isEmpty()) {
        m_erreur = "L'identifiant est généré automatiquement : laissez-le vide."; return false;
    }
    if (nom.isEmpty()) { m_erreur = "Le nom du projet est obligatoire."; return false; }
    if (nom.size() > 100) { m_erreur = "Le nom ne doit pas dépasser 100 caractères."; return false; }
    if (equipe.isEmpty()) { m_erreur = "Le nom de l'équipe est obligatoire."; return false; }
    if (equipe.size() > 100) { m_erreur = "Le nom de l'équipe ne doit pas dépasser 100 caractères."; return false; }
    if (!categories.contains(p.categorie())) { m_erreur = "Catégorie invalide."; return false; }
    if (!statuts.contains(p.statut())) { m_erreur = "Statut invalide."; return false; }
    if (!p.deadline().isValid()) { m_erreur = "La date limite est obligatoire et doit être valide."; return false; }
    if (p.deadline() < QDate::currentDate() && p.statut() != "Terminé") {
        m_erreur = "La date limite ne peut pas être dans le passé pour un projet non terminé."; return false;
    }
    if (p.description().trimmed().size() > 500) { m_erreur = "La description ne doit pas dépasser 500 caractères."; return false; }
    if (p.documentation().trimmed().isEmpty()) { m_erreur = "Le lien de documentation est obligatoire."; return false; }
    if (p.codeSource().trimmed().isEmpty()) { m_erreur = "Le lien du code source est obligatoire."; return false; }
    if (p.demo().trimmed().isEmpty()) { m_erreur = "Le lien de démonstration est obligatoire."; return false; }
    if (p.documentation().size()>500 || p.codeSource().size()>500 || p.demo().size()>500) {
        m_erreur = "Les liens ne doivent pas dépasser 500 caractères."; return false;
    }
    if (dao.existeNom(nom, idIgnore)) { m_erreur = "Un projet porte déjà ce nom (sans distinction majuscules/minuscules)."; return false; }
    return true;
}

bool ProjetManager::transitionStatutValide(const QString &ancien, const QString &nouveau) const
{
    if (ancien == nouveau) return true;
    if (ancien == "En préparation") return nouveau == "En cours" || nouveau == "En attente";
    if (ancien == "En cours") return nouveau == "En attente" || nouveau == "Terminé";
    if (ancien == "En attente") return nouveau == "En cours" || nouveau == "Terminé";
    // Un projet terminé est clôturé : il faut le réouvrir explicitement en le recréant.
    return false;
}

bool ProjetManager::ajouter(const Projet &p)
{
    if (!valider(p, QString(), true)) return false;
    if (!dao.ajouter(p)) { m_erreur=dao.derniereErreur(); return false; }
    m_erreur.clear(); return true;
}

bool ProjetManager::modifier(const Projet &p)
{
    if (p.id().trimmed().isEmpty()) { m_erreur = "Sélectionnez un projet à modifier."; return false; }
    const QList<Projet> existants = dao.tous();
    bool trouve = false;
    QString ancienStatut;
    for (const Projet &existant : existants) if (existant.id() == p.id()) { trouve=true; ancienStatut=existant.statut(); break; }
    if (!trouve) { m_erreur = "Le projet à modifier n'existe plus."; return false; }
    if (!transitionStatutValide(ancienStatut, p.statut())) {
        m_erreur = "Transition de statut interdite : " + ancienStatut + " → " + p.statut() + "."; return false;
    }
    if (!valider(p, p.id(), false)) return false;
    if (!dao.modifier(p)) { m_erreur=dao.derniereErreur(); return false; }
    m_erreur.clear(); return true;
}

bool ProjetManager::supprimer(const QString &id)
{
    if (id.trimmed().isEmpty()) { m_erreur = "Identifiant de projet invalide."; return false; }
    if (!dao.supprimer(id)) { m_erreur=dao.derniereErreur(); return false; }
    m_erreur.clear(); return true;
}
QList<Projet> ProjetManager::lister(const QString &r,const QString &t) { return dao.tous(r,t); }
QString ProjetManager::verifier(const Projet &p,const QString &idIgnore)
{
    if (dao.existeNom(p.nom(),idIgnore)) return "Doublon détecté : ce nom de projet existe déjà.";
    return p.verifier();
}
QStringList ProjetManager::alertes(const QList<Projet> &projets) const
{
    QStringList a; const QDate today=QDate::currentDate();
    for (const Projet &p:projets) {
        if (p.statut()=="Terminé" || !p.deadline().isValid()) continue;
        int days=today.daysTo(p.deadline());
        if (days<0) a << QString("EN RETARD : %1 (deadline dépassée de %2 jour(s))").arg(p.nom()).arg(-days);
        else if (days==0) a << QString("ÉCHÉANCE AUJOURD'HUI : %1").arg(p.nom());
        else if (days==1) a << QString("ALERTE J-1 : %1").arg(p.nom());
        else if (days<=3) a << QString("ALERTE J-%1 : %2").arg(days).arg(p.nom());
        else if (days<=7) a << QString("À SURVEILLER : %1 (deadline dans %2 jours)").arg(p.nom()).arg(days);
    }
    return a;
}
