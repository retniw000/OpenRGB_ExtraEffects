#-----------------------------------------------------------#
# OpenRGB Extra Effects Plugin                              #
# Works with the sources in src/ or next to this file.      #
#-----------------------------------------------------------#

QT          += core gui widgets
TEMPLATE     = lib
CONFIG      += plugin c++17 silent
TARGET       = OpenRGBExtraEffectsPlugin

!exists($$PWD/OpenRGB/OpenRGBPluginInterface.h) {
    error("OpenRGB headers not found. Clone OpenRGB into $$PWD/OpenRGB (see README.md).")
}

SRCDIR = $$PWD/src
!exists($$SRCDIR/Effects.cpp): SRCDIR = $$PWD

INCLUDEPATH +=                                  \
    $$SRCDIR                                    \
    $$PWD/OpenRGB                               \
    $$PWD/OpenRGB/RGBController                 \
    $$PWD/OpenRGB/dependencies/json

HEADERS +=                                      \
    $$SRCDIR/EffectCore.h                       \
    $$SRCDIR/EffectEngine.h                     \
    $$SRCDIR/ExtraEffectsPlugin.h               \
    $$SRCDIR/ExtraEffectsWidget.h

SOURCES +=                                      \
    $$SRCDIR/Effects.cpp                        \
    $$SRCDIR/EffectEngine.cpp                   \
    $$SRCDIR/ExtraEffectsPlugin.cpp             \
    $$SRCDIR/ExtraEffectsWidget.cpp

win32 {
    DEFINES         += NOMINMAX _USE_MATH_DEFINES WIN32_LEAN_AND_MEAN
    win32-msvc*: QMAKE_CXXFLAGS += /utf-8 /permissive-
}

unix:!macx {
    target.path = $$(HOME)/.config/OpenRGB/plugins
    INSTALLS   += target
}
