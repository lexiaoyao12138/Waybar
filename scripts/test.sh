#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build artifacts
python3 tests/right_order.py
python3 tests/deploy.py
c++ -std=c++20 -O2 -I include tests/spectrum.cpp src/util/output_spectrum.cpp src/modules/mpris/spectrum.cpp $(pkg-config --cflags --libs gtkmm-3.0 libpulse-mainloop-glib fftw3f) -o build/test-spectrum
build/test-spectrum
c++ -std=c++20 -O2 -I include tests/metrics.cpp -lfmt -o build/test-metrics
build/test-metrics
c++ -std=c++20 -O2 -I include tests/optical.cpp src/util/ink_label.cpp $(pkg-config --cflags --libs gtkmm-3.0 jsoncpp) -o build/test-optical
c++ -std=c++20 -O2 -I include tests/rate_slot.cpp src/util/ink_label.cpp $(pkg-config --cflags --libs gtkmm-3.0) -o build/test-rate-slot
c++ -std=c++20 -O2 -I include tests/weather_center.cpp src/util/ink_label.cpp $(pkg-config --cflags --libs gtkmm-3.0) -o build/test-weather-center
c++ -std=c++20 -O2 -I include tests/nerd_icon.cpp src/util/nerd_icon.cpp $(pkg-config --cflags --libs gtkmm-3.0 pangocairo harfbuzz) -o build/test-nerd-icon
GDK_BACKEND=wayland build/test-nerd-icon
for scale in 1 2; do
  GDK_BACKEND=wayland GDK_SCALE="$scale" build/test-weather-center > "artifacts/weather-center-${scale}x.txt"
  cat "artifacts/weather-center-${scale}x.txt"
  GDK_BACKEND=wayland GDK_SCALE="$scale" build/test-rate-slot > "artifacts/rate-slot-${scale}x.txt"
  cat "artifacts/rate-slot-${scale}x.txt"
  GDK_BACKEND=wayland GDK_SCALE="$scale" build/test-optical > "artifacts/optical-${scale}x.txt"
  cat "artifacts/optical-${scale}x.txt"
done
