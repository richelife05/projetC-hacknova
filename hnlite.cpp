/*
 * HACKNOVA - Mode démo hors ligne : pilote Qt SQL « HNLITE » (SQLite + dialecte Oracle).
 * Voir hnlite.h. Aucun module n'est modifié : seules les requêtes sont traduites ici.
 */
#include "hnlite.h"

#include <sqlite3.h>

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlField>
#include <QSqlRecord>
#include <QSqlResult>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimeZone>
#include <QVector>
#include <cmath>

namespace {

// ===========================================================================
// Poignée SQLite partagée par toutes les connexions Qt (par défaut + "hacknova_connection")
// ===========================================================================
struct Partage {
    sqlite3 *db = nullptr;
    int references = 0;
    int profondeurTransaction = 0;
    QHash<QString, qint64> sequences;      // valeur courante (CURRVAL) par séquence
};
Partage &partage() { static Partage p; return p; }

const char *kFormatIso = "yyyy-MM-dd HH:mm:ss";

QString texteUtf8(const unsigned char *t) { return t ? QString::fromUtf8(reinterpret_cast<const char *>(t)) : QString(); }

// ---------------------------------------------------------------------------
// Dates : stockées en texte ISO « AAAA-MM-JJ HH:MM:SS » (ordre lexicographique = ordre chronologique)
// ---------------------------------------------------------------------------
QDateTime lireDate(const QString &s)
{
    const QString t = s.trimmed();
    if (t.size() < 8) return {};
    static const QRegularExpression re(R"(^(\d{4})-(\d{2})-(\d{2})(?:[ T](\d{2}):(\d{2})(?::(\d{2})(?:\.\d+)?)?)?$)");
    const auto m = re.match(t);
    if (!m.hasMatch()) return {};
    const QDate d(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    const QTime h(m.captured(4).toInt(), m.captured(5).toInt(), m.captured(6).toInt());
    if (!d.isValid()) return {};
    return QDateTime(d, h.isValid() ? h : QTime(0, 0));
}
QString ecrireDate(const QDateTime &d) { return d.toString(QString::fromLatin1(kFormatIso)); }
QString maintenant() { return ecrireDate(QDateTime::currentDateTime()); }

// Format de date Oracle (TO_CHAR / TO_DATE) -> texte
QString formaterDateOracle(const QDateTime &dt, const QString &format)
{
    static const QLocale fr(QLocale::French);
    QString out;
    bool fm = false;
    int i = 0;
    auto commence = [&](const char *jeton) {
        const QString j = QString::fromLatin1(jeton);
        return format.mid(i, j.size()).compare(j, Qt::CaseInsensitive) == 0;
    };
    auto casse = [&](const QString &brut, int longueur) {
        const QString src = format.mid(i, longueur);
        if (src == src.toUpper()) return brut.toUpper();
        if (src.at(0).isUpper()) return brut.left(1).toUpper() + brut.mid(1).toLower();
        return brut.toLower();
    };
    auto nombre = [&](int v, int largeur) { return fm ? QString::number(v) : QString::number(v).rightJustified(largeur, '0'); };
    while (i < format.size()) {
        const QChar c = format.at(i);
        if (c == '"') { const int fin = format.indexOf('"', i + 1); out += format.mid(i + 1, fin < 0 ? -1 : fin - i - 1); i = fin < 0 ? format.size() : fin + 1; continue; }
        if (commence("FM")) { fm = !fm; i += 2; continue; }
        if (commence("YYYY")) { out += QString::number(dt.date().year()); i += 4; continue; }
        if (commence("YY")) { out += QString::number(dt.date().year() % 100).rightJustified(2, '0'); i += 2; continue; }
        if (commence("MONTH")) { QString n = fr.monthName(dt.date().month()); if (!fm) n = n.leftJustified(9); out += casse(n, 5); i += 5; continue; }
        if (commence("MON")) { out += casse(fr.monthName(dt.date().month(), QLocale::ShortFormat).remove('.'), 3); i += 3; continue; }
        if (commence("MM")) { out += nombre(dt.date().month(), 2); i += 2; continue; }
        if (commence("DAY")) { QString n = fr.dayName(dt.date().dayOfWeek()); if (!fm) n = n.leftJustified(8); out += casse(n, 3); i += 3; continue; }
        if (commence("DDD")) { out += nombre(dt.date().dayOfYear(), 3); i += 3; continue; }
        if (commence("DD")) { out += nombre(dt.date().day(), 2); i += 2; continue; }
        if (commence("DY")) { out += casse(fr.dayName(dt.date().dayOfWeek(), QLocale::ShortFormat).remove('.'), 2); i += 2; continue; }
        if (commence("D")) { out += QString::number(dt.date().dayOfWeek()); i += 1; continue; }   // NLS français : lundi = 1
        if (commence("HH24")) { out += nombre(dt.time().hour(), 2); i += 4; continue; }
        if (commence("HH12")) { int h = dt.time().hour() % 12; out += nombre(h ? h : 12, 2); i += 4; continue; }
        if (commence("HH")) { int h = dt.time().hour() % 12; out += nombre(h ? h : 12, 2); i += 2; continue; }
        if (commence("MI")) { out += nombre(dt.time().minute(), 2); i += 2; continue; }
        if (commence("SSSSS")) { out += QString::number(dt.time().msecsSinceStartOfDay() / 1000); i += 5; continue; }
        if (commence("SS")) { out += nombre(dt.time().second(), 2); i += 2; continue; }
        if (commence("FF")) { i += 2; while (i < format.size() && format.at(i).isDigit()) ++i; out += "000000"; continue; }
        if (commence("AM") || commence("PM")) { out += dt.time().hour() < 12 ? "AM" : "PM"; i += 2; continue; }
        if (commence("IW")) { out += nombre(dt.date().weekNumber(), 2); i += 2; continue; }
        if (commence("WW")) { out += nombre((dt.date().dayOfYear() - 1) / 7 + 1, 2); i += 2; continue; }
        if (commence("Q")) { out += QString::number((dt.date().month() - 1) / 3 + 1); i += 1; continue; }
        out += c; ++i;
    }
    return out;
}

// Format Oracle -> format Qt pour TO_DATE
QString formatQt(QString f)
{
    f.replace(QRegularExpression("FM", QRegularExpression::CaseInsensitiveOption), "");
    const QList<QPair<QString, QString>> t = {{"YYYY", "yyyy"}, {"HH24", "HH"}, {"HH12", "hh"}, {"MI", "mm"}, {"SS", "ss"},
                                               {"MM", "MM"}, {"DD", "dd"}, {"YY", "yy"}, {"HH", "hh"}};
    QString out;
    for (int i = 0; i < f.size();) {
        bool trouve = false;
        for (const auto &p : t)
            if (f.mid(i, p.first.size()).compare(p.first, Qt::CaseInsensitive) == 0) { out += p.second; i += p.first.size(); trouve = true; break; }
        if (!trouve) { const QChar c = f.at(i++); out += c.isLetter() ? QString("'%1'").arg(c) : QString(c); }
    }
    return out;
}

// Nombre -> texte (comme Oracle : pas de « .0 » pour les entiers)
QString texteNombre(double v)
{
    if (std::isfinite(v) && v == std::floor(v) && std::fabs(v) < 1e15) return QString::number(qint64(v));
    QString s = QString::number(v, 'f', 10);
    while (s.endsWith('0')) s.chop(1);
    if (s.endsWith('.')) s.chop(1);
    if (s.startsWith("0.")) s.remove(0, 1);          // Oracle : ,5 -> .5
    else if (s.startsWith("-0.")) s.remove(1, 1);
    return s;
}

QString formaterNombreOracle(double v, QString f)
{
    const bool fm = f.startsWith("FM", Qt::CaseInsensitive);
    if (fm) f = f.mid(2);
    int decimales = 0;
    const int point = f.indexOf(QRegularExpression("[.D]"));
    if (point >= 0) decimales = f.mid(point + 1).count(QRegularExpression("[09]"));
    const bool groupes = f.contains(QRegularExpression("[G,]"));
    QString s = QLocale::c().toString(v, 'f', decimales);
    if (groupes) {
        const bool francais = f.contains('G', Qt::CaseInsensitive);
        s = QLocale(francais ? QLocale::French : QLocale::English).toString(v, 'f', decimales);
        s.replace(QChar(0x202F), ' ').replace(QChar(0xA0), ' ');
    }
    return fm ? s.trimmed() : s;
}

// ---------------------------------------------------------------------------
// Conversions sqlite3_value <-> QVariant
// ---------------------------------------------------------------------------
QVariant lireValeur(sqlite3_value *v)
{
    switch (sqlite3_value_type(v)) {
    case SQLITE_INTEGER: return QVariant(qlonglong(sqlite3_value_int64(v)));
    case SQLITE_FLOAT: return QVariant(sqlite3_value_double(v));
    case SQLITE_TEXT: return QVariant(texteUtf8(sqlite3_value_text(v)));
    case SQLITE_BLOB: return QVariant(QByteArray(static_cast<const char *>(sqlite3_value_blob(v)), sqlite3_value_bytes(v)));
    default: return QVariant();
    }
}

void renvoyer(sqlite3_context *ctx, const QVariant &v)
{
    if (!v.isValid() || v.isNull()) { sqlite3_result_null(ctx); return; }
    switch (v.typeId()) {
    case QMetaType::Int: case QMetaType::LongLong: case QMetaType::UInt: case QMetaType::Bool:
        sqlite3_result_int64(ctx, v.toLongLong()); return;
    case QMetaType::Double: case QMetaType::Float: sqlite3_result_double(ctx, v.toDouble()); return;
    default: {
        const QByteArray b = v.toString().toUtf8();
        sqlite3_result_text(ctx, b.constData(), b.size(), SQLITE_TRANSIENT);
    }
    }
}

QString arg(sqlite3_value **a, int i) { return texteUtf8(sqlite3_value_text(a[i])); }
bool estNul(sqlite3_value **a, int i) { return sqlite3_value_type(a[i]) == SQLITE_NULL; }
bool estNombre(sqlite3_value *v) { const int t = sqlite3_value_type(v); return t == SQLITE_INTEGER || t == SQLITE_FLOAT; }
double nombre(sqlite3_value **a, int i, bool *ok = nullptr)
{
    if (estNombre(a[i])) { if (ok) *ok = true; return sqlite3_value_double(a[i]); }
    QString s = arg(a, i).trimmed(); s.replace(',', '.');
    bool b = false; const double d = s.toDouble(&b);
    if (ok) *ok = b;
    return b ? d : 0.0;
}
void renvoyerNombre(sqlite3_context *ctx, double d)
{
    if (d == std::floor(d) && std::fabs(d) < 9e15) sqlite3_result_int64(ctx, qint64(d));
    else sqlite3_result_double(ctx, d);
}
void renvoyerTexte(sqlite3_context *ctx, const QString &s)
{
    const QByteArray b = s.toUtf8();
    sqlite3_result_text(ctx, b.constData(), b.size(), SQLITE_TRANSIENT);
}

// ---------------------------------------------------------------------------
// Expressions régulières Oracle (classes POSIX [[:space:]] ...)
// ---------------------------------------------------------------------------
QRegularExpression regex(const QString &motif, const QString &options = QString())
{
    static QHash<QString, QRegularExpression> cache;
    const QString cle = options + QChar(1) + motif;
    auto it = cache.find(cle);
    if (it != cache.end()) return *it;
    QString p = motif;
    const QList<QPair<QString, QString>> classes = {
        {"[:space:]", "\\s"}, {"[:digit:]", "\\d"}, {"[:alpha:]", "\\p{L}"}, {"[:alnum:]", "\\p{L}\\d"},
        {"[:upper:]", "\\p{Lu}"}, {"[:lower:]", "\\p{Ll}"}, {"[:punct:]", "\\p{P}"}, {"[:blank:]", " \\t"},
        {"[:xdigit:]", "0-9A-Fa-f"}, {"[:cntrl:]", "\\x00-\\x1f"}};
    for (const auto &c : classes) p.replace(c.first, c.second);
    QRegularExpression::PatternOptions o = QRegularExpression::UseUnicodePropertiesOption;
    if (options.contains('i')) o |= QRegularExpression::CaseInsensitiveOption;
    if (options.contains('n')) o |= QRegularExpression::DotMatchesEverythingOption;
    if (options.contains('m')) o |= QRegularExpression::MultilineOption;
    if (options.contains('x')) o |= QRegularExpression::ExtendedPatternSyntaxOption;
    QRegularExpression re(p, o);
    cache.insert(cle, re);
    return re;
}

// ===========================================================================
// Fonctions Oracle enregistrées dans SQLite
// ===========================================================================
void fNvl(sqlite3_context *c, int, sqlite3_value **a) { sqlite3_result_value(c, estNul(a, 0) ? a[1] : a[0]); }
void fNvl2(sqlite3_context *c, int, sqlite3_value **a) { sqlite3_result_value(c, estNul(a, 0) ? a[2] : a[1]); }
void fDecode(sqlite3_context *c, int n, sqlite3_value **a)
{
    for (int i = 1; i + 1 < n; i += 2) {
        const bool nul0 = estNul(a, 0), nulI = estNul(a, i);
        if ((nul0 && nulI) || (!nul0 && !nulI && lireValeur(a[0]).toString() == lireValeur(a[i]).toString())) { sqlite3_result_value(c, a[i + 1]); return; }
    }
    if (n % 2 == 0) sqlite3_result_value(c, a[n - 1]); else sqlite3_result_null(c);
}
void fSysdate(sqlite3_context *c, int, sqlite3_value **) { renvoyerTexte(c, maintenant()); }

void fTrunc(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0)) { sqlite3_result_null(c); return; }
    if (!estNombre(a[0])) {
        const QDateTime d = lireDate(arg(a, 0));
        if (d.isValid()) {
            QDate j = d.date();
            const QString f = n > 1 ? arg(a, 1).toUpper() : QString();
            if (f == "MM" || f == "MONTH" || f == "MON") j = QDate(j.year(), j.month(), 1);
            else if (f == "YYYY" || f == "YEAR" || f == "YY") j = QDate(j.year(), 1, 1);
            else if (f == "IW" || f == "D" || f == "DY") j = j.addDays(1 - j.dayOfWeek());
            else if (f == "HH" || f == "HH24") { renvoyerTexte(c, ecrireDate(QDateTime(j, QTime(d.time().hour(), 0)))); return; }
            else if (f == "MI") { renvoyerTexte(c, ecrireDate(QDateTime(j, QTime(d.time().hour(), d.time().minute())))); return; }
            renvoyerTexte(c, ecrireDate(QDateTime(j, QTime(0, 0))));
            return;
        }
    }
    bool ok = false; const double v = nombre(a, 0, &ok);
    if (!ok) { sqlite3_result_null(c); return; }
    const int dec = n > 1 ? int(nombre(a, 1)) : 0;
    const double p = std::pow(10.0, dec);
    renvoyerNombre(c, std::trunc(v * p) / p);
}

