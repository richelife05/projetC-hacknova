#ifndef RECUPERATION_H
#define RECUPERATION_H

/*
 * HACKNOVA - Assistant « Mot de passe oublié » (présentation) :
 *   1. Adresse e-mail du compte            -> recherche dans EMPLOYE.EMAIL
 *   2. « Êtes-vous sûr ? »  Oui / Non
 *   3. Envoi du code (Gmail, module de Lina) puis saisie du code à 6 chiffres
 *      (expiration 5 min, 5 essais, renvoi après 60 s)
 *   4. Nouveau mot de passe + confirmation (8 à 50 caractères, comme le module Employés)
 *   5. Confirmation finale
 *
 * L'envoi réutilise envoyerEmailGmail() de employe.cpp (via hnEnvoyerCodeVerification).
 * Mode démo : si aucun compte Gmail n'est configuré, le code est affiché à l'écran
 * (clairement signalé) pour que l'assistant reste testable sans configuration.
 */

#include "hnui.h"

#include <QDateTime>

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTimer;
class QProgressBar;

class AssistantRecuperation : public HnUi::CarteModale
{
    Q_OBJECT
public:
    explicit AssistantRecuperation(QWidget *parent = nullptr, const QString &suggestion = QString());
    QString identifiantReinitialise() const { return m_id; }   // pour pré-remplir la connexion

    // Fenêtre « E-mail d'envoi » : adresse Gmail + mot de passe d'application, test d'envoi.
    static bool configurerEnvoi(QWidget *parent);

private:
    QWidget *pageEmail();
    QWidget *pageEnvoi();
    QWidget *pageCode();
    QWidget *pageMotDePasse();
    QWidget *pageSucces();
    void allerA(int index);
    void validerEmail();
    void envoyerCode();
    void verifierCode();
    void majCompteur();
    void enregistrer();
    void majForce();
    void erreur(QLabel *l, const QString &texte);

    QStackedWidget *m_pile = nullptr;
    QList<QLabel *> m_points;
    // étape 1
    QLineEdit *m_editEmail = nullptr; QLabel *m_errEmail = nullptr; QPushButton *m_btnContinuer = nullptr;
    // étape envoi
    QLabel *m_lblEnvoi = nullptr, *m_lblEnvoiDetail = nullptr; QWidget *m_zoneEchec = nullptr;
    // étape 2
    QList<QLineEdit *> m_chiffres; QLabel *m_lblCodeInfo = nullptr, *m_errCode = nullptr, *m_lblCompteur = nullptr;
    QLabel *m_bandeauDemo = nullptr;
    QPushButton *m_btnRenvoyer = nullptr, *m_btnVerifier = nullptr;
    // étape 3
    QLineEdit *m_editMdp = nullptr, *m_editMdp2 = nullptr; QProgressBar *m_force = nullptr;
    QLabel *m_lblForce = nullptr, *m_errMdp = nullptr, *m_regles = nullptr; QPushButton *m_btnEnregistrer = nullptr;
    // étape 4
    QLabel *m_lblSucces = nullptr;

    QString m_id, m_nom, m_email, m_code;
    QDateTime m_expiration, m_dernierEnvoi;
    int m_essais = 0;
    QTimer *m_timer = nullptr;
};

#endif // RECUPERATION_H
