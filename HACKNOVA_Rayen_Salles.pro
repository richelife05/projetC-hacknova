# ============================================================================
#  HACKNOVA - Module autonome : module-salle (Rayen)
#  Ouvrir ce fichier dans Qt Creator (Qt 6.7.3 MinGW 64-bit).
#  Base Oracle : DSN ODBC "HACKNOVA" (utilisateur rayen / rayen), pilote QODBC.
#  Si Oracle est absent sur ce poste, bascule automatique sur SQLite local.
# ============================================================================

QT += core gui widgets sql printsupport serialport network multimedia multimediawidgets

CONFIG += c++17
TEMPLATE = app
TARGET = HACKNOVA_Rayen_Salles
DEFINES += MODULE_SALLES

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
    salle.cpp

HEADERS += \
    mainwindow.h \
    connection.h \
    hnlite.h \
    apparence.h \
    harmonisation.h \
    statistiques.h \
    salle.h

FORMS += \
    salle.ui

RESOURCES += Resources/resources.qrc

INCLUDEPATH += $$PWD/third_party/sqlite
win32-g++: LIBS += -L$$PWD/third_party/sqlite -lsqlite3
win32: LIBS += -lwinmm