void fToChar(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0)) { sqlite3_result_null(c); return; }
    const QString f = n > 1 && !estNul(a, 1) ? arg(a, 1) : QString();
    if (estNombre(a[0])) {
        const double v = sqlite3_value_double(a[0]);
        renvoyerTexte(c, f.isEmpty() || f.startsWith("TM", Qt::CaseInsensitive) ? texteNombre(v) : formaterNombreOracle(v, f));
        return;
    }
    const QString s = arg(a, 0);
    const QDateTime d = lireDate(s);
    if (d.isValid()) { renvoyerTexte(c, formaterDateOracle(d, f.isEmpty() ? QStringLiteral("DD/MM/YY") : f)); return; }
    if (!f.isEmpty()) { bool ok = false; const double v = QString(s).replace(',', '.').toDouble(&ok); if (ok) { renvoyerTexte(c, formaterNombreOracle(v, f)); return; } }
    renvoyerTexte(c, s);
}

void fToNumber(sqlite3_context *c, int, sqlite3_value **a)
{
    if (estNul(a, 0)) { sqlite3_result_null(c); return; }
    bool ok = false; const double v = nombre(a, 0, &ok);
    if (!ok) { sqlite3_result_error(c, "ORA-01722: Nombre non valide", -1); return; }
    renvoyerNombre(c, v);
}

