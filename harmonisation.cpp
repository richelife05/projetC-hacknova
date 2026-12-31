#include "harmonisation.h"
#include "apparence.h"

#include <QAbstractItemModel>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QBoxLayout>
#include <QCalendarWidget>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFontMetrics>
#include <QFrame>
#include <QPixmap>
#include <QTransform>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QTableView>
#include <QTabBar>
#include <QRegularExpression>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

namespace Harmonisation {

namespace {

QList<QPointer<QWidget>> &racines()
{
    static QList<QPointer<QWidget>> r;
    return r;
}

// ---------------------------------------------------------------------------
// Périmètre : widgets des modules (et de leurs dialogues), sauf exceptions
// ---------------------------------------------------------------------------
bool dansModule(const QWidget *w)
{
    for (const QWidget *p = w; p; p = p->parentWidget())
        for (const auto &r : racines())
            if (r == p) return true;
    return false;
}

bool exclu(const QWidget *w)
{
    for (const QWidget *p = w; p; p = p->parentWidget()) {
        if (qobject_cast<const QCalendarWidget *>(p) || qobject_cast<const QMessageBox *>(p)) return true;
        if (p->inherits("DialogEmploiDuTemps")) return true;          // grille horaire colorée de Chahd
        if (p->property("hn_garder").toBool()) return true;
    }
    return false;
}

// Widget de la coque (déjà au thème) : propriété "hn" posée par MainWindow, sauf les nôtres
bool estCoque(const QWidget *w)
{
    const QVariant hn = w->property("hn");
    return hn.isValid() && hn.toString() != QLatin1String("unifie");
}

bool dansCellule(const QWidget *w)
{
    for (const QWidget *p = w->parentWidget(); p; p = p->parentWidget())
        if (qobject_cast<const QAbstractItemView *>(p)) return true;
    return false;
}

// ---------------------------------------------------------------------------
// Couleurs et images
// ---------------------------------------------------------------------------
QString hex(const QColor &c) { return c.name(QColor::HexRgb); }
QString rgba(const QColor &c, int a) { return QString("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(a); }

QString imageChevron(bool haut)
{
    const QColor c = Apparence::palette().texteDoux;
    const QString dossier = QDir::temp().filePath("hacknova_ui");
    QDir().mkpath(dossier);
    const QString f = dossier + QString("/chevron_%1_%2.png").arg(haut ? "haut" : "bas", hex(c).mid(1));
    if (!QFile::exists(f)) {
        QPixmap pm = Apparence::icone("chevron", c, 32).pixmap(32, 32);
        if (haut) pm = pm.transformed(QTransform().rotate(180));
        pm.save(f);
    }
    return QDir::fromNativeSeparators(f);
}

QString sansAccents(QString t)
{
    t = t.toLower();
    const QString avec = QStringLiteral("àâäéèêëîïôöùûüç"), sans = QStringLiteral("aaaeeeeiioouuuc");
    for (int i = 0; i < avec.size(); ++i) t.replace(avec[i], sans[i]);
    return t;
}

// ---------------------------------------------------------------------------
// Feuilles de style unifiées
// ---------------------------------------------------------------------------
QString qssTable()
{
    const auto &p = Apparence::palette();
    const bool s = Apparence::estSombre();
    return QString(R"(
QTableView, QTableWidget { background:%1; alternate-background-color:%2; color:%3; border:1px solid %4; border-radius:14px;
  gridline-color:transparent; selection-background-color:%5; selection-color:%3; font-size:13px; outline:0; }
QTableView::item { padding:0 10px; border:none; border-bottom:1px solid %6; }
QTableView::item:hover { background:%7; }
QTableView::item:selected { background:%5; color:%3; }
QHeaderView { background:transparent; border:none; }
QHeaderView::section:horizontal { background:%8; color:%9; border:none; border-bottom:1px solid %4; padding:12px 10px;
  font-size:12px; font-weight:700; letter-spacing:0.2px; }
QHeaderView::section:horizontal:first { border-top-left-radius:13px; }
QHeaderView::section:horizontal:last { border-top-right-radius:13px; }
QTableCornerButton::section { background:%8; border:none; }
QTableView QWidget { background:transparent; }
)")
        .arg(hex(p.carte), hex(s ? p.carte.lighter(106) : p.carteAlt), hex(p.texte), hex(p.bordure))
        .arg(rgba(p.accent, s ? 48 : 34), rgba(p.bordure, s ? 150 : 210), rgba(p.accent, s ? 22 : 16))
        .arg(hex(s ? p.carteAlt : p.fondAlt), hex(p.texteDoux));
}

QString qssChamp(bool etroit = false)
{
    const auto &p = Apparence::palette();
    const bool s = Apparence::estSombre();
    const QString fond = hex(s ? p.fondAlt : p.carte);
    return QString(R"(
QLineEdit, QTextEdit, QPlainTextEdit, QComboBox, QAbstractSpinBox {
  background:%1; color:%2; border:1px solid %3; border-radius:10px; padding:%13; font-size:13px;
  selection-background-color:%4; selection-color:#FFFFFF; }
QLineEdit:hover, QTextEdit:hover, QPlainTextEdit:hover, QComboBox:hover, QAbstractSpinBox:hover { border:1px solid %5; }
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QComboBox:focus, QAbstractSpinBox:focus { border:1px solid %6; background:%7; }
QLineEdit:read-only { color:%8; background:%9; }
QLineEdit:disabled, QComboBox:disabled, QAbstractSpinBox:disabled { color:%10; background:%9; }
QComboBox { padding-right:%14px; }
QComboBox::drop-down, QDateTimeEdit::drop-down { subcontrol-origin:padding; subcontrol-position:center right; width:%15px; border:none; background:transparent; image:none; }
QComboBox::down-arrow, QDateTimeEdit::down-arrow { image:url(%11); width:14px; height:14px; border:none; background:transparent; }
QComboBox QAbstractItemView { background:%7; color:%2; border:1px solid %3; border-radius:8px; padding:4px; outline:0;
  selection-background-color:%4; selection-color:#FFFFFF; }
QAbstractSpinBox { padding-right:%16px; }
QAbstractSpinBox::up-button { subcontrol-origin:border; subcontrol-position:top right; width:22px; border:none; background:transparent; margin:3px 3px 0 0; }
QAbstractSpinBox::down-button { subcontrol-origin:border; subcontrol-position:bottom right; width:22px; border:none; background:transparent; margin:0 3px 3px 0; }
QAbstractSpinBox::up-arrow { image:url(%12); width:11px; height:11px; }
QAbstractSpinBox::down-arrow { image:url(%11); width:11px; height:11px; }
)")
        .arg(fond, hex(p.texte), hex(p.bordure), hex(p.secondaire))
        .arg(rgba(p.accent, 140), hex(p.accent), hex(p.carte), hex(p.texteDoux), hex(s ? p.fond : p.fondAlt))
        .arg(hex(p.texteFaible), imageChevron(false), imageChevron(true))
        .arg(etroit ? "4px 6px" : "6px 12px", etroit ? "22" : "32", etroit ? "20" : "30", etroit ? "20" : "26");
}

enum class Role { Primaire, Succes, Danger, Secondaire, Voir };

Role roleBouton(const QString &texte)
{
    const QString t = sansAccents(texte);
    if (t.contains("voir") || t.contains("detail") || t.contains("consulter")) return Role::Voir;
    if (t.contains("supprim") || t.startsWith("suppr") || t.contains("deconnexion") || t.contains("retirer")) return Role::Danger;
    if (t.contains("ajouter") || t.contains("enregistrer") || t.contains("valider") || t.contains("confirmer")
        || t.contains("export") || t.contains("pdf") || t.contains("csv")) return Role::Succes;
    if (t.contains("annuler") || t.contains("trier") || t.contains("tri ") || t.contains("fermer") || t.contains("parcourir")
        || t.contains("ports") || t.contains("retour") || t.contains("effacer") || t.contains("vider")
        || t.contains("actualiser") || t.contains("reinitialiser")) return Role::Secondaire;
    return Role::Primaire;
}

QString qssBouton(Role r, bool compact)
{
    const auto &p = Apparence::palette();
    const bool s = Apparence::estSombre();
    const QString forme = compact ? "border-radius:8px; padding:0 10px; font-size:11px; font-weight:700;"
                                  : "border-radius:10px; padding:8px 16px; font-size:12px; font-weight:700; letter-spacing:0.4px;";
    const QColor accent = Apparence::teinte(QColor("#4F46E5")), accent2 = Apparence::teinte(QColor("#7C3AED"));
    const QColor clair = Apparence::teinte(QColor("#6366F1"));
    switch (r) {
    case Role::Primaire:
        return QString("QPushButton{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 %1,stop:1 %2);color:#FFFFFF;border:none;%3}"
                       "QPushButton:hover{background:%4;}QPushButton:pressed{background:%1;}"
                       "QPushButton:checked{background:%2;}"
                       "QPushButton:disabled{background:%5;color:%6;}")
            .arg(hex(accent), hex(accent2), forme, hex(clair), hex(p.bordure), hex(p.texteFaible));
    case Role::Succes:
        return QString("QPushButton{background:%1;color:#FFFFFF;border:none;%2}QPushButton:hover{background:%3;}"
                       "QPushButton:pressed{background:%4;}QPushButton:disabled{background:%5;color:%6;}")
            .arg(hex(QColor("#059669")), forme, hex(QColor("#10B981")), hex(QColor("#047857")), hex(p.bordure), hex(p.texteFaible));
    case Role::Danger:
        if (compact)
            return QString("QPushButton{background:%1;color:%2;border:1px solid %3;%4}QPushButton:hover{background:%5;color:#FFFFFF;border-color:%5;}"
                           "QPushButton:disabled{background:transparent;color:%6;border-color:%7;}")
                .arg(rgba(p.danger, s ? 38 : 22), hex(s ? QColor("#FCA5A5") : QColor("#B91C1C")), rgba(p.danger, 110), forme,
                     hex(QColor("#DC2626")), hex(p.texteFaible), hex(p.bordure));
        return QString("QPushButton{background:%1;color:#FFFFFF;border:none;%2}QPushButton:hover{background:%3;}"
                       "QPushButton:disabled{background:%4;color:%5;}")
            .arg(hex(QColor("#DC2626")), forme, hex(QColor("#EF4444")), hex(p.bordure), hex(p.texteFaible));
    case Role::Voir:
    case Role::Secondaire:
        return QString("QPushButton{background:%1;color:%2;border:1px solid %3;%4}QPushButton:hover{border-color:%5;color:%5;background:%6;}"
                       "QPushButton:checked{background:%7;color:#FFFFFF;border-color:%7;}"
                       "QPushButton:disabled{color:%8;}")
            .arg(hex(s ? p.carteAlt : p.carte), hex(p.texte), hex(p.bordure), forme, hex(p.accent), rgba(p.accent, 22),
                 hex(accent), hex(p.texteFaible));
    }
    return {};
}

QColor couleurIcone(Role r)
{
    const auto &p = Apparence::palette();
    if (r == Role::Danger) return Apparence::estSombre() ? QColor("#FCA5A5") : QColor("#B91C1C");
    if (r == Role::Voir || r == Role::Secondaire) return p.texte;
    return QColor("#FFFFFF");
}

// ---------------------------------------------------------------------------
// Application d'un style « unifié » à un widget (mémorisé pour le changement de mode)
// ---------------------------------------------------------------------------
void poser(QWidget *w, const QString &genre, const QString &qss)
{
    w->setProperty("hn", "unifie");
    w->setProperty("hn_u", genre);
    w->setProperty("hn_u_qss", qss);
    if (w->styleSheet() != qss) w->setStyleSheet(qss);
}

bool champEtroit(QWidget *w)
{
    return (qobject_cast<QComboBox *>(w) || qobject_cast<QAbstractSpinBox *>(w)) && w->width() < 150;
}

void styliserChamp(QWidget *w)
{
    const bool e = champEtroit(w);
    poser(w, e ? "champ_etroit" : "champ", qssChamp(e));
}

void styliserBouton(QPushButton *b, bool compact)
{
    const Role r = roleBouton(b->text());
    poser(b, compact ? "bouton_compact" : "bouton", qssBouton(r, compact));
    if (!compact) {
        QFont f = b->font();
        f.setCapitalization(QFont::AllUppercase);
        b->setFont(f);
    }
    b->setCursor(Qt::PointingHandCursor);
}

// ---------------------------------------------------------------------------
// Fiche « Voir » : lecture seule, valeurs lues dans la ligne du tableau
// ---------------------------------------------------------------------------
QString texteCellule(QTableView *v, const QModelIndex &idx)
{
    QString t = idx.data(Qt::DisplayRole).toString().trimmed();
    if (t.isEmpty()) {
        if (QWidget *w = v->indexWidget(idx)) {
            QStringList morceaux;
            for (QLabel *l : w->findChildren<QLabel *>()) if (!l->text().trimmed().isEmpty()) morceaux << l->text().trimmed();
            for (QPushButton *b : w->findChildren<QPushButton *>()) if (!b->text().trimmed().isEmpty()) morceaux << b->text().trimmed();
            t = morceaux.join(" · ");
        }
    }
    return t;
}

QLabel *etiquette(const QString &t, const char *role, bool wrap = false)
{
    auto *l = new QLabel(t);
    l->setProperty("hn", role);
    l->setWordWrap(wrap);
    return l;
}

void afficherFiche(QTableView *v, const QPersistentModelIndex &ligne, int colActions,
                   QPointer<QPushButton> modifier, QPointer<QPushButton> supprimer)
{
    if (!v || !ligne.isValid()) return;
    QAbstractItemModel *m = v->model();
    const int r = ligne.row();
    const auto &p = Apparence::palette();

    QDialog dlg(v->window());
    dlg.setProperty("hn", "dialogue");
    dlg.setWindowTitle("Fiche détaillée");
    dlg.setMinimumWidth(620);
    auto *racine = new QVBoxLayout(&dlg);
    racine->setContentsMargins(26, 24, 26, 20);
    racine->setSpacing(16);

    // En-tête : pastille + titre (2e colonne) + identifiant (1re colonne)
    const QString id = texteCellule(v, m->index(r, 0));
    QString titre = m->columnCount() > 1 ? texteCellule(v, m->index(r, 1)) : id;
    if (m->columnCount() > 2 && colActions != 2) {
        const QString h2 = sansAccents(m->headerData(2, Qt::Horizontal).toString());
        if (h2.contains("prenom")) titre = texteCellule(v, m->index(r, 2)) + " " + titre;
    }
    auto *entete = new QHBoxLayout;
    entete->setSpacing(14);
    auto *pastille = new QLabel;
    pastille->setFixedSize(52, 52);
    pastille->setAlignment(Qt::AlignCenter);
    pastille->setStyleSheet(QString("background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 %1,stop:1 %2);border-radius:14px;")
                                .arg(hex(Apparence::teinte(QColor("#4F46E5"))), hex(Apparence::teinte(QColor("#A855F7")))));
    pastille->setProperty("hn", "pastille");
    pastille->setPixmap(Apparence::icone("fiche", Qt::white, 26).pixmap(26, 26));
    auto *textes = new QVBoxLayout;
    textes->setSpacing(2);
    textes->addWidget(etiquette(titre.isEmpty() ? QString("Détails") : titre, "titre"));
    textes->addWidget(etiquette(m->headerData(0, Qt::Horizontal).toString() + " : " + id, "doux"));
    entete->addWidget(pastille);
    entete->addLayout(textes, 1);
    racine->addLayout(entete);

    auto *sep = new QFrame;
    sep->setProperty("hn", "separateur");
    racine->addWidget(sep);

    // Champs en deux colonnes
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(14);
    grille->setVerticalSpacing(12);
    int n = 0;
    for (int c = 0; c < m->columnCount(); ++c) {
        if (c == colActions || v->isColumnHidden(c)) continue;
        const QString entete = m->headerData(c, Qt::Horizontal).toString().trimmed();
        if (entete.isEmpty() && c > 0) continue;
        QString valeur = texteCellule(v, m->index(r, c));
        auto *carte = new QFrame;
        carte->setProperty("hn", "carteAlt");
        auto *cv = new QVBoxLayout(carte);
        cv->setContentsMargins(14, 10, 14, 11);
        cv->setSpacing(3);
        auto *le = etiquette(entete.toUpper(), "faible");
        auto *va = etiquette(valeur.isEmpty() ? QString("—") : valeur, "texte", true);
        va->setTextInteractionFlags(Qt::TextSelectableByMouse);
        const QVariant fg = m->index(r, c).data(Qt::ForegroundRole);
        if (fg.canConvert<QBrush>() && fg.value<QBrush>().style() != Qt::NoBrush)
            va->setStyleSheet(QString("color:%1; font-weight:700;").arg(hex(fg.value<QBrush>().color())));
        cv->addWidget(le);
        cv->addWidget(va);
        grille->addWidget(carte, n / 2, n % 2);
        ++n;
    }
    racine->addLayout(grille);
    racine->addStretch();

    // Actions : les boutons d'origine du module (même logique)
    auto *bas = new QHBoxLayout;
    bas->setSpacing(10);
    auto *note = etiquette("Lecture seule · données de la base Oracle", "faible");
    bas->addWidget(note);
    bas->addStretch();
    auto *fermer = new QPushButton("Fermer");
    fermer->setProperty("hn", "secondaire");
    fermer->setCursor(Qt::PointingHandCursor);
    QObject::connect(fermer, &QPushButton::clicked, &dlg, &QDialog::reject);
    bas->addWidget(fermer);
    if (supprimer && supprimer->isEnabled()) {
        auto *b = new QPushButton("  Supprimer");
        b->setProperty("hn", "danger");
        b->setIcon(Apparence::icone("poubelle", Qt::white, 16));
        b->setCursor(Qt::PointingHandCursor);
        QObject::connect(b, &QPushButton::clicked, &dlg, [&dlg, supprimer]() {
            dlg.accept();
            if (supprimer) QTimer::singleShot(0, supprimer, [supprimer]() { if (supprimer) supprimer->click(); });
        });
        bas->addWidget(b);
    }
    if (modifier && modifier->isEnabled()) {
        auto *b = new QPushButton("  Modifier");
        b->setProperty("hn", "primaire");
        b->setIcon(Apparence::icone("crayon", Qt::white, 16));
        b->setCursor(Qt::PointingHandCursor);
        QObject::connect(b, &QPushButton::clicked, &dlg, [&dlg, modifier]() {
            dlg.accept();
            if (modifier) QTimer::singleShot(0, modifier, [modifier]() { if (modifier) modifier->click(); });
        });
        bas->addWidget(b);
    }
    racine->addLayout(bas);
    Q_UNUSED(p);
    v->selectRow(r);
    dlg.exec();
}

// ---------------------------------------------------------------------------
// Tableaux
// ---------------------------------------------------------------------------
// Rôle d'un bouton de cellule : mémorisé au premier passage (le texte peut ensuite être masqué)
QString roleAction(QPushButton *b)
{
    const QString memo = b->property("hn_u_role").toString();
    if (!memo.isEmpty()) return memo;
    const QString t = sansAccents(b->text());
    QString r;
    if (b->property("hn_u_voir_ajoute").toBool() || t.contains("voir") || t.contains("consulter")) r = "voir";
    else if (t.contains("modif") || t.contains("editer")) r = "modifier";
    else if (t.contains("supp")) r = "supprimer";
    if (!r.isEmpty()) b->setProperty("hn_u_role", r);
    return r;
}

int colonneActions(QTableView *v)
{
    QAbstractItemModel *m = v->model();
    if (!m) return -1;
    const int lignes = qMin(m->rowCount(), 4);
    for (int c = m->columnCount() - 1; c >= 0; --c)
        for (int r = 0; r < lignes; ++r)
            if (QWidget *w = v->indexWidget(m->index(r, c)))
                for (QPushButton *b : w->findChildren<QPushButton *>())
                    if (!roleAction(b).isEmpty() && roleAction(b) != "voir") return c;
    return -1;
}

constexpr int kLargeurBouton = 100, kLargeurIcone = 36, kHauteurBouton = 32, kEspace = 6, kMarge = 22;

int largeurActions(bool compact) { return 3 * (compact ? kLargeurIcone : kLargeurBouton) + 2 * kEspace + kMarge; }

void decorerCelluleActions(QTableView *v, int ligne, int col, bool compact)
{
    QAbstractItemModel *m = v->model();
    QWidget *cont = v->indexWidget(m->index(ligne, col));
    if (!cont) return;
    auto *lay = qobject_cast<QBoxLayout *>(cont->layout());
    QPointer<QPushButton> voir, modifier, supprimer;
    for (QPushButton *b : cont->findChildren<QPushButton *>()) {
        const QString r = roleAction(b);
        if (r == "voir") voir = b;
        else if (r == "modifier") modifier = b;
        else if (r == "supprimer") supprimer = b;
        else styliserBouton(b, true);
    }
    if (!modifier && !supprimer) return;
    const QPersistentModelIndex index(m->index(ligne, 0));
    if (!voir && lay) {
        auto *b = new QPushButton("Voir", cont);
        b->setProperty("hn_u_voir_ajoute", true);
        b->setProperty("hn_u_role", "voir");
        QPointer<QTableView> pv(v);
        QObject::connect(b, &QPushButton::clicked, b, [pv, index, col, modifier, supprimer]() {
            if (pv) afficherFiche(pv, index, col, modifier, supprimer);
        });
        lay->insertWidget(0, b);
        voir = b;
    }
    struct Def { QPushButton *b; const char *texte; const char *icone; Role role; const char *aide; };
    for (const Def &d : {Def{voir, "Voir", "oeil", Role::Voir, "Voir la fiche complète"},
                         Def{modifier, "Modifier", "crayon", Role::Primaire, "Modifier cette ligne"},
                         Def{supprimer, "Supprimer", "poubelle", Role::Danger, "Supprimer cette ligne"}}) {
        if (!d.b) continue;
        d.b->setText(compact ? QString() : QString::fromUtf8(d.texte));
        if (d.b->toolTip().isEmpty() || compact) d.b->setToolTip(QString::fromUtf8(d.aide));
        d.b->setIcon(Apparence::icone(d.icone, couleurIcone(d.role), 15));
        d.b->setIconSize(QSize(15, 15));
        d.b->setFixedSize(compact ? kLargeurIcone : kLargeurBouton, kHauteurBouton);
        d.b->setCursor(Qt::PointingHandCursor);
        poser(d.b, QString("action_%1").arg(int(d.role)), qssBouton(d.role, true));
    }
    if (lay) {
        lay->setContentsMargins(8, 0, 8, 0);
        lay->setSpacing(kEspace);
        lay->setAlignment(Qt::AlignCenter);
        int pos = 0;                                   // ordre fixe : Voir, Modifier, Supprimer
        for (QPushButton *b : {voir.data(), modifier.data(), supprimer.data()})
            if (b) { lay->removeWidget(b); lay->insertWidget(pos++, b); }
    }
    cont->setAttribute(Qt::WA_TranslucentBackground);
    cont->setStyleSheet("background:transparent;");
}

// Largeurs : chaque colonne reçoit la place qu'il lui faut (en-tête et contenu),
// le reste de la largeur est réparti au prorata ; la colonne Actions a une largeur fixe.
void dimensionnerColonnes(QTableView *v, int colActions, bool compact)
{
    QAbstractItemModel *m = v->model();
    auto *h = v->horizontalHeader();
    h->setStretchLastSection(false);
    h->setMinimumSectionSize(56);
    const int dispo = v->viewport()->width() - (colActions >= 0 ? largeurActions(compact) : 0) - 2;
    QVector<int> voulu(m->columnCount(), 0);
    int total = 0;
    for (int c = 0; c < m->columnCount(); ++c) {
        if (c == colActions || v->isColumnHidden(c)) continue;
        QFont fe = h->font(); fe.setBold(true); fe.setPixelSize(12);
        const int entete = QFontMetrics(fe).horizontalAdvance(m->headerData(c, Qt::Horizontal).toString()) + 34;
        int contenu = 0;
        const QFontMetrics fm(v->font());
        for (int r = 0; r < qMin(m->rowCount(), 80); ++r) {
            const QModelIndex i = m->index(r, c);
            if (QWidget *w = v->indexWidget(i)) contenu = qMax(contenu, w->sizeHint().width() + 12);
            const QStringList lignes = i.data().toString().split(QLatin1Char('\n'));
            for (const QString &t : lignes) contenu = qMax(contenu, fm.horizontalAdvance(t) + 28);
        }
        contenu = qMin(contenu, 300);
        voulu[c] = qBound(64, qMax(entete, contenu), 320);
        total += voulu[c];
    }
    // trop étroit : les colonnes les plus larges sont réduites en premier (plafond commun)
    int plafond = 100000;
    if (total > dispo) {
        int bas = 60, haut = 320;
        while (bas < haut) {
            const int milieu = (bas + haut + 1) / 2;
            int s = 0;
            for (int c = 0; c < voulu.size(); ++c) if (voulu[c] > 0) s += qMin(voulu[c], milieu);
            if (s <= dispo) bas = milieu; else haut = milieu - 1;
        }
        plafond = bas;
    }
    for (int c = 0; c < m->columnCount(); ++c) {
        if (c == colActions || v->isColumnHidden(c)) continue;
        h->setSectionResizeMode(c, QHeaderView::Interactive);
        const int l = total <= 0 ? 100 : (dispo > total ? voulu[c] + (dispo - total) * voulu[c] / total
                                                        : qMin(voulu[c], plafond));
        v->setColumnWidth(c, l);
    }
    if (colActions >= 0) {
        h->setSectionResizeMode(colActions, QHeaderView::Fixed);
        v->setColumnWidth(colActions, largeurActions(compact));
    }
}

// Mode icônes si le tableau est trop étroit pour les libellés
bool tableEtroite(QTableView *v, int colActions)
{
    QAbstractItemModel *m = v->model();
    int besoin = largeurActions(false);
    for (int c = 0; c < m->columnCount(); ++c)
        if (c != colActions && !v->isColumnHidden(c)) besoin += 80;
    return besoin > v->viewport()->width();
}

void decorerTable(QTableView *v)
{
    if (!v || !v->model()) return;
    poser(v, "table", qssTable());
    if (!v->horizontalHeader()->styleSheet().isEmpty()) v->horizontalHeader()->setStyleSheet(QString());
    v->setShowGrid(false);
    v->setAlternatingRowColors(true);
    v->setFrameShape(QFrame::NoFrame);
    v->verticalHeader()->setVisible(false);
    v->verticalHeader()->setDefaultSectionSize(52);
    v->verticalHeader()->setMinimumSectionSize(44);
    v->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    v->horizontalHeader()->setHighlightSections(false);
    v->horizontalHeader()->setFixedHeight(44);
    v->setMouseTracking(true);
    v->setTextElideMode(Qt::ElideRight);
    v->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    v->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    QAbstractItemModel *m = v->model();
    for (int r = 0; r < m->rowCount(); ++r)
        if (v->rowHeight(r) < 52) v->setRowHeight(r, 52);

    const int col = colonneActions(v);
    const bool compact = col >= 0 && tableEtroite(v, col);
    if (col >= 0) {
        for (int r = 0; r < m->rowCount(); ++r) decorerCelluleActions(v, r, col, compact);
        if (m->headerData(col, Qt::Horizontal).toString() != QLatin1String("Actions"))
            m->setHeaderData(col, Qt::Horizontal, QStringLiteral("Actions"));
        if (m->headerData(col, Qt::Horizontal, Qt::TextAlignmentRole).toInt() != int(Qt::AlignCenter))
            m->setHeaderData(col, Qt::Horizontal, int(Qt::AlignCenter), Qt::TextAlignmentRole);
    }
    dimensionnerColonnes(v, col, compact);
    v->setProperty("hn_u_largeur", v->viewport()->width());
}

void planifierTable(QTableView *v)
{
    if (!v || v->property("hn_u_prevu").toBool()) return;
    v->setProperty("hn_u_prevu", true);
    QPointer<QTableView> pv(v);
    QTimer::singleShot(0, v, [pv]() {
        if (!pv) return;
        pv->setProperty("hn_u_prevu", false);
        decorerTable(pv);
    });
}

void brancherTable(QTableView *v)
{
    QAbstractItemModel *m = v->model();
    if (!m) return;
    if (v->property("hn_u_modele").value<QObject *>() == m) { planifierTable(v); return; }
    v->setProperty("hn_u_modele", QVariant::fromValue<QObject *>(m));
    QPointer<QTableView> pv(v);
    auto plan = [pv]() { if (pv) planifierTable(pv); };
    QObject::connect(m, &QAbstractItemModel::rowsInserted, v, plan);
    QObject::connect(m, &QAbstractItemModel::rowsRemoved, v, plan);
    QObject::connect(m, &QAbstractItemModel::modelReset, v, plan);
    QObject::connect(m, &QAbstractItemModel::layoutChanged, v, plan);
    QObject::connect(m, &QAbstractItemModel::columnsInserted, v, plan);
    planifierTable(v);
}

// ---------------------------------------------------------------------------
// Traitement d'un widget au moment où il s'affiche
// ---------------------------------------------------------------------------
void traiter(QWidget *w)
{
    if (!w || estCoque(w) || !dansModule(w) || exclu(w)) return;

    if (auto *v = qobject_cast<QTableView *>(w)) { brancherTable(v); return; }
    if (auto *tb = qobject_cast<QTabBar *>(w)) {
        // « Planning & assistant » : un & seul serait lu comme raccourci clavier (affiché « Planning _assistant »)
        static const QRegularExpression esperluetteSeule("(?<!&)&(?![&])");
        for (int i = 0; i < tb->count(); ++i) {
            const QString t = tb->tabText(i);
            if (t.contains(" & ")) tb->setTabText(i, QString(t).replace(esperluetteSeule, "&&"));
        }
        return;
    }
    if (dansCellule(w)) return;                                   // contenu des cellules : géré par la table

    if (auto *b = qobject_cast<QPushButton *>(w)) {
        if (b->text().trimmed().isEmpty() || b->isFlat()) return;   // boutons-icônes : inchangés
        if (b->property("hn_u_libre").toBool()) return;            // le module a repris la main
        styliserBouton(b, false);
        return;
    }
    if (qobject_cast<QLineEdit *>(w)) {
        QWidget *p = w->parentWidget();
        if (qobject_cast<QComboBox *>(p) || qobject_cast<QAbstractSpinBox *>(p)) return;   // éditeur interne
    }
    if (qobject_cast<QLineEdit *>(w) || qobject_cast<QComboBox *>(w) || qobject_cast<QAbstractSpinBox *>(w)
        || qobject_cast<QTextEdit *>(w) || qobject_cast<QPlainTextEdit *>(w)) {
        if (qobject_cast<QTextEdit *>(w) && static_cast<QTextEdit *>(w)->isReadOnly()) return;   // zones d'affichage
        if (w->property("hn_u_libre").toBool()) return;
        styliserChamp(w);
    }
}

void reappliquer(QWidget *w)
{
    const QString g = w->property("hn_u").toString();
    if (g == "table") poser(w, g, qssTable());
    else if (g == "champ" || g == "champ_etroit") poser(w, g, qssChamp(g == "champ_etroit"));
    else if (g == "bouton" || g == "bouton_compact") styliserBouton(static_cast<QPushButton *>(w), g == "bouton_compact");
    else if (g.startsWith("action_")) {
        if (auto *t = qobject_cast<QTableView *>(w->parentWidget() ? w->parentWidget()->parentWidget() : nullptr)) {
            Q_UNUSED(t);
        }
        const Role r = Role(g.mid(7).toInt());
        poser(w, g, qssBouton(r, true));
        const char *ic = r == Role::Voir ? "oeil" : r == Role::Danger ? "poubelle" : "crayon";
        static_cast<QPushButton *>(w)->setIcon(Apparence::icone(ic, couleurIcone(r), 15));
    }
}

class Filtre : public QObject
{
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (!o->isWidgetType()) return false;
        if (e->type() == QEvent::Show) {
            traiter(static_cast<QWidget *>(o));
        } else if (e->type() == QEvent::Resize) {
            if (auto *v = qobject_cast<QTableView *>(o); v && v->property("hn_u").toString() == "table"
                && qAbs(v->viewport()->width() - v->property("hn_u_largeur").toInt()) > 8)
                planifierTable(v);
        } else if (e->type() == QEvent::StyleChange) {
            auto *w = static_cast<QWidget *>(o);
            const QVariant genre = w->property("hn_u");
            if (genre.isValid() && w->styleSheet() != w->property("hn_u_qss").toString()) {
                const QString g = genre.toString();
                if (g == "table" || g.startsWith("action_") || w->styleSheet().isEmpty()) {
                    // le module a réinitialisé le style : on réapplique le style unifié
                    QTimer::singleShot(0, w, [w]() { reappliquer(w); });
                } else {
                    // le module exprime un état (validation, connexion…) : son style reprend la main
                    w->setProperty("hn", QVariant());
                    w->setProperty("hn_u", QVariant());
                    w->setProperty("hn_u_libre", true);
                    QTimer::singleShot(0, w, [w]() { Apparence::adapterArbre(w); });
                }
            }
        }
        return false;
    }
};

} // namespace

void enregistrerRacine(QWidget *racine)
{
    if (!racine) return;
    racines() << racine;
    QTimer::singleShot(0, racine, [racine]() {
        for (QWidget *w : racine->findChildren<QWidget *>())
            if (w->isVisible()) traiter(w);
    });
}

void installer()
{
    static Filtre *filtre = new Filtre(qApp);
    qApp->installEventFilter(filtre);
    QObject::connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, qApp, []() {
        for (QWidget *w : QApplication::allWidgets())
            if (w->property("hn_u").isValid()) reappliquer(w);
    });
}

} // namespace Harmonisation
