#ifndef STATISTIQUES_H
#define STATISTIQUES_H

// Bande de statistiques HACKNOVA affichée en tête de chaque module (couche d'interface uniquement) :
// chiffres clés, anneau de pourcentage, barres horizontales et barres verticales, animés.
// Les données sont lues en lecture seule (SELECT) dans la base ouverte par l'application :
// aucune logique des modules n'est modifiée.

#include <QWidget>
#include <QVector>
#include <QPair>
#include <QColor>

class QLabel;
class QPushButton;
class QVariantAnimation;

namespace Statistiques {

struct Chiffre { QString libelle; QString valeur; QString detail; };
using Serie = QVector<QPair<QString, double>>;

struct Donnees {
    bool valide = false;
    QVector<Chiffre> chiffres;              // 3 chiffres clés
    QString anneauTitre, anneauLegende;     // anneau : pourcentage + légende
    double anneauPct = 0;
    QString horizTitre; Serie horiz;        // barres horizontales
    QString vertTitre;  Serie vert;         // barres verticales
    QString vertUnite;                      // suffixe des valeurs verticales (ex. « % »)
};

// Calcule les statistiques d'un module : "salles", "employes", "participants", "evaluateurs", "sponsors", "projets"
Donnees calculer(const QString &cle);
bool moduleConcerne(const QString &cle);
// Masque les anciennes statistiques propres à chaque module (la bande unifiée les remplace)
void masquerAnciennes(const QString &cle, QWidget *page);

class Bande : public QWidget
{
    Q_OBJECT
public:
    explicit Bande(const QString &cle, const QString &titreModule, QWidget *parent = nullptr);
    void actualiser();                      // relit la base et rejoue l'animation

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;

private:
    void basculer();
    void placer();
    QRectF zoneCarte(int i) const;
    void peindreChiffres(class QPainter &p, const QRectF &r);
    void peindreAnneau(QPainter &p, const QRectF &r);
    void peindreHoriz(QPainter &p, const QRectF &r);
    void peindreVert(QPainter &p, const QRectF &r);

    QString m_cle, m_titre;
    Donnees m_d;
    double m_t = 1.0;                       // progression de l'animation 0 -> 1
    bool m_replie = false;
    QLabel *m_lblTitre = nullptr;
    QPushButton *m_btnActualiser = nullptr, *m_btnReplier = nullptr;
    QVariantAnimation *m_anim = nullptr;
};

} // namespace Statistiques

#endif // STATISTIQUES_H
