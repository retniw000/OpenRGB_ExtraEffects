#-----------------------------------------------------------#
# OpenRGB Extra Effects Plugin                              #
#                                                           #
# Requires the OpenRGB source tree (headers only) in the    #
# OpenRGB/ subfolder, checked out at the release you run:   #
#   git clone --depth 1 --branch release_1.1 \              #
#       https://github.com/CalcProgrammer1/OpenRGB.git      #
#-----------------------------------------------------------#

QT          += core gui widgets
TEMPLATE     = lib
CONFIG      += plugin c++17 silent
TARGET       = OpenRGBExtraEffectsPlugin
VERSION_STR  = 1.0.0

!exists($$PWD/OpenRGB/OpenRGBPluginInterface.h) {
    error("OpenRGB headers not found. Clone OpenRGB into $$PWD/OpenRGB (see README.md).")
}

INCLUDEPATH +=                                  \
    $$PWD/src                                   \
    $$PWD/OpenRGB                               \
    $$PWD/OpenRGB/RGBController                 \
    $$PWD/OpenRGB/dependencies/json

HEADERS +=                                      \
    src/EffectCore.h                            \
    src/EffectEngine.h                          \
    src/ExtraEffectsPlugin.h                    \
    src/ExtraEffectsWidget.h

SOURCES +=                                      \
    src/Effects.cpp                             \
    src/EffectEngine.cpp                        \
    src/ExtraEffectsPlugin.cpp                  \
    src/ExtraEffectsWidget.cpp

win32 {
    DEFINES         += NOMINMAX _USE_MATH_DEFINES WIN32_LEAN_AND_MEAN
    win32-msvc*: QMAKE_CXXFLAGS += /utf-8 /permissive-
}

unix:!
