#!/usr/bin/env bash
set -euo pipefail
source /etc/os-release
case "$ID" in
  arch)
    pacman -S --needed --noconfirm \
      meson ninja pkgconf glib2-devel wayland-protocols gtk-layer-shell gtkmm3 \
      fmt spdlog jsoncpp libxkbcommon libdbusmenu-gtk3 libpulse fftw playerctl \
      libnl libinput libevdev libpipewire libwireplumber libmpdclient upower \
      dbus sway ttf-dejavu
    ;;
  debian)
    export DEBIAN_FRONTEND=noninteractive
    apt-get install -y --no-install-recommends \
      build-essential meson ninja-build pkg-config libglib2.0-dev libglib2.0-bin \
      libwayland-dev wayland-protocols libgtk-layer-shell-dev libgtkmm-3.0-dev \
      libfmt-dev libspdlog-dev libjsoncpp-dev libxkbregistry-dev libdbusmenu-gtk3-dev \
      libpulse-dev libfftw3-dev libplayerctl-dev libnl-3-dev libnl-genl-3-dev \
      libinput-dev libevdev-dev libudev-dev libsystemd-dev libpipewire-0.3-dev \
      libwireplumber-0.5-dev libmpdclient-dev libupower-glib-dev \
      dbus-daemon sway fonts-dejavu-core
    ;;
  *) exit 1 ;;
esac
