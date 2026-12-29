QT += widgets sql printsupport serialport network opengl charts
CONFIG += c++17
TEMPLATE = app
TARGET = AUREA
QMAKE_CXXFLAGS_DEBUG += -O1
win32: LIBS += -luser32 -ldwmapi -lole32 -luuid

MODULES = Integration Database Employes Clients Commandes Matieres Production

INCLUDEPATH += Integration Database
INCLUDEPATH += Employes/Assistant Employes/Crud Employes/Metier Employes/Arduino Employes/Animations
INCLUDEPATH += Employes/Suivi/Donnees Employes/Suivi/Employe Employes/Suivi/Responsable
INCLUDEPATH += Employes/Extras/Interface Employes/Extras/Outils
INCLUDEPATH += Clients/Crud Clients/Metier Clients/Arduino
INCLUDEPATH += Commandes/Crud Commandes/Metier
INCLUDEPATH += Matieres/Crud Matieres/Metier Matieres/Arduino Matieres/Animations
INCLUDEPATH += Matieres/Libs/qrcodegen Matieres/Libs/quirc
INCLUDEPATH += Production/Crud Production/Metier

SOURCES += main.cpp
for(module, MODULES) {
    SOURCES += $$files($$module/*.cpp, true) $$files($$module/*.c, true)
    HEADERS += $$files($$module/*.h, true) $$files($$module/*.hpp, true)
    FORMS += $$files($$module/*.ui, true)
}

RESOURCES += Resources/assets.qrc
DISTFILES += $$files(Database/*.sql) $$files(Database/*.ps1)
