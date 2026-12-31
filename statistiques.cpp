#include "statistiques.h"
#include "apparence.h"

#include <QConicalGradient>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QLocale>
#include <QMap>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSet>
#include <QRegularExpression>
#include <QTimer>
#include <QVariantAnimation>
#include <QtMath>
#include <algorithm>

namespace Statistiques {

// ---------------------------------------------------------------- données (lecture seule)
namespace {

QVector<QStringList> lire(const QString &sql, int colonnes)
{
    QVector<QStringList> lignes;
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isValid() || !db.isOpen()) return lignes;
    QSqlQuery q(db);
    if (!q.exec(sql)) return lignes;
    while (q.next()) {
        QStringList l;
        for (int i = 0; i < colonnes; ++i) l << q.value(i).toString().trimmed();
        lignes << l;
    }
    return lignes;
}

// Compte les occurrences d'une colonne, trie par nombre décroissant, garde les n premières (le reste dans « Autres »)
Serie compter(const QVector<QStringList> &lignes, int col, int n, const QString &vide = QStringLiteral("Non renseigné"))
{
    QMap<QString, double> m;
    for (const QStringList &l : lignes) m[l.value(col).isEmpty() ? vide : l.value(col)] += 1;
    Serie s;
    for (auto it = m.cbegin(); it != m.cend(); ++it) s << qMakePair(it.key(), it.value());
    std::stable_sort(s.begin(), s.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    if (s.size() > n) {
        double autres = 0;
        for (int i = n - 1; i < s.size(); ++i) autres += s[i].second;
        s.resize(n - 1);
        s << qMakePair(QStringLiteral("Autres"), autres);
    }
    return s;
}

QString nombre(double v) { return QLocale(QLocale::French).toString(v, 'f', 0); }
double pct(double a, double b) { return b > 0 ? 100.0 * a / b : 0; }
bool egal(const QString &a, const char *b) { return a.compare(QLatin1String(b), Qt::CaseInsensitive) == 0; }

} // namespace

bool moduleConcerne(const QString &cle)
{
    static const QStringList cles = {"salles", "employes", "participants", "evaluateurs", "sponsors", "projets"};
    return cles.contains(cle);
}

Donnees calculer(const QString &cle)
{
    Donnees d;
    if (cle == "salles") {
        const auto L = lire("SELECT NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE, NOMBRE_PRESENTS FROM SALLE", 5);
        double cap = 0, pres = 0, dispo = 0;
        Serie occ;
        for (const auto &l : L) {
            cap += l[1].toDouble(); pres += l[4].toDouble();
            if (egal(l[3], "Disponible")) ++dispo;
            if (l[1].toDouble() > 0) occ << qMakePair(l[0], qMin(100.0, pct(l[4].toDouble(), l[1].toDouble())));
        }
        std::stable_sort(occ.begin(), occ.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
        if (occ.size() > 7) occ.resize(7);
        d.chiffres = {{"Salles", nombre(L.size()), "dans la base"}, {"Places", nombre(cap), "capacité totale"},
                      {"Présents", nombre(pres), QString("%1 % d'occupation").arg(qRound(pct(pres, cap)))}};
        d.anneauTitre = "Disponibilité"; d.anneauPct = pct(dispo, L.size());
        d.anneauLegende = QString("%1 salle(s) disponible(s) sur %2").arg(dispo).arg(L.size());
        d.horizTitre = "Salles par type"; d.horiz = compter(L, 2, 5);
        d.vertTitre = "Taux d'occupation (Smart Room)"; d.vert = occ; d.vertUnite = "%";
        d.valide = !L.isEmpty();
    } else if (cle == "employes") {
        const auto L = lire("SELECT ROLE, STATUT, IDSALLE FROM EMPLOYE", 3);
        double actifs = 0, admins = 0, affectes = 0;
        QMap<QString, double> combi;
        for (const auto &l : L) {
            const bool a = egal(l[1], "Actif");
            if (a) ++actifs;
            if (l[0].contains("Admin", Qt::CaseInsensitive)) ++admins;
            if (!l[2].isEmpty()) ++affectes;
            const QString r = l[0].contains("Admin", Qt::CaseInsensitive) ? "Admin." : l[0].contains("RH", Qt::CaseInsensitive) ? "RH" : l[0];
            combi[r + (a ? " actifs" : " inactifs")] += 1;
        }
        Serie v; for (auto it = combi.cbegin(); it != combi.cend(); ++it) v << qMakePair(it.key(), it.value());
        d.chiffres = {{"Employés", nombre(L.size()), "comptes"}, {"Administrateurs", nombre(admins), "accès complet"},
                      {"Affectés", nombre(affectes), "à une salle"}};
        d.anneauTitre = "Comptes actifs"; d.anneauPct = pct(actifs, L.size());
        d.anneauLegende = QString("%1 actif(s) sur %2").arg(actifs).arg(L.size());
        d.horizTitre = "Répartition par rôle"; d.horiz = compter(L, 0, 5);
        d.vertTitre = "Rôle et statut"; d.vert = v;
        d.valide = !L.isEmpty();
    } else if (cle == "participants") {
        const auto L = lire("SELECT EQUIPE, SPECIALITE, CV_PATH FROM PARTICIPANT", 3);
        double cv = 0; QSet<QString> equipes;
        for (const auto &l : L) { if (!l[2].isEmpty()) ++cv; if (!l[0].isEmpty()) equipes.insert(l[0]); }
        d.chiffres = {{"Participants", nombre(L.size()), "inscrits"}, {"Équipes", nombre(equipes.size()), "formées"},
                      {"Moyenne", equipes.isEmpty() ? "0" : QLocale(QLocale::French).toString(double(L.size()) / equipes.size(), 'f', 1), "membres par équipe"}};
        d.anneauTitre = "Dossiers avec CV"; d.anneauPct = pct(cv, L.size());
        d.anneauLegende = QString("%1 CV déposé(s) sur %2").arg(cv).arg(L.size());
        d.horizTitre = "Spécialités"; d.horiz = compter(L, 1, 5);
        d.vertTitre = "Membres par équipe"; d.vert = compter(L, 0, 7, "Sans équipe");
        d.valide = !L.isEmpty();
    } else if (cle == "evaluateurs") {
        const auto L = lire("SELECT STATUT, SPECIALITE, STATUT_ACCES, DISPONIBILITE, RFID_UID FROM EVALUATEUR", 5);
        double actifs = 0, presents = 0, badges = 0;
        for (const auto &l : L) {
            if (egal(l[0], "Actif")) ++actifs;
            if (egal(l[3], "PRESENT") || egal(l[3], "PRÉSENT")) ++presents;
            if (!l[4].isEmpty()) ++badges;
        }
        QVector<QStringList> spe;
        for (const auto &l : L) spe << QStringList{l[1].section(QRegularExpression("[,;/]"), 0, 0).trimmed()};
        d.chiffres = {{"Évaluateurs", nombre(L.size()), "membres du jury"}, {"Disponibles", nombre(actifs), "statut actif"},
                      {"Badges RFID", nombre(badges), "associés"}};
        d.anneauTitre = "Jury disponible"; d.anneauPct = pct(actifs, L.size());
        d.anneauLegende = QString("%1 présent(s) en salle aujourd'hui").arg(presents);
        d.horizTitre = "Spécialités du jury"; d.horiz = compter(spe, 0, 5);
        d.vertTitre = "Accès RFID"; d.vert = compter(L, 2, 6);
        d.valide = !L.isEmpty();
    } else if (cle == "sponsors") {
        const auto L = lire("SELECT TYPE_SPONSOR, STATUT, BUDGET_DT FROM SPONSOR", 3);
        double actifs = 0, budget = 0; QMap<QString, double> parType;
        for (const auto &l : L) {
            if (egal(l[1], "Actif")) ++actifs;
            budget += l[2].toDouble();
            parType[l[0].isEmpty() ? "Autre" : l[0]] += l[2].toDouble() / 1000.0;
        }
        Serie v;
        for (const char *t : {"Gold", "Silver", "Bronze"}) if (parType.contains(t)) v << qMakePair(QString(t), parType.take(t));
        for (auto it = parType.cbegin(); it != parType.cend(); ++it) v << qMakePair(it.key(), it.value());
        d.chiffres = {{"Sponsors", nombre(L.size()), "partenaires"}, {"Budget engagé", nombre(budget / 1000.0) + " k", "dinars (DT)"},
                      {"Actifs", nombre(actifs), "contrats en cours"}};
        d.anneauTitre = "Partenaires actifs"; d.anneauPct = pct(actifs, L.size());
        d.anneauLegende = QString("%1 actif(s) sur %2").arg(actifs).arg(L.size());
        d.horizTitre = "Niveaux de sponsoring"; d.horiz = compter(L, 0, 5);
        d.vertTitre = "Budget par niveau (k DT)"; d.vert = v;
        d.valide = !L.isEmpty();
    } else if (cle == "projets") {
        const auto L = lire("SELECT STATUT, CATEGORIE, EQUIPE FROM PROJET", 3);
        double termines = 0, enCours = 0;
        for (const auto &l : L) {
            if (l[0].startsWith("Termin", Qt::CaseInsensitive)) ++termines;
            if (egal(l[0], "En cours")) ++enCours;
        }
        d.chiffres = {{"Projets", nombre(L.size()), "déposés"}, {"En cours", nombre(enCours), "de développement"},
                      {"Terminés", nombre(termines), "prêts pour le jury"}};
        d.anneauTitre = "Avancement"; d.anneauPct = pct(termines, L.size());
        d.anneauLegende = QString("%1 projet(s) terminé(s) sur %2").arg(termines).arg(L.size());
        d.horizTitre = "Projets par catégorie"; d.horiz = compter(L, 1, 5);
        d.vertTitre = "Projets par statut"; d.vert = compter(L, 0, 6);
        d.valide = !L.isEmpty();
    }
    return d;
}

// ---------------------------------------------------------------- affichage
namespace {
constexpr int H_ENTETE = 44, H_CARTES = 150, MARGE = 12;

QVector<QColor> couleurs()
{
    return {Apparence::teinte(QColor("#6366F1")), QColor("#22D3EE"), QColor("#10B981"), QColor("#F59E0B"),
            Apparence::teinte(QColor("#A855F7")), QColor("#F43F5E"), QColor("#38BDF8")};
}
QString styleBouton()
{
    const auto &p = Apparence::palette();
    return QString("QPushButton{background:%1;color:%2;border:1px solid %3;border-radius:10px;padding:5px 12px;font-weight:600}"
                   "QPushButton:hover{border-color:%4;color:%5}")
        .arg(p.carte.name(), p.texteDoux.name(), p.bordure.name(), p.primaire.name(), p.texte.name());
}
} // namespace

Bande::Bande(const QString &cle, const QString &titreModule, QWidget *parent)
    : QWidget(parent), m_cle(cle), m_titre(titreModule)
{
    setObjectName("bandeStats_" + cle);
    setProperty("hn_fixe", true);
    setAttribute(Qt::WA_StyledBackground, false);
    m_replie = QSettings().value("affichage/stats_repliees/" + cle, false).toBool();

    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(MARGE + 6, 8, MARGE + 6, 0);
    h->setSpacing(8);
    m_lblTitre = new QLabel(this);
    h->addWidget(m_lblTitre, 0, Qt::AlignTop);
    h->addStretch(1);
    m_btnActualiser = new QPushButton("Actualiser", this);
    m_btnReplier = new QPushButton(this);
    for (QPushButton *b : {m_btnActualiser, m_btnReplier}) { b->setCursor(Qt::PointingHandCursor); h->addWidget(b, 0, Qt::AlignTop); }
    connect(m_btnActualiser, &QPushButton::clicked, this, &Bande::actualiser);
    connect(m_btnReplier, &QPushButton::clicked, this, &Bande::basculer);

    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(900);
    m_anim->setStartValue(0.0); m_anim->setEndValue(1.0);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_t = v.toDouble(); update(); });

    connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, this, [this]() { placer(); update(); });
    // rafraîchissement discret toutes les 15 s quand la bande est visible (après un ajout, une modification...)
    auto *minuterie = new QTimer(this);
    connect(minuterie, &QTimer::timeout, this, [this]() { if (isVisible() && !m_replie) { m_d = calculer(m_cle); update(); } });
    minuterie->start(15000);
    placer();
}

void Bande::placer()
{
    const auto &p = Apparence::palette();
    m_lblTitre->setText(QString("<span style='color:%1;font-size:11px;font-weight:800;letter-spacing:2px'>STATISTIQUES EN DIRECT</span>"
                                "<span style='color:%2;font-size:14px;font-weight:700'>&nbsp;&nbsp;%3</span>")
                            .arg(Apparence::teinte(QColor("#22D3EE")).name(), p.texte.name(), m_titre.toHtmlEscaped()));
    m_btnActualiser->setStyleSheet(styleBouton());
    m_btnReplier->setStyleSheet(styleBouton());
    m_btnReplier->setText(m_replie ? "Afficher les graphiques" : "Réduire");
    m_btnActualiser->setVisible(!m_replie);
    setFixedHeight(m_replie ? H_ENTETE + 4 : H_ENTETE + H_CARTES + MARGE);
}

