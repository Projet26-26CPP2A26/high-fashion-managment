QT += widgets printsupport serialport network websockets opengl charts
CONFIG += c++17
TEMPLATE = app
TARGET = AUREA
QMAKE_CXXFLAGS_DEBUG += -O1
win32: LIBS += -luser32 -ldwmapi -lole32 -luuid

MODULES = Integration Reseau Employes Clients Commandes Matieres Production

INCLUDEPATH += Integration Reseau/Client Reseau/Commun
INCLUDEPATH += Employes/Assistant Employes/Crud Employes/Metier Employes/Arduino Employes/Animations
INCLUDEPATH += Employes/Suivi/Donnees Employes/Suivi/Employe Employes/Suivi/Responsable
INCLUDEPATH += Employes/Extras/Interface Employes/Comptes Employes/Demandes Employes/Notifications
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
# Les fichiers *_sql.cpp parlent à Oracle : ils n'existent que dans le serveur.
SOURCES -= $$files(*_sql.cpp, true)

RESOURCES += Resources/assets.qrc

# Programme d'essai seulement (qmake CONFIG+=pilote) : l'application conduite par un scénario.
pilote {
    TARGET = AUREA_Pilote
    SOURCES += Tests/Interface/pilote.cpp
}