void fToDate(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0)) { sqlite3_result_null(c); return; }
    const QString s = arg(a, 0).trimmed();
    QDateTime d;
    if (n > 1 && !estNul(a, 1)) {
        d = QDateTime::fromString(s, formatQt(arg(a, 1)));
        if (!d.isValid()) { const QDate j = QDate::fromString(s, formatQt(arg(a, 1))); if (j.isValid()) d = QDateTime(j, QTime(0, 0)); }
    }
    if (!d.isValid()) d = lireDate(s);
    if (!d.isValid()) d = QDateTime::fromString(s, "dd/MM/yyyy");
    if (!d.isValid()) d = QDateTime::fromString(s, "dd/MM/yyyy HH:mm:ss");
    if (!d.isValid()) { sqlite3_result_error(c, "ORA-01858: Format de date non valide", -1); return; }
    renvoyerTexte(c, ecrireDate(d));
}

void fExtract(sqlite3_context *c, int, sqlite3_value **a)
{
    if (estNul(a, 1)) { sqlite3_result_null(c); return; }
    const QString p = arg(a, 0).toUpper();
    const QDateTime d = estNombre(a[1]) ? QDateTime() : lireDate(arg(a, 1));
    if (d.isValid()) {
        int v = 0;
        if (p == "YEAR") v = d.date().year(); else if (p == "MONTH") v = d.date().month(); else if (p == "DAY") v = d.date().day();
        else if (p == "HOUR") v = d.time().hour(); else if (p == "MINUTE") v = d.time().minute(); else if (p == "SECOND") v = d.time().second();
        sqlite3_result_int(c, v);
        return;
    }
    const double jours = nombre(a, 1);      // intervalle exprimé en jours (différence de deux dates)
    const double s = jours * 86400.0;
    if (p == "DAY") renvoyerNombre(c, std::trunc(jours));
    else if (p == "HOUR") renvoyerNombre(c, std::fmod(std::trunc(s / 3600), 24));
    else if (p == "MINUTE") renvoyerNombre(c, std::fmod(std::trunc(s / 60), 60));
    else if (p == "SECOND") renvoyerNombre(c, std::fmod(s, 60));
    else sqlite3_result_null(c);
}

void fRegexpLike(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0) || estNul(a, 1)) { sqlite3_result_null(c); return; }
    sqlite3_result_int(c, regex(arg(a, 1), n > 2 ? arg(a, 2) : QString()).match(arg(a, 0)).hasMatch() ? 1 : 0);
}
void fRegexpOperateur(sqlite3_context *c, int, sqlite3_value **a)      // x REGEXP motif -> regexp(motif, x)
{
    if (estNul(a, 0) || estNul(a, 1)) { sqlite3_result_null(c); return; }
    sqlite3_result_int(c, regex(arg(a, 0)).match(arg(a, 1)).hasMatch() ? 1 : 0);
}
void fRegexpSubstr(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0) || estNul(a, 1)) { sqlite3_result_null(c); return; }
    const QString s = arg(a, 0);
    const int pos = n > 2 ? qMax(1, int(nombre(a, 2))) : 1;
    const int occ = n > 3 ? qMax(1, int(nombre(a, 3))) : 1;
    const QString opt = n > 4 ? arg(a, 4) : QString();
    const int grp = n > 5 ? int(nombre(a, 5)) : 0;
    auto it = regex(arg(a, 1), opt).globalMatch(s, pos - 1);
    int k = 0;
    while (it.hasNext()) {
        const auto m = it.next();
        if (++k == occ) { const QString r = m.captured(grp); if (r.isEmpty()) sqlite3_result_null(c); else renvoyerTexte(c, r); return; }
    }
    sqlite3_result_null(c);
}
void fRegexpCount(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0) || estNul(a, 1)) { sqlite3_result_int(c, 0); return; }
    const int pos = n > 2 ? qMax(1, int(nombre(a, 2))) : 1;
    auto it = regex(arg(a, 1), n > 3 ? arg(a, 3) : QString()).globalMatch(arg(a, 0), pos - 1);
    int k = 0;
    while (it.hasNext()) { it.next(); ++k; }
    sqlite3_result_int(c, k);
}
void fRegexpInstr(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0) || estNul(a, 1)) { sqlite3_result_null(c); return; }
    const int pos = n > 2 ? qMax(1, int(nombre(a, 2))) : 1;
    const int occ = n > 3 ? qMax(1, int(nombre(a, 3))) : 1;
    auto it = regex(arg(a, 1), n > 5 ? arg(a, 5) : QString()).globalMatch(arg(a, 0), pos - 1);
    int k = 0;
    while (it.hasNext()) { const auto m = it.next(); if (++k == occ) { sqlite3_result_int(c, int(m.capturedStart()) + 1); return; } }
    sqlite3_result_int(c, 0);
}
void fRegexpReplace(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0)) { sqlite3_result_null(c); return; }
    if (estNul(a, 1)) { sqlite3_result_value(c, a[0]); return; }
    const QString s = arg(a, 0);
    const QString rep = n > 2 && !estNul(a, 2) ? arg(a, 2) : QString();
    const int pos = n > 3 ? qMax(1, int(nombre(a, 3))) : 1;
    const int occ = n > 4 ? int(nombre(a, 4)) : 0;
    const QRegularExpression re = regex(arg(a, 1), n > 5 ? arg(a, 5) : QString());
    QString debut = s.left(pos - 1), reste = s.mid(pos - 1), r;
    if (occ == 0) r = QString(reste).replace(re, rep);
    else {
        auto it = re.globalMatch(reste);
        int k = 0; r = reste;
        while (it.hasNext()) {
            const auto m = it.next();
            if (++k == occ) {
                QString remplace = rep;
                for (int g = 9; g >= 0; --g) remplace.replace(QString("\\%1").arg(g), m.captured(g));
                r = reste.left(m.capturedStart()) + remplace + reste.mid(m.capturedEnd());
                break;
            }
        }
    }
    const QString res = debut + r;
    if (res.isEmpty()) sqlite3_result_null(c); else renvoyerTexte(c, res);
}

void fPad(sqlite3_context *c, int n, sqlite3_value **a, bool gauche)
{
    if (estNul(a, 0) || estNul(a, 1)) { sqlite3_result_null(c); return; }
    const QString s = lireValeur(a[0]).toString();
    const int len = int(nombre(a, 1));
    const QString pad = n > 2 ? arg(a, 2) : QStringLiteral(" ");
    if (len <= 0 || pad.isEmpty()) { sqlite3_result_null(c); return; }
    if (s.size() >= len) { renvoyerTexte(c, s.left(len)); return; }
    QString remplissage;
    while (remplissage.size() < len - s.size()) remplissage += pad;
    remplissage = remplissage.left(len - s.size());
    renvoyerTexte(c, gauche ? remplissage + s : s + remplissage);
}
void fLpad(sqlite3_context *c, int n, sqlite3_value **a) { fPad(c, n, a, true); }
void fRpad(sqlite3_context *c, int n, sqlite3_value **a) { fPad(c, n, a, false); }

void fInstr(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0) || estNul(a, 1)) { sqlite3_result_null(c); return; }
    const QString s = lireValeur(a[0]).toString(), sub = lireValeur(a[1]).toString();
    int pos = n > 2 ? int(nombre(a, 2)) : 1;
    const int occ = n > 3 ? qMax(1, int(nombre(a, 3))) : 1;
    if (pos == 0 || sub.isEmpty()) { sqlite3_result_int(c, 0); return; }
    int trouve = -1, k = 0;
    if (pos > 0) {
        int from = pos - 1;
        while ((trouve = s.indexOf(sub, from)) >= 0) { if (++k == occ) break; from = trouve + 1; }
    } else {
        int from = s.size() + pos;
        while (from >= 0 && (trouve = s.lastIndexOf(sub, from)) >= 0) { if (++k == occ) break; from = trouve - 1; trouve = -1; }
    }
    sqlite3_result_int(c, k == occ && trouve >= 0 ? trouve + 1 : 0);
}