void Bande::basculer()
{
    m_replie = !m_replie;
    QSettings().setValue("affichage/stats_repliees/" + m_cle, m_replie);
    placer();
    if (!m_replie) actualiser();
}

void Bande::actualiser()
{
    m_d = calculer(m_cle);
    if (m_replie) { update(); return; }
    m_anim->stop();
    m_anim->start();
}

void Bande::resizeEvent(QResizeEvent *e) { QWidget::resizeEvent(e); update(); }

QRectF Bande::zoneCarte(int i) const
{
    static const double parts[4] = {0.19, 0.21, 0.30, 0.30};
    const double l = width() - 2.0 * MARGE, esp = 12;
    const double utile = l - 3 * esp;
    double x = MARGE;
    for (int k = 0; k < i; ++k) x += utile * parts[k] + esp;
    return QRectF(x, H_ENTETE, utile * parts[i], H_CARTES);
}

void Bande::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto &pal = Apparence::palette();
    if (m_replie) return;
    for (int i = 0; i < 4; ++i) {
        const QRectF r = zoneCarte(i).adjusted(0.5, 0.5, -0.5, -0.5);
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0, pal.carte); g.setColorAt(1, pal.carteAlt.isValid() ? pal.carteAlt : pal.carte);
        p.setPen(QPen(pal.bordure, 1)); p.setBrush(g);
        p.drawRoundedRect(r, 16, 16);
        // liseré d'accent en haut de chaque carte
        QPainterPath clip; clip.addRoundedRect(r, 16, 16);
        p.save(); p.setClipPath(clip);
        QLinearGradient a(r.left(), 0, r.right(), 0);
        a.setColorAt(0, Apparence::teinte(QColor("#6366F1"))); a.setColorAt(1, Apparence::teinte(QColor("#22D3EE")));
        p.fillRect(QRectF(r.left(), r.top(), r.width(), 3), a);
        p.restore();
    }
    if (!m_d.valide) {
        p.setPen(pal.texteDoux);
        p.drawText(QRectF(MARGE, H_ENTETE, width() - 2 * MARGE, H_CARTES), Qt::AlignCenter,
                   "Statistiques indisponibles : aucune donnée lisible pour ce module.");
        return;
    }
    peindreChiffres(p, zoneCarte(0));
    peindreAnneau(p, zoneCarte(1));
    peindreHoriz(p, zoneCarte(2));
    peindreVert(p, zoneCarte(3));
}

