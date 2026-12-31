#ifndef CONNECTION_H
#define CONNECTION_H

/*
 * HACKNOVA - Connexion Oracle unique (QODBC) pour tous les modules.
 *
 * Base officielle : la base Oracle de Rayen (DSN ODBC "HACKNOVA").
 * Cette classe regroupe, sans changer leur comportement, les API utilisées
 * par les modules d'origine :
 *   - Lina / Aziz : createInstance().createConnection() / closeConnection()
 *   - Chahd       : createInstance().isConnected() / lastError() / reconnect() / verifier() / database()
 *   - Amine       : createInstance().createConnection() / database() / lastError()
 *   - Fatma       : Connection::createConnect() / Connection::closeConnect()
 *
 * Toutes ces API ouvrent la MÊME connexion Qt par défaut, celle utilisée par les
 * QSqlQuery sans base explicite. Le module Salle (Rayen) garde sa connexion nommée
 * "hacknova_connection", ouverte sur le même DSN et le même compte.
 *
 * Les paramètres peuvent être remplacés sans recompiler par les variables
 * d'environnement HACKNOVA_DSN / HACKNOVA_USER / HACKNOVA_PASSWORD.
 */

#include <QSqlDatabase>
#include <QSqlError>
#include <QString>
#include <QDebug>

class Connection
{
public:
    static Connection& createInstance();

    // API Lina / Aziz / Amine
    bool createConnection();
    void closeConnection();

    // API Chahd / Amine
    QSqlDatabase database() const;
    bool isConnected() const;
    QString lastError() const;
    bool reconnect();
    bool verifier();

    // API Fatma (statique)
    static bool createConnect();
    static void closeConnect();

    // Informations affichées par le tableau de bord et les paramètres
    QString dsn() const;
    QString utilisateur() const;

    // Mode démo hors ligne : base SQLite intégrée (données fictives) quand Oracle est absent.
    // HACKNOVA_MODE=demo force ce mode, HACKNOVA_MODE=oracle l'interdit.
    bool modeDemo() const { return m_demo; }
    static bool editionTest();      // édition Test du site : base locale + compte admin uniquement

    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

private:
    Connection();
    ~Connection();
    bool ouvrir();
    bool ouvrirDemo();

    QSqlDatabase m_database;
    QString m_lastError;
    bool m_demo = false;
    bool m_oracleDejaOuvert = false;
};

#endif // CONNECTION_H
