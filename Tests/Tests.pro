QT = core network sql concurrent httpserver websockets testlib
CONFIG += console c++2a release
CONFIG -= app_bundle debug_and_release
TEMPLATE = app
TARGET = Tests

RACINE = $$PWD/..
INCLUDEPATH += $$RACINE/Employes/Suivi/Donnees $$RACINE/Reseau/Commun $$RACINE/Reseau/Client $$RACINE/Serveur $$RACINE/Employes/Crud $$RACINE/Employes/Arduino $$RACINE/Clients/Crud $$RACINE/Matieres/Crud $$RACINE/Production/Crud

HEADERS += $$RACINE/Employes/Arduino/badgeservice.h suite.h serveurdetest.h basedetest.h $$RACINE/Serveur/serveur.h $$RACINE/Serveur/presence.h $$RACINE/Reseau/Client/api.h $$RACINE/Reseau/Client/transport.h
SOURCES += main.cpp $$files(tst_*.cpp)
SOURCES += $$RACINE/Employes/Suivi/Donnees/activitystore.cpp $$RACINE/Employes/Suivi/Donnees/taskcatalog.cpp $$RACINE/Employes/Arduino/badgeservice.cpp $$files($$RACINE/Serveur/activite*.cpp)
SOURCES += $$RACINE/Reseau/Commun/protocole.cpp $$RACINE/Serveur/operations.cpp
SOURCES += $$RACINE/Serveur/serveur.cpp $$RACINE/Serveur/presence.cpp $$RACINE/Serveur/serveurconfig.cpp $$RACINE/Serveur/motdepasse.cpp $$RACINE/Serveur/base.cpp $$RACINE/Serveur/comptes.cpp $$RACINE/Serveur/notifications.cpp $$files($$RACINE/Serveur/registre_*.cpp)
SOURCES += $$RACINE/Reseau/Commun/conversions.cpp $$RACINE/Clients/Crud/client.cpp $$RACINE/Matieres/Crud/material.cpp $$RACINE/Matieres/Crud/materialrepository.cpp $$RACINE/Production/Crud/productionstore.cpp
SOURCES += $$RACINE/Employes/Crud/employee.cpp $$RACINE/Employes/Crud/employeerepository.cpp $$RACINE/Employes/Crud/employeerepository_sql.cpp
SOURCES += $$files($$RACINE/Reseau/Client/*.cpp)
