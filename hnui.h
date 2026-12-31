#ifndef HNUI_H
#define HNUI_H

/*
 * HACKNOVA - Petits composants d'interface communs à la coque (présentation uniquement) :
 *   - Contact      : coordonnées commerciales officielles
 *   - CarteModale  : fenêtre modale sans cadre, carte arrondie avec ombre, déplaçable
 *   - confirmer()  : « Êtes-vous sûr ? » Oui / Non au design HACKNOVA
 *   - accesRefuse(): alerte d'accès refusé (rôle insuffisant), animée et sonore
 *   - Spinner      : indicateur d'attente animé
 *   - pastille()   : icône vectorielle dans un disque dégradé
 */

#include <QDialog>
#include <QPixmap>
#include <QWidget>

class QVBoxLayout;
class QTimer;

namespace Contact {
inline const char *telephone()   { return "+216 99 235 096"; }
inline const char *whatsapp()    { return "+216 52 548 269"; }
inline const char *lienWhatsapp(){ return "https://wa.me/21652548269"; }
inline const char *lienTel()     { return "tel:+21699235096"; }
}

namespace HnUi {

class CarteModale : public QDialog
{
    Q_OBJECT
public:
    explicit CarteModale(QWidget *parent = nullptr, const QColor &lueur = QColor());
    QVBoxLayout *contenu() const { return m_contenu; }
    void secouer();                     // petite secousse horizontale (erreur)
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void showEvent(QShowEvent *e) override;
private:
    QVBoxLayout *m_contenu = nullptr;
    QColor m_lueur;
    QPoint m_ancre;
};

QPixmap pastille(const QString &icone, const QColor &c1, const QColor &c2, int taille = 64, int tailleIcone = 0);

// Renvoie true si l'utilisateur clique sur « oui ».
bool confirmer(QWidget *parent, const QString &icone, const QString &titre, const QString &texteHtml,
               const QString &oui = QStringLiteral("Oui"), const QString &non = QStringLiteral("Non"),
               bool danger = false);

void information(QWidget *parent, const QString &icone, const QString &titre, const QString &texteHtml,
                 const QString &bouton = QStringLiteral("Compris"), bool succes = true);

void accesRefuse(QWidget *parent, const QString &nomComplet, const QString &role, const QString &module);

class Spinner : public QWidget
{
    Q_OBJECT
public:
    explicit Spinner(QWidget *parent = nullptr, int taille = 54);
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QTimer *m_timer;
    int m_angle = 0;
};

} // namespace HnUi

#endif // HNUI_H
