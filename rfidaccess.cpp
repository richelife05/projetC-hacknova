#include "rfidaccess.h"
#include "connection.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>

#include <QLabel>
#include <QVBoxLayout>
#include <QTimer>
#include <QMessageBox>
#include <QStringList>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
#ifdef Q_OS_WIN
QString cheminPort(const QString &nom)
{
    return QStringLiteral("\\\\.\\") + nom;
}

HANDLE ouvrirPortWindows(const QString &nom)
{
    const QString chemin = cheminPort(nom);
    return CreateFileW(reinterpret_cast<LPCWSTR>(chemin.utf16()),
                       GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, nullptr);
}
#endif
}

RfidAccessWidget::RfidAccessWidget(QWidget *parent)
    : QFrame(parent),
      m_statut(new QLabel("PASSER VOTRE RFID", this)),
      m_detail(new QLabel("Recherche automatique de l'Arduino UNO...", this)),
      m_timerLecture(new QTimer(this)),
      m_timerConnexion(new QTimer(this)),
      m_timerHandshake(new QTimer(this)),
      m_handle(nullptr)
{
    setObjectName("rfidAccessPanel");
    setFrameShape(QFrame::StyledPanel);
    setMinimumHeight(94);
    setStyleSheet(
        "QFrame#rfidAccessPanel{background:#111827;border:1px solid #4338CA;border-radius:12px;}"
        "QLabel{color:#E5E7EB;background:transparent;}"
        "QLabel#rfidStatus{font-size:21px;font-weight:900;color:#A5B4FC;padding:4px;}"
        "QLabel#rfidDetail{font-size:12px;color:#CBD5E1;padding:4px;}"
    );

    m_statut->setObjectName("rfidStatus");
    m_detail->setObjectName("rfidDetail");
    m_detail->setWordWrap(true);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 10, 18, 10);
    layout->setSpacing(3);
    layout->addWidget(m_statut);
    layout->addWidget(m_detail);

    m_timerLecture->setInterval(25);
    m_timerConnexion->setInterval(2000);
    m_timerHandshake->setSingleShot(true);
    m_timerHandshake->setInterval(3000);
    // Le message READY de l'Arduino n'est emis qu'une seule fois au demarrage.
    // Il peut arriver avant l'ouverture du port COM (ou etre vide par PurgeComm).
    // Son absence apres 3 secondes ne doit donc JAMAIS fermer le port ni effacer
    // le dernier resultat RFID affiche.
    connect(m_timerHandshake, &QTimer::timeout, this, [this]() {
        if (m_handle && !m_resultatAffiche) {
            afficherEtat("PASSER VOTRE RFID",
                         QString("Lecteur connecte sur %1. Presentez votre badge.").arg(m_portActuel),
                         "#A5B4FC");
        }
    });
    connect(m_timerLecture, &QTimer::timeout, this, &RfidAccessWidget::lireSerie);
    connect(m_timerConnexion, &QTimer::timeout, this, &RfidAccessWidget::tenterConnexionAutomatique);

#ifdef Q_OS_WIN
    // Premiere tentative apres l'affichage de la fenetre, puis nouvelle tentative
    // toutes les 2 secondes si Arduino n'est pas encore branche ou disponible.
    QTimer::singleShot(500, this, &RfidAccessWidget::tenterConnexionAutomatique);
    m_timerConnexion->start();
#else
    afficherEtat("PASSER VOTRE RFID",
                 "La connexion automatique au lecteur RFID est disponible dans cette version Windows.",
                 "#A5B4FC");
#endif
}

RfidAccessWidget::~RfidAccessWidget()
{
    fermerPort();
}

// Restaure le panneau a partir de la base : le tableau et le bandeau doivent
// montrer le meme etat meme apres fermeture puis relance de l application.
void RfidAccessWidget::restaurerPresenceDepuisOracle()
{
    // Lecture directe Oracle par requete SQL : restaurer les presences sauvegardees.
    Connection &connexion = Connection::createInstance();
    if (!connexion.verifier())
        return;

    QSqlQuery query(connexion.database());
    query.prepare("SELECT ID_EVALUATEUR, NOM, PRENOM "
                  "FROM EVALUATEUR "
                  "WHERE UPPER(TRIM(DISPONIBILITE)) = 'PRESENT' "
                  "ORDER BY ID_EVALUATEUR");
    if (!query.exec())
        return;

 // On crée une chaîne de caractères qui contient l'identifiant, le nom et le prénom de l'évaluateur.

    QStringList presents;
    while (query.next()) {
        presents << QString("ID %1 — %2 %3")
                        .arg(query.value(0).toString(),
                             query.value(1).toString(),
                             query.value(2).toString()).trimmed();
    } // Supprime les espaces

    if (!presents.isEmpty()) {
        m_resultatAffiche = true;
        m_timerHandshake->stop();
        afficherEtat("ÉVALUATEUR(S) PRÉSENT(S)",
                     "Présence restaurée depuis Oracle : " + presents.join(" | "),
                     "#10B981");
    }
}

