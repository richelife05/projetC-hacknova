#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMap>
#include <QPointer>

class QButtonGroup;
class QFrame;
class QLabel;
class QPushButton;
class QStackedWidget;
class QPropertyAnimation;

#ifdef MODULE_SALLES
class salle;
#endif
#ifdef MODULE_EMPLOYES
class integration;
#endif
#ifdef MODULE_PARTICIPANTS
class ParticipantModule;
namespace Ui { class participants; }
#endif
#ifdef MODULE_EVALUATEURS
class GestionEvaluateurs;
#endif
#ifdef MODULE_SPONSORS
class Sponsoring;
#endif
#ifdef MODULE_PROJETS
class ProjetWidget;
#endif

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QFrame *construireSidebar();
    QFrame *construireHeader();
    QWidget *construireModuleActif();
    QWidget *habiller(const QString &cle, QWidget *page);
    void masquerWidgets(QWidget *racine, const QStringList &noms);
    void cliquer(QWidget *racine, const QString &nomBouton);
    void deplacerIndicateur(bool anime);
    void majEtatBase();
    void majIcones();
    void basculerTheme();
    void basculerSidebar();
    void onBoutonMenu(const QString &cle);

    QString m_cleActive;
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
    QStackedWidget *m_pages = nullptr;
    bool m_menuCompact = false;

#ifdef MODULE_SALLES
    QPointer<salle> m_salle;
#endif
#ifdef MODULE_EMPLOYES
    integration *m_employes = nullptr;
#endif
#ifdef MODULE_PARTICIPANTS
    QWidget *m_hoteParticipants = nullptr;
    Ui::participants *m_uiParticipants = nullptr;
    ParticipantModule *m_participants = nullptr;
#endif
#ifdef MODULE_EVALUATEURS
    GestionEvaluateurs *m_evaluateurs = nullptr;
#endif
#ifdef MODULE_SPONSORS
    Sponsoring *m_sponsors = nullptr;
#endif
#ifdef MODULE_PROJETS
    ProjetWidget *m_projets = nullptr;
#endif
};

#endif // MAINWINDOW_H