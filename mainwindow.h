#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "settings.h"

#include <QMainWindow>
#include <QMap>

class QButtonGroup;
class QCheckBox;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QPropertyAnimation;
class integration;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QWidget *construireLogin();
    QWidget *construireCoque();
    QFrame *construireSidebar();
    QFrame *construireHeader();
    QWidget *habiller(const QString &cle, QWidget *page);
    void masquerWidgets(QWidget *racine, const QStringList &noms);
    void cliquer(QWidget *racine, const QString &nomBouton);
    void deplacerIndicateur(bool anime);
    void majEtatBase();
    void majIcones();
    void basculerTheme();
    void basculerSidebar();
    void onBoutonMenu(const QString &cle);

    // Authentification et recuperation
    void tenterConnexion();
    bool connexionEmploye(const QString &id, const QString &mdp);
    bool connexionUtilisateur(const QString &id, const QString &mdp);
    void ouvrirSession(const Session &s);
    void deconnecter();
    void motDePasseOublie();
    void animerPage(QWidget *page);

    QString m_cleActive;
    QStackedWidget *m_racine = nullptr;
    QWidget *m_pageLogin = nullptr;
    QWidget *m_pageCoque = nullptr;

    // Connexion
    QLineEdit *m_editId = nullptr;
    QLineEdit *m_editMdp = nullptr;
    QCheckBox *m_caseConditions = nullptr;
    QCheckBox *m_caseSouvenir = nullptr;
    QPushButton *m_btnConnexion = nullptr;
    QLabel *m_lblEtatBaseLogin = nullptr;

    // Coque
    QFrame *m_sidebar = nullptr;
    QFrame *m_header = nullptr;
    QFrame *m_indicateur = nullptr;
    QPropertyAnimation *m_animIndicateur = nullptr;
    QButtonGroup *m_groupeNav = nullptr;
    QMap<QString, QPushButton *> m_nav;
    QLabel *m_lblMarque = nullptr;
    QLabel *m_lblSousMarque = nullptr;
    QLabel *m_lblSection = nullptr;
    QLabel *m_lblPiedSidebar = nullptr;
    QLabel *m_lblFil = nullptr;
    QLabel *m_lblTitre = nullptr;
    QLabel *m_lblSousTitre = nullptr;
    QLabel *m_lblEtatBase = nullptr;
    QPushButton *m_btnTheme = nullptr;
    QPushButton *m_btnReduire = nullptr;
    QPushButton *m_btnDeconnexion = nullptr;
    QStackedWidget *m_pages = nullptr;
    bool m_menuCompact = false;

    integration *m_employes = nullptr;
    Session m_session;
};

#endif // MAINWINDOW_H
