#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT_DIR="$PWD"
if [[ -d .deps/usr ]]; then
  export PATH="$ROOT_DIR/.deps/usr/bin:$PATH"
  export PKG_CONFIG_PATH="$ROOT_DIR/.deps/usr/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
  export PYTHONPATH="$ROOT_DIR/.deps/usr/share/glib-2.0${PYTHONPATH:+:$PYTHONPATH}"
fi
MESON_ARGS=()
[[ ! -f build/build.ninja ]] || MESON_ARGS+=(--reconfigure)
meson setup build upstream "${MESON_ARGS[@]}" -Dman-pages=disabled -Dtests=disabled -Dcava=disabled -Dgps=disabled -Dniri=true -Dmpris=enabled -Dmpris-spectrum=enabled
ninja -C build -j"${BUILD_JOBS:-4}"
