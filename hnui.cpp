#include "hnui.h"
#include "apparence.h"
#include "son.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScreen>
#include <QSequentialAnimationGroup>
#include <QTimer>
#include <QVBoxLayout>

namespace HnUi {

// ---------------------------------------------------------------------------
CarteModale::CarteModale(QWidget *parent, const QColor &lueur)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint), m_lueur(lueur)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setModal(true);
    setProperty("hn_fixe", true);   // couleurs déjà issues de la palette courante
    auto *externe = new QVBoxLayout(this);
    externe->setContentsMargins(26, 26, 26, 26);   // place de l'ombre
    m_contenu = new QVBoxLayout;
    m_contenu->setContentsMargins(34, 30, 34, 28);
    m_contenu->setSpacing(12);
    externe->addLayout(m_contenu);
}

void CarteModale::paintEvent(QPaintEvent *)
{
    const auto &p = Apparence::palette();
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    const QRectF carte = rect().adjusted(26, 26, -26, -26);
    // ombre douce (couches successives)
    for (int i = 0; i < 18; ++i) {
        QColor c = m_lueur.isValid() ? m_lueur : QColor(0, 0, 0);
        c.setAlpha(m_lueur.isValid() ? 10 - i / 2 : 9 - i / 2);
        if (c.alpha() <= 0) break;
        g.setPen(Qt::NoPen); g.setBrush(c);
        g.drawRoundedRect(carte.adjusted(-i, -i + 4, i, i + 6), 22 + i, 22 + i);
    }
    QPainterPath chemin; chemin.addRoundedRect(carte, 22, 22);
    g.fillPath(chemin, p.carte);
    // liseré supérieur dégradé
    g.save(); g.setClipPath(chemin);
    QLinearGradient bande(carte.topLeft(), carte.topRight());
    bande.setColorAt(0, Apparence::teinte(QColor("#22D3EE")));
    bande.setColorAt(0.5, Apparence::teinte(QColor("#6366F1")));
    bande.setColorAt(1, Apparence::teinte(QColor("#C084FC")));
    if (m_lueur.isValid()) { bande.setColorAt(0, m_lueur); bande.setColorAt(1, m_lueur.lighter(130)); }
    g.fillRect(QRectF(carte.left(), carte.top(), carte.width(), 4), bande);
    g.restore();
    g.setPen(QPen(p.bordure, 1)); g.setBrush(Qt::NoBrush);
    g.drawPath(chemin);
}

void CarteModale::mousePressEvent(QMouseEvent *e) { m_ancre = e->globalPosition().toPoint() - frameGeometry().topLeft(); }
void CarteModale::mouseMoveEvent(QMouseEvent *e)
{
    if (e->buttons() & Qt::LeftButton) move(e->globalPosition().toPoint() - m_ancre);
}

void CarteModale::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);
    adjustSize();
    QWidget *ref = parentWidget() ? parentWidget()->window() : nullptr;
    const QRect zone = ref ? ref->geometry() : QApplication::primaryScreen()->availableGeometry();
    move(zone.center() - rect().center());
    setWindowOpacity(0.0);
    auto *a = new QPropertyAnimation(this, "windowOpacity", this);
    a->setDuration(180); a->setStartValue(0.0); a->setEndValue(1.0);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void CarteModale::secouer()
{
    const QPoint o = pos();
    auto *grp = new QSequentialAnimationGroup(this);
    for (int dx : {-12, 10, -8, 6, -3, 0}) {
        auto *a = new QPropertyAnimation(this, "pos");
        a->setDuration(45); a->setEndValue(o + QPoint(dx, 0));
        grp->addAnimation(a);
    }
    grp->start(QAbstractAnimation::DeleteWhenStopped);
}

