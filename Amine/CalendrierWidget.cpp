#include "CalendrierWidget.h"
#include "Theme.h"

#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTextCharFormat>
#include <QVBoxLayout>
#include <algorithm>

namespace {
QFrame *panneau(const QString &titre)
{
    auto *p = new QFrame;
    p->setObjectName("panel");
    auto *l = new QVBoxLayout(p);
    l->setContentsMargins(14, 12, 14, 14);
    l->setSpacing(9);
    auto *t = new QLabel(titre);
    t->setObjectName("panelTitle");
    l->addWidget(t);
    return p;
}

QLabel *pastille(const QString &texte, const QString &couleur)
{
    auto *l = new QLabel(texte);
    l->setStyleSheet(QString("background:%1;color:#FFFFFF;border-radius:4px;padding:3px 8px;font-size:8pt;font-weight:700;").arg(couleur));
    return l;
}
}

CalendrierWidget::CalendrierWidget(QWidget *parent) : QWidget(parent)
{
    setObjectName("page");
    setStyleSheet(HackNovaTheme::style());

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 18);
    root->setSpacing(12);

    auto *titre = new QLabel("◷  Calendrier intelligent");
    titre->setObjectName("pageTitle");
    root->addWidget(titre);

    auto *corps = new QHBoxLayout;
    corps->setSpacing(12);

    // ---------- colonne gauche : calendrier
    auto *gauche = panneau("Échéances et jalons conseillés");
    auto *gl = qobject_cast<QVBoxLayout *>(gauche->layout());

    m_calendrier = new QCalendarWidget;
    m_calendrier->setLocale(QLocale(QLocale::French));
    m_calendrier->setFirstDayOfWeek(Qt::Monday);
    m_calendrier->setGridVisible(true);
    QTextCharFormat entete;
    entete.setForeground(QColor("#C4B5FD"));
    entete.setFontWeight(QFont::Bold);
    m_calendrier->setHeaderTextFormat(entete);
    m_calendrier->setVerticalHeaderFormat(QCalendarWidget::ISOWeekNumbers);
    m_calendrier->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    gl->addWidget(m_calendrier, 1);

    auto *legende = new QHBoxLayout;
    legende->addWidget(pastille("Retard", CalendrierManager::couleurUrgence(Urgence::Retard)));
    legende->addWidget(pastille("Critique ≤ 3 j", CalendrierManager::couleurUrgence(Urgence::Critique)));
    legende->addWidget(pastille("À surveiller ≤ 7 j", CalendrierManager::couleurUrgence(Urgence::Surveillance)));
    legende->addWidget(pastille("Dans les temps", CalendrierManager::couleurUrgence(Urgence::Normale)));
    legende->addWidget(pastille("Terminé", CalendrierManager::couleurUrgence(Urgence::Termine)));
    legende->addWidget(pastille("Jalon conseillé", "#1E3A5F"));
    legende->addStretch();
    gl->addLayout(legende);

    m_afficherJalons = new QCheckBox("Afficher les jalons conseillés (gel du code, documentation, démo…)");
    m_afficherJalons->setChecked(true);
    gl->addWidget(m_afficherJalons);

    auto *boutons = new QHBoxLayout;
    auto *bAujourdhui = new QPushButton("AUJOURD'HUI");
    auto *bLibre = new QPushButton("DATE LIBRE PROCHE");
    auto *bIcs = new QPushButton("EXPORTER .ICS");
    bAujourdhui->setStyleSheet(HackNovaTheme::bouton("#475569"));
    bLibre->setStyleSheet(HackNovaTheme::bouton("#4F46E5"));
    bIcs->setStyleSheet(HackNovaTheme::bouton("#059669"));
    boutons->addWidget(bAujourdhui);
    boutons->addWidget(bLibre);
    boutons->addStretch();
    boutons->addWidget(bIcs);
    gl->addLayout(boutons);

    m_info = new QLabel("Sélectionnez un jour pour voir ses échéances.");
    m_info->setObjectName("info");
    m_info->setWordWrap(true);
    gl->addWidget(m_info);
    corps->addWidget(gauche, 3);

    // ---------- colonne droite
    auto *droite = new QVBoxLayout;
    droite->setSpacing(12);

    auto *pJour = panneau("Jour sélectionné");
    m_jour = new QListWidget;
    m_jour->setMinimumHeight(110);
    m_jour->setWordWrap(true);
    m_jour->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    qobject_cast<QVBoxLayout *>(pJour->layout())->addWidget(m_jour);
    droite->addWidget(pJour, 2);

    auto *pPlan = panneau("Plan conseillé du projet sélectionné");
    m_plan = new QTextBrowser;
    m_plan->setPlaceholderText("Cliquez sur un projet du jour pour afficher son plan de travail inversé.");
    qobject_cast<QVBoxLayout *>(pPlan->layout())->addWidget(m_plan);
    droite->addWidget(pPlan, 3);

    auto *pReco = panneau("Recommandations intelligentes");
    m_reco = new QTextBrowser;
    qobject_cast<QVBoxLayout *>(pReco->layout())->addWidget(m_reco);
    droite->addWidget(pReco, 3);
    corps->addLayout(droite, 2);
    root->addLayout(corps, 1);

    connect(m_calendrier, &QCalendarWidget::selectionChanged, this, &CalendrierWidget::jourChange);
    connect(m_jour, &QListWidget::currentRowChanged, this, &CalendrierWidget::projetChange);
    connect(m_afficherJalons, &QCheckBox::toggled, this, [this] { colorerCalendrier(); jourChange(); });
    connect(bAujourdhui, &QPushButton::clicked, this, &CalendrierWidget::allerAujourdhui);
    connect(bLibre, &QPushButton::clicked, this, &CalendrierWidget::proposerDateLibre);
    connect(bIcs, &QPushButton::clicked, this, &CalendrierWidget::exporterIcs);
}

