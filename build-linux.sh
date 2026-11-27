#!/usr/bin/env bash
# Build libOpenRGBExtraEffectsPlugin.so and install it to ~/.config/OpenRGB/plugins
# Needs: git, a C++17 compiler, Qt 6 dev packages (Debian/Ubuntu: qt6-base-dev qt6-base-dev-tools)
set -euo pipefail
cd "$(dirname "$0")"

if [ ! -f OpenRGB/OpenRGBPluginInterface.h ]; then
    git clone --depth 1 --branch release_1.1 https://github.com/CalcProgrammer1/OpenRGB.git OpenRGB
fi

QMAKE="${QMAKE:-$(command -v qmake6 || echo /usr/lib/qt6/bin/qmake)}"
mkdir -p build && cd build
"$QMAKE" ../OpenRGBExtraEffectsPlugin.pro
make -j"$(nproc)"

mkdir -p "$HOME/.config/OpenRGB/plugins"
cp libOpenRGBExtraEffectsPlugin.so "$HOME/.config/OpenRGB/plugins/"
echo "Installed to $HOME/.config/OpenRGB/plugins/ - restart OpenRGB."
