#include "Projet.h"

Projet::Projet() : m_id(QString()) {}
Projet::Projet(const QString &id, const QString &nom, const QString &categorie,
               const QString &statut, const QString &equipe,
               const QString &documentation, const QString &codeSource,
               const QString &demo, const QDate &deadline, const QString &description)
    : m_id(id), m_nom(nom), m_categorie(categorie), m_statut(statut),
      m_equipe(equipe), m_documentation(documentation),
      m_codeSource(codeSource), m_demo(demo), m_deadline(deadline), m_description(description) {}

QString Projet::id() const { return m_id; }
QString Projet::nom() const { return m_nom; }
QString Projet::categorie() const { return m_categorie; }
QString Projet::statut() const { return m_statut; }
QString Projet::equipe() const { return m_equipe; }
QString Projet::documentation() const { return m_documentation; }
QString Projet::codeSource() const { return m_codeSource; }
QString Projet::demo() const { return m_demo; }
QDate Projet::deadline() const { return m_deadline; }
QString Projet::description() const { return m_description; }

void Projet::setId(const QString &v) { m_id=v; }
void Projet::setNom(const QString &v) { m_nom=v; }
void Projet::setCategorie(const QString &v) { m_categorie=v; }
void Projet::setStatut(const QString &v) { m_statut=v; }
void Projet::setEquipe(const QString &v) { m_equipe=v; }
void Projet::setDocumentation(const QString &v) { m_documentation=v; }
void Projet::setCodeSource(const QString &v) { m_codeSource=v; }
void Projet::setDemo(const QString &v) { m_demo=v; }
void Projet::setDeadline(const QDate &v) { m_deadline=v; }
void Projet::setDescription(const QString &v) { m_description=v; }

bool Projet::estComplet() const
{
    return !m_nom.trimmed().isEmpty() && !m_categorie.isEmpty()
        && !m_statut.isEmpty() && !m_equipe.trimmed().isEmpty()
        && !m_documentation.trimmed().isEmpty()
        && !m_codeSource.trimmed().isEmpty() && !m_demo.trimmed().isEmpty()
        && m_deadline.isValid();
}
bool Projet::estEnRetard() const
{
    return m_deadline.isValid() && m_deadline < QDate::currentDate()
        && m_statut != "Terminé";
}
QString Projet::verifier() const
{
    QStringList manquants;
    if (m_nom.trimmed().isEmpty()) manquants << "nom";
    if (m_categorie.isEmpty()) manquants << "catégorie";
    if (m_statut.isEmpty()) manquants << "statut";
    if (m_equipe.trimmed().isEmpty()) manquants << "équipe";
    if (m_documentation.trimmed().isEmpty()) manquants << "documentation";
    if (m_codeSource.trimmed().isEmpty()) manquants << "code source";
    if (m_demo.trimmed().isEmpty()) manquants << "lien de démonstration";
    if (!m_deadline.isValid()) manquants << "date limite";
    return manquants.isEmpty() ? "Projet conforme" :
           "Informations manquantes : " + manquants.join(", ");
}
