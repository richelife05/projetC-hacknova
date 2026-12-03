#include "emploidutemps.h"
#include "evaluateur.h"

#include <QComboBox>
#include <QDate>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

// ===========================================================================
//  Fonctions utilitaires : jours, sérialisation, disponibilité
// ===========================================================================
namespace EmploiDuTemps {

QStringList nomsJours()
{
    return {"Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"};
}

QString nomJour(int jour)
{
    static const QStringList tous = {"Lundi", "Mardi", "Mercredi", "Jeudi",
                                     "Vendredi", "Samedi", "Dimanche"};
    return (jour >= 0 && jour < tous.size()) ? tous[jour] : QString();
}

// Format stocké dans DUREE : « jour|HHmm|HHmm|classe|module » séparés par « ; »
// (classe et module sont encodés en pourcentage pour pouvoir contenir | ; ou accents).
QString serialiser(const QList<Creneau> &planning)
{
    QStringList parts;
    for (const Creneau &c : planning) {
        parts << QString("%1|%2|%3|%4|%5")
                     .arg(c.jour)
                     .arg(c.debut.toString("HHmm"))
                     .arg(c.fin.toString("HHmm"))
                     .arg(QString::fromLatin1(QUrl::toPercentEncoding(c.classe)))
                     .arg(QString::fromLatin1(QUrl::toPercentEncoding(c.module)));
    }
    return parts.join(';');
}

QList<Creneau> deserialiser(const QString &texte)
{
    QList<Creneau> planning;
    const QStringList lignes = texte.split(';', Qt::SkipEmptyParts);
    for (const QString &ligne : lignes) {
        const QStringList f = ligne.split('|');
        if (f.size() != 5) continue;                       // ancienne valeur / texte libre : ignoré

        bool ok = false;
        const int jour = f[0].toInt(&ok);
        if (!ok || jour < 0 || jour >= kNbJours) continue;

        const QTime debut = QTime::fromString(f[1], "HHmm");
        const QTime fin   = QTime::fromString(f[2], "HHmm");
        if (!debut.isValid() || !fin.isValid()) continue;
        QTime finCorrigee = fin;
        if (finCorrigee > QTime(kHeureFin, 0)) finCorrigee = QTime(kHeureFin, 0);   // ancien créneau jusqu'à 18:00
        if (debut.hour() < kHeureDebut || debut.hour() >= kHeureFin || !(debut < finCorrigee)) continue;

        Creneau c;
        c.jour   = jour;
        c.debut  = debut;
        c.fin    = finCorrigee;
        c.classe = QUrl::fromPercentEncoding(f[3].toLatin1());
        c.module = QUrl::fromPercentEncoding(f[4].toLatin1());
        planning.append(c);
    }
    return planning;
}

const Creneau *creneauA(const QList<Creneau> &planning, const QDateTime &instant)
{
    const int jour = instant.date().dayOfWeek() - 1;      // Qt : 1 = lundi ... 7 = dimanche
    if (jour < 0 || jour >= kNbJours) return nullptr;     // dimanche : jamais disponible

    const QTime t = instant.time();
    if (t < QTime(kHeureDebut, 0) || !(t < QTime(kHeureFin, 0)))
        return nullptr;                                   // hors 08:00 - 17:00

    for (const Creneau &c : planning)
        if (c.jour == jour && !(t < c.debut) && t < c.fin)
            return &c;
    return nullptr;
}

int heuresCours(const QList<Creneau> &planning, int jour)
{
    int minutes = 0;
    for (const Creneau &c : planning)
        if (c.jour == jour) minutes += c.debut.secsTo(c.fin) / 60;
    return (minutes + 59) / 60;
}

// Plages libres CONTINUES d'au moins 4 h (08:00 – 17:00) d'un jour.
QList<QPair<int,int>> plagesLibres(const QList<Creneau> &planning, int jour)
{
    QList<QPair<int,int>> plages;
    if (planning.isEmpty() || jour < 0 || jour >= kNbJours) return plages;   // pas d'emploi du temps

    bool occupe[24] = {false};
    for (const Creneau &c : planning) {
        if (c.jour != jour) continue;
        for (int h = c.debut.hour(); h < c.fin.hour() && h < 24; ++h) occupe[h] = true;
    }
    int h = kHeureDebut;
    while (h < kHeureFin) {
        if (occupe[h]) { ++h; continue; }
        const int debut = h;
        while (h < kHeureFin && !occupe[h]) ++h;
        if (h - debut >= kHeuresLibresMin) plages.append(qMakePair(debut, h));
    }
    return plages;
}

QStringList joursLibres(const QList<Creneau> &planning)
{
    QStringList jours;
    for (int j = 0; j < kNbJours; ++j)
        if (!plagesLibres(planning, j).isEmpty()) jours << nomJour(j);
    return jours;
}

QString plagesTexte(const QList<Creneau> &planning)
{
    QStringList parts;
    for (int j = 0; j < kNbJours; ++j) {
        QStringList plages;
        for (const auto &p : plagesLibres(planning, j))
            plages << QString("%1:00–%2:00").arg(p.first, 2, 10, QChar('0')).arg(p.second, 2, 10, QChar('0'));
        if (!plages.isEmpty()) parts << nomJour(j) + " " + plages.join(" / ");
    }
    return parts.join(", ");
}

bool estActif(const QList<Creneau> &planning)
{
    return !joursLibres(planning).isEmpty();
}

// Disponible à cet instant = pas en cours de cours ET dans une plage libre d'au moins 4 h consécutives.
bool estDisponible(const QList<Creneau> &planning, const QDateTime &instant)
{
    if (planning.isEmpty()) return false;                         // pas d'emploi du temps : inactif
    const int jour = instant.date().dayOfWeek() - 1;
    if (jour < 0 || jour >= kNbJours) return false;               // dimanche
    const QTime t = instant.time();
    if (t < QTime(kHeureDebut, 0) || !(t < QTime(kHeureFin, 0))) return false;
    if (creneauA(planning, instant) != nullptr) return false;     // en cours de cours (rose)
    for (const auto &p : plagesLibres(planning, jour))
        if (t.hour() >= p.first && t.hour() < p.second) return true;   // plage verte
    return false;
}

// Lit le jour et l'heure exacts de l'horloge du système : aucune saisie manuelle.
bool estDisponibleMaintenant(const QList<Creneau> &planning)
{
    return estDisponible(planning, QDateTime::currentDateTime());
}

QString descriptionDisponibilite(const QList<Creneau> &planning, const QDateTime &instant)
{
    const int jour = instant.date().dayOfWeek() - 1;
    const QString quand = QString("%1 %2").arg(nomJour(jour), instant.time().toString("HH:mm"));

    if (planning.isEmpty())
        return QString("Non disponible — %1 (aucun emploi du temps défini : bouton « Durée »)").arg(quand);
    if (jour < 0 || jour >= kNbJours)
        return QString("Non disponible — %1 (dimanche)").arg(quand);
    const QTime t = instant.time();
    if (t < QTime(kHeureDebut, 0) || !(t < QTime(kHeureFin, 0)))
        return QString("Non disponible — %1 (hors 08:00 – 17:00)").arg(quand);
    if (const Creneau *c = creneauA(planning, instant))
        return QString("Non disponible — %1 (en cours : %2 de %3 à %4)")
            .arg(quand, c->module, c->debut.toString("HH:mm"), c->fin.toString("HH:mm"));
    for (const auto &p : plagesLibres(planning, jour))
        if (t.hour() >= p.first && t.hour() < p.second)
            return QString("Disponible — %1 (libre de %2:00 à %3:00, soit %4 h consécutives)")
                .arg(quand).arg(p.first, 2, 10, QChar('0')).arg(p.second, 2, 10, QChar('0')).arg(p.second - p.first);
    return QString("Non disponible — %1 (moins de %2 h libres consécutives ce jour-là)")
        .arg(quand).arg(kHeuresLibresMin);
}

QString descriptionActivite(const QList<Creneau> &planning, const QDateTime &instant)
{
    QString debut;
    if (planning.isEmpty())
        debut = "Inactif — aucun emploi du temps défini (bouton « Durée »)";
    else if (joursLibres(planning).isEmpty())
        debut = QString("Inactif — aucune plage libre de %1 h consécutives dans la semaine").arg(kHeuresLibresMin);
    else
        debut = "Actif — peut évaluer : " + plagesTexte(planning);
    return debut + "\nMaintenant : " + descriptionDisponibilite(planning, instant);
}

bool enregistrerDansOracle(const QString &idEvaluateur, const QList<Creneau> &planning, QString *err)
{
    return Evaluateur::enregistrerDuree(idEvaluateur, serialiser(planning), err);
}

bool chargerDepuisOracle(const QString &idEvaluateur, QList<Creneau> &planning, QString *err)
{
    QString texte;
    if (!Evaluateur::chargerDuree(idEvaluateur, texte, err)) return false;
    planning = deserialiser(texte);
    return true;
}

} // namespace EmploiDuTemps