void Bande::peindreChiffres(QPainter &p, const QRectF &r)
{
    const auto &pal = Apparence::palette();
    const auto cols = couleurs();
    const double h = (r.height() - 20) / 3.0;
    for (int i = 0; i < m_d.chiffres.size() && i < 3; ++i) {
        const auto &c = m_d.chiffres[i];
        const QRectF l(r.left() + 16, r.top() + 12 + i * h, r.width() - 26, h);
        p.setPen(Qt::NoPen); p.setBrush(cols[i % cols.size()]);
        p.drawRoundedRect(QRectF(l.left(), l.top() + 8, 4, h - 16), 2, 2);
        // valeur animée (nombre entier uniquement)
        QString v = c.valeur;
        bool ok = false; const double n = QLocale(QLocale::French).toDouble(QString(v).remove(' ').remove(QChar(0x202F)).remove(QChar(0xA0)), &ok);
        if (ok && !v.contains(',')) v = QLocale(QLocale::French).toString(qRound(n * m_t));
        QFont f = font(); f.setPointSizeF(16); f.setWeight(QFont::Black); p.setFont(f); p.setPen(pal.texte);
        p.drawText(QRectF(l.left() + 14, l.top() + 2, l.width() - 14, h * 0.55), Qt::AlignLeft | Qt::AlignBottom, v);
        f.setPointSizeF(8.2); f.setWeight(QFont::DemiBold); p.setFont(f); p.setPen(pal.texteDoux);
        const QString sous = c.libelle + " · " + c.detail;
        p.drawText(QRectF(l.left() + 14, l.top() + h * 0.56, l.width() - 14, h * 0.4), Qt::AlignLeft | Qt::AlignTop,
                   QFontMetrics(f).elidedText(sous, Qt::ElideRight, int(l.width() - 14)));
    }
}

