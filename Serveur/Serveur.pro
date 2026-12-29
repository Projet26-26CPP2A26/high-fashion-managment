QT = core network sql concurrent httpserver websockets
CONFIG += console c++2a release
CONFIG -= app_bundle debug_and_release
TEMPLATE = app
TARGET = AUREA_Server

RACINE = $$PWD/..
INCLUDEPATH += $$PWD $$RACINE/Reseau/Commun $$RACINE/Employes/Crud $$RACINE/Employes/Arduino $$RACINE/Employes/Suivi/Donnees $$RACINE/Clients/Crud $$RACINE/Matieres/Crud $$RACINE/Production/Crud

HEADERS += $$files($$PWD/*.h) $$files($$RACINE/Reseau/Commun/*.h) $$RACINE/Employes/Arduino/badgeservice.h
SOURCES += $$files($$PWD/*.cpp) $$files($$RACINE/Reseau/Commun/*.cpp)
# Fiches et règles communes au serveur et aux postes.
SOURCES += $$RACINE/Employes/Crud/employee.cpp $$RACINE/Employes/Crud/employeerepository.cpp $$RACINE/Employes/Crud/employeerepository_sql.cpp
SOURCES += $$RACINE/Employes/Arduino/badgeservice.cpp $$RACINE/Employes/Suivi/Donnees/taskcatalog.cpp
SOURCES += $$RACINE/Clients/Crud/client.cpp $$RACINE/Matieres/Crud/material.cpp $$RACINE/Matieres/Crud/materialrepository.cpp $$RACINE/Production/Crud/productionstore.cpp
