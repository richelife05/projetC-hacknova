/*
 * HACKNOVA - Application autonome : module-employees (Lina)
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
    app.setApplicationName(QStringLiteral("HACKNOVA_Lina_Employes"));
    app.setOrganizationName(QStringLiteral("EL FALLEGA"));
    app.setApplicationDisplayName(QStringLiteral("HACKNOVA — Lina (module-employees)"));
    app.setApplicationVersion(QStringLiteral("2.0"));
    app.setFont(QFont(QStringLiteral("Segoe UI"), 10));

    qInfo().noquote() << "Pilotes SQL Qt disponibles :" << QSqlDatabase::drivers().join(", ");

    // Connexion Oracle unique (DSN ODBC configurable via HACKNOVA_DSN / HACKNOVA_USER / HACKNOVA_PASSWORD).
    // Si Oracle n'est pas configure/accessible : mode demo hors ligne SQLite.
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