// ---------------------------------------------------------------------------
QPixmap pastille(const QString &icone, const QColor &c1, const QColor &c2, int taille, int tailleIcone)
{
    const qreal dpr = qApp->devicePixelRatio();
    QPixmap pm(QSize(taille, taille) * dpr); pm.setDevicePixelRatio(dpr); pm.fill(Qt::transparent);
    QPainter g(&pm); g.setRenderHint(QPainter::Antialiasing);
    QColor halo = c1; halo.setAlpha(45);
    g.setPen(Qt::NoPen); g.setBrush(halo); g.drawEllipse(QRectF(0, 0, taille, taille));
    QLinearGradient d(0, 0, taille, taille); d.setColorAt(0, c1); d.setColorAt(1, c2);
    g.setBrush(d); g.drawEllipse(QRectF(taille * 0.12, taille * 0.12, taille * 0.76, taille * 0.76));
    const int ti = tailleIcone > 0 ? tailleIcone : int(taille * 0.38);
    const QPixmap ic = Apparence::icone(icone, QColor("#FFFFFF"), ti).pixmap(ti, ti);
    g.drawPixmap(QPointF((taille - ti) / 2.0, (taille - ti) / 2.0), ic);
    return pm;
}

static QLabel *etiquette(const QString &t, int px, int poids, const QColor &c, bool centre = true)
{
    auto *l = new QLabel(t); l->setWordWrap(true); l->setTextFormat(Qt::RichText);
    l->setStyleSheet(QString("color:%1;font-size:%2px;font-weight:%3;background:transparent;").arg(c.name()).arg(px).arg(poids));
    if (centre) l->setAlignment(Qt::AlignCenter);
    return l;
}

bool confirmer(QWidget *parent, const QString &icone, const QString &titre, const QString &texteHtml,
               const QString &oui, const QString &non, bool danger)
{
    const auto &p = Apparence::palette();
    CarteModale d(parent, danger ? p.danger : QColor());
    d.setFixedWidth(500);
    auto *ic = new QLabel; ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(danger ? pastille(icone, QColor("#F43F5E"), QColor("#F59E0B"), 76)
                         : pastille(icone, Apparence::teinte(QColor("#6366F1")), QColor("#22D3EE"), 76));
    d.contenu()->addWidget(ic);
    d.contenu()->addWidget(etiquette(titre, 21, 800, p.texte));
    d.contenu()->addWidget(etiquette(texteHtml, 13, 400, p.texteDoux));
    d.contenu()->addSpacing(10);
    auto *rang = new QHBoxLayout; rang->setSpacing(10);
    auto *bNon = new QPushButton(non); bNon->setProperty("hn", "secondaire"); bNon->setMinimumHeight(44);
    auto *bOui = new QPushButton(oui); bOui->setProperty("hn", "primaire"); bOui->setMinimumHeight(44);
    if (danger) bOui->setStyleSheet("QPushButton{background:#E11D48;color:#fff;border:none;border-radius:10px;font-weight:700;padding:0 18px}"
                                    "QPushButton:hover{background:#F43F5E}");
    for (auto *b : {bNon, bOui}) b->setCursor(Qt::PointingHandCursor);
    rang->addWidget(bNon, 1); rang->addWidget(bOui, 1);
    d.contenu()->addLayout(rang);
    QObject::connect(bOui, &QPushButton::clicked, &d, &QDialog::accept);
    QObject::connect(bNon, &QPushButton::clicked, &d, &QDialog::reject);
    bOui->setDefault(true); bOui->setFocus();
    Son::jouer(Son::Type::Notification);
    return d.exec() == QDialog::Accepted;
}

void information(QWidget *parent, const QString &icone, const QString &titre, const QString &texteHtml,
                 const QString &bouton, bool succes)
{
    const auto &p = Apparence::palette();
    CarteModale d(parent, succes ? QColor() : p.alerte);
    d.setFixedWidth(500);
    auto *ic = new QLabel; ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(succes ? pastille(icone, QColor("#10B981"), QColor("#22D3EE"), 76)
                         : pastille(icone, QColor("#F59E0B"), QColor("#F43F5E"), 76));
    d.contenu()->addWidget(ic);
    d.contenu()->addWidget(etiquette(titre, 21, 800, p.texte));
    d.contenu()->addWidget(etiquette(texteHtml, 13, 400, p.texteDoux));
    d.contenu()->addSpacing(10);
    auto *b = new QPushButton(bouton); b->setProperty("hn", "primaire"); b->setMinimumHeight(44);
    b->setCursor(Qt::PointingHandCursor);
    d.contenu()->addWidget(b);
    QObject::connect(b, &QPushButton::clicked, &d, &QDialog::accept);
    Son::jouer(succes ? Son::Type::Succes : Son::Type::Alerte);
    d.exec();
}

