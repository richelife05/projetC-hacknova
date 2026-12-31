#ifndef RFIDACCESS_H
#define RFIDACCESS_H

#include <QFrame>
#include <QByteArray>

class QLabel;
class QTimer;

// Panneau RFID integre a la page Gestion des evaluateurs.
// La detection et la connexion au port COM sont automatiques.
class RfidAccessWidget : public QFrame
{
    Q_OBJECT
signals:
    void presenceMiseAJour(const QString &id, const QString &etat);

public:
    explicit RfidAccessWidget(QWidget *parent = nullptr);
    ~RfidAccessWidget();

    // Recharge la presence deja enregistree dans Oracle au demarrage de l interface.
    void restaurerPresenceDepuisOracle();

private slots:
    void tenterConnexionAutomatique();
    void lireSerie();

private:
    bool ouvrirEtConfigurerPort(const QString &nom);
    void traiterLigne(const QByteArray &ligne);
    void envoyerArduino(const QByteArray &message);
    void fermerPort();
    void afficherEtat(const QString &titre, const QString &detail, const QString &couleur);

    QLabel *m_statut;
    QLabel *m_detail;
    QTimer *m_timerLecture;
    QTimer *m_timerConnexion;
    QTimer *m_timerHandshake;
    void *m_handle;
    QString m_portActuel;
    QByteArray m_buffer;
    bool m_resultatAffiche = false; // conserve le dernier resultat RFID a l'ecran
};

#endif // RFIDACCESS_H