void fSubstr(sqlite3_context *c, int n, sqlite3_value **a)
{
    if (estNul(a, 0) || estNul(a, 1)) { sqlite3_result_null(c); return; }
    const QString s = lireValeur(a[0]).toString();
    int pos = int(nombre(a, 1));
    if (pos == 0) pos = 1;
    if (pos < 0) pos = s.size() + pos + 1;
    if (pos < 1 || pos > s.size()) { sqlite3_result_null(c); return; }
    QString r;
    if (n > 2) { if (estNul(a, 2)) { sqlite3_result_null(c); return; } const int len = int(nombre(a, 2)); if (len < 1) { sqlite3_result_null(c); return; } r = s.mid(pos - 1, len); }
    else r = s.mid(pos - 1);
    if (r.isEmpty()) sqlite3_result_null(c); else renvoyerTexte(c, r);
}

void fUpper(sqlite3_context *c, int, sqlite3_value **a) { if (estNul(a, 0)) sqlite3_result_null(c); else renvoyerTexte(c, lireValeur(a[0]).toString().toUpper()); }
void fLower(sqlite3_context *c, int, sqlite3_value **a) { if (estNul(a, 0)) sqlite3_result_null(c); else renvoyerTexte(c, lireValeur(a[0]).toString().toLower()); }
void fInitcap(sqlite3_context *c, int, sqlite3_value **a)
{
    if (estNul(a, 0)) { sqlite3_result_null(c); return; }
    QString s = arg(a, 0).toLower();
    bool debut = true;
    for (QChar &ch : s) { if (ch.isLetterOrNumber()) { if (debut) ch = ch.toUpper(); debut = false; } else debut = true; }
    renvoyerTexte(c, s);
}
void fConcat(sqlite3_context *c, int n, sqlite3_value **a)
{
    QString r;
    for (int i = 0; i < n; ++i) if (!estNul(a, i)) r += lireValeur(a[i]).toString();
    if (r.isEmpty()) sqlite3_result_null(c); else renvoyerTexte(c, r);
}

void fExtreme(sqlite3_context *c, int n, sqlite3_value **a, bool plusGrand)
{
    int meilleur = 0;
    for (int i = 0; i < n; ++i) if (estNul(a, i)) { sqlite3_result_null(c); return; }
    bool numerique = true;
    for (int i = 0; i < n; ++i) { bool ok = false; nombre(a, i, &ok); numerique = numerique && ok; }
    for (int i = 1; i < n; ++i) {
        const bool sup = numerique ? nombre(a, i) > nombre(a, meilleur) : arg(a, i) > arg(a, meilleur);
        if (sup == plusGrand && (numerique ? nombre(a, i) != nombre(a, meilleur) : arg(a, i) != arg(a, meilleur))) meilleur = i;
    }
    if (numerique) renvoyerNombre(c, nombre(a, meilleur)); else sqlite3_result_value(c, a[meilleur]);
}
void fGreatest(sqlite3_context *c, int n, sqlite3_value **a) { fExtreme(c, n, a, true); }
void fLeast(sqlite3_context *c, int n, sqlite3_value **a) { fExtreme(c, n, a, false); }

void fMath(sqlite3_context *c, int n, sqlite3_value **a, int op)
{
    for (int i = 0; i < n; ++i) if (estNul(a, i)) { sqlite3_result_null(c); return; }
    const double x = nombre(a, 0), y = n > 1 ? nombre(a, 1) : 0;
    switch (op) {
    case 0: renvoyerNombre(c, y == 0 ? x : x - y * std::trunc(x / y)); break;     // MOD
    case 1: renvoyerNombre(c, std::floor(x)); break;
    case 2: renvoyerNombre(c, std::ceil(x)); break;
    case 3: renvoyerNombre(c, std::pow(x, y)); break;
    case 4: renvoyerNombre(c, std::sqrt(x)); break;
    case 5: renvoyerNombre(c, x > 0 ? 1 : (x < 0 ? -1 : 0)); break;
    }
}
void fMod(sqlite3_context *c, int n, sqlite3_value **a) { fMath(c, n, a, 0); }
void fFloor(sqlite3_context *c, int n, sqlite3_value **a) { fMath(c, n, a, 1); }
void fCeil(sqlite3_context *c, int n, sqlite3_value **a) { fMath(c, n, a, 2); }
void fPower(sqlite3_context *c, int n, sqlite3_value **a) { fMath(c, n, a, 3); }
void fSqrt(sqlite3_context *c, int n, sqlite3_value **a) { fMath(c, n, a, 4); }
void fSign(sqlite3_context *c, int n, sqlite3_value **a) { fMath(c, n, a, 5); }

void fAddMonths(sqlite3_context *c, int, sqlite3_value **a)
{
    const QDateTime d = lireDate(arg(a, 0));
    if (!d.isValid()) { sqlite3_result_null(c); return; }
    renvoyerTexte(c, ecrireDate(QDateTime(d.date().addMonths(int(nombre(a, 1))), d.time())));
}
void fLastDay(sqlite3_context *c, int, sqlite3_value **a)
{
    const QDateTime d = lireDate(arg(a, 0));
    if (!d.isValid()) { sqlite3_result_null(c); return; }
    renvoyerTexte(c, ecrireDate(QDateTime(QDate(d.date().year(), d.date().month(), d.date().daysInMonth()), d.time())));
}
void fMonthsBetween(sqlite3_context *c, int, sqlite3_value **a)
{
    const QDateTime x = lireDate(arg(a, 0)), y = lireDate(arg(a, 1));
    if (!x.isValid() || !y.isValid()) { sqlite3_result_null(c); return; }
    sqlite3_result_double(c, (x.date().year() - y.date().year()) * 12 + (x.date().month() - y.date().month())
                                 + (x.date().day() - y.date().day()) / 31.0);
}
// Différence de deux dates en jours (utilisé par la traduction de « date - date »)
void fJours(sqlite3_context *c, int, sqlite3_value **a)
{
    const QDateTime x = lireDate(arg(a, 0)), y = lireDate(arg(a, 1));
    if (!x.isValid() || !y.isValid()) { sqlite3_result_null(c); return; }
    sqlite3_result_double(c, y.msecsTo(x) / 86400000.0);
}

// NUMTODSINTERVAL(n, unité) -> nombre de jours
void fIntervalle(sqlite3_context *c, int, sqlite3_value **a)
{
    const QString u = arg(a, 1).toUpper();
    const double n = nombre(a, 0);
    sqlite3_result_double(c, u == "DAY" ? n : u == "HOUR" ? n / 24 : u == "MINUTE" ? n / 1440 : n / 86400);
}

// Séquences Oracle : valeur suivante = max(courante, max(id de la table) ) + 1
void fNextval(sqlite3_context *c, int, sqlite3_value **a)
{
    const QString nom = arg(a, 0).toUpper();
    static const QHash<QString, QPair<QString, QString>> cibles = {
        {"SEQ_SALLE", {"SALLE", "ID_SALLE"}},
        {"SEQ_HISTORIQUE_SALLE", {"HISTORIQUE_SALLE", "ID_HISTORIQUE"}},
        {"SEQ_AFFECTATION_SALLE", {"AFFECTATION_SALLE", "ID_AFFECTATION"}}};
    qint64 base = partage().sequences.value(nom, 0);
    if (cibles.contains(nom)) {
        const auto t = cibles.value(nom);
        sqlite3_stmt *st = nullptr;
        const QByteArray sql = QString("SELECT COALESCE(MAX(%1), 0) FROM %2").arg(t.second, t.first).toUtf8();
        if (sqlite3_prepare_v2(sqlite3_context_db_handle(c), sql.constData(), -1, &st, nullptr) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW)
            base = qMax(base, qint64(sqlite3_column_int64(st, 0)));
        sqlite3_finalize(st);
    }
    partage().sequences[nom] = base + 1;
    sqlite3_result_int64(c, base + 1);
}
void fCurrval(sqlite3_context *c, int, sqlite3_value **a)
{
    const QString nom = arg(a, 0).toUpper();
    if (!partage().sequences.contains(nom)) { sqlite3_result_error(c, "ORA-08002: la séquence n'est pas encore définie dans cette session", -1); return; }
    sqlite3_result_int64(c, partage().sequences.value(nom));
}

