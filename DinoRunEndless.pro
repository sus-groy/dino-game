QT += core gui widgets multimedia

CONFIG += c++17

TARGET = DinoRunEndless
TEMPLATE = app

INCLUDEPATH += src

SOURCES += \
    src/main.cpp \
    src/MainWindow.cpp \
    src/GameWidget.cpp \
    src/GameEngine.cpp \
    src/TerrainSystem.cpp \
    src/EntitySystem.cpp \
    src/PixelSprites.cpp \
    src/PixelRenderer.cpp \
    src/RetroAudio.cpp

HEADERS += \
    src/MainWindow.h \
    src/GameWidget.h \
    src/GameEngine.h \
    src/TerrainSystem.h \
    src/EntitySystem.h \
    src/PixelSprites.h \
    src/PixelRenderer.h \
    src/RetroAudio.h
