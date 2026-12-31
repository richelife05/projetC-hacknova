#ifndef CONNECTION_H
#define CONNECTION_H

#include <QSqlDatabase>
#include <QSqlError>
#include <QDebug>

class Connection {
public:
    static bool createConnect();
    static void closeConnect();
};

#endif // CONNECTION_H