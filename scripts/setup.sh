#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p deps
patch_file="$PWD/scripts/console.patch"

checkout() {
  local url=$1 path=$2 rev=$3
  if [[ ! -d $path/.git ]]; then
    git init -q "$path"
    git -C "$path" remote add origin "$url"
  fi
  if ! git -C "$path" cat-file -e "$rev^{commit}" 2>/dev/null; then
    git -C "$path" fetch --depth=1 origin "$rev"
  fi
  git -C "$path" checkout -q --detach "$rev"
}

checkout https://github.com/m5stack/M5GFX.git deps/M5GFX 7b6f7d104c910a924e679af249334c17f8d132c3
checkout https://github.com/m5stack/M5Unified.git deps/M5Unified 9aac9ffe76ad186583d9a155dc45bb98e551976c
checkout https://github.com/picoruby/R2P2-ESP32.git deps/R2P2-ESP32 1582232fef5d432fb05840335eb8784d42bd5a58
cd deps/R2P2-ESP32
git submodule update --init --depth=1
cd components/picoruby-esp32/picoruby
# Only Mbed TLS is needed from the Pico SDK.
git submodule update --init --recursive --depth=1 --jobs 6 -- mrbgems ':!mrbgems/picoruby-r2p2'
git submodule update --init --depth=1 mrbgems/picoruby-r2p2/lib/pico-sdk
git -C mrbgems/picoruby-r2p2/lib/pico-sdk submodule update --init --depth=1 lib/mbedtls

# The cross build creates a host mrbc before compiling main_task.rb.
mkdir -p bin
if [[ ! -e bin/mrbc && ! -L bin/mrbc ]]; then
  ln -s ../build/mrbc/default/bin/mrbc bin/mrbc
fi

if ! git apply --reverse --check "$patch_file" 2>/dev/null; then
  git apply "$patch_file"
fi