// ===========================================================================
//  Thème sombre (même palette que gestion_evaluateurs.ui)
// ===========================================================================
static QString styleSombre()
{
    return QStringLiteral(
        "QDialog{background-color:#111827;color:#E5E7EB;font-family:Arial;font-size:13px;}"
        "QLabel{color:#E5E7EB;background:transparent;}"
        "QLabel#titre{font-size:22px;font-weight:900;color:#FFFFFF;}"
        "QLabel#sousTitre{color:#94A3B8;font-size:12px;}"
        "QLabel#info{background:#1E1B4B;border:1px solid #312E81;border-radius:8px;"
            "padding:10px;color:#C7D2FE;font-weight:700;}"
        "QLineEdit,QComboBox{background-color:#0B1020;border:1.5px solid #374151;border-radius:8px;"
            "padding:8px 12px;min-height:20px;color:#E5E7EB;selection-background-color:#6366F1;}"
        "QLineEdit:focus,QComboBox:focus{border:1.5px solid #6366F1;background-color:#111827;}"
        "QComboBox::drop-down{border:none;width:24px;}"
        "QComboBox QAbstractItemView{background-color:#111827;border:1px solid #374151;"
            "selection-background-color:#6366F1;selection-color:#FFFFFF;color:#E5E7EB;outline:none;}"
        "QTableWidget{background-color:#0B1020;border:1px solid #1F2937;gridline-color:#1F2937;"
            "color:#E5E7EB;outline:none;}"
        "QTableWidget::item{padding:3px;}"
        "QHeaderView::section{background-color:#111827;color:#818CF8;padding:8px;border:none;"
            "border-right:1px solid #1F2937;border-bottom:2px solid #6366F1;"
            "font-size:11px;font-weight:800;letter-spacing:1px;}"
        "QHeaderView::section:vertical{border-bottom:1px solid #1F2937;border-right:2px solid #6366F1;"
            "padding:4px 10px;}"
        "QTableCornerButton::section{background-color:#111827;border:none;}"
        "QPushButton{border-radius:8px;padding:10px 18px;font-weight:800;font-size:11px;letter-spacing:1px;}"
        "QPushButton#btnOk{background-color:#047857;color:#FFFFFF;border:none;}"
        "QPushButton#btnOk:hover{background-color:#34D399;}"
        "QPushButton#btnAnnuler{background-color:#475569;color:#E5E7EB;border:none;}"
        "QPushButton#btnAnnuler:hover{background-color:#64748B;color:#FFFFFF;}"
        "QPushButton#btnSupprimer{background-color:#B91C1C;color:#FFFFFF;border:none;}"
        "QPushButton#btnSupprimer:hover{background-color:#F87171;}"
        "QMessageBox{background-color:#111827;}"
        "QMessageBox QLabel{color:#E5E7EB;font-size:13px;}"
        "QMessageBox QPushButton{background-color:#4338CA;color:#FFFFFF;border:none;min-width:80px;}"
        "QMessageBox QPushButton:hover{background-color:#6366F1;}");
}