void RfidAccessWidget::afficherEtat(const QString &titre, const QString &detail, const QString &couleur)
{
    m_statut->setText(titre);
    m_statut->setStyleSheet(QString("font-size:21px;font-weight:900;padding:4px;color:%1;").arg(couleur));
    m_detail->setText(detail);
}

void RfidAccessWidget::fermerPort()
{
    m_timerLecture->stop();
    m_timerHandshake->stop();
#ifdef Q_OS_WIN
    if (m_handle) {
        CloseHandle(static_cast<HANDLE>(m_handle));
        m_handle = nullptr;
    }
#else
    m_handle = nullptr;
#endif
    m_portActuel.clear();
}

bool RfidAccessWidget::ouvrirEtConfigurerPort(const QString &nom)
{
#ifdef Q_OS_WIN
    HANDLE h = ouvrirPortWindows(nom);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    DCB dcb{};
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(h, &dcb)) {
        CloseHandle(h);
        return false;
    }
    dcb.BaudRate = CBR_9600;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    if (!SetCommState(h, &dcb)) {
        CloseHandle(h);
        return false;
    }

    COMMTIMEOUTS timeouts{};
    timeouts.ReadIntervalTimeout = MAXDWORD;
    timeouts.ReadTotalTimeoutConstant = 0;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 1000;
    timeouts.WriteTotalTimeoutMultiplier = 10;
    SetCommTimeouts(h, &timeouts);
    SetupComm(h, 4096, 4096);
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);

    m_handle = h;
    m_portActuel = nom;
    m_buffer.clear();
    m_timerLecture->start();
    m_timerHandshake->start();
    if (!m_resultatAffiche) {
        afficherEtat("PASSER VOTRE RFID",
                     QString("Arduino detecte sur %1. Presentez votre badge devant le lecteur RC522.").arg(nom),
                     "#A5B4FC");
    }
    return true;
#else
    Q_UNUSED(nom);
    return false;
#endif
}

void RfidAccessWidget::tenterConnexionAutomatique()
{
#ifdef Q_OS_WIN
    if (m_handle)
        return;

    // Les ports COM sont sondes automatiquement. Un delai de validation
    // attend le message READY du sketch avant de considerer le port comme Arduino.
    for (int numero = 1; numero <= 32; ++numero) {
        const QString nom = QStringLiteral("COM%1").arg(numero);
        if (ouvrirEtConfigurerPort(nom)) {
            return;
        }
    }

    if (!m_resultatAffiche) {
        afficherEtat("PASSER VOTRE RFID",
                     "En attente de l'Arduino UNO... Branchez le cable USB et fermez le Moniteur serie Arduino IDE. La detection recommence automatiquement.",
                     "#A5B4FC");
    }
#endif
}

void RfidAccessWidget::lireSerie()
{
#ifdef Q_OS_WIN
    if (!m_handle)
        return;

    HANDLE h = static_cast<HANDLE>(m_handle);
    DWORD erreurs = 0;
    COMSTAT etat{};
    if (!ClearCommError(h, &erreurs, &etat)) {
        fermerPort();
        if (!m_resultatAffiche) {
            afficherEtat("CONNEXION RFID INTERROMPUE",
                         "La liaison USB a ete interrompue. Recherche automatique de l'Arduino...",
                         "#F87171");
        }
        return;
    }

    if (etat.cbInQue > 0) {
        char donnees[256];
        DWORD lus = 0;
        const DWORD aLire = qMin<DWORD>(etat.cbInQue, sizeof(donnees));
        if (ReadFile(h, donnees, aLire, &lus, nullptr) && lus > 0) {
            m_buffer.append(donnees, static_cast<int>(lus));
            while (m_buffer.contains('\n')) {
                const int pos = m_buffer.indexOf('\n');
                const QByteArray ligne = m_buffer.left(pos).trimmed();
                m_buffer.remove(0, pos + 1);
                traiterLigne(ligne);
            }
        }
    }
#endif
}

void RfidAccessWidget::envoyerArduino(const QByteArray &message)
{
#ifdef Q_OS_WIN
    if (!m_handle)
        return;
    DWORD ecrits = 0;
    WriteFile(static_cast<HANDLE>(m_handle), message.constData(),
              static_cast<DWORD>(message.size()), &ecrits, nullptr);
#else
    Q_UNUSED(message);
#endif
}

