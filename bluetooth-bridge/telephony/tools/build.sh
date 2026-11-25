#!/usr/bin/env bash
set -euo pipefail
BRIDGE_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BRIDGE_SDK="${1:-/opt/nordic/ncs/v3.3.3}"
BRIDGE_TOOLCHAIN="${2:-/opt/nordic/ncs/toolchains/0c0f19d91c}"
BRIDGE_BUILD="${3:-/private/tmp/oe-cybt-call-build}"
export PATH="$BRIDGE_TOOLCHAIN/bin:$BRIDGE_TOOLCHAIN/opt/bin:$PATH"
export ZEPHYR_BASE="$BRIDGE_SDK/zephyr"
export ZEPHYR_SDK_INSTALL_DIR="$BRIDGE_TOOLCHAIN/opt/zephyr-sdk"
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr
cd "$BRIDGE_SDK"
west build -b nrf5340dk/nrf5340/cpuapp --sysbuild -d "$BRIDGE_BUILD" "$BRIDGE_ROOT/firmware/nrf"
