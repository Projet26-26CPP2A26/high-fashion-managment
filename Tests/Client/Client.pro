# Les classes du client, testées contre le vrai programme serveur. Aucun SQL ici.
QT = core gui network websockets testlib
CONFIG += console c++17 release
CONFIG -= app_bundle debug_and_release
TEMPLATE = app
TARGET = Client

RACINE = $$PWD/../..
INCLUDEPATH += $$RACINE/Reseau/Client $$RACINE/Reseau/Commun $$RACINE/Employes/Crud $$RACINE/Employes/Suivi/Donnees $$RACINE/Employes/Arduino $$RACINE/Employes/Demandes
INCLUDEPATH += $$RACINE/Clients/Crud $$RACINE/Matieres/Crud $$RACINE/Production/Crud $$RACINE/Commandes/Crud $$RACINE/Commandes/Metier

HEADERS += $$files(*.h) $$RACINE/Reseau/Client/api.h $$RACINE/Reseau/Client/transport.h $$RACINE/Employes/Arduino/badgeservice.h
SOURCES += $$files(*.cpp) $$files($$RACINE/Reseau/Client/*.cpp) $$files($$RACINE/Reseau/Commun/*.cpp) $$RACINE/Employes/Demandes/demande.cpp
SOURCES += $$RACINE/Employes/Crud/employee.cpp $$RACINE/Employes/Crud/employeerepository.cpp $$RACINE/Employes/Crud/employeerepository_distant.cpp
SOURCES += $$RACINE/Employes/Suivi/Donnees/activitystore.cpp $$RACINE/Employes/Suivi/Donnees/activitystore_distant.cpp $$RACINE/Employes/Suivi/Donnees/taskcatalog.cpp
SOURCES += $$RACINE/Employes/Arduino/badgeservice.cpp $$RACINE/Employes/Arduino/badgeservice_distant.cpp
SOURCES += $$RACINE/Clients/Crud/client.cpp $$RACINE/Clients/Crud/client_distant.cpp $$RACINE/Clients/Metier/retouches.cpp
SOURCES += $$RACINE/Matieres/Crud/material.cpp $$RACINE/Matieres/Crud/materialrepository.cpp $$RACINE/Matieres/Crud/materialrepository_distant.cpp
SOURCES += $$RACINE/Production/Crud/productionstore.cpp $$RACINE/Production/Crud/productionstore_distant.cpp
SOURCES += $$RACINE/Commandes/Metier/releveenv.cpp $$RACINE/Commandes/Metier/releveenv_distant.cpp
