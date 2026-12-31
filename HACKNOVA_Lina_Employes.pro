# ============================================================================
#  HACKNOVA - Module autonome : module-employees (Lina)
#  Avec ecran de connexion + assistant "Mot de passe oublie ?"
#  Ouvrir ce fichier dans Qt Creator (Qt 6.7.3 MinGW 64-bit).
#  Base Oracle : DSN ODBC "HACKNOVA" (identifiants via variables d'environnement), pilote QODBC.
#  Si Oracle est absent sur ce poste, bascule automatique sur SQLite local.
# ============================================================================

QT += core gui widgets sql printsupport serialport network multimedia multimediawidgets

CONFIG += c++17
TEMPLATE = app
TARGET = HACKNOVA_Lina_Employes
DEFINES += MODULE_EMPLOYES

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
    son.cpp \
    hnui.cpp \
    recuperation.cpp \
    settings.cpp \
    employe.cpp

HEADERS += \
    mainwindow.h \
    connection.h \
    hnlite.h \
    apparence.h \
    harmonisation.h \
    statistiques.h \
    son.h \
    hnui.h \
    recuperation.h \
    settings.h \
    employe.h

FORMS += \
    employe.ui

RESOURCES += Resources/resources.qrc

INCLUDEPATH += $$PWD/third_party/sqlite
win32-g++: LIBS += -L$$PWD/third_party/sqlite -lsqlite3
win32: LIBS += -lwinmm
