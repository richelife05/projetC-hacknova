#include "mainwindow.h"
#include "connection.h"
#include <QApplication>
#include <QMessageBox>

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);

    if (!Connection::createConnect()) {
        QMessageBox::critical(nullptr, "Erreur base de données",
                              "Impossible de se connecter à la base de données Oracle.");
        return -1;
    }

    MainWindow w;
    w.show();

    int ret = a.exec();
    Connection::closeConnect();
    return ret;
}