#ifndef APPARENCE_H
#define APPARENCE_H

/*
 * HACKNOVA - Apparence globale (Mode Sombre / Mode Clair) et icônes vectorielles.
 *
 * - Les pages de la coque (MainWindow, Dashboard, Paramètres, Profil) utilisent
 *   directement la palette ci-dessous.
 * - Les modules des membres gardent leur code et leurs feuilles de style d'origine.
 *   En Mode Clair, leurs feuilles de style sont converties à l'affichage
 *   (fonds sombres -> clairs, textes clairs -> sombres, couleurs d'accent conservées).
 *   Seule la présentation change : aucune donnée ni règle métier n'est touchée.
 * - La préférence est enregistrée avec QSettings (préférence d'interface uniquement).
 *
 * (Nom "apparence" choisi car "theme.h" entrerait en conflit avec Theme.h d'Amine
 *  sous Windows, qui ne distingue pas les majuscules dans les noms de fichiers.)
 */

#include <QColor>
#include <QIcon>
#include <QObject>
#include <QString>

class QWidget;

namespace Apparence {

enum class Mode { Sombre, Clair };

struct Palette {
    QColor fond, fondAlt, carte, carteAlt, bordure, texte, texteDoux, texteFaible;
    QColor primaire, secondaire, accent, succes, alerte, danger, info;
};

Mode mode();
bool estSombre();
void definirMode(Mode m);          // applique à toute l'application et enregistre
const Palette &palette();
QString qssGlobal();               // feuille de style de la coque HACKNOVA

// Designs (palettes d'accent) : "indigo" (défaut), "ocean", "emeraude", "aurore", "ambre", "graphite"
QString design();
void definirDesign(const QString &id);    // applique à toute l'application et enregistre
QStringList designs();
QString nomDesign(const QString &id);
QString descriptionDesign(const QString &id);
QColor teinte(const QColor &c);           // couleur de la marque (indigo) -> design courant
QColor couleurDesign(const QString &id, int nuance = 0);   // 0 = principale, 1 = secondaire (aperçu)
bool adaptationActive();                  // conversion des styles des modules nécessaire

// Conversion d'une feuille de style / d'un texte riche pour le mode courant
QString adapterStyle(const QString &qss);
QString adapterHtml(const QString &html);
// Applique l'adaptation à un widget et à ses descendants (réversible)
void adapterArbre(QWidget *racine);
// Filtre global : adapte automatiquement les fenêtres et dialogues des modules
void installer();

// Icônes vectorielles dessinées (aucun fichier image nécessaire)
QIcon icone(const QString &nom, const QColor &couleur, int taille = 20);

class Notificateur : public QObject
{
    Q_OBJECT
public:
    static Notificateur &instance();
signals:
    void modeChange();
};

} // namespace Apparence

#endif // APPARENCE_H
