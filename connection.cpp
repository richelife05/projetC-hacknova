#include "connection.h"
#include "hnlite.h"

#include <QSqlQuery>
#include <QCoreApplication>
#include <QFile>
#include <QStringList>
#include <QSettings>

// Paramètres Oracle lus depuis l'environnement : aucun identifiant n'est codé en dur.
// Définir HACKNOVA_DSN, HACKNOVA_USER et HACKNOVA_PASSWORD pour activer Oracle (QODBC).
static const char *kDefaultDsn  = "HACKNOVA";
static const char *kDefaultUser = "";
static const char *kDefaultPass = "";

static QString parametre(const char *variable, const char *defaut)
{
    const QString v = qEnvironmentVariable(variable).trimmed();
    return v.isEmpty() ? QString::fromLatin1(defaut) : v;
}

Connection& Connection::createInstance()
{
    static Connection instance;
    return instance;
}

Connection::Connection()
{
    ouvrir();
}

// La fermeture est faite par closeConnection() avant la destruction de QApplication.
Connection::~Connection() = default;

// Édition Test (téléchargée depuis le site) : fichier EDITION_TEST.txt à côté de HACKNOVA.exe.
// Elle fonctionne uniquement sur la base locale (jamais Oracle), avec le compte admin / admin.
bool Connection::editionTest()
{
    static const int etat = QFile::exists(QCoreApplication::applicationDirPath() + "/EDITION_TEST.txt") ? 1 : 0;
    return etat == 1;
}

static QString modeDemande()
{
    if (Connection::editionTest()) return "demo";
    return qEnvironmentVariable("HACKNOVA_MODE").trimmed().toLower();
}

// Base démo hors ligne : même schéma qu'Oracle, données fictives, aucune installation requise.
// La connexion nommée "hacknova_connection" (module Salles) est créée sur la même base.
bool Connection::ouvrirDemo()
{
    if (m_demo && m_database.isOpen()) return true;
    if (QSettings().value("demo/reinitialiser", false).toBool()) {      // demandé dans Paramètres
        QSettings().remove("demo/reinitialiser");
        HnLite::reinitialiser();
    }
    if (QSqlDatabase::contains(QSqlDatabase::defaultConnection)) {
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(QSqlDatabase::defaultConnection);
    }
    m_database = QSqlDatabase::addDatabase(HnLite::creerPilote());
    m_database.setDatabaseName(HnLite::cheminBase());
    m_database.setUserName("demo");
    if (!m_database.open()) {
        m_lastError = m_database.lastError().text();
        qWarning().noquote() << "Mode démo indisponible :" << m_lastError;
        return false;
    }
    if (!QSqlDatabase::contains("hacknova_connection")) {
        QSqlDatabase dbSalle = QSqlDatabase::addDatabase(HnLite::creerPilote(), "hacknova_connection");
        dbSalle.setDatabaseName(HnLite::cheminBase());
        dbSalle.setUserName("demo");
        dbSalle.open();
    }
    m_demo = true;
    m_lastError.clear();
    qInfo().noquote() << "HACKNOVA : mode démo hors ligne (Oracle absent) - connexion admin / admin";
    return true;
}

bool Connection::ouvrir()
{
    if (m_demo) return ouvrirDemo();
    if (modeDemande() == "demo") return ouvrirDemo();
    if (!QSqlDatabase::isDriverAvailable("QODBC")) {
        m_lastError = "Le pilote QODBC de Qt n'est pas disponible.\nPilotes détectés : "
                      + QSqlDatabase::drivers().join(", ");
        qWarning().noquote() << m_lastError;
        return modeDemande() == "oracle" ? false : ouvrirDemo();
    }

    if (QSqlDatabase::contains(QSqlDatabase::defaultConnection))
        m_database = QSqlDatabase::database(QSqlDatabase::defaultConnection, false);
    else
        m_database = QSqlDatabase::addDatabase("QODBC");

    if (m_database.isOpen())
        return true;

    const QString dsn  = parametre("HACKNOVA_DSN", kDefaultDsn);
    const QString user = parametre("HACKNOVA_USER", kDefaultUser);
    const QString pass = parametre("HACKNOVA_PASSWORD", kDefaultPass);

    if (user.isEmpty() || pass.isEmpty()) {
        m_lastError = "Identifiants Oracle non configurés (définissez HACKNOVA_USER et HACKNOVA_PASSWORD).";
        qInfo().noquote() << m_lastError;
        return modeDemande() == "oracle" ? false : ouvrirDemo();
    }

    m_database.setDatabaseName(dsn);
    m_database.setUserName(user);
    m_database.setPassword(pass);

    if (!m_database.open()) {
        m_lastError = m_database.lastError().text();
        qWarning().noquote() << "Erreur Oracle :" << m_lastError;
        if (modeDemande() == "oracle" || m_oracleDejaOuvert) return false;
        return ouvrirDemo();             // pas de base Oracle sur ce poste : mode démo
    }

    m_oracleDejaOuvert = true;
    m_lastError.clear();
    qDebug() << "Connexion Oracle réussie (DSN =" << m_database.databaseName()
             << ", utilisateur =" << m_database.userName() << ")";
    return true;
}

bool Connection::createConnection() { return ouvrir(); }

void Connection::closeConnection()
{
    if (m_database.isOpen())
        m_database.close();
    m_database = QSqlDatabase();
    QSqlDatabase::removeDatabase(QSqlDatabase::defaultConnection);
}

bool Connection::reconnect()
{
    if (m_database.isOpen())
        m_database.close();
    return ouvrir();
}

bool Connection::verifier()
{
    if (isConnected()) {
        QSqlQuery q(m_database);
        if (q.exec("SELECT 1 FROM DUAL"))
            return true;
        qWarning() << "Session Oracle perdue, reconnexion...";
    }
    return reconnect();
}

QSqlDatabase Connection::database() const { return m_database; }
bool Connection::isConnected() const { return m_database.isValid() && m_database.isOpen(); }
QString Connection::lastError() const { return m_lastError; }
QString Connection::dsn() const { return m_demo ? QStringLiteral("Mode démo (hors ligne)") : m_database.databaseName(); }
QString Connection::utilisateur() const { return m_demo ? QStringLiteral("démo") : m_database.userName(); }

bool Connection::createConnect() { return createInstance().createConnection(); }
void Connection::closeConnect() { createInstance().closeConnection(); }
