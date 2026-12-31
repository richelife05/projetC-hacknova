# ============================================================================
#  HACKNOVA - Module autonome : module-evaluators (Chahd)
#  Ouvrir ce fichier dans Qt Creator (Qt 6.7.3 MinGW 64-bit).
#  Base Oracle : DSN ODBC "HACKNOVA" (utilisateur rayen / rayen), pilote QODBC.
#  Si Oracle est absent sur ce poste, bascule automatique sur SQLite local.
# ============================================================================

QT += core gui widgets sql printsupport serialport network multimedia multimediawidgets

CONFIG += c++17
TEMPLATE = app
TARGET = HACKNOVA_Chahd_Evaluateurs
DEFINES += MODULE_EVALUATEURS

win32-g++:QMAKE_CXXFLAGS_DEBUG += -g0
win32-g++:QMAKE_CXXFLAGS_RELEASE += -g0

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    connection.cpp \
    hnlite.cpp \
    apparence.cpp \
    harmonisation.cpp \
    statistiques.cpp \
    gestion_evaluateurs.cpp \
    evaluateur.cpp \
    emploidutemps.cpp \
    rfidaccess.cpp

HEADERS += \
    mainwindow.h \
    connection.h \
    hnlite.h \
    apparence.h \
    harmonisation.h \
    statistiques.h \
    gestion_evaluateurs.h \
    evaluateur.h \
    emploidutemps.h \
    rfidaccess.h \
    saisie.h

FORMS += \
    gestion_evaluateurs.ui

RESOURCES += Resources/resources.qrc

INCLUDEPATH += $$PWD/third_party/sqlite
win32-g++: LIBS += -L$$PWD/third_party/sqlite -lsqlite3
win32: LIBS += -lwinmm