#ifndef CHATBOTWIDGET_H
#define CHATBOTWIDGET_H

#include <QLineEdit>
#include <QTextBrowser>
#include <QWidget>
#include "ChatbotManager.h"
#include "ProjetManager.h"

class ChatbotWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ChatbotWidget(QWidget *parent = nullptr);
    bool initialiser();                           // ouvre la connexion Oracle (singleton)
    void definirProjets(const QList<Projet> &p);  // charge une liste sans passer par Oracle
public slots:
    void poserQuestion(const QString &texte);
private slots:
    void envoyer();
    void effacer();
private:
    void ajouterMessage(bool utilisateur, const QString &texte);
    void afficherBienvenue();

    ProjetManager m_manager;
    ChatbotManager m_bot;
    QList<Projet> m_projets;
    bool m_dbOk = false;

    QTextBrowser *m_conversation;
    QLineEdit *m_saisie;
};

#endif