// HN_REL('D', n) = aujourd'hui + n jours (00:00) ; HN_REL('S', n) = maintenant + n secondes (données de démo)
void fRel(sqlite3_context *c, int, sqlite3_value **a)
{
    const qint64 n = qint64(nombre(a, 1));
    if (arg(a, 0) == "D") renvoyerTexte(c, ecrireDate(QDateTime(QDate::currentDate().addDays(n), QTime(0, 0))));
    else renvoyerTexte(c, ecrireDate(QDateTime::currentDateTime().addSecs(n)));
}

void enregistrerFonctions(sqlite3 *db)
{
    struct F { const char *nom; int n; void (*f)(sqlite3_context *, int, sqlite3_value **); bool det; };
    const F fonctions[] = {
        {"NVL", 2, fNvl, true}, {"NVL2", 3, fNvl2, true}, {"DECODE", -1, fDecode, true},
        {"SYSDATE", 0, fSysdate, false}, {"SYSTIMESTAMP", 0, fSysdate, false}, {"HN_MAINTENANT", 0, fSysdate, false},
        {"TRUNC", 1, fTrunc, true}, {"TRUNC", 2, fTrunc, true},
        {"TO_CHAR", 1, fToChar, true}, {"TO_CHAR", 2, fToChar, true}, {"TO_CHAR", 3, fToChar, true},
        {"TO_NUMBER", 1, fToNumber, true}, {"TO_NUMBER", 2, fToNumber, true},
        {"TO_DATE", 1, fToDate, true}, {"TO_DATE", 2, fToDate, true}, {"TO_DATE", 3, fToDate, true},
        {"TO_TIMESTAMP", 1, fToDate, true}, {"TO_TIMESTAMP", 2, fToDate, true},
        {"HN_EXTRACT", 2, fExtract, true},
        {"REGEXP_LIKE", 2, fRegexpLike, true}, {"REGEXP_LIKE", 3, fRegexpLike, true}, {"regexp", 2, fRegexpOperateur, true},
        {"REGEXP_SUBSTR", -1, fRegexpSubstr, true}, {"REGEXP_COUNT", -1, fRegexpCount, true},
        {"REGEXP_REPLACE", -1, fRegexpReplace, true}, {"REGEXP_INSTR", -1, fRegexpInstr, true},
        {"LPAD", 2, fLpad, true}, {"LPAD", 3, fLpad, true}, {"RPAD", 2, fRpad, true}, {"RPAD", 3, fRpad, true},
        {"INSTR", 2, fInstr, true}, {"INSTR", 3, fInstr, true}, {"INSTR", 4, fInstr, true},
        {"SUBSTR", 2, fSubstr, true}, {"SUBSTR", 3, fSubstr, true},
        {"UPPER", 1, fUpper, true}, {"LOWER", 1, fLower, true}, {"INITCAP", 1, fInitcap, true}, {"CONCAT", -1, fConcat, true},
        {"GREATEST", -1, fGreatest, true}, {"LEAST", -1, fLeast, true},
        {"MOD", 2, fMod, true}, {"FLOOR", 1, fFloor, true}, {"CEIL", 1, fCeil, true}, {"POWER", 2, fPower, true},
        {"SQRT", 1, fSqrt, true}, {"SIGN", 1, fSign, true},
        {"ADD_MONTHS", 2, fAddMonths, true}, {"LAST_DAY", 1, fLastDay, true}, {"MONTHS_BETWEEN", 2, fMonthsBetween, true},
        {"HN_JOURS", 2, fJours, true}, {"HN_INTERVALLE", 2, fIntervalle, true},
        {"HN_NEXTVAL", 1, fNextval, false}, {"HN_CURRVAL", 1, fCurrval, false}, {"HN_REL", 2, fRel, false},
    };
    for (const F &f : fonctions)
        sqlite3_create_function_v2(db, f.nom, f.n, SQLITE_UTF8 | (f.det ? SQLITE_DETERMINISTIC : 0), nullptr, f.f, nullptr, nullptr, nullptr);
}

// ===========================================================================
// Traduction du dialecte Oracle vers SQLite (les littéraux sont protégés)
// ===========================================================================
QString traduire(const QString &sqlOracle)
{
    // 1) Protège les chaînes '...' et identifiants "..."
    QStringList litteraux;
    QString s;
    s.reserve(sqlOracle.size());
    for (int i = 0; i < sqlOracle.size(); ++i) {
        const QChar ch = sqlOracle.at(i);
        if (ch == '\'' || ch == '"') {
            int j = i + 1;
            while (j < sqlOracle.size()) {
                if (sqlOracle.at(j) == ch) { if (j + 1 < sqlOracle.size() && sqlOracle.at(j + 1) == ch) { j += 2; continue; } break; }
                ++j;
            }
            litteraux << sqlOracle.mid(i, j - i + 1);
            s += QChar(0xE000) + QString::number(litteraux.size() - 1) + QChar(0xE001);
            i = j;
        } else s += ch;
    }

    auto remplacer = [&s](const char *motif, const char *par) {
        s.replace(QRegularExpression(QString::fromLatin1(motif), QRegularExpression::CaseInsensitiveOption), QString::fromLatin1(par));
    };
    remplacer(R"(\bSYSTIMESTAMP\b(\s*\(\s*\d*\s*\))?)", "SYSTIMESTAMP()");
    remplacer(R"(\bSYSDATE\b(?!\s*\())", "SYSDATE()");
    remplacer(R"(\bCURRENT_TIMESTAMP\b|\bCURRENT_DATE\b|\bLOCALTIMESTAMP\b)", "SYSTIMESTAMP()");
    remplacer(R"(\b(\w+)\.NEXTVAL\b)", "HN_NEXTVAL('\\1')");
    remplacer(R"(\b(\w+)\.CURRVAL\b)", "HN_CURRVAL('\\1')");
    remplacer(R"(\bEXTRACT\s*\(\s*(YEAR|MONTH|DAY|HOUR|MINUTE|SECOND)\s+FROM\s+)", "HN_EXTRACT('\\1', ");
    remplacer(R"(\bSELECT\s+LEVEL(\s*[-+]\s*\d+)?\s+AS\s+(\w+)\s+FROM\s+DUAL\s+CONNECT\s+BY\s+LEVEL\s*<=\s*(\d+))",
              "SELECT N\\1 AS \\2 FROM HN_NUMS WHERE N <= \\3");
    remplacer(R"(\bSELECT\s+LEVEL(\s*[-+]\s*\d+)?\s+FROM\s+DUAL\s+CONNECT\s+BY\s+LEVEL\s*<=\s*(\d+))",
              "SELECT N\\1 AS \"LEVEL\" FROM HN_NUMS WHERE N <= \\2");
    remplacer(R"(\bFETCH\s+(FIRST|NEXT)\s+(\d+|\?)\s+ROWS?\s+ONLY\b)", "LIMIT \\2");
    remplacer(R"(\bMINUS\b)", "EXCEPT");
    remplacer(R"(\bSELECT\s+USER\s+FROM\b)", "SELECT 'RAYEN' AS \"USER\" FROM");
    remplacer(R"(\bSYS_CONTEXT\s*\(\s*\x{E000}\d+\x{E001}\s*,\s*\x{E000}\d+\x{E001}\s*\))", "'RAYEN'");
    remplacer(R"(\bNUMTODSINTERVAL\s*\()", "HN_INTERVALLE(");
    remplacer(R"(\bAS\s+(VARCHAR2|NVARCHAR2|CHAR)\s*\(\s*\d+\s*(BYTE|CHAR)?\s*\))", "AS TEXT");
    remplacer(R"(\bAS\s+NUMBER(\s*\(\s*\d+\s*(,\s*\d+\s*)?\))?)", "AS NUMERIC");
    // DATE 'AAAA-MM-JJ' / TIMESTAMP '...'
    remplacer(R"(\b(DATE|TIMESTAMP)\s*(\x{E000}\d+\x{E001}))", "TO_DATE(\\2)");

    // Division décimale comme Oracle (SQLite fait une division entière entre deux entiers)
    s.replace(QRegularExpression(QStringLiteral("(?<![*/])/(?![*/])")), QStringLiteral("* 1.0 /"));

    // ROWNUM en fin de requête -> LIMIT
    static const QRegularExpression reRownum(R"(\s+(WHERE|AND)\s+ROWNUM\s*(<=|<|=)\s*(\d+)\s*;?\s*$)",
                                            QRegularExpression::CaseInsensitiveOption);
    auto m = reRownum.match(s);
    if (m.hasMatch()) {
        int n = m.captured(3).toInt();
        if (m.captured(2) == "<") --n;
        if (m.captured(2) == "=" && n != 1) n = 0;
        s = s.left(m.capturedStart()) + QString(" LIMIT %1").arg(n);
    }

    // 2) Restaure les littéraux
    static const QRegularExpression reJeton(QStringLiteral("\\x{E000}(\\d+)\\x{E001}"));
    QString out;
    int dernier = 0;
    auto it = reJeton.globalMatch(s);
    while (it.hasNext()) {
        const auto j = it.next();
        out += s.mid(dernier, j.capturedStart() - dernier) + litteraux.value(j.captured(1).toInt());
        dernier = j.capturedEnd();
    }
    out += s.mid(dernier);
    return out;
}

