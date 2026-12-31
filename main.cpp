/*
 * HACKNOVA - Application autonome : module-evaluators (Chahd)
 */
#include "mainwindow.h"
#include "apparence.h"
#include "connection.h"
#include "harmonisation.h"

#include <QApplication>
#include <QDebug>
#include <QFont>
#include <QSqlDatabase>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("HACKNOVA_Chahd_Evaluateurs"));
    app.setOrganizationName(QStringLiteral("EL FALLEGA"));
    app.setApplicationDisplayName(QStringLiteral("HACKNOVA — Chahd (module-evaluators)"));
    app.setApplicationVersion(QStringLiteral("2.0"));
    app.setFont(QFont(QStringLiteral("Segoe UI"), 10));

    qInfo().noquote() << "Pilotes SQL Qt disponibles :" << QSqlDatabase::drivers().join(", ");

    // Connexion Oracle unique (DSN ODBC "HACKNOVA", compte rayen/rayen).
    // Si Oracle n'est pas installe/accessible : mode demo hors ligne SQLite.
    Connection &connexion = Connection::createInstance();
    if (!connexion.isConnected()) {
        qWarning().noquote() << "Base non connectee :" << connexion.lastError();
    } else if (connexion.modeDemo()) {
        qInfo().noquote() << "Base locale SQLite prete (mode hors ligne).";
    } else {
        qInfo().noquote() << "Base Oracle connectee :" << connexion.dsn();
    }

    QObject::connect(&app, &QCoreApplication::aboutToQuit, []() {
        Connection::createInstance().closeConnection();
    });

    Apparence::installer();
    Harmonisation::installer();

    MainWindow fenetre;
    fenetre.showMaximized();
    return app.exec();
}