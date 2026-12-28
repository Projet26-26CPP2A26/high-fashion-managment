QT += widgets sql printsupport charts serialport
CONFIG += c++17
TEMPLATE = app
TARGET = AureaCommandes

INCLUDEPATH += common orders clients employees

SOURCES += main.cpp orders/orderwindow.cpp orders/arduino.cpp clients/clientdatabase.cpp employees/pdfexport.cpp \
    orders/fx.cpp \
    orders/stockmessage.cpp
HEADERS += common/icons.h common/appsetup.h orders/orderwindow.h orders/arduino.h clients/clientdatabase.h employees/pdfexport.h \
    orders/fx.h \
    orders/stockmessage.h
RESOURCES += assets.qrc chevrons.qrc orders/orders.qrc