void accesRefuse(QWidget *parent, const QString &nomComplet, const QString &role, const QString &module)
{
    const auto &p = Apparence::palette();
    CarteModale d(parent, QColor("#F43F5E"));
    d.setFixedWidth(540);
    auto *ic = new QLabel; ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(pastille("verrou", QColor("#F43F5E"), QColor("#F59E0B"), 92));
    auto *tag = new QLabel("ACCÈS REFUSÉ"); tag->setAlignment(Qt::AlignCenter);
    tag->setStyleSheet("color:#FB7185;background:rgba(244,63,94,0.14);border:1px solid rgba(244,63,94,0.45);"
                       "border-radius:12px;padding:5px 14px;font-size:11px;font-weight:900;letter-spacing:3px;");
    auto *tagRang = new QHBoxLayout; tagRang->addStretch(); tagRang->addWidget(tag); tagRang->addStretch();
    d.contenu()->addWidget(ic);
    d.contenu()->addLayout(tagRang);
    const QString civilite = nomComplet.trimmed().isEmpty() ? QString("Cher utilisateur") : QString("M. / Mme %1").arg(nomComplet.toHtmlEscaped());
    d.contenu()->addWidget(etiquette(QString("%1, vous êtes %2.").arg(civilite, role.toHtmlEscaped()), 20, 800, p.texte));
    d.contenu()->addWidget(etiquette(
        QString("Vous ne pouvez pas consulter le module <b style='color:#FB7185'>%1</b> et vous n'avez pas d'accès à ses données.<br><br>"
                "Votre rôle vous donne accès uniquement à la <b style='color:#34D399'>gestion des employés</b>, "
                "à votre profil et à vos paramètres.").arg(module.toHtmlEscaped()), 13, 400, p.texteDoux));
    d.contenu()->addWidget(etiquette("Besoin d'un accès ? Contactez un Administrateur HACKNOVA.", 11, 600, p.texteFaible));
    d.contenu()->addSpacing(8);
    auto *b = new QPushButton("J'ai compris"); b->setMinimumHeight(44); b->setCursor(Qt::PointingHandCursor);
    b->setStyleSheet("QPushButton{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #E11D48,stop:1 #F97316);color:#fff;border:none;"
                     "border-radius:10px;font-size:13px;font-weight:800}QPushButton:hover{background:#F43F5E}");
    d.contenu()->addWidget(b);
    QObject::connect(b, &QPushButton::clicked, &d, &QDialog::accept);
    Son::jouer(Son::Type::Danger);
    QTimer::singleShot(230, &d, [&d]() { d.secouer(); });
    d.exec();
}

// ---------------------------------------------------------------------------
Spinner::Spinner(QWidget *parent, int taille) : QWidget(parent)
{
    setFixedSize(taille, taille);
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, [this]() { m_angle = (m_angle + 9) % 360; update(); });
    m_timer->start(16);
}

void Spinner::paintEvent(QPaintEvent *)
{
    QPainter g(this); g.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(5, 5, -5, -5);
    QPen fond(Apparence::palette().bordure, 5); g.setPen(fond); g.drawEllipse(r);
    QConicalGradient cg(r.center(), -m_angle);
    cg.setColorAt(0, Apparence::teinte(QColor("#6366F1")));
    cg.setColorAt(0.5, QColor("#22D3EE"));
    cg.setColorAt(1, QColor(34, 211, 238, 0));
    QPen arc(QBrush(cg), 5, Qt::SolidLine, Qt::RoundCap); g.setPen(arc);
    g.drawArc(r, -m_angle * 16, 270 * 16);
}

} // namespace HnUi