bool CalendrierWidget::initialiser()
{
    m_dbOk = m_manager.initialiser();
    if (m_dbOk) rafraichir();
    return m_dbOk;
}

void CalendrierWidget::rafraichir()
{
    if (m_dbOk) m_projets = m_manager.lister();
    afficher(m_projets);
}

void CalendrierWidget::afficher(const QList<Projet> &projets)
{
    m_projets = projets;
    colorerCalendrier();
    jourChange();

    const QStringList reco = m_cal.recommandations(m_projets);
    QString html;
    for (const QString &r : reco) html += "<p style='margin:3px 0'>• " + r.toHtmlEscaped() + "</p>";
    m_reco->setHtml(html);
}

void CalendrierWidget::colorerCalendrier()
{
    m_calendrier->setDateTextFormat(QDate(), QTextCharFormat()); // efface tout

    // Week-ends en gris : ce sont des jours non ouvrés.
    QTextCharFormat we;
    we.setForeground(QColor("#64748B"));
    m_calendrier->setWeekdayTextFormat(Qt::Saturday, we);
    m_calendrier->setWeekdayTextFormat(Qt::Sunday, we);

    const QDate today = QDate::currentDate();
    QMap<QDate, QList<Projet>> parJour;
    for (const Projet &p : m_projets)
        if (p.deadline().isValid()) parJour[p.deadline()].append(p);

    // Jalons d'abord (couleur la plus discrète), puis les deadlines par-dessus.
    if (m_afficherJalons->isChecked()) {
        QMap<QDate, QStringList> jalons;
        for (const Projet &p : m_projets)
            for (const Jalon &j : m_cal.jalons(p, today))
                if (j.titre != "Livraison du projet") jalons[j.date] << j.titre + " — " + p.nom();
        for (auto it = jalons.cbegin(); it != jalons.cend(); ++it) {
            if (parJour.contains(it.key())) continue;
            QTextCharFormat f;
            f.setBackground(QColor("#1E3A5F"));
            f.setForeground(QColor("#67E8F9"));
            f.setToolTip("Jalon conseillé :\n" + it.value().join("\n"));
            m_calendrier->setDateTextFormat(it.key(), f);
        }
    }

    for (auto it = parJour.cbegin(); it != parJour.cend(); ++it) {
        Urgence pire = Urgence::Termine;
        QStringList lignes;
        int actifs = 0;
        for (const Projet &p : it.value()) {
            const Urgence u = CalendrierManager::urgence(p, today);
            if (u > pire) pire = u;
            if (p.statut() != "Terminé") ++actifs;
            lignes << QString("%1 (%2) — %3").arg(p.nom(), p.equipe(), p.statut());
        }
        QTextCharFormat f;
        f.setBackground(QColor(CalendrierManager::couleurUrgence(pire)));
        f.setForeground(QColor("#FFFFFF"));
        if (actifs >= 3) f.setFontWeight(QFont::Black);
        f.setToolTip(QString("%1 échéance(s) :\n%2").arg(it.value().size()).arg(lignes.join("\n")));
        m_calendrier->setDateTextFormat(it.key(), f);
    }
}