void Bande::peindreAnneau(QPainter &p, const QRectF &r)
{
    const auto &pal = Apparence::palette();
    QFont f = font(); f.setPointSizeF(8.5); f.setWeight(QFont::Bold); p.setFont(f); p.setPen(pal.texteDoux);
    p.drawText(QRectF(r.left() + 14, r.top() + 10, r.width() - 28, 18), Qt::AlignLeft | Qt::AlignVCenter, m_d.anneauTitre.toUpper());
    const double d = qMin(r.width() - 40, r.height() - 66), ep = 13;
    const QRectF c(r.center().x() - d / 2, r.top() + 34, d, d);
    p.setPen(QPen(pal.bordure, ep, Qt::SolidLine, Qt::RoundCap)); p.setBrush(Qt::NoBrush);
    p.drawEllipse(c.adjusted(ep / 2, ep / 2, -ep / 2, -ep / 2));
    const double pct = qBound(0.0, m_d.anneauPct, 100.0) * m_t;
    QConicalGradient g(c.center(), 90);
    g.setColorAt(0, Apparence::teinte(QColor("#22D3EE"))); g.setColorAt(0.5, Apparence::teinte(QColor("#6366F1")));
    g.setColorAt(1, Apparence::teinte(QColor("#A855F7")));
    p.setPen(QPen(QBrush(g), ep, Qt::SolidLine, Qt::RoundCap));
    if (pct > 0.3) p.drawArc(c.adjusted(ep / 2, ep / 2, -ep / 2, -ep / 2), 90 * 16, -int(pct / 100.0 * 360 * 16));
    f.setPointSizeF(qMax(11.0, d / 6.2)); f.setWeight(QFont::Black); p.setFont(f); p.setPen(pal.texte);
    p.drawText(c, Qt::AlignCenter, QString("%1 %").arg(qRound(pct)));
    f.setPointSizeF(7.8); f.setWeight(QFont::DemiBold); p.setFont(f); p.setPen(pal.texteDoux);
    p.drawText(QRectF(r.left() + 8, c.bottom() + 4, r.width() - 16, 20), Qt::AlignCenter,
               QFontMetrics(f).elidedText(m_d.anneauLegende, Qt::ElideRight, int(r.width() - 16)));
}