static QString libelleHeure(int h) { return QString("%1:00").arg(h, 2, 10, QChar('0')); }


// ===========================================================================
//  DialogCreneau : formulaire d'un créneau
// ===========================================================================
DialogCreneau::DialogCreneau(const Creneau &initial, bool existant, Verification verification,
                             QWidget *parent)
    : QDialog(parent), m_verification(std::move(verification))
{
    setWindowTitle(existant ? "Modifier le créneau" : "Nouveau créneau");
    setModal(true);
    setMinimumWidth(420);
    setStyleSheet(styleSombre());

    m_jour = new QComboBox(this);                       // Lundi - Samedi uniquement
    const QStringList jours = EmploiDuTemps::nomsJours();
    for (int j = 0; j < jours.size(); ++j) m_jour->addItem(jours[j], j);
    m_jour->setCurrentIndex(qBound(0, initial.jour, jours.size() - 1));

    m_debut = new QComboBox(this);                      // 08:00 ... 17:00
    for (int h = EmploiDuTemps::kHeureDebut; h < EmploiDuTemps::kHeureFin; ++h)
        m_debut->addItem(libelleHeure(h), h);
    const int hDebut = qBound(EmploiDuTemps::kHeureDebut, initial.debut.hour(), EmploiDuTemps::kHeureFin - 1);
    m_debut->setCurrentIndex(m_debut->findData(hDebut));

    m_fin = new QComboBox(this);                        // début + 1h ... 17:00
    for (int h = hDebut + 1; h <= EmploiDuTemps::kHeureFin; ++h)
        m_fin->addItem(libelleHeure(h), h);
    int hFin = qBound(hDebut + 1, initial.fin.hour(), EmploiDuTemps::kHeureFin);
    m_fin->setCurrentIndex(m_fin->findData(hFin));

    // Module = projet du hackathon (liste modifiable : on peut aussi taper un autre nom).
    m_module = new QComboBox(this);
    m_module->setEditable(true);
    m_module->setInsertPolicy(QComboBox::NoInsert);
    m_module->addItems({"Smart Campus", "Green City", "Health AI", "FinTech Junior", "Cyber Défense"});
    m_module->lineEdit()->setMaxLength(40);
    m_module->lineEdit()->setPlaceholderText("ex. Smart Campus");
    if (initial.module.isEmpty()) m_module->setCurrentIndex(-1);
    else                          m_module->setCurrentText(initial.module);

    QLabel *titre = new QLabel(existant ? "Modifier le créneau" : "Nouveau créneau", this);
    titre->setObjectName("titre");
    QLabel *sous = new QLabel("Plage autorisée : Lundi – Samedi, de 08:00 à 17:00.", this);
    sous->setObjectName("sousTitre");

    QFormLayout *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeft);
    form->setSpacing(10);
    form->addRow("Jour", m_jour);
    form->addRow("Heure de début", m_debut);
    form->addRow("Heure de fin", m_fin);
    form->addRow("Module", m_module);

    QPushButton *ok = new QPushButton("Enregistrer", this);
    ok->setObjectName("btnOk");
    ok->setDefault(true);
    QPushButton *annuler = new QPushButton("Annuler", this);
    annuler->setObjectName("btnAnnuler");

    QHBoxLayout *boutons = new QHBoxLayout;
    if (existant) {
        QPushButton *suppr = new QPushButton("Supprimer", this);
        suppr->setObjectName("btnSupprimer");
        boutons->addWidget(suppr);
        connect(suppr, &QPushButton::clicked, this, [this]() { m_supprimer = true; accept(); });
    }
    boutons->addStretch();
    boutons->addWidget(annuler);
    boutons->addWidget(ok);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 18, 22, 18);
    root->setSpacing(12);
    root->addWidget(titre);
    root->addWidget(sous);
    root->addLayout(form);
    root->addLayout(boutons);

    connect(m_debut, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &DialogCreneau::debutChange);
    connect(ok, &QPushButton::clicked, this, &DialogCreneau::valider);
    connect(annuler, &QPushButton::clicked, this, &QDialog::reject);
}

