QT += core gui widgets sql

CONFIG += c++17

TARGET = hacknova_evaluateurs
TEMPLATE = app

# Tous les fichiers doivent etre dans CE MEME dossier que ce .pro
INCLUDEPATH += $$PWD

SOURCES += \
    connection.cpp \
    evaluateur.cpp \
    emploidutemps.cpp \
    main.cpp \
    gestion_evaluateurs.cpp

HEADERS += \
    connection.h \
    evaluateur.h \
    emploidutemps.h \
    saisie.h \
    gestion_evaluateurs.h

FORMS += \
    gestion_evaluateurs.ui
