#include "salle.h"

#include <QApplication>
#include <QFont>
#include <QSqlDatabase>
#include <QDebug>

// ==============================================================================
// POINT D'ENTREE APPLICATION HACKNOVA
// ==============================================================================
int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    QFont font("Segoe UI", 11);
    a.setFont(font);

    qDebug() << "Pilotes SQL disponibles :" << QSqlDatabase::drivers();

    salle w;
    w.showMaximized();

    return a.exec();
}