// L'heure de fin est toujours comprise entre (début + 1h) et 17:00.
void DialogCreneau::debutChange()
{
    const int hDebut = m_debut->currentData().toInt();
    const int ancienne = m_fin->currentData().toInt();
    m_fin->clear();
    for (int h = hDebut + 1; h <= EmploiDuTemps::kHeureFin; ++h)
        m_fin->addItem(libelleHeure(h), h);
    m_fin->setCurrentIndex(m_fin->findData(ancienne > hDebut ? ancienne : hDebut + 1));
}

Creneau DialogCreneau::creneau() const
{
    Creneau c;
    c.jour   = m_jour->currentData().toInt();
    c.debut  = QTime(m_debut->currentData().toInt(), 0);
    c.fin    = QTime(m_fin->currentData().toInt(), 0);
    c.classe.clear();                       // la classe n'est plus saisie
    c.module = m_module->currentText().trimmed();
    return c;
}

void DialogCreneau::valider()
{
    const Creneau c = creneau();

    if (c.debut.hour() < EmploiDuTemps::kHeureDebut || c.fin.hour() > EmploiDuTemps::kHeureFin
        || !(c.debut < c.fin)) {
        QMessageBox::warning(this, "Horaire invalide",
                             "Le créneau doit être compris entre 08:00 et 17:00, "
                             "avec une heure de fin postérieure à l'heure de début.");
        return;
    }
    if (c.module.isEmpty()) {
        QMessageBox::warning(this, "Champ obligatoire", "Veuillez saisir le module (ex. Smart Campus).");
        m_module->setFocus();
        return;
    }
    if (m_verification) {
        const QString erreur = m_verification(c);
        if (!erreur.isEmpty()) {
            QMessageBox::warning(this, "Créneau impossible", erreur);
            return;
        }
    }
    accept();
}