void Bande::peindreHoriz(QPainter &p, const QRectF &r)
{
    const auto &pal = Apparence::palette();
    const auto cols = couleurs();
    QFont f = font(); f.setPointSizeF(8.5); f.setWeight(QFont::Bold); p.setFont(f); p.setPen(pal.texteDoux);
    p.drawText(QRectF(r.left() + 14, r.top() + 10, r.width() - 28, 18), Qt::AlignLeft | Qt::AlignVCenter, m_d.horizTitre.toUpper());
    if (m_d.horiz.isEmpty()) return;
    double max = 1; for (const auto &s : m_d.horiz) max = qMax(max, s.second);
    const int n = m_d.horiz.size();
    const double top = r.top() + 36, h = (r.height() - 46) / qMax(n, 4), labelW = r.width() * 0.34;
    f.setPointSizeF(8.3); f.setWeight(QFont::DemiBold);
    for (int i = 0; i < n; ++i) {
        const double y = top + i * h;
        p.setFont(f); p.setPen(pal.texte);
        p.drawText(QRectF(r.left() + 14, y, labelW - 8, h), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(f).elidedText(m_d.horiz[i].first, Qt::ElideRight, int(labelW - 10)));
        const QRectF piste(r.left() + 14 + labelW, y + h / 2 - 5, r.width() - labelW - 64, 10);
        p.setPen(Qt::NoPen); p.setBrush(pal.bordure); p.drawRoundedRect(piste, 5, 5);
        const double w = piste.width() * (m_d.horiz[i].second / max) * m_t;
        QLinearGradient g(piste.left(), 0, piste.left() + qMax(w, 1.0), 0);
        const QColor c = cols[i % cols.size()];
        g.setColorAt(0, c.darker(115)); g.setColorAt(1, c.lighter(125));
        p.setBrush(g); p.drawRoundedRect(QRectF(piste.left(), piste.top(), qMax(w, 10.0 * m_t), piste.height()), 5, 5);
        p.setPen(pal.texteDoux);
        p.drawText(QRectF(piste.right() + 6, y, 40, h), Qt::AlignLeft | Qt::AlignVCenter, nombre(m_d.horiz[i].second));
    }
}

