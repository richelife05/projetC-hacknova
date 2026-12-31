#include "apparence.h"

#include <QApplication>
#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRegularExpression>
#include <QSettings>
#include <QStyleFactory>
#include <QTextDocument>
#include <QWidget>

namespace Apparence {

// ---------------------------------------------------------------------------
// Palettes
// ---------------------------------------------------------------------------
static Palette paletteSombre()
{
    Palette p;
    p.fond        = QColor("#0B1020");
    p.fondAlt     = QColor("#0F1529");
    p.carte       = QColor("#141B34");
    p.carteAlt    = QColor("#1B2342");
    p.bordure     = QColor("#27304F");
    p.texte       = QColor("#E8EAF6");
    p.texteDoux   = QColor("#A5ADCB");
    p.texteFaible = QColor("#6B7394");
    p.primaire    = QColor("#1E1B4B");
    p.secondaire  = QColor("#4338CA");
    p.accent      = QColor("#818CF8");
    p.succes      = QColor("#10B981");
    p.alerte      = QColor("#F59E0B");
    p.danger      = QColor("#EF4444");
    p.info        = QColor("#38BDF8");
    return p;
}

static Palette paletteClaire()
{
    Palette p;
    p.fond        = QColor("#F3F5FB");
    p.fondAlt     = QColor("#ECEFF8");
    p.carte       = QColor("#FFFFFF");
    p.carteAlt    = QColor("#F6F7FC");
    p.bordure     = QColor("#E0E4F0");
    p.texte       = QColor("#1B1A3D");
    p.texteDoux   = QColor("#4B5375");
    p.texteFaible = QColor("#8A91AD");
    p.primaire    = QColor("#1E1B4B");
    p.secondaire  = QColor("#4338CA");
    p.accent      = QColor("#4F46E5");
    p.succes      = QColor("#059669");
    p.alerte      = QColor("#D97706");
    p.danger      = QColor("#DC2626");
    p.info        = QColor("#0284C7");
    return p;
}

static Mode g_mode = Mode::Sombre;
static bool g_modeCharge = false;

static void chargerMode()
{
    if (g_modeCharge) return;
    g_modeCharge = true;
    QSettings s;
    g_mode = s.value("apparence/mode", "sombre").toString() == "clair" ? Mode::Clair : Mode::Sombre;
}

Mode mode() { chargerMode(); return g_mode; }
bool estSombre() { return mode() == Mode::Sombre; }

// ---------------------------------------------------------------------------
// Designs : la teinte de la marque (indigo) est remplacée par celle du design
// choisi, dans la coque comme dans les feuilles de style des modules.
// ---------------------------------------------------------------------------
static QString g_design;
static bool g_designCharge = false;

QStringList designs() { return {"indigo", "ocean", "emeraude", "aurore", "ambre", "graphite"}; }

static void chargerDesign()
{
    if (g_designCharge) return;
    g_designCharge = true;
    g_design = QSettings().value("apparence/design", "indigo").toString();
    if (!designs().contains(g_design)) g_design = "indigo";
}

QString design() { chargerDesign(); return g_design; }

QString nomDesign(const QString &id)
{
    static const QMap<QString, QString> noms = {{"indigo", "Indigo Nova"}, {"ocean", "Océan"}, {"emeraude", "Émeraude"},
                                                {"aurore", "Aurore"}, {"ambre", "Ambre"}, {"graphite", "Graphite"}};
    return noms.value(id, id);
}

QString descriptionDesign(const QString &id)
{
    static const QMap<QString, QString> d = {
        {"indigo", "L'identité HACKNOVA : indigo profond et violet."},
        {"ocean", "Bleu océan et cyan, calme et lumineux."},
        {"emeraude", "Vert émeraude, frais et naturel."},
        {"aurore", "Rose et magenta, créatif et énergique."},
        {"ambre", "Ambre et or, chaleureux."},
        {"graphite", "Gris anthracite sobre, pour se concentrer."}};
    return d.value(id);
}

static int cibleDesign(const QString &id)
{
    if (id == "ocean") return 199;
    if (id == "emeraude") return 158;
    if (id == "aurore") return 328;
    if (id == "ambre") return 34;
    if (id == "graphite") return 220;
    return 243;
}

static QColor teinteDe(const QColor &c, const QString &d)
{
    if (d == "indigo" || !c.isValid()) return c;
    float h, s, l, a;
    c.getHslF(&h, &s, &l, &a);
    if (h < 0 || s < 0.10f) return c;
    const float deg = h * 360.0f;
    if (deg < 205.0f || deg > 295.0f) return c;          // seules les teintes de la marque changent
    float nh = deg + float(cibleDesign(d) - 243);
    while (nh < 0) nh += 360.0f;
    while (nh >= 360.0f) nh -= 360.0f;
    if (d == "graphite") s *= (l > 0.30f && l < 0.75f) ? 0.45f : 0.22f;
    if (d == "ambre" && l > 0.30f && l < 0.75f) l = qMin(0.60f, l + 0.05f);
    return QColor::fromHslF(nh / 360.0f, s, l, a);
}

QColor teinte(const QColor &c) { return teinteDe(c, design()); }

QColor couleurDesign(const QString &id, int nuance)
{
    return teinteDe(QColor(nuance == 0 ? "#4F46E5" : "#A855F7"), id);
}

bool adaptationActive() { return !estSombre() || design() != "indigo"; }

static Palette appliquerDesign(Palette p)
{
    for (QColor *c : {&p.fond, &p.fondAlt, &p.carte, &p.carteAlt, &p.bordure, &p.texte, &p.texteDoux,
                      &p.texteFaible, &p.primaire, &p.secondaire, &p.accent})
        *c = teinte(*c);
    return p;
}

const Palette &palette()
{
    static Palette courante;
    static QString cle;
    const QString k = (estSombre() ? "s:" : "c:") + design();
    if (k != cle) {
        cle = k;
        courante = appliquerDesign(estSombre() ? paletteSombre() : paletteClaire());
    }
    return courante;
}

Notificateur &Notificateur::instance()
{
    static Notificateur n;
    return n;
}

// ---------------------------------------------------------------------------
// Conversion des couleurs pour le Mode Clair
//   fonds sombres -> fonds clairs, textes clairs -> textes sombres,
//   couleurs d'accent saturées (boutons, badges) conservées.
// ---------------------------------------------------------------------------
static bool estAccent(const QColor &c)
{
    const double l = c.lightnessF();
    const double s = c.hslSaturationF();
    return s > 0.45 && l > 0.28 && l < 0.72;
}

static QColor convertirCouleur(const QColor &c)
{
    if (!c.isValid() || c.alpha() == 0) return c;
    if (estSombre()) return teinte(c);             // mode sombre : seul le design change la couleur
    if (estAccent(c)) return teinte(c);
    float h, s, l, a;
    teinte(c).getHslF(&h, &s, &l, &a);
    if (l < 0.45f) {                       // fond / bordure sombre
        l = 0.985f - 0.55f * l;
        s = s * 0.55f;
    } else if (l > 0.58f) {                // texte clair
        l = qMax(0.09f, (1.0f - l) * 1.1f);
    } else {
        return teinte(c);
    }
    QColor r = QColor::fromHslF(h < 0 ? 0 : h, s, qBound(0.0f, l, 1.0f), a);
    return r;
}

static const QRegularExpression &regexCouleur()
{
    static const QRegularExpression re(
        "#([0-9a-fA-F]{6}|[0-9a-fA-F]{3})(?![0-9a-fA-F])"
        "|rgba?\\(\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)\\s*(?:,\\s*([\\d.]+%?)\\s*)?\\)"
        "|\\b(white|black)\\b",
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

static QColor lireCouleur(const QRegularExpressionMatch &m)
{
    if (m.captured(1).size()) return QColor("#" + m.captured(1));
    if (m.captured(6).size()) return QColor(m.captured(6).toLower());
    QColor c(m.captured(2).toInt(), m.captured(3).toInt(), m.captured(4).toInt());
    const QString a = m.captured(5);
    if (!a.isEmpty()) {
        double v = a.endsWith('%') ? a.chopped(1).toDouble() / 100.0 : a.toDouble();
        if (v > 1.0) v /= 255.0;
        c.setAlphaF(qBound(0.0, v, 1.0));
    }
    return c;
}

static QString ecrireCouleur(const QColor &c)
{
    if (c.alpha() < 255)
        return QString("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
    return c.name(QColor::HexRgb).toUpper();
}

static QString convertirValeur(const QString &valeur)
{
    QString out;
    int pos = 0;
    auto it = regexCouleur().globalMatch(valeur);
    while (it.hasNext()) {
        const auto m = it.next();
        out += valeur.mid(pos, m.capturedStart() - pos);
        out += ecrireCouleur(convertirCouleur(lireCouleur(m)));
        pos = m.capturedEnd();
    }
    out += valeur.mid(pos);
    return out;
}

static bool fondAccent(const QString &declarations)
{
    static const QRegularExpression reFond("background(?:-color)?\\s*:\\s*([^;]+)",
                                           QRegularExpression::CaseInsensitiveOption);
    const auto m = reFond.match(declarations);
    if (!m.hasMatch()) return false;
    auto it = regexCouleur().globalMatch(m.captured(1));
    while (it.hasNext())
        if (const QColor c = lireCouleur(it.next()); estAccent(c) && c.alpha() >= 200) return true;   // fond coloré opaque
    return false;
}

// Liste de déclarations "prop: valeur; ..." : le texte d'un bouton coloré reste lisible
// Mode clair : un texte de couleur vive mais pâle (ex. #F87171 sur fond rosé) est assombri pour rester lisible
static QString convertirTexteValeur(const QString &valeur)
{
    if (estSombre()) return convertirValeur(valeur);
    QString out;
    int pos = 0;
    auto it = regexCouleur().globalMatch(valeur);
    while (it.hasNext()) {
        const auto m = it.next();
        out += valeur.mid(pos, m.capturedStart() - pos);
        const QColor c = lireCouleur(m);
        QColor r = convertirCouleur(c);
        if (estAccent(c) && r.lightnessF() > 0.50) {
            float h, s, l, a;
            r.getHslF(&h, &s, &l, &a);
            r = QColor::fromHslF(h < 0 ? 0 : h, s, 0.36f, a);
        }
        out += ecrireCouleur(r);
        pos = m.capturedEnd();
    }
    out += valeur.mid(pos);
    return out;
}

static QString convertirDeclarations(const QString &decl)
{
    const bool garderTexte = fondAccent(decl);
    const QStringList parties = decl.split(';');
    QStringList res;
    for (const QString &p : parties) {
        const int deuxPoints = p.indexOf(':');
        if (deuxPoints < 0) { res << p; continue; }
        const QString prop = p.left(deuxPoints).trimmed().toLower();
        if (garderTexte && (prop == "color" || prop == "selection-color")) { res << p; continue; }
        res << p.left(deuxPoints + 1) + (prop == "color" ? convertirTexteValeur(p.mid(deuxPoints + 1)) : convertirValeur(p.mid(deuxPoints + 1)));
    }
    return res.join(';');
}

QString adapterStyle(const QString &qss)
{
    if (!adaptationActive() || qss.isEmpty()) return qss;
    if (!qss.contains('{')) return convertirDeclarations(qss);
    static const QRegularExpression reBloc("\\{([^{}]*)\\}");
    QString out;
    int pos = 0;
    auto it = reBloc.globalMatch(qss);
    while (it.hasNext()) {
        const auto m = it.next();
        out += qss.mid(pos, m.capturedStart() - pos);
        out += '{' + convertirDeclarations(m.captured(1)) + '}';
        pos = m.capturedEnd();
    }
    out += qss.mid(pos);
    return out;
}

QString adapterHtml(const QString &html)
{
    if (!adaptationActive() || html.isEmpty()) return html;
    static const QRegularExpression reAttr(
        "(style\\s*=\\s*)(['\"])(.*?)\\2"
        "|((?:bg)?color\\s*=\\s*['\"]?)(#[0-9a-fA-F]{3,6})",
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    QString out;
    int pos = 0;
    auto it = reAttr.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        out += html.mid(pos, m.capturedStart() - pos);
        if (m.captured(1).size())
            out += m.captured(1) + m.captured(2) + convertirDeclarations(m.captured(3)) + m.captured(2);
        else
            out += m.captured(4) + ecrireCouleur(convertirCouleur(QColor(m.captured(5))));
        pos = m.capturedEnd();
    }
    out += html.mid(pos);
    return out;
}

// Adapte un seul widget en gardant l'original (réversible, et suit les changements du module)
static void adapterWidget(QWidget *w)
{
    if (!w || w->property("hn").isValid()) return;   // widgets de la coque : déjà au bon thème
    // panneaux à couleurs fixes (vitrine, panneau de marque, fenêtres HACKNOVA) : jamais convertis
    for (QWidget *a = w; a; a = a->parentWidget())
        if (a->property("hn_fixe").toBool()) return;
    // widget encore en construction (sa fenêtre n'est pas affichée) : il sera adapté à l'affichage de
    // la fenêtre, une fois rangé à sa place (sinon un panneau « hn_fixe » serait converti trop tôt)
    if (!w->window()->isVisible()) return;

    const QString actuel = w->styleSheet();
    const QVariant applique = w->property("hn_qss_app");
    if (!actuel.isEmpty() || applique.isValid()) {
        QString original = w->property("hn_qss_orig").toString();
        if (!applique.isValid() || actuel != applique.toString()) original = actuel;  // le module a changé son style
        const QString cible = adapterStyle(original);
        w->setProperty("hn_qss_orig", original);
        w->setProperty("hn_qss_app", cible);
        if (actuel != cible) w->setStyleSheet(cible);
    }

    if (auto *label = qobject_cast<QLabel *>(w)) {
        const QString texte = label->text();
        const QVariant appTxt = label->property("hn_txt_app");
        if (appTxt.isValid() || (Qt::mightBeRichText(texte) && texte.contains('#'))) {
            QString original = label->property("hn_txt_orig").toString();
            if (!appTxt.isValid() || texte != appTxt.toString()) original = texte;
            const QString cible = adapterHtml(original);
            label->setProperty("hn_txt_orig", original);
            label->setProperty("hn_txt_app", cible);
            if (texte != cible) label->setText(cible);
        }
    }
}

void adapterArbre(QWidget *racine)
{
    if (!racine) return;
    adapterWidget(racine);
    const auto enfants = racine->findChildren<QWidget *>();
    for (QWidget *w : enfants) adapterWidget(w);
}

namespace {
class FiltreApparence : public QObject
{
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Show || e->type() == QEvent::StyleChange) {
            if (auto *w = qobject_cast<QWidget *>(o)) {
                if (adaptationActive() || w->property("hn_qss_app").isValid() || w->property("hn_txt_app").isValid()) {
                    if (e->type() == QEvent::StyleChange) {
                        // le module vient d'appeler setStyleSheet() : on ré-adapte ce widget
                        if (w->styleSheet() != w->property("hn_qss_app").toString()) adapterWidget(w);
                    } else if (w->isWindow()) {
                        adapterArbre(w);
                    } else {
                        adapterWidget(w);
                    }
                }
            }
        }
        return QObject::eventFilter(o, e);
    }
};
}

static void appliquerPaletteQt()
{
    const Palette &p = palette();
    QPalette pal;
    pal.setColor(QPalette::Window, p.fond);
    pal.setColor(QPalette::WindowText, p.texte);
    pal.setColor(QPalette::Base, p.carte);
    pal.setColor(QPalette::AlternateBase, p.carteAlt);
    pal.setColor(QPalette::Text, p.texte);
    pal.setColor(QPalette::Button, p.carteAlt);
    pal.setColor(QPalette::ButtonText, p.texte);
    pal.setColor(QPalette::Highlight, p.secondaire);
    pal.setColor(QPalette::HighlightedText, QColor("#FFFFFF"));
    pal.setColor(QPalette::ToolTipBase, p.carte);
    pal.setColor(QPalette::ToolTipText, p.texte);
    pal.setColor(QPalette::PlaceholderText, p.texteFaible);
    pal.setColor(QPalette::Link, p.accent);
    pal.setColor(QPalette::Disabled, QPalette::Text, p.texteFaible);
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, p.texteFaible);
    pal.setColor(QPalette::Disabled, QPalette::WindowText, p.texteFaible);
    qApp->setPalette(pal);
}

void installer()
{
    chargerMode();
    qApp->setStyle(QStyleFactory::create("Fusion"));
    static FiltreApparence *filtre = new FiltreApparence(qApp);
    qApp->installEventFilter(filtre);
    appliquerPaletteQt();
    qApp->setStyleSheet(qssGlobal());
}

void definirMode(Mode m)
{
    chargerMode();
    if (m == g_mode) return;
    g_mode = m;
    QSettings s;
    s.setValue("apparence/mode", m == Mode::Clair ? "clair" : "sombre");
    appliquerPaletteQt();
    qApp->setStyleSheet(qssGlobal());
    const auto fenetres = QApplication::topLevelWidgets();
    for (QWidget *w : fenetres) adapterArbre(w);
    emit Notificateur::instance().modeChange();
}

void definirDesign(const QString &id)
{
    chargerMode();
    chargerDesign();
    if (!designs().contains(id) || id == g_design) return;
    g_design = id;
    QSettings().setValue("apparence/design", id);
    appliquerPaletteQt();
    qApp->setStyleSheet(qssGlobal());
    const auto fenetres = QApplication::topLevelWidgets();
    for (QWidget *w : fenetres) adapterArbre(w);
    emit Notificateur::instance().modeChange();
}

// ---------------------------------------------------------------------------
// Feuille de style de la coque (sélecteurs [hn="..."] : n'affecte pas les modules)
// ---------------------------------------------------------------------------
QString qssGlobal()
{
    const Palette &p = palette();
    auto c = [](const QColor &x) { return x.name(QColor::HexRgb); };
    auto a = [](const QColor &x, int alpha) {
        return QString("rgba(%1,%2,%3,%4)").arg(x.red()).arg(x.green()).arg(x.blue()).arg(alpha);
    };
    const bool sombre = estSombre();

    QString q = QString(R"(
QToolTip { background:%1; color:%2; border:1px solid %3; border-radius:6px; padding:6px 8px; }
QMenu[hn="menu"] { background:%1; color:%2; border:1px solid %3; border-radius:10px; padding:6px; }
QMenu[hn="menu"]::item { padding:8px 22px 8px 12px; border-radius:6px; }
QMenu[hn="menu"]::item:selected { background:%4; color:%2; }
QMenu[hn="menu"]::separator { height:1px; background:%3; margin:5px 8px; }

QWidget[hn="racine"] { background:%5; }
QWidget[hn="contenu"] { background:%5; }
QFrame[hn="sidebar"] { background:%6; border:none; border-right:1px solid %3; }
QFrame[hn="header"] { background:%5; border:none; border-bottom:1px solid %3; }
QLabel[hn="marque"] { color:%2; font-size:17px; font-weight:800; letter-spacing:2px; }
QLabel[hn="sousmarque"] { color:%7; font-size:10px; font-weight:700; letter-spacing:1.5px; }
QLabel[hn="section"] { color:%8; font-size:10px; font-weight:800; letter-spacing:1.2px; padding:14px 14px 4px 16px; }
QPushButton[hn="nav"] { background:transparent; color:%9; border:none; border-radius:10px; text-align:left; padding:10px 14px; font-size:13px; font-weight:600; }
QPushButton[hn="nav"]:hover { background:%4; color:%2; }
QPushButton[hn="nav"]:checked { background:%10; color:%2; font-weight:700; }
QPushButton[hn="nav"]:disabled { color:%8; }
QFrame[hn="topbar"] { background:%11; border:none; border-bottom:1px solid %3; }
QWidget[hn="onglets"] { background:transparent; }
QPushButton[hn="onglet"] { background:transparent; color:%9; border:none; border-radius:10px; padding:9px 13px; font-size:13px; font-weight:600; }
QPushButton[hn="onglet"]:hover { background:%4; color:%2; }
QPushButton[hn="onglet"]:checked { color:%2; font-weight:700; background:%4; }
QFrame[hn="indicateur"] { background:qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 %7, stop:1 %16); border:none; border-radius:2px; }
QFrame[hn="bandeau"] { background:%5; border:none; }
QLabel[hn="horloge"] { color:%9; font-size:12px; font-weight:600; background:%12; border:1px solid %3; border-radius:14px; padding:6px 12px; }
QLabel[hn="fil"] { color:%8; font-size:11px; font-weight:600; letter-spacing:0.5px; }
QPlainTextEdit[hn="champ"], QDateEdit[hn="champ"] { background:%12; color:%2; border:1px solid %3; border-radius:10px; padding:8px 10px; font-size:13px; selection-background-color:%13; }
QPlainTextEdit[hn="champ"]:focus, QDateEdit[hn="champ"]:focus { border:1px solid %7; background:%11; }
QLineEdit[hn="champ"]:read-only { color:%9; background:%5; }
QLabel[hn="tag"] { background:%4; color:%2; border:1px solid %3; border-radius:11px; padding:3px 10px; font-size:11px; font-weight:600; }
QLabel[hn="erreur"] { color:%15; font-size:12px; font-weight:600; }
QLabel[hn="titre"] { color:%2; font-size:22px; font-weight:800; }
QLabel[hn="soustitre"] { color:%9; font-size:12px; }
QLabel[hn="h2"] { color:%2; font-size:15px; font-weight:700; }
QLabel[hn="texte"] { color:%2; font-size:13px; }
QLabel[hn="doux"] { color:%9; font-size:12px; }
QLabel[hn="faible"] { color:%8; font-size:11px; }
QLabel[hn="kpi"] { color:%2; font-size:28px; font-weight:800; }
QLabel[hn="lien"] { color:%7; font-size:12px; }
QFrame[hn="carte"] { background:%11; border:1px solid %3; border-radius:16px; }
QFrame[hn="carteAlt"] { background:%12; border:1px solid %3; border-radius:12px; }
QFrame[hn="separateur"] { background:%3; max-height:1px; min-height:1px; border:none; }
QLineEdit[hn="champ"] { background:%12; color:%2; border:1px solid %3; border-radius:10px; padding:10px 12px; font-size:13px; selection-background-color:%13; }
QLineEdit[hn="champ"]:focus { border:1px solid %7; background:%11; }
QLineEdit[hn="recherche"] { background:%12; color:%2; border:1px solid %3; border-radius:18px; padding:8px 14px 8px 36px; font-size:13px; }
QLineEdit[hn="recherche"]:focus { border:1px solid %7; }
QPushButton[hn="primaire"] { background:qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 %13, stop:1 %17); color:#FFFFFF; border:none; border-radius:10px; padding:11px 18px; font-size:13px; font-weight:700; }
QPushButton[hn="primaire"]:hover { background:qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 %18, stop:1 %19); }
QPushButton[hn="primaire"]:pressed { background:%14; }
QPushButton[hn="primaire"]:disabled { background:%3; color:%8; }
QPushButton[hn="secondaire"] { background:%12; color:%2; border:1px solid %3; border-radius:10px; padding:10px 16px; font-size:13px; font-weight:600; }
QPushButton[hn="secondaire"]:hover { border:1px solid %7; color:%7; }
QPushButton[hn="danger"] { background:%15; color:#FFFFFF; border:none; border-radius:10px; padding:10px 16px; font-size:13px; font-weight:700; }
QPushButton[hn="danger"]:hover { background:#F87171; }
QPushButton[hn="lien"] { background:transparent; color:%7; border:none; font-size:12px; font-weight:600; padding:2px; text-align:left; }
QPushButton[hn="lien"]:hover { text-decoration:underline; }
QPushButton[hn="icone"] { background:transparent; border:1px solid transparent; border-radius:10px; padding:7px; }
QPushButton[hn="icone"]:hover { background:%4; border:1px solid %3; }
QPushButton[hn="chip"] { background:%12; color:%2; border:1px solid %3; border-radius:18px; padding:5px 12px 5px 5px; font-size:12px; font-weight:600; text-align:left; }
QPushButton[hn="chip"]:hover { border:1px solid %7; }
QPushButton[hn="action"] { background:%12; color:%2; border:1px solid %3; border-radius:12px; padding:12px; font-size:12px; font-weight:600; text-align:left; }
QPushButton[hn="action"]:hover { border:1px solid %7; background:%4; }
QCheckBox[hn="case"], QRadioButton[hn="case"] { color:%2; font-size:13px; spacing:9px; }
QComboBox[hn="choix"], QSpinBox[hn="choix"] { background:%12; color:%2; border:1px solid %3; border-radius:9px; padding:7px 10px; min-width:150px; font-size:13px; }
QComboBox[hn="choix"]:hover, QSpinBox[hn="choix"]:hover { border:1px solid %7; }
QComboBox[hn="choix"] QAbstractItemView { background:%11; color:%2; selection-background-color:%13; border:1px solid %3; }
QScrollArea[hn="defil"] { background:transparent; border:none; }
QScrollArea[hn="defil"] > QWidget > QWidget { background:transparent; }
QTextBrowser[hn="texte"] { background:%12; color:%2; border:1px solid %3; border-radius:12px; padding:10px; font-size:13px; }
QListWidget[hn="liste"] { background:transparent; color:%2; border:none; font-size:12px; }
QListWidget[hn="liste"]::item { padding:9px 6px; border-bottom:1px solid %3; }
QListWidget[hn="liste"]::item:selected { background:%4; color:%2; }
QDialog[hn="dialogue"] { background:%5; }
QFrame[hn="toast"] { background:%11; border:1px solid %3; border-radius:12px; }
QProgressBar[hn="barre"] { background:%12; border:none; border-radius:4px; max-height:8px; text-align:center; color:transparent; }
QProgressBar[hn="barre"]::chunk { background:qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 %13, stop:1 %19); border-radius:4px; }
QLabel[hn="badge"] { background:%15; color:#FFFFFF; border-radius:8px; font-size:10px; font-weight:800; padding:1px 5px; }
)")
        .arg(c(p.carte), c(p.texte), c(p.bordure), a(p.secondaire, sombre ? 55 : 30))   // 1..4
        .arg(c(p.fond), c(p.fondAlt), c(p.accent), c(p.texteFaible))                      // 5..8
        .arg(c(p.texteDoux), a(p.secondaire, sombre ? 110 : 45), c(p.carte), c(p.carteAlt)) // 9..12
        .arg(c(p.secondaire), c(p.primaire), c(p.danger))                                   // 13..15
        .arg(c(teinte(QColor("#A855F7"))), c(teinte(QColor("#6366F1"))), c(teinte(QColor("#4F46E5"))), c(teinte(QColor("#818CF8"))));  // 16..19 (design)

    // Barres de défilement modernes (toute l'application)
    q += QString(R"(
QScrollBar:vertical { background:transparent; width:10px; margin:2px; }
QScrollBar::handle:vertical { background:%1; border-radius:4px; min-height:30px; }
QScrollBar::handle:vertical:hover { background:%2; }
QScrollBar:horizontal { background:transparent; height:10px; margin:2px; }
QScrollBar::handle:horizontal { background:%1; border-radius:4px; min-width:30px; }
QScrollBar::handle:horizontal:hover { background:%2; }
QScrollBar::add-line, QScrollBar::sub-line { width:0; height:0; }
QScrollBar::add-page, QScrollBar::sub-page { background:transparent; }
)").arg(a(p.texteFaible, 110), c(p.accent));
    return q;
}

// ---------------------------------------------------------------------------
// Icônes vectorielles (traits arrondis, style "line icons")
// ---------------------------------------------------------------------------
QIcon icone(const QString &nom, const QColor &couleur, int taille)
{
    const qreal dpr = qApp ? qApp->devicePixelRatio() : 1.0;
    QPixmap pm(int(taille * dpr), int(taille * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(taille / 24.0, taille / 24.0);
    QPen pen(couleur, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    if (nom == "dashboard") {
        p.drawRoundedRect(QRectF(3, 3, 7.5, 9), 2, 2);
        p.drawRoundedRect(QRectF(13.5, 3, 7.5, 5.5), 2, 2);
        p.drawRoundedRect(QRectF(13.5, 11.5, 7.5, 9.5), 2, 2);
        p.drawRoundedRect(QRectF(3, 15, 7.5, 6), 2, 2);
    } else if (nom == "salle") {
        p.drawRoundedRect(QRectF(4, 3, 16, 18), 2, 2);
        p.drawLine(QPointF(8, 7.5), QPointF(10, 7.5)); p.drawLine(QPointF(14, 7.5), QPointF(16, 7.5));
        p.drawLine(QPointF(8, 11.5), QPointF(10, 11.5)); p.drawLine(QPointF(14, 11.5), QPointF(16, 11.5));
        p.drawRect(QRectF(10, 15.5, 4, 5.5));
    } else if (nom == "employes") {
        p.drawEllipse(QPointF(9, 8), 3.5, 3.5);
        p.drawArc(QRectF(2.5, 13, 13, 12), 0, 180 * 16);
        p.drawEllipse(QPointF(17, 9), 2.6, 2.6);
        p.drawArc(QRectF(14, 14, 8, 8), 0, 180 * 16);
    } else if (nom == "participants") {
        p.drawEllipse(QPointF(10, 8), 3.8, 3.8);
        p.drawArc(QRectF(3, 13.5, 14, 12), 0, 180 * 16);
        p.drawLine(QPointF(19, 8), QPointF(19, 14)); p.drawLine(QPointF(16, 11), QPointF(22, 11));
    } else if (nom == "evaluateurs") {
        QPainterPath e;
        e.moveTo(12, 3); e.lineTo(14.6, 8.6); e.lineTo(20.6, 9.2); e.lineTo(16, 13.2); e.lineTo(17.4, 19.2);
        e.lineTo(12, 16); e.lineTo(6.6, 19.2); e.lineTo(8, 13.2); e.lineTo(3.4, 9.2); e.lineTo(9.4, 8.6); e.closeSubpath();
        p.drawPath(e);
    } else if (nom == "sponsors") {
        p.drawEllipse(QPointF(12, 12), 9, 9);
        p.drawLine(QPointF(12, 6.5), QPointF(12, 17.5));
        QPainterPath s;
        s.moveTo(15, 9); s.cubicTo(14, 7.6, 9, 7.4, 9, 10); s.cubicTo(9, 12.6, 15, 11.4, 15, 14.2);
        s.cubicTo(15, 16.6, 10, 16.6, 8.8, 15);
        p.drawPath(s);
    } else if (nom == "projets") {
        QPainterPath f;
        f.moveTo(3, 6.5); f.lineTo(3, 18.5); f.quadTo(3, 20, 4.5, 20); f.lineTo(19.5, 20); f.quadTo(21, 20, 21, 18.5);
        f.lineTo(21, 8.5); f.quadTo(21, 7, 19.5, 7); f.lineTo(12, 7); f.lineTo(10, 4.5); f.lineTo(4.5, 4.5); f.quadTo(3, 4.5, 3, 6.5);
        p.drawPath(f);
    } else if (nom == "parametres") {
        p.drawEllipse(QPointF(12, 12), 3, 3);
        for (int i = 0; i < 8; ++i) {
            p.save(); p.translate(12, 12); p.rotate(i * 45);
            p.drawLine(QPointF(0, -6.2), QPointF(0, -9));
            p.restore();
        }
        p.drawEllipse(QPointF(12, 12), 6.2, 6.2);
    } else if (nom == "profil") {
        p.drawEllipse(QPointF(12, 12), 9, 9);
        p.drawEllipse(QPointF(12, 9.5), 3.2, 3.2);
        p.drawArc(QRectF(6, 14.5, 12, 10), 30 * 16, 120 * 16);
    } else if (nom == "deconnexion") {
        QPainterPath d;
        d.moveTo(10, 4); d.lineTo(5, 4); d.quadTo(4, 4, 4, 5); d.lineTo(4, 19); d.quadTo(4, 20, 5, 20); d.lineTo(10, 20);
        p.drawPath(d);
        p.drawLine(QPointF(10, 12), QPointF(20, 12));
        p.drawLine(QPointF(16, 8), QPointF(20, 12)); p.drawLine(QPointF(16, 16), QPointF(20, 12));
    } else if (nom == "recherche") {
        p.drawEllipse(QPointF(10.5, 10.5), 6, 6);
        p.drawLine(QPointF(15, 15), QPointF(20, 20));
    } else if (nom == "cloche") {
        QPainterPath b;
        b.moveTo(6, 16.5); b.lineTo(6, 11); b.cubicTo(6, 7, 8.5, 4.5, 12, 4.5); b.cubicTo(15.5, 4.5, 18, 7, 18, 11);
        b.lineTo(18, 16.5); b.lineTo(19.5, 18); b.lineTo(4.5, 18); b.closeSubpath();
        p.drawPath(b);
        p.drawArc(QRectF(10, 18, 4, 3.5), 180 * 16, 180 * 16);
    } else if (nom == "soleil") {
        p.drawEllipse(QPointF(12, 12), 4, 4);
        for (int i = 0; i < 8; ++i) {
            p.save(); p.translate(12, 12); p.rotate(i * 45);
            p.drawLine(QPointF(0, -7), QPointF(0, -9.2));
            p.restore();
        }
    } else if (nom == "lune") {
        QPainterPath l;
        l.moveTo(19, 14.5); l.cubicTo(13, 17, 7, 11, 9.5, 4.5); l.cubicTo(5, 6, 3.5, 12, 6.3, 16.3);
        l.cubicTo(9.5, 21, 16.5, 20.5, 19, 14.5);
        p.drawPath(l);
    } else if (nom == "menu") {
        p.drawLine(QPointF(4, 7), QPointF(20, 7)); p.drawLine(QPointF(4, 12), QPointF(20, 12)); p.drawLine(QPointF(4, 17), QPointF(20, 17));
    } else if (nom == "actualiser") {
        p.drawArc(QRectF(4.5, 4.5, 15, 15), 40 * 16, 280 * 16);
        p.drawLine(QPointF(18.5, 4), QPointF(18.5, 8.5)); p.drawLine(QPointF(18.5, 8.5), QPointF(14, 8.5));
    } else if (nom == "aide") {
        p.drawEllipse(QPointF(12, 12), 9, 9);
        QPainterPath h; h.moveTo(9.5, 9.5); h.cubicTo(9.5, 6.5, 14.5, 6.5, 14.5, 9.5); h.cubicTo(14.5, 11.5, 12, 11.5, 12, 14);
        p.drawPath(h);
        p.drawPoint(QPointF(12, 17));
    } else if (nom == "bouclier") {
        QPainterPath s;
        s.moveTo(12, 3); s.lineTo(19.5, 6); s.lineTo(19.5, 11.5); s.cubicTo(19.5, 16, 16, 19.5, 12, 21);
        s.cubicTo(8, 19.5, 4.5, 16, 4.5, 11.5); s.lineTo(4.5, 6); s.closeSubpath();
        p.drawPath(s);
        p.drawLine(QPointF(9, 12), QPointF(11.2, 14.2)); p.drawLine(QPointF(11.2, 14.2), QPointF(15.5, 9.8));
    } else if (nom == "info") {
        p.drawEllipse(QPointF(12, 12), 9, 9);
        p.drawLine(QPointF(12, 11), QPointF(12, 16.5)); p.drawPoint(QPointF(12, 7.8));
    } else if (nom == "base") {
        p.drawEllipse(QRectF(5, 3.5, 14, 5));
        p.drawLine(QPointF(5, 6), QPointF(5, 18)); p.drawLine(QPointF(19, 6), QPointF(19, 18));
        p.drawArc(QRectF(5, 9.5, 14, 5), 180 * 16, 180 * 16);
        p.drawArc(QRectF(5, 15.5, 14, 5), 180 * 16, 180 * 16);
    } else if (nom == "smartroom") {
        p.drawRoundedRect(QRectF(3, 6, 18, 12), 2, 2);
        p.drawEllipse(QPointF(8, 12), 2, 2); p.drawEllipse(QPointF(16, 12), 2, 2);
        p.drawLine(QPointF(10, 12), QPointF(14, 12));
    } else if (nom == "check") {
        p.drawEllipse(QPointF(12, 12), 9, 9);
        p.drawLine(QPointF(8, 12.5), QPointF(11, 15.5)); p.drawLine(QPointF(11, 15.5), QPointF(16.5, 9));
    } else if (nom == "alerte") {
        QPainterPath t; t.moveTo(12, 3.5); t.lineTo(21, 19.5); t.lineTo(3, 19.5); t.closeSubpath();
        p.drawPath(t);
        p.drawLine(QPointF(12, 9.5), QPointF(12, 14)); p.drawPoint(QPointF(12, 17));
    } else if (nom == "cle") {
        p.drawEllipse(QPointF(8, 12), 4, 4);
        p.drawLine(QPointF(12, 12), QPointF(21, 12)); p.drawLine(QPointF(18, 12), QPointF(18, 15.5)); p.drawLine(QPointF(21, 12), QPointF(21, 15));
    } else if (nom == "langue") {
        p.drawEllipse(QPointF(12, 12), 9, 9);
        p.drawEllipse(QRectF(8, 3, 8, 18));
        p.drawLine(QPointF(3, 12), QPointF(21, 12));
    } else if (nom == "calendrier") {
        p.drawRoundedRect(QRectF(3.5, 5, 17, 15.5), 2, 2);
        p.drawLine(QPointF(3.5, 10), QPointF(20.5, 10));
        p.drawLine(QPointF(8, 3), QPointF(8, 7)); p.drawLine(QPointF(16, 3), QPointF(16, 7));
    } else if (nom == "horloge") {
        p.drawEllipse(QPointF(12, 12), 9, 9);
        p.drawLine(QPointF(12, 7), QPointF(12, 12)); p.drawLine(QPointF(12, 12), QPointF(15.5, 14));
    } else if (nom == "activite") {
        QPainterPath a; a.moveTo(3, 12); a.lineTo(7, 12); a.lineTo(10, 5); a.lineTo(14, 19); a.lineTo(17, 12); a.lineTo(21, 12);
        p.drawPath(a);
    } else if (nom == "export") {
        p.drawLine(QPointF(12, 3.5), QPointF(12, 15)); p.drawLine(QPointF(7.5, 8), QPointF(12, 3.5)); p.drawLine(QPointF(16.5, 8), QPointF(12, 3.5));
        QPainterPath b; b.moveTo(4, 14); b.lineTo(4, 19); b.quadTo(4, 20.5, 5.5, 20.5); b.lineTo(18.5, 20.5); b.quadTo(20, 20.5, 20, 19); b.lineTo(20, 14);
        p.drawPath(b);
    } else if (nom == "fermer") {
        p.drawLine(QPointF(6, 6), QPointF(18, 18)); p.drawLine(QPointF(18, 6), QPointF(6, 18));
    } else if (nom == "verrou") {
        p.drawRoundedRect(QRectF(5, 10.5, 14, 10), 2, 2);
        p.drawArc(QRectF(8, 4, 8, 11), 0, 180 * 16);
        p.drawLine(QPointF(8, 9.5), QPointF(8, 10.5)); p.drawLine(QPointF(16, 9.5), QPointF(16, 10.5));
    } else if (nom == "oeil") {
        QPainterPath o; o.moveTo(2.5, 12); o.cubicTo(6, 5.5, 18, 5.5, 21.5, 12); o.cubicTo(18, 18.5, 6, 18.5, 2.5, 12);
        p.drawPath(o); p.drawEllipse(QPointF(12, 12), 3, 3);
    } else if (nom == "document") {
        QPainterPath d; d.moveTo(6, 3); d.lineTo(14, 3); d.lineTo(19, 8); d.lineTo(19, 21); d.lineTo(6, 21); d.closeSubpath();
        p.drawPath(d); p.drawLine(QPointF(9, 12), QPointF(16, 12)); p.drawLine(QPointF(9, 16), QPointF(16, 16));
    } else if (nom == "clavier") {
        p.drawRoundedRect(QRectF(2.5, 6, 19, 12), 2, 2);
        for (int i = 0; i < 4; ++i) p.drawPoint(QPointF(6.5 + i * 3.7, 10));
        p.drawLine(QPointF(7.5, 14.5), QPointF(16.5, 14.5));
    } else if (nom == "fleche") {
        p.drawLine(QPointF(4, 12), QPointF(19, 12));
        p.drawLine(QPointF(13.5, 6.5), QPointF(19, 12)); p.drawLine(QPointF(13.5, 17.5), QPointF(19, 12));
    } else if (nom == "contrat") {
        QPainterPath d; d.moveTo(6, 3); d.lineTo(18, 3); d.lineTo(18, 21); d.lineTo(6, 21); d.closeSubpath();
        p.drawPath(d); p.drawLine(QPointF(9, 8), QPointF(15, 8)); p.drawLine(QPointF(9, 12), QPointF(15, 12));
        QPainterPath s; s.moveTo(9, 17); s.cubicTo(10, 15, 11, 19, 12.5, 16.5); s.lineTo(15, 17);
        p.drawPath(s);
    } else if (nom == "camera") {
        QPainterPath c; c.moveTo(3, 8.5); c.quadTo(3, 7, 4.5, 7); c.lineTo(7.5, 7); c.lineTo(9, 4.5); c.lineTo(15, 4.5);
        c.lineTo(16.5, 7); c.lineTo(19.5, 7); c.quadTo(21, 7, 21, 8.5); c.lineTo(21, 18); c.quadTo(21, 19.5, 19.5, 19.5);
        c.lineTo(4.5, 19.5); c.quadTo(3, 19.5, 3, 18); c.closeSubpath();
        p.drawPath(c); p.drawEllipse(QPointF(12, 13), 3.6, 3.6);
    } else if (nom == "poubelle") {
        p.drawLine(QPointF(4, 6.5), QPointF(20, 6.5)); p.drawLine(QPointF(9.5, 6.5), QPointF(10, 3.5));
        p.drawLine(QPointF(10, 3.5), QPointF(14, 3.5)); p.drawLine(QPointF(14, 3.5), QPointF(14.5, 6.5));
        QPainterPath b; b.moveTo(6, 6.5); b.lineTo(7, 20.5); b.lineTo(17, 20.5); b.lineTo(18, 6.5); p.drawPath(b);
        p.drawLine(QPointF(10, 10), QPointF(10.4, 17)); p.drawLine(QPointF(14, 10), QPointF(13.6, 17));
    } else if (nom == "enregistrer") {
        QPainterPath d; d.moveTo(4, 4); d.lineTo(16.5, 4); d.lineTo(20, 7.5); d.lineTo(20, 20); d.lineTo(4, 20); d.closeSubpath();
        p.drawPath(d); p.drawRect(QRectF(8, 4, 7, 5)); p.drawRect(QRectF(7, 13, 10, 7));
    } else if (nom == "mail") {
        p.drawRoundedRect(QRectF(3, 5.5, 18, 13), 2, 2);
        p.drawLine(QPointF(3.5, 6.5), QPointF(12, 13)); p.drawLine(QPointF(20.5, 6.5), QPointF(12, 13));
    } else if (nom == "telephone") {
        p.drawRoundedRect(QRectF(7, 2.5, 10, 19), 2.5, 2.5); p.drawLine(QPointF(11, 18.5), QPointF(13, 18.5));
    } else if (nom == "whatsapp") {
        // bulle de discussion ronde avec un combiné (contour)
        QPainterPath bulle;
        bulle.moveTo(5.2, 18.8); bulle.lineTo(3.5, 21); bulle.lineTo(6.6, 20.2);
        p.drawArc(QRectF(3, 3, 18, 18), 225 * 16, -330 * 16);
        p.drawPath(bulle);
        QPainterPath tel;
        tel.moveTo(9, 8.2); tel.cubicTo(8.3, 8.5, 8, 9.6, 8.6, 11); tel.cubicTo(9.6, 13.3, 11.2, 14.9, 13.4, 15.6);
        tel.cubicTo(14.6, 16, 15.6, 15.6, 15.9, 14.9); tel.lineTo(14.4, 13.6); tel.lineTo(13.3, 14.2);
        tel.cubicTo(12, 13.6, 11, 12.6, 10.3, 11.1); tel.lineTo(10.9, 10); tel.closeSubpath();
        p.drawPath(tel);
    } else if (nom == "globe") {
        p.drawEllipse(QPointF(12, 12), 9, 9);
        p.drawEllipse(QRectF(8, 3, 8, 18));
        p.drawLine(QPointF(3, 12), QPointF(21, 12));
        p.drawArc(QRectF(4.5, 4, 15, 6), 180 * 16, 180 * 16);
        p.drawArc(QRectF(4.5, 14, 15, 6), 0, 180 * 16);
    } else if (nom == "lien") {
        p.drawRoundedRect(QRectF(2.5, 8.5, 10.5, 7), 3.5, 3.5); p.drawRoundedRect(QRectF(11, 8.5, 10.5, 7), 3.5, 3.5);
    } else if (nom == "travail") {
        p.drawRoundedRect(QRectF(3, 7.5, 18, 12.5), 2, 2); p.drawRect(QRectF(9, 4, 6, 3.5)); p.drawLine(QPointF(3, 13), QPointF(21, 13));
    } else if (nom == "localisation") {
        QPainterPath l; l.moveTo(12, 21); l.cubicTo(5, 14, 5, 10, 5, 9.5); l.cubicTo(5, 5.5, 8.2, 3, 12, 3);
        l.cubicTo(15.8, 3, 19, 5.5, 19, 9.5); l.cubicTo(19, 10, 19, 14, 12, 21);
        p.drawPath(l); p.drawEllipse(QPointF(12, 9.5), 2.5, 2.5);
    } else if (nom == "crayon") {
        QPainterPath c; c.moveTo(16.5, 3.5); c.lineTo(20.5, 7.5); c.lineTo(8, 20); c.lineTo(3.5, 20.5);
        c.lineTo(4, 16); c.closeSubpath();
        p.drawPath(c); p.drawLine(QPointF(14, 6), QPointF(18, 10));
    } else if (nom == "plus") {
        p.drawLine(QPointF(12, 5), QPointF(12, 19)); p.drawLine(QPointF(5, 12), QPointF(19, 12));
    } else if (nom == "chevron") {
        QPainterPath c; c.moveTo(6, 9); c.lineTo(12, 15); c.lineTo(18, 9); p.drawPath(c);
    } else if (nom == "fiche") {
        p.drawRoundedRect(QRectF(3, 4, 18, 16), 3, 3);
        p.drawEllipse(QPointF(8.5, 10.5), 2.2, 2.2);
        p.drawLine(QPointF(5.5, 16.5), QPointF(11.5, 16.5));
        p.drawLine(QPointF(14, 9), QPointF(18, 9)); p.drawLine(QPointF(14, 13), QPointF(18, 13));
    } else {
        p.drawEllipse(QPointF(12, 12), 8, 8);
    }
    p.end();
    return QIcon(pm);
}

} // namespace Apparence
