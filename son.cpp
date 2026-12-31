#include "son.h"

#include <QByteArray>
#include <QHash>
#include <QSettings>
#include <QtEndian>
#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#include <mmsystem.h>
#endif

namespace {

constexpr int kFrequence = 44100;

struct Note { double debut, frequence, duree, amplitude; };

// Carillon « verre » : fondamentale + harmoniques douces, attaque rapide, déclin exponentiel
QByteArray synthetiser(const QList<Note> &notes, double dureeTotale, double volume)
{
    const int n = int(dureeTotale * kFrequence);
    QVector<double> buf(n, 0.0);
    for (const Note &note : notes) {
        const int d = int(note.debut * kFrequence);
        const int len = qMin(n - d, int(note.duree * kFrequence));
        for (int i = 0; i < len; ++i) {
            const double t = double(i) / kFrequence;
            const double attaque = qMin(1.0, t / 0.006);
            const double declin = std::exp(-t * 5.5 / note.duree);
            const double w = 2 * M_PI * note.frequence * t;
            const double s = std::sin(w) + 0.32 * std::sin(2 * w) * std::exp(-t * 9) + 0.12 * std::sin(3 * w) * std::exp(-t * 14);
            buf[d + i] += s * attaque * declin * note.amplitude;
        }
    }
    // Normalisation + volume
    double crete = 0.0001;
    for (double v : buf) crete = qMax(crete, std::fabs(v));
    const double gain = 0.85 * volume / crete;

    QByteArray wav;
    const quint32 donnees = quint32(n * 2);
    auto u32 = [&](quint32 v) { char b[4]; qToLittleEndian(v, b); wav.append(b, 4); };
    auto u16 = [&](quint16 v) { char b[2]; qToLittleEndian(v, b); wav.append(b, 2); };
    wav.append("RIFF"); u32(36 + donnees); wav.append("WAVE");
    wav.append("fmt "); u32(16); u16(1); u16(1); u32(kFrequence); u32(kFrequence * 2); u16(2); u16(16);
    wav.append("data"); u32(donnees);
    for (double v : buf) u16(quint16(qint16(qBound(-32767.0, v * gain * 32767.0, 32767.0))));
    return wav;
}

QByteArray creer(Son::Type type, double volume)
{
    switch (type) {
    case Son::Succes:      // arpège montant do - mi - sol
        return synthetiser({{0.00, 1046.5, 0.30, 0.8}, {0.08, 1318.5, 0.32, 0.8}, {0.16, 1568.0, 0.45, 0.9}}, 0.65, volume);
    case Son::Alerte:      // deux notes égales, ton moyen
        return synthetiser({{0.00, 880.0, 0.22, 0.9}, {0.17, 880.0, 0.30, 0.9}}, 0.52, volume);
    case Son::Danger:      // descente grave
        return synthetiser({{0.00, 987.8, 0.20, 1.0}, {0.14, 739.99, 0.22, 1.0}, {0.28, 587.3, 0.42, 1.0}}, 0.75, volume);
    case Son::Bienvenue:   // accord brisé lumineux
        return synthetiser({{0.00, 523.25, 0.60, 0.55}, {0.09, 659.25, 0.60, 0.6}, {0.18, 783.99, 0.60, 0.65}, {0.30, 1046.5, 0.80, 0.8}}, 1.15, volume);
    case Son::Clic:
        return synthetiser({{0.00, 1760.0, 0.06, 0.6}}, 0.08, volume * 0.6);
    case Son::Notification:
    default:               // carillon deux tons (la - mi)
        return synthetiser({{0.00, 880.0, 0.35, 0.75}, {0.11, 1318.5, 0.55, 0.9}}, 0.70, volume);
    }
}

void lire(Son::Type type)
{
#ifdef Q_OS_WIN
    static QHash<int, QByteArray> cache;          // les tampons doivent rester valides pendant la lecture
    const int vol = Son::volume();
    const int cle = int(type) * 1000 + vol;
    if (!cache.contains(cle)) cache.insert(cle, creer(type, vol / 100.0));
    PlaySoundA(cache.value(cle).constData(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
#else
    Q_UNUSED(type);
#endif
}

}

namespace Son {

bool actif() { return QSettings().value("notifications/son", true).toBool(); }
int volume() { return qBound(0, QSettings().value("notifications/volume", 60).toInt(), 100); }
void jouer(Type type) { if (actif() && volume() > 0) lire(type); }
void jouerToujours(Type type) { lire(type); }

}