// ===========================================================================
//  DialogEmploiDuTemps : grille hebdomadaire façon Google Calendar
// ===========================================================================
DialogEmploiDuTemps::DialogEmploiDuTemps(const QString &titreEvaluateur, const QList<Creneau> &planning,
                                         const QString &idOracle, QWidget *parent)
    : QDialog(parent), m_planning(planning), m_idOracle(idOracle)
{
    setWindowTitle("Durée — Emploi du temps de l'évaluateur");
    setModal(true);
    resize(1050, 760);
    setMinimumSize(900, 640);
    setStyleSheet(styleSombre());

    QLabel *titre = new QLabel("Emploi du temps hebdomadaire — " + titreEvaluateur, this);
    titre->setObjectName("titre");
    QLabel *sous = new QLabel("Cliquez sur une cellule pour ajouter une séance de cours (Lundi – Samedi, 08:00 – 17:00). "
                              "Rose = en cours (ne peut pas évaluer) • Vert = libre (peut évaluer un projet). "
                              "Il faut 4 h libres consécutives dans la journée, sinon le jour est indisponible.", this);
    sous->setObjectName("sousTitre");
    sous->setWordWrap(true);

    m_info = new QLabel(this);
    m_info->setObjectName("info");
    m_info->setWordWrap(true);

    const int nbLignes = EmploiDuTemps::kHeureFin - EmploiDuTemps::kHeureDebut;   // 9 lignes
    // +1 ligne de fermeture : l'étiquette « 17:00 » marque la fin de la journée (ligne non cliquable)
    m_table = new QTableWidget(nbLignes + 1, EmploiDuTemps::kNbJours, this);
    m_table->setHorizontalHeaderLabels(EmploiDuTemps::nomsJours());
    QStringList heures;
    for (int h = EmploiDuTemps::kHeureDebut; h <= EmploiDuTemps::kHeureFin; ++h) heures << libelleHeure(h);   // 08:00 ... 17:00
    m_table->setVerticalHeaderLabels(heures);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->verticalHeader()->setMinimumSectionSize(24);
    m_table->verticalHeader()->setSectionResizeMode(nbLignes, QHeaderView::Fixed);   // ligne « 17:00 » fine
    m_table->setRowHeight(nbLignes, 26);
    // L'étiquette « 08:00 » est alignée sur le haut de la ligne = début réel de l'heure
    // (avant, elle était au milieu de la ligne, ce qui faisait croire que les blocs étaient décalés).
    m_table->verticalHeader()->setDefaultAlignment(Qt::AlignRight | Qt::AlignTop);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->setShowGrid(true);
    m_table->setCursor(Qt::PointingHandCursor);

    QPushButton *enregistrer = new QPushButton("Enregistrer", this);
    enregistrer->setObjectName("btnOk");
    QPushButton *fermer = new QPushButton("Fermer", this);
    fermer->setObjectName("btnAnnuler");
    QHBoxLayout *boutons = new QHBoxLayout;
    boutons->addStretch();
    boutons->addWidget(fermer);
    boutons->addWidget(enregistrer);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 18, 22, 18);
    root->setSpacing(12);
    root->addWidget(titre);
    root->addWidget(sous);
    root->addWidget(m_info);
    root->addWidget(m_table, 1);
    root->addLayout(boutons);

    connect(m_table, &QTableWidget::cellClicked, this, &DialogEmploiDuTemps::celluleCliquee);
    connect(enregistrer, &QPushButton::clicked, this, &DialogEmploiDuTemps::enregistrerTout);
    connect(fermer, &QPushButton::clicked, this, &QDialog::reject);

    rafraichirGrille();
}

