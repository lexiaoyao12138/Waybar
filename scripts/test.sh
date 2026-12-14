#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build artifacts
python3 tests/deploy.py
c++ -std=c++20 -O2 -I upstream/include tests/spectrum.cpp upstream/src/util/output_spectrum.cpp upstream/src/modules/mpris/spectrum.cpp $(pkg-config --cflags --libs gtkmm-3.0 libpulse-mainloop-glib fftw3f) -o build/test-spectrum
build/test-spectrum
c++ -std=c++20 -O2 -I upstream/include tests/metrics.cpp -lfmt -o build/test-metrics
build/test-metrics
c++ -std=c++20 -O2 -I upstream/include tests/optical.cpp upstream/src/util/ink_label.cpp $(pkg-config --cflags --libs gtkmm-3.0 jsoncpp) -o build/test-optical
c++ -std=c++20 -O2 -I upstream/include tests/rate_slot.cpp upstream/src/util/ink_label.cpp $(pkg-config --cflags --libs gtkmm-3.0) -o build/test-rate-slot
c++ -std=c++20 -O2 -I upstream/include tests/weather_center.cpp upstream/src/util/ink_label.cpp $(pkg-config --cflags --libs gtkmm-3.0) -o build/test-weather-center
for scale in 1 2; do
  GDK_BACKEND=wayland GDK_SCALE="$scale" build/test-weather-center > "artifacts/weather-center-${scale}x.txt"
  cat "artifacts/weather-center-${scale}x.txt"
  GDK_BACKEND=wayland GDK_SCALE="$scale" build/test-rate-slot > "artifacts/rate-slot-${scale}x.txt"
  cat "artifacts/rate-slot-${scale}x.txt"
  GDK_BACKEND=wayland GDK_SCALE="$scale" build/test-optical > "artifacts/optical-${scale}x.txt"
  cat "artifacts/optical-${scale}x.txt"
done