void journaliser(const QString &sql, const QString &erreur)
{
    qWarning().noquote() << "[HNLITE]" << erreur << "|" << sql.simplified().left(400);
    const QString fichier = qEnvironmentVariable("HACKNOVA_SQL_LOG");
    if (fichier.isEmpty()) return;
    QFile f(fichier);
    if (f.open(QIODevice::Append | QIODevice::Text))
        QTextStream(&f) << erreur << "\n    " << sql.simplified() << "\n";
}

// ===========================================================================
// Résultat Qt SQL : les lignes sont lues entièrement à l'exécution (accès direct)
// ===========================================================================
class Resultat : public QSqlResult
{
public:
    explicit Resultat(const QSqlDriver *d) : QSqlResult(d) {}

protected:
    QVariant data(int i) override { return (at() >= 0 && at() < m_lignes.size() && i >= 0 && i < m_lignes[at()].size()) ? m_lignes[at()][i] : QVariant(); }
    bool isNull(int i) override { const QVariant v = data(i); return !v.isValid() || v.isNull(); }
    bool reset(const QString &q) override { if (!prepare(q)) return false; return executer(q, {}); }
    bool prepare(const QString &q) override { m_sql = q; setQuery(q); return true; }
    bool exec() override { return executer(m_sql, boundValues()); }
    bool fetch(int i) override { if (i < 0 || i >= m_lignes.size()) return false; setAt(i); return true; }
    bool fetchFirst() override { return fetch(0); }
    bool fetchLast() override { return fetch(int(m_lignes.size()) - 1); }
    bool fetchNext() override { return fetch(at() + 1); }
    int size() override { return isSelect() ? int(m_lignes.size()) : -1; }
    int numRowsAffected() override { return m_modifiees; }
    QSqlRecord record() const override { return m_enregistrement; }
    QVariant lastInsertId() const override { return m_dernierId; }
    QVariant handle() const override { return QVariant(); }

private:
    bool executer(const QString &sqlOracle, const QVariantList &valeurs);
    bool erreur(const QString &sql, const QString &texte)
    {
        journaliser(sql, texte);
        setLastError(QSqlError(QStringLiteral("Mode démo (SQLite)"), texte, QSqlError::StatementError));
        setActive(false);
        return false;
    }

    QString m_sql;
    QVector<QVector<QVariant>> m_lignes;
    QSqlRecord m_enregistrement;
    int m_modifiees = 0;
    QVariant m_dernierId;
};

bool executerSimple(const QString &sql, QString *err = nullptr)
{
    char *e = nullptr;
    const int rc = sqlite3_exec(partage().db, sql.toUtf8().constData(), nullptr, nullptr, &e);
    if (rc != SQLITE_OK && err) *err = QString::fromUtf8(e ? e : "erreur SQLite");
    sqlite3_free(e);
    return rc == SQLITE_OK;
}