int DialogEmploiDuTemps::indexCreneauSur(int jour, int heure) const
{
    for (int i = 0; i < m_planning.size(); ++i) {
        const Creneau &c = m_planning[i];
        if (c.jour == jour && heure >= c.debut.hour() && heure < c.fin.hour())
            return i;
    }
    return -1;
}

bool DialogEmploiDuTemps::chevauche(const Creneau &c, int ignorer) const
{
    for (int i = 0; i < m_planning.size(); ++i) {
        if (i == ignorer) continue;
        const Creneau &o = m_planning[i];
        if (o.jour == c.jour && c.debut < o.fin && o.debut < c.fin)
            return true;
    }
    return false;
}

void DialogEmploiDuTemps::rafraichirGrille()
{
    std::sort(m_planning.begin(), m_planning.end(), [](const Creneau &a, const Creneau &b) {
        return a.jour != b.jour ? a.jour < b.jour : a.debut < b.debut;
    });

    for (int r = 0; r < m_table->rowCount(); ++r)
        for (int c = 0; c < m_table->columnCount(); ++c)
            m_table->removeCellWidget(r, c);
    m_table->clearSpans();
    m_table->clearContents();

    // Cellules vides cliquables ; la colonne du jour courant est légèrement éclairée.
    const int aujourdhui = QDate::currentDate().dayOfWeek() - 1;
    const int ligneFin = m_table->rowCount() - 1;                 // ligne « 17:00 » (fermeture)
    for (int r = 0; r < m_table->rowCount(); ++r) {
        for (int c = 0; c < m_table->columnCount(); ++c) {
            QTableWidgetItem *it = new QTableWidgetItem;
            it->setFlags(r == ligneFin ? Qt::NoItemFlags : Qt::ItemIsEnabled);
            if (r == ligneFin) it->setBackground(QColor("#111827"));
            else if (c == aujourdhui) it->setBackground(QColor("#0F1A36"));
            m_table->setItem(r, c, it);
        }
    }

    // Heures libres (vert) : uniquement les plages libres d'au moins 4 h CONSÉCUTIVES.
    // Les clics traversent le label.
    for (int j = 0; j < EmploiDuTemps::kNbJours; ++j) {
        for (const auto &plage : EmploiDuTemps::plagesLibres(m_planning, j)) {
            for (int h = plage.first; h < plage.second; ++h) {
                QLabel *libre = new QLabel("Libre");
                libre->setAlignment(Qt::AlignCenter);
                libre->setAttribute(Qt::WA_TransparentForMouseEvents, true);
                libre->setStyleSheet("background-color:#065F46;color:#A7F3D0;font-size:10px;"
                                     "font-weight:700;border-radius:4px;margin:2px;");
                m_table->setCellWidget(h - EmploiDuTemps::kHeureDebut, j, libre);
            }
        }
    }

    for (const Creneau &c : m_planning) {
        const int ligne = c.debut.hour() - EmploiDuTemps::kHeureDebut;
        const int duree = c.fin.hour() - c.debut.hour();
        if (ligne < 0 || duree < 1 || c.jour < 0 || c.jour >= EmploiDuTemps::kNbJours) continue;

        if (duree > 1) m_table->setSpan(ligne, c.jour, duree, 1);   // fusion des lignes

        const QString plage = QString("%1 – %2").arg(c.debut.toString("HH:mm"), c.fin.toString("HH:mm"));
        QTableWidgetItem *it = m_table->item(ligne, c.jour);
        it->setToolTip(QString("%1 — %2\nModule : %3\nCliquez pour modifier")
                           .arg(EmploiDuTemps::nomJour(c.jour), plage, c.module));

        // Bloc coloré (QLabel) : fiable malgré la feuille de style ; les clics traversent le label
        // et arrivent à la cellule, donc « cliquer sur un bloc pour le modifier » fonctionne.
        QLabel *bloc = new QLabel(QString("%1\n%2").arg(c.module, plage));
        bloc->setAlignment(Qt::AlignCenter);
        bloc->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        bloc->setStyleSheet(QString("background-color:%1;color:#FFFFFF;font-weight:800;"
                                    "border-radius:6px;margin:2px;")
                                .arg("#BE185D"));          // rose = en cours de cours (occupé)
        m_table->setCellWidget(ligne, c.jour, bloc);
    }

    const QDateTime maintenant = QDateTime::currentDateTime();
    const QString libres = EmploiDuTemps::plagesTexte(m_planning);
    const QString statut = libres.isEmpty() ? QString("Statut : Inactif (aucune plage libre de 4 h consécutives)")
                                            : "Statut : Actif (peut évaluer : " + libres + ")";
    m_info->setText(statut + "   •   Maintenant : "
                    + EmploiDuTemps::descriptionDisponibilite(m_planning, maintenant)
                    + QString("   •   %1 créneau(x) enregistré(s)").arg(m_planning.size()));
}

