#ifndef PROJET_H
#define PROJET_H

#include <QString>
#include <QDate>

class Projet
{
public:
    Projet();
    Projet(const QString &id, const QString &nom, const QString &categorie,
           const QString &statut, const QString &equipe,
           const QString &documentation, const QString &codeSource,
           const QString &demo, const QDate &deadline, const QString &description = QString());

    QString id() const;
    QString nom() const;
    QString categorie() const;
    QString statut() const;
    QString equipe() const;
    QString documentation() const;
    QString codeSource() const;
    QString demo() const;
    QDate deadline() const;
    QString description() const;

    void setId(const QString &value);
    void setNom(const QString &value);
    void setCategorie(const QString &value);
    void setStatut(const QString &value);
    void setEquipe(const QString &value);
    void setDocumentation(const QString &value);
    void setCodeSource(const QString &value);
    void setDemo(const QString &value);
    void setDeadline(const QDate &value);
    void setDescription(const QString &value);

    bool estComplet() const;
    bool estEnRetard() const;
    QString verifier() const;

private:
    QString m_id;
    QString m_nom, m_categorie, m_statut, m_equipe;
    QString m_documentation, m_codeSource, m_demo;
    QDate m_deadline;
    QString m_description;
};
#endif
