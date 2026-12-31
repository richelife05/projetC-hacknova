#include "connection.h"

bool Connection::createConnect() {
    if (QSqlDatabase::contains()) {
        QSqlDatabase existingDb = QSqlDatabase::database();
        if (existingDb.isOpen()) {
            return true;
        }
    }

    QSqlDatabase db = QSqlDatabase::addDatabase("QODBC");
    db.setDatabaseName("LINA_DB");
    db.setUserName("LINA");
    db.setPassword("lina123456");

    if (!db.open()) {
        qDebug() << "ODBC/Oracle connection error:" << db.lastError().text();
        return false;
    }

    qDebug() << "Connected to LINA_DB via QODBC successfully!";
    return true;
}

void Connection::closeConnect() {
    if (QSqlDatabase::contains()) {
        QSqlDatabase::database().close();
    }
}