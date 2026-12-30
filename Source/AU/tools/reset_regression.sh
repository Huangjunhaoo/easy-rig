#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Use an already built matching NAM archive. This script never builds a plug-in.
set -eu
src="$(cd "$(dirname "$0")/.." && pwd)"
build="${1:-$src/../build}"
if [ ! -f "$build/librig_nam.a" ] && [ "$#" -eq 0 ]; then
    build="$src/../../build"
fi
build="$(cd "$build" && pwd)"
dest="$build/reset-tests"
archive="$build/librig_nam.a"
nam="$src/third_party/NeuralAmpModelerCore"
test -f "$archive"
mkdir -p "$dest"
cd "$dest"
export TMPDIR="$PWD" CLANG_MODULE_CACHE_PATH="$PWD"/modules
# A one-cell recurrent fixture with zero steady-state output, at a fixed rate.
cat > reset-fixture.nam <<'JSON'
{"version":"0.7.0","architecture":"LSTM","sample_rate":48000,"metadata":{"name":"ECAmp reset fixture"},"config":{"input_size":1,"hidden_size":1,"num_layers":1},"weights":[0,0,0,0,1.2,0.15,0,0,1,0.7,0,1,0,0,0.85,0]}
JSON
clang++ -O3 -DNDEBUG -std=gnu++20 -arch arm64 -mmacosx-version-min=15.6 -DNAM_SAMPLE_FLOAT -DNAM_ENABLE_A2_FAST \
    -I"$src/src" -I"$nam" -I"$nam/Dependencies/eigen" -I"$nam/Dependencies/nlohmann" \
    -I"$nam/Dependencies/AudioDSPTools/dsp" "$src/tools/reset_regression.cpp" "$src/src/Engine.cpp" \
    -Wl,-force_load,"$archive" -framework Accelerate -o reset_regression
./reset_regression "$src/Factory/ECAmp Studio Clean.nam" "$src/Factory/ECAmp Compact Cab.wav" "$PWD/reset-fixture.nam" > reset_regression.log
cat reset_regression.log