void Bande::peindreVert(QPainter &p, const QRectF &r)
{
    const auto &pal = Apparence::palette();
    const auto cols = couleurs();
    QFont f = font(); f.setPointSizeF(8.5); f.setWeight(QFont::Bold); p.setFont(f); p.setPen(pal.texteDoux);
    p.drawText(QRectF(r.left() + 14, r.top() + 10, r.width() - 28, 18), Qt::AlignLeft | Qt::AlignVCenter, m_d.vertTitre.toUpper());
    if (m_d.vert.isEmpty()) return;
    double max = 1; for (const auto &s : m_d.vert) max = qMax(max, s.second);
    if (m_d.vertUnite == "%") max = 100;
    const int n = m_d.vert.size();
    const QRectF zone(r.left() + 16, r.top() + 56, r.width() - 32, r.height() - 56 - 30);
    // lignes de repère
    p.setPen(QPen(pal.bordure, 1, Qt::DashLine));
    for (int k = 1; k <= 3; ++k) { const double y = zone.bottom() - zone.height() * k / 3.0; p.drawLine(QPointF(zone.left(), y), QPointF(zone.right(), y)); }
    const double pas = zone.width() / n, bw = qMin(34.0, pas * 0.56);
    f.setPointSizeF(7.6); f.setWeight(QFont::DemiBold);
    for (int i = 0; i < n; ++i) {
        const double cx = zone.left() + pas * (i + 0.5);
        const double hb = zone.height() * (m_d.vert[i].second / max) * m_t;
        const QRectF b(cx - bw / 2, zone.bottom() - hb, bw, hb);
        const QColor c = cols[i % cols.size()];
        QLinearGradient g(b.topLeft(), b.bottomLeft());
        g.setColorAt(0, c.lighter(130)); g.setColorAt(1, c.darker(120));
        p.setPen(Qt::NoPen); p.setBrush(g);
        QPainterPath path; path.addRoundedRect(b.adjusted(0, 0, 0, 6), 7, 7);
        p.save(); p.setClipRect(QRectF(b.left() - 1, zone.top() - 30, bw + 2, zone.height() + 30)); p.drawPath(path); p.restore();
        p.setFont(f); p.setPen(pal.texte);
        p.drawText(QRectF(cx - pas / 2, b.top() - 18, pas, 16), Qt::AlignCenter, nombre(m_d.vert[i].second) + (m_d.vertUnite.isEmpty() ? "" : " " + m_d.vertUnite));
        p.setPen(pal.texteDoux);
        p.drawText(QRectF(cx - pas / 2, zone.bottom() + 6, pas, 20), Qt::AlignHCenter | Qt::AlignTop,
                   QFontMetrics(f).elidedText(m_d.vert[i].first, Qt::ElideRight, int(pas - 4)));
    }
}

} // namespace Statistiques

// ---------------------------------------------------------------------------------------------
// Anciennes statistiques des modules : masquées (interface uniquement) pour ne garder que la bande
// unifiée. Un filtre d'événements les garde masquées même si le module les réaffiche.
namespace Statistiques {
namespace {
class Masqueur : public QObject
{
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Show || e->type() == QEvent::ShowToParent)
            if (auto *w = qobject_cast<QWidget *>(o)) QTimer::singleShot(0, w, [w]() { w->hide(); });
        return false;
    }
};
void cacher(QWidget *w, QObject *proprietaire)
{
    if (!w || w->property("hn_masque").toBool()) return;
    static Masqueur *m = nullptr;
    if (!m) m = new Masqueur(proprietaire);
    w->setProperty("hn_masque", true);
    w->hide();
    w->installEventFilter(m);
}
} // namespace

void masquerAnciennes(const QString &cle, QWidget *page)
{
    if (!page) return;
    auto parNom = [&](const char *nom) { for (QWidget *w : page->findChildren<QWidget *>(nom)) cacher(w, page->window()); };
    auto parClasse = [&](const char *classe, bool parent) {
        for (QWidget *w : page->findChildren<QWidget *>())
            if (qstrcmp(w->metaObject()->className(), classe) == 0) cacher(parent && w->parentWidget() ? w->parentWidget() : w, page->window());
    };
    if (cle == "salles") {
        parNom("sallesPage_cardStats");
        for (QLabel *l : page->findChildren<QLabel *>())
            if (l->text().contains("Total salles") && l->parentWidget()) cacher(l->parentWidget(), page->window());
    } else if (cle == "employes") {
        parNom("cardStats");
    } else if (cle == "evaluateurs") {
        for (const char *n : {"statCardBlue", "statCard", "statCardRed", "cardStats"}) parNom(n);
    } else if (cle == "sponsors") {
        parClasse("CustomChart", true);
    } else if (cle == "projets") {
        parClasse("StatistiquesWidget", true);
        for (QLabel *l : page->findChildren<QLabel *>())
            if (l->text().trimmed() == "Vue globale" && l->parentWidget()) cacher(l->parentWidget(), page->window());
    } else if (cle == "participants") {
        for (QPushButton *b : page->findChildren<QPushButton *>())
            if (b->text().trimmed().compare("STATISTIQUES", Qt::CaseInsensitive) == 0) cacher(b, page->window());
    }
}
} // namespace Statistiques