void RfidAccessWidget::traiterLigne(const QByteArray &ligne)
{
    const QString message = QString::fromLatin1(ligne).trimmed();
    if (message == "READY") {
        m_timerHandshake->stop();
        // READY confirme le lecteur, mais ne doit pas remplacer le resultat
        // d'un badge deja traite pendant cette session.
        if (!m_resultatAffiche) {
            afficherEtat("PASSER VOTRE RFID",
                         QString("Lecteur RC522 pret sur %1. Presentez votre badge.").arg(m_portActuel),
                         "#A5B4FC");
        }
        return;
    }
    if (message.startsWith("ERROR:RC522_NOT_FOUND")) {
        afficherEtat("LECTEUR RC522 NON DETECTE",
                     "Arduino est connecte, mais le RC522 ne repond pas. Verifiez SDA=D10, SCK=D13, MOSI=D11, MISO=D12, RST=D9 et alimentation 3.3V.",
                     "#F87171");
        return;
    }
    if (!message.startsWith("UID:", Qt::CaseInsensitive))
        return;

    const QString uid = message.mid(4).trimmed().toUpper();
    // A partir de ce scan, conserver le resultat (autorise ou refuse) a l'ecran.
    // Aucun timer/handshake ne doit revenir ensuite a "PASSER VOTRE RFID".
    m_resultatAffiche = true;
    m_timerHandshake->stop();
    QString id;
    QString erreur;

    // Toutes les operations RFID sont executees ici en SQL prepare.
    // 1) Rechercher l'evaluateur associe a l'UID.
    // 2) Mettre a jour son acces et sa presence dans la meme transaction.
    bool badgeValide = false;
    Connection &connexion = Connection::createInstance();
    if (!connexion.verifier()) {
        erreur = "Connexion Oracle impossible : " + connexion.lastError();
    } else {
        QSqlDatabase db = connexion.database();
        const bool transactionOuverte = db.transaction();

        QSqlQuery recherche(db);
        recherche.prepare(
            "SELECT ID_EVALUATEUR "
            "FROM EVALUATEUR "
            "WHERE UPPER(TRIM(RFID_UID)) = ?");
        recherche.addBindValue(uid);

        if (!recherche.exec()) {
            erreur = "SELECT RFID_UID : " + recherche.lastError().text();
        } else if (!recherche.next()) {
            erreur = "Badge inconnu : aucun evaluateur ne correspond a cet UID.";
        } else {
            id = recherche.value(0).toString();

            QSqlQuery maj(db);
            maj.prepare(
                "UPDATE EVALUATEUR "
                "SET STATUT_ACCES = 'ACTIF', DISPONIBILITE = 'PRESENT' "
                "WHERE ID_EVALUATEUR = ?");
            maj.addBindValue(id);

            if (!maj.exec()) {
                erreur = "UPDATE EVALUATEUR : " + maj.lastError().text();
                id.clear();
            } else if (maj.numRowsAffected() != 1) {
                erreur = "UPDATE EVALUATEUR : aucune ligne modifiee pour cet identifiant.";
                id.clear();
            } else if (transactionOuverte && !db.commit()) {
                erreur = "COMMIT Oracle : " + db.lastError().text();
                id.clear();
            } else {
                badgeValide = true;
            }
        }

        if (!badgeValide && transactionOuverte)
            db.rollback();
    }

    if (badgeValide) {
        emit presenceMiseAJour(id, "PRESENT");
        afficherEtat("ÉVALUATEUR PRÉSENT",
                     QString("ACCES AUTORISE | ID_EVALUATEUR : %1 | UID : %2 | Disponibilité : PRESENT | Statut accès : ACTIF")
                         .arg(id, uid), "#10B981");

        QMessageBox::information(
            this,
            "ÉVALUATEUR PRÉSENT",
            QString("Évaluateur présent !\nBadge reconnu. Accès autorisé.\nID évaluateur : %1").arg(id)
        );

        envoyerArduino(QString("RESULT:OK:%1\n").arg(id).toLatin1());
    } else {
        afficherEtat("FAUX — ACCÈS REFUSÉ",
                     QString("UID RFID : %1 | %2").arg(uid, erreur), "#F87171");

        if (erreur.startsWith("Badge inconnu")) {
            QMessageBox::warning(
                this,
                "FAUX — ACCÈS REFUSÉ",
                "FAUX !\nCe badge n'est associé à aucun évaluateur dans la base Oracle."
            );
        } else {
            QMessageBox::critical(
                this,
                "ERREUR DE VÉRIFICATION",
                QString("Impossible de vérifier le badge dans Oracle :\n%1").arg(erreur)
            );
        }

        envoyerArduino("RESULT:DENIED\n");
    }

    // Conserver le résultat du dernier scan à l'écran. Aucun retour automatique
    // à ABSENT / « PASSER VOTRE RFID » après quelques secondes.
}
