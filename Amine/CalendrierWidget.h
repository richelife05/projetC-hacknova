#ifndef CALENDRIERWIDGET_H
#define CALENDRIERWIDGET_H

#include <QCalendarWidget>
#include <QCheckBox>
#include <QLabel>
#include <QListWidget>
#include <QTextBrowser>
#include <QWidget>
#include "CalendrierManager.h"
#include "ProjetManager.h"

class CalendrierWidget : public QWidget
{
    Q_OBJECT
public:
    explicit CalendrierWidget(QWidget *parent = nullptr);
    bool initialiser();                         // ouvre la connexion Oracle (singleton)
    void afficher(const QList<Projet> &projets); // affiche une liste donnée
public slots:
    void rafraichir();                           // recharge depuis Oracle puis affiche
private slots:
    void jourChange();
    void projetChange();
    void allerAujourdhui();
    void proposerDateLibre();
    void exporterIcs();
private:
    void colorerCalendrier();
    QDate dateCourante() const { return m_calendrier->selectedDate(); }

    ProjetManager m_manager;
    CalendrierManager m_cal;
    QList<Projet> m_projets;
    bool m_dbOk = false;

    QCalendarWidget *m_calendrier;
    QCheckBox *m_afficherJalons;
    QLabel *m_info;
    QListWidget *m_jour;
    QTextBrowser *m_plan;
    QTextBrowser *m_reco;
};

#endif
