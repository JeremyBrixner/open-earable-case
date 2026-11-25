#!/bin/bash
# Compile and package only. This script never connects to hardware.
set -euo pipefail
cd "$(dirname "$0")"
project_dir="$PWD"
toolchain_dir=/opt/nordic/ncs/toolchains/0c0f19d91c
ncs_zephyr=/opt/nordic/ncs/v3.3.3/zephyr
ncs_nrf=/opt/nordic/ncs/v3.3.3/nrf

# Sysbuild configures child images before it imports their cache variables.
# In a restricted workspace that makes Zephyr fall back to a cache below its
# read-only installation. A lightweight symlink view keeps all SDK sources at
# their original location while giving every child image a local .cache.
zephyr_view="$project_dir/.zephyr_base"
mkdir -p "$zephyr_view/.cache"
for entry in "$ncs_zephyr"/*; do
  name="${entry##*/}"
  [ -e "$zephyr_view/$name" ] || ln -s "$entry" "$zephyr_view/$name"
done
[ -e "$zephyr_view/.git" ] || ln -s "$ncs_zephyr/.git" "$zephyr_view/.git"

nrf_view="$project_dir/nrf_module_view"
for entry in "$ncs_nrf"/*; do
  name="${entry##*/}"
  case "$name" in
    CMakeLists.txt|zephyr) continue ;;
  esac
  [ -e "$nrf_view/$name" ] || ln -s "$entry" "$nrf_view/$name"
done
[ -e "$nrf_view/.git" ] || ln -s "$ncs_nrf/.git" "$nrf_view/.git"
mkdir -p "$nrf_view/zephyr"
for entry in "$ncs_nrf/zephyr"/*; do
  name="${entry##*/}"
  [ "$name" = module.yml ] && continue
  [ -e "$nrf_view/zephyr/$name" ] || ln -s "$entry" "$nrf_view/zephyr/$name"
done
module_paths="$(cd /opt/nordic/ncs/v3.3.3 && "$toolchain_dir/bin/west" list -f '{abspath}' | sed "s|^$ncs_nrf$|$nrf_view|" | paste -sd ';' -)"
export PATH="$toolchain_dir/opt/python@3.12/bin:$toolchain_dir/bin:$PATH"
export ZEPHYR_BASE="$zephyr_view"
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr
export ZEPHYR_SDK_INSTALL_DIR="$toolchain_dir/opt/zephyr-sdk"
export CCACHE_DIR="$project_dir/.ccache"
export CCACHE_TEMPDIR="$CCACHE_DIR/tmp"
mkdir -p "$CCACHE_TEMPDIR" "$project_dir/.cache"

if [ -d "$project_dir/build" ]; then
  find "$project_dir/build" -depth -delete
fi
"$toolchain_dir/bin/cmake" -GNinja \
  -S "$zephyr_view/share/sysbuild" \
  -B "$project_dir/build" \
  "-DAPP_DIR=$project_dir" \
  -DBOARD=raytac_mdbt53_db_40/nrf5340/cpuapp \
  "-DZephyr_DIR=$zephyr_view/share/zephyr-package/cmake" \
  "-DZEPHYR_MODULES=$module_paths" \
  -DBUILD_VERSION=v4.3.99-ncs3 \
  "-DUSER_CACHE_DIR=$project_dir/.cache" \
  "-DWEST_PYTHON=$toolchain_dir/opt/python@3.12/bin/python3.12"
"$toolchain_dir/bin/cmake" --build "$project_dir/build" --parallel 4