void CalendrierWidget::jourChange()
{
    const QDate d = dateCourante();
    const QDate today = QDate::currentDate();
    m_jour->clear();
    m_plan->clear();

    for (const Projet &p : m_projets) {
        if (p.deadline() != d) continue;
        auto *item = new QListWidgetItem(QString("%1 — équipe %2 — %3 · %4")
            .arg(p.nom(), p.equipe(), p.statut(), CalendrierManager::libelleUrgence(CalendrierManager::urgence(p, today))));
        item->setData(Qt::UserRole, p.id());
        item->setForeground(QColor(CalendrierManager::couleurUrgence(CalendrierManager::urgence(p, today))).lighter(150));
        m_jour->addItem(item);
    }
    if (m_afficherJalons->isChecked()) {
        for (const Projet &p : m_projets)
            for (const Jalon &j : m_cal.jalons(p, today))
                if (j.date == d && j.titre != "Livraison du projet") {
                    auto *item = new QListWidgetItem(QString("◆ %1 — %2").arg(j.titre, p.nom()));
                    item->setData(Qt::UserRole, p.id());
                    item->setForeground(QColor("#67E8F9"));
                    m_jour->addItem(item);
                }
    }

    QString texte = QString("%1 %2").arg(CalendrierManager::nomJour(d), d.toString("dd/MM/yyyy"));
    if (!CalendrierManager::estJourOuvre(d)) texte += " — week-end (jour non ouvré)";
    texte += m_jour->count() == 0 ? " : rien de prévu." : QString(" : %1 élément(s).").arg(m_jour->count());
    m_info->setText(texte);
    if (m_jour->count() > 0) m_jour->setCurrentRow(0);
}

void CalendrierWidget::projetChange()
{
    auto *item = m_jour->currentItem();
    if (!item) { m_plan->clear(); return; }
    const QString id = item->data(Qt::UserRole).toString();
    const QDate today = QDate::currentDate();
    for (const Projet &p : m_projets) {
        if (p.id() != id) continue;
        const QList<Jalon> js = m_cal.jalons(p, today);
        QString html = QString("<p><b>%1</b> — deadline %2</p>").arg(p.nom().toHtmlEscaped(), p.deadline().toString("dd/MM/yyyy"));
        if (js.isEmpty()) html += "<p>Projet terminé ou sans date limite : aucun jalon à planifier.</p>";
        for (const Jalon &j : js)
            html += QString("<p style='margin:3px 0'><span style='color:#67E8F9'>%1 %2</span> — %3</p>")
                        .arg(CalendrierManager::nomJour(j.date), j.date.toString("dd/MM"), j.titre.toHtmlEscaped());
        m_plan->setHtml(html);
        return;
    }
}

void CalendrierWidget::allerAujourdhui()
{
    m_calendrier->setSelectedDate(QDate::currentDate());
    m_calendrier->showSelectedDate();
}

void CalendrierWidget::proposerDateLibre()
{
    const QDate souhaitee = dateCourante();
    const QDate d = m_cal.prochaineDateLibre(m_projets, souhaitee);
    if (!d.isValid()) { m_info->setText("Aucune date libre trouvée dans les 60 jours autour de cette date."); return; }
    m_calendrier->setSelectedDate(d);
    m_calendrier->showSelectedDate();
    m_info->setText(QString("Date libre la plus proche du %1 : %2 %3 (jour ouvré avec moins de 2 échéances).")
                        .arg(souhaitee.toString("dd/MM/yyyy"), CalendrierManager::nomJour(d), d.toString("dd/MM/yyyy")));
}

void CalendrierWidget::exporterIcs()
{
    QString chemin = QFileDialog::getSaveFileName(this, "Exporter le calendrier", "hacknova_calendrier.ics", "Calendrier (*.ics)");
    if (chemin.isEmpty()) return;
    if (!chemin.endsWith(".ics", Qt::CaseInsensitive)) chemin += ".ics";
    QFile f(chemin);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::critical(this, "Export", "Impossible d'écrire le fichier : " + f.errorString());
        return;
    }
    f.write(m_cal.exporterIcs(m_projets, m_afficherJalons->isChecked()).toUtf8());
    QMessageBox::information(this, "Export", "Calendrier exporté. Vous pouvez l'importer dans Google Calendar ou Outlook.");
}