void DialogEmploiDuTemps::celluleCliquee(int ligne, int colonne)
{
    if (ligne >= EmploiDuTemps::kHeureFin - EmploiDuTemps::kHeureDebut) return;   // ligne « 17:00 » : fin de journée
    const int heure = EmploiDuTemps::kHeureDebut + ligne;
    const int idx = indexCreneauSur(colonne, heure);

    if (idx < 0) {                                     // cellule libre -> nouveau créneau
        Creneau c;
        c.jour  = colonne;
        c.debut = QTime(heure, 0);
        c.fin   = QTime(heure + 1, 0);
        DialogCreneau dlg(c, false, [this](const Creneau &n) -> QString {
            return chevauche(n, -1) ? "Ce créneau chevauche une autre séance du même jour." : QString();
        }, this);
        if (dlg.exec() != QDialog::Accepted) return;
        m_planning.append(dlg.creneau());
    } else {                                           // créneau existant -> modifier / supprimer
        DialogCreneau dlg(m_planning[idx], true, [this, idx](const Creneau &n) -> QString {
            return chevauche(n, idx) ? "Ce créneau chevauche une autre séance du même jour." : QString();
        }, this);
        if (dlg.exec() != QDialog::Accepted) return;
        if (dlg.suppressionDemandee()) m_planning.removeAt(idx);
        else                           m_planning[idx] = dlg.creneau();
    }
    rafraichirGrille();
}

// Bouton global « Enregistrer » : valide tout l'emploi du temps.
void DialogEmploiDuTemps::enregistrerTout()
{
    const QString texte = EmploiDuTemps::serialiser(m_planning);
    if (texte.toUtf8().size() > 4000) {
        QMessageBox::warning(this, "Emploi du temps trop long",
                             "L'emploi du temps dépasse la taille de la colonne DUREE (4000 octets). "
                             "Supprimez quelques créneaux.");
        return;
    }

    if (!m_idOracle.isEmpty()) {                       // évaluateur déjà présent dans Oracle
        QString err;
        if (!EmploiDuTemps::enregistrerDansOracle(m_idOracle, m_planning, &err)) {
            QMessageBox::critical(this, "Erreur Oracle",
                                  "Enregistrement de l'emploi du temps impossible :\n" + err);
            return;
        }
        QMessageBox::information(this, "Emploi du temps enregistré",
                                 QString("L'emploi du temps (%1 créneau(x)) a été enregistré dans Oracle "
                                         "(colonne DUREE) et vérifié par relecture.\n\n%2")
                                     .arg(m_planning.size())
                                     .arg(EmploiDuTemps::descriptionActivite(m_planning, QDateTime::currentDateTime())));
    } else {
        QMessageBox::information(this, "Emploi du temps validé",
                                 "L'emploi du temps est validé. Il sera stocké dans Oracle (colonne DUREE) "
                                 "lorsque vous cliquerez sur « Ajouter » dans le formulaire.");
    }
    accept();
}