bool Resultat::executer(const QString &sqlOracle, const QVariantList &valeurs)
{
    m_lignes.clear();
    m_enregistrement.clear();
    m_modifiees = 0;
    setAt(QSql::BeforeFirstRow);
    sqlite3 *db = partage().db;
    if (!db) return erreur(sqlOracle, "Base démo non ouverte");

    QString sqlBrut = sqlOracle.trimmed();
    while (sqlBrut.endsWith(';')) sqlBrut.chop(1);
    const QString premier = sqlBrut.section(QRegularExpression("\\s+"), 0, 0).toUpper();

    // Instructions de session Oracle sans équivalent
    if (premier == "COMMIT" || premier == "ROLLBACK" || premier == "SAVEPOINT" || sqlBrut.startsWith("SET TRANSACTION", Qt::CaseInsensitive)
        || sqlBrut.startsWith("ALTER SESSION", Qt::CaseInsensitive)) {
        if (premier == "COMMIT" && !sqlite3_get_autocommit(db)) { executerSimple("COMMIT"); partage().profondeurTransaction = 0; }
        if (premier == "ROLLBACK" && !sqlite3_get_autocommit(db)) { executerSimple("ROLLBACK"); partage().profondeurTransaction = 0; }
        setSelect(false); setActive(true);
        return true;
    }
    // ALTER TABLE T ADD (COL TYPE ...) : colonnes déjà présentes dans la base démo
    static const QRegularExpression reAlter(R"(^ALTER\s+TABLE\s+(\w+)\s+(ADD|MODIFY)\s*\(?\s*(\w+)\s+(.*?)\)?$)",
                                            QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    const auto alt = reAlter.match(sqlBrut);
    if (alt.hasMatch()) {
        if (alt.captured(2).compare("MODIFY", Qt::CaseInsensitive) == 0) { setSelect(false); setActive(true); return true; }
        sqlite3_stmt *st = nullptr;
        bool existe = false;
        if (sqlite3_prepare_v2(db, "SELECT 1 FROM HN_COLONNES WHERE TABLE_NAME = ?1 AND COLUMN_NAME = ?2", -1, &st, nullptr) == SQLITE_OK) {
            const QByteArray t = alt.captured(1).toUpper().toUtf8(), c = alt.captured(3).toUpper().toUtf8();
            sqlite3_bind_text(st, 1, t.constData(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(st, 2, c.constData(), -1, SQLITE_TRANSIENT);
            existe = sqlite3_step(st) == SQLITE_ROW;
        }
        sqlite3_finalize(st);
        if (existe) return erreur(sqlBrut, "ORA-01430: la colonne ajoutée existe déjà dans la table");
        QString err;
        const QString type = alt.captured(4).section(QRegularExpression("\\s+(DEFAULT|NOT|NULL)\\b", QRegularExpression::CaseInsensitiveOption), 0, 0);
        if (!executerSimple(QString("ALTER TABLE %1 ADD COLUMN %2 %3").arg(alt.captured(1), alt.captured(3), alt.captured(4)), &err))
            return erreur(sqlBrut, err);
        executerSimple(QString("INSERT INTO HN_COLONNES VALUES ('%1','%2','%3',0,0,'Y',99)")
                           .arg(alt.captured(1).toUpper(), alt.captured(3).toUpper(), type.section('(', 0, 0).trimmed().toUpper()));
        setSelect(false); setActive(true);
        return true;
    }

    const QString sql = traduire(sqlBrut);
    sqlite3_stmt *st = nullptr;
    const QByteArray utf8 = sql.toUtf8();
    if (sqlite3_prepare_v2(db, utf8.constData(), utf8.size(), &st, nullptr) != SQLITE_OK) {
        const QString e = QString::fromUtf8(sqlite3_errmsg(db));
        sqlite3_finalize(st);
        return erreur(sql, e);
    }

    // Paramètres : '' = NULL (comme Oracle), dates en texte ISO
    const int nbParams = sqlite3_bind_parameter_count(st);
    for (int i = 0; i < nbParams && i < valeurs.size(); ++i) {
        const QVariant &v = valeurs.at(i);
        const int p = i + 1;
        if (!v.isValid() || v.isNull()) { sqlite3_bind_null(st, p); continue; }
        switch (v.typeId()) {
        case QMetaType::Int: case QMetaType::UInt: case QMetaType::LongLong: case QMetaType::ULongLong: case QMetaType::Short: case QMetaType::Bool:
            sqlite3_bind_int64(st, p, v.toLongLong()); break;
        case QMetaType::Double: case QMetaType::Float: sqlite3_bind_double(st, p, v.toDouble()); break;
        case QMetaType::QDateTime: { const QByteArray b = ecrireDate(v.toDateTime()).toUtf8(); sqlite3_bind_text(st, p, b.constData(), b.size(), SQLITE_TRANSIENT); break; }
        case QMetaType::QDate: { const QByteArray b = ecrireDate(QDateTime(v.toDate(), QTime(0, 0))).toUtf8(); sqlite3_bind_text(st, p, b.constData(), b.size(), SQLITE_TRANSIENT); break; }
        case QMetaType::QTime: { const QByteArray b = v.toTime().toString("HH:mm:ss").toUtf8(); sqlite3_bind_text(st, p, b.constData(), b.size(), SQLITE_TRANSIENT); break; }
        case QMetaType::QByteArray: { const QByteArray b = v.toByteArray(); if (b.isEmpty()) sqlite3_bind_null(st, p); else sqlite3_bind_blob(st, p, b.constData(), b.size(), SQLITE_TRANSIENT); break; }
        default: {
            const QString t = v.toString();
            if (t.isEmpty()) sqlite3_bind_null(st, p);
            else { const QByteArray b = t.toUtf8(); sqlite3_bind_text(st, p, b.constData(), b.size(), SQLITE_TRANSIENT); }
        }
        }
    }

    const int nbColonnes = sqlite3_column_count(st);
    setSelect(nbColonnes > 0);
    QVector<bool> colonneDate(nbColonnes, false), sansType(nbColonnes, false);
    for (int c = 0; c < nbColonnes; ++c) {
        QString nom = QString::fromUtf8(sqlite3_column_name(st, c));
        if (!sqlOracle.contains('"' + nom + '"')) nom = nom.toUpper();        // Oracle : identifiants non cités en majuscules
        const QString type = QString::fromUtf8(sqlite3_column_decltype(st, c) ? sqlite3_column_decltype(st, c) : "").toUpper();
        colonneDate[c] = type.contains("DATE") || type.contains("TIMESTAMP");
        sansType[c] = type.isEmpty();
        QMetaType mt(QMetaType::QString);
        if (colonneDate[c]) mt = QMetaType(QMetaType::QDateTime);
        else if (type.startsWith("NUMBER") || type.startsWith("INTEGER")) mt = QMetaType(QMetaType::Double);
        else if (type == "BLOB") mt = QMetaType(QMetaType::QByteArray);
        QSqlField champ(nom, mt);
        m_enregistrement.append(champ);
    }

    static const QRegularExpression reIso(R"(^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}$)");
    int rc;
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        QVector<QVariant> ligne(nbColonnes);
        for (int c = 0; c < nbColonnes; ++c) {
            switch (sqlite3_column_type(st, c)) {
            case SQLITE_INTEGER: ligne[c] = qlonglong(sqlite3_column_int64(st, c)); break;
            case SQLITE_FLOAT: ligne[c] = sqlite3_column_double(st, c); break;
            case SQLITE_BLOB: ligne[c] = QByteArray(static_cast<const char *>(sqlite3_column_blob(st, c)), sqlite3_column_bytes(st, c)); break;
            case SQLITE_TEXT: {
                const QString t = texteUtf8(sqlite3_column_text(st, c));
                if (colonneDate[c] || (sansType[c] && reIso.match(t).hasMatch())) {
                    const QDateTime d = lireDate(t);
                    ligne[c] = d.isValid() ? QVariant(d) : QVariant(t);
                } else ligne[c] = t;
                break;
            }
            default: ligne[c] = QVariant(m_enregistrement.field(c).metaType());
            }
        }
        m_lignes.append(ligne);
    }
    if (rc != SQLITE_DONE) {
        const QString e = QString::fromUtf8(sqlite3_errmsg(db));
        sqlite3_finalize(st);
        m_lignes.clear();
        return erreur(sql, e);
    }
    sqlite3_finalize(st);
    m_modifiees = isSelect() ? 0 : sqlite3_changes(db);
    m_dernierId = qlonglong(sqlite3_last_insert_rowid(db));
    setActive(true);
    return true;
}

// ===========================================================================
// Création de la base démo : schéma Oracle + données fictives (avec une part d'aléatoire)
// ===========================================================================
QString lireRessource(const QString &chemin)
{
    QFile f(chemin);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    return QString::fromUtf8(f.readAll());
}

void donneesAleatoires()
{
    auto *g = QRandomGenerator::global();
    // Présences aléatoires dans les salles (état et disponibilité cohérents avec le module Salles)
    sqlite3_stmt *st = nullptr;
    QList<QPair<qint64, int>> salles;
    if (sqlite3_prepare_v2(partage().db, "SELECT ID_SALLE, CAPACITE FROM SALLE", -1, &st, nullptr) == SQLITE_OK)
        while (sqlite3_step(st) == SQLITE_ROW) salles.append({sqlite3_column_int64(st, 0), sqlite3_column_int(st, 1)});
    sqlite3_finalize(st);
    for (const auto &s : salles) {
        const int tirage = g->bounded(100);
        int presents = tirage < 30 ? 0 : (tirage < 88 ? g->bounded(1, s.second) : s.second);
        const QString etat = presents >= s.second ? "COMPLET" : "EN COURS";
        const QString dispo = presents > 0 ? "Indisponible" : "Disponible";
        executerSimple(QString("UPDATE SALLE SET NOMBRE_PRESENTS = %1, ETAT = '%2', DISPONIBILITE = '%3' WHERE ID_SALLE = %4")
                           .arg(presents).arg(etat, dispo).arg(s.first));
    }
    // Participants supplémentaires (noms fictifs tirés au hasard)
    const QStringList prenoms = {"Ahmed", "Sarra", "Mehdi", "Yasmine", "Omar", "Rania", "Bilel", "Nour", "Firas", "Eya",
                                 "Hamza", "Malek", "Selim", "Asma", "Karim", "Ines", "Wassim", "Amira", "Youssef", "Salma"};
    const QStringList noms = {"Ben Ali", "Trabelsi", "Gharbi", "Jaziri", "Mabrouk", "Chebbi", "Haddad", "Zribi", "Ayari",
                              "Bouzid", "Sassi", "Toumi", "Kammoun", "Nasri", "Riahi", "Hamdi"};
    const QStringList specialites = {"Développement web", "Intelligence artificielle", "Cybersécurité", "Design UX/UI",
                                     "Systèmes embarqués", "Data science", "Développement mobile", "Cloud et DevOps"};
    QStringList equipes;
    if (sqlite3_prepare_v2(partage().db, "SELECT DISTINCT EQUIPE FROM PARTICIPANT WHERE EQUIPE IS NOT NULL", -1, &st, nullptr) == SQLITE_OK)
        while (sqlite3_step(st) == SQLITE_ROW) equipes << texteUtf8(sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
    if (equipes.isEmpty()) equipes << "Phénix";
    int numero = 100;
    if (sqlite3_prepare_v2(partage().db, "SELECT COUNT(*) FROM PARTICIPANT", -1, &st, nullptr) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW)
        numero = sqlite3_column_int(st, 0) + 1;
    sqlite3_finalize(st);
    const int ajout = 8 + g->bounded(8);
    for (int i = 0; i < ajout; ++i, ++numero) {
        const QString p = prenoms.at(g->bounded(prenoms.size())), n = noms.at(g->bounded(noms.size()));
        const QString mail = QString(p + "." + n).toLower().remove(' ').replace(QString::fromUtf8("é"), "e") + "@demo.hacknova.tn";
        const QString tel = QString("+216 %1 %2 %3").arg(20 + g->bounded(80)).arg(g->bounded(100, 999)).arg(g->bounded(100, 999));
        sqlite3_stmt *ins = nullptr;
        if (sqlite3_prepare_v2(partage().db, "INSERT OR IGNORE INTO PARTICIPANT (ID_PARTICIPANT, NOM, PRENOM, EMAIL, TELEPHONE, EQUIPE, SPECIALITE) "
                                             "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)", -1, &ins, nullptr) == SQLITE_OK) {
            const QList<QByteArray> v = {QString("PAR-%1").arg(numero, 3, 10, QChar('0')).toUtf8(), n.toUtf8(), p.toUtf8(), mail.toUtf8(), tel.toUtf8(),
                                         equipes.at(g->bounded(equipes.size())).toUtf8(), specialites.at(g->bounded(specialites.size())).toUtf8()};
            for (int k = 0; k < v.size(); ++k) sqlite3_bind_text(ins, k + 1, v[k].constData(), -1, SQLITE_TRANSIENT);
            sqlite3_step(ins);
        }
        sqlite3_finalize(ins);
    }
}

bool creerBase(QString *err)
{
    QString e;
    if (!executerSimple(lireRessource(":/demo/hn_schema.sql"), &e)) { if (err) *err = "Schéma : " + e; return false; }
    executerSimple("BEGIN");
    if (!executerSimple(lireRessource(":/demo/hn_donnees.sql"), &e)) { executerSimple("ROLLBACK"); if (err) *err = "Données : " + e; return false; }
    donneesAleatoires();
    executerSimple("COMMIT");
    return true;
}

bool ouvrirPartage(QString *err)
{
    Partage &p = partage();
    if (p.db) { ++p.references; return true; }
    const QString chemin = HnLite::cheminBase();
    QDir().mkpath(QFileInfo(chemin).absolutePath());
    const bool nouvelle = !QFile::exists(chemin);
    if (sqlite3_open_v2(chemin.toUtf8().constData(), &p.db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK) {
        if (err) *err = QString::fromUtf8(sqlite3_errmsg(p.db));
        sqlite3_close(p.db); p.db = nullptr;
        return false;
    }
    sqlite3_busy_timeout(p.db, 3000);
    enregistrerFonctions(p.db);
    executerSimple("PRAGMA case_sensitive_like = ON");
    executerSimple("PRAGMA journal_mode = WAL");
    if (nouvelle && !creerBase(err)) {
        sqlite3_close(p.db); p.db = nullptr;
        QFile::remove(chemin);
        return false;
    }
    if (!nouvelle)   // v5 : le compte de test Responsable RH porte le nom du chef de projet
        executerSimple("UPDATE EMPLOYE SET NOM = 'Ouerghemmi', PRENOM = 'Rayen', EMAIL = 'drayen001@gmail.com' WHERE IDEMPLOYE = 'EMP-003' AND NOM = 'Mejri'");
    executerSimple("PRAGMA foreign_keys = ON");   // après le chargement des données (ordre des tables libre)
    p.references = 1;
    qInfo().noquote() << "Mode démo hors ligne : base" << chemin << (nouvelle ? "(créée avec des données fictives)" : "");
    return true;
}

void fermerPartage()
{
    Partage &p = partage();
    if (!p.db || --p.references > 0) return;
    sqlite3_close_v2(p.db);
    p.db = nullptr;
    p.profondeurTransaction = 0;
}

// ===========================================================================
// Pilote Qt SQL
// ===========================================================================
class Pilote : public QSqlDriver
{
public:
    Pilote() = default;
    ~Pilote() override { if (isOpen()) close(); }

    bool hasFeature(DriverFeature f) const override
    {
        switch (f) {
        case Transactions: case QuerySize: case PreparedQueries: case PositionalPlaceholders: case Unicode:
        case LastInsertId: case BLOB: case SimpleLocking: case LowPrecisionNumbers:
            return true;
        default: return false;
        }
    }
    bool open(const QString &, const QString &, const QString &, const QString &, int, const QString &) override
    {
        if (isOpen()) return true;
        QString err;
        if (!ouvrirPartage(&err)) {
            setLastError(QSqlError("Base démo impossible à ouvrir", err, QSqlError::ConnectionError));
            setOpenError(true);
            return false;
        }
        setOpen(true); setOpenError(false);
        return true;
    }
    void close() override { if (isOpen()) { fermerPartage(); setOpen(false); setOpenError(false); } }
    QSqlResult *createResult() const override { return new Resultat(this); }

    bool beginTransaction() override
    {
        Partage &p = partage();
        if (!p.db) return false;
        if (sqlite3_get_autocommit(p.db)) { if (!executerSimple("BEGIN")) return false; p.profondeurTransaction = 1; }
        else ++p.profondeurTransaction;
        return true;
    }
    bool commitTransaction() override
    {
        Partage &p = partage();
        if (!p.db) return false;
        if (p.profondeurTransaction > 1) { --p.profondeurTransaction; return true; }
        p.profondeurTransaction = 0;
        return sqlite3_get_autocommit(p.db) || executerSimple("COMMIT");
    }
    bool rollbackTransaction() override
    {
        Partage &p = partage();
        if (!p.db) return false;
        p.profondeurTransaction = 0;
        return sqlite3_get_autocommit(p.db) || executerSimple("ROLLBACK");
    }
    QStringList tables(QSql::TableType type) const override
    {
        QStringList t;
        if (!partage().db || !(type & QSql::Tables)) return t;
        sqlite3_stmt *st = nullptr;
        if (sqlite3_prepare_v2(partage().db, "SELECT name FROM sqlite_master WHERE type = 'table' AND name NOT LIKE 'HN_%' "
                                             "AND name NOT LIKE 'sqlite_%' AND name <> 'DUAL' ORDER BY name", -1, &st, nullptr) == SQLITE_OK)
            while (sqlite3_step(st) == SQLITE_ROW) t << texteUtf8(sqlite3_column_text(st, 0));
        sqlite3_finalize(st);
        return t;
    }
    QSqlRecord record(const QString &table) const override
    {
        QSqlRecord r;
        if (!partage().db) return r;
        sqlite3_stmt *st = nullptr;
        const QByteArray sql = QString("PRAGMA table_info(%1)").arg(table.toUpper()).toUtf8();
        if (sqlite3_prepare_v2(partage().db, sql.constData(), -1, &st, nullptr) == SQLITE_OK)
            while (sqlite3_step(st) == SQLITE_ROW) r.append(QSqlField(texteUtf8(sqlite3_column_text(st, 1)), QMetaType(QMetaType::QString), table));
        sqlite3_finalize(st);
        return r;
    }
    QString escapeIdentifier(const QString &id, IdentifierType) const override
    {
        if (id.startsWith('"') && id.endsWith('"')) return id;
        return '"' + QString(id).replace('"', "\"\"") + '"';
    }
};

} // namespace

namespace HnLite {

QString cheminBase()
{
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return QDir(dossier.isEmpty() ? QDir::homePath() + "/HACKNOVA" : dossier).filePath("hacknova_demo.sqlite");
}

QSqlDriver *creerPilote() { return new Pilote; }

bool reinitialiser()
{
    if (partage().db) return false;
    const QString c = cheminBase();
    QFile::remove(c + "-wal"); QFile::remove(c + "-shm");
    return !QFile::exists(c) || QFile::remove(c);
}

}
