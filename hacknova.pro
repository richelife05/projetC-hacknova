# ==============================================================================
# PROJET HACKNOVA - CONFIGURATION QMAKE (C++17, WIDGETS, SQL, PRINTSUPPORT)
# ==============================================================================
QT += widgets sql printsupport

CONFIG += c++17

TARGET = hacknova
TEMPLATE = app

SOURCES += \
    main.cpp \
    salle.cpp

HEADERS += \
    salle.h

FORMS += \
    salle.ui

qnx: target.path = /tmp/$${TARGET}/bin else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target