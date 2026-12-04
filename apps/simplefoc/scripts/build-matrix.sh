#!/bin/sh

# Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
#
# SPDX-License-Identifier: Apache-2.0

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
APP_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
WS_ROOT=$(west topdir)
BUILD_ROOT=${BUILD_ROOT:-"$WS_ROOT/build/simplefoc"}

export ZEPHYR_EXTRA_MODULES="${ZEPHYR_EXTRA_MODULES:-$WS_ROOT/hpm-zephyr}"
if [ -z "${HPM_SDK_BASE:-}" ] && [ -d "$WS_ROOT/modules/hal/hpmicro/hpm_sdk" ]; then
	export HPM_SDK_BASE="$WS_ROOT/modules/hal/hpmicro/hpm_sdk"
fi

mkdir -p "$BUILD_ROOT"

build() {
	name=$1
	shift

	printf '\n=== %s ===\n' "$name"
	if [ "$#" -eq 0 ]; then
		west build -p always -b hpm5300evk/hpm5361 "$APP_DIR" -d "$BUILD_ROOT/$name"
	else
		west build -p always -b hpm5300evk/hpm5361 "$APP_DIR" -d "$BUILD_ROOT/$name" -- "$@"
	fi
}

build default
build bringup -DEXTRA_CONF_FILE="$APP_DIR/prj_bringup.conf"
build motor-safety -DEXTRA_CONF_FILE="$APP_DIR/prj_motor_safety.conf"
build ram -DEXTRA_CONF_FILE="$APP_DIR/prj_ram.conf"
build knob -DEXTRA_CONF_FILE="$APP_DIR/prj_knob.conf"

printf '\nAll build profiles completed in %s\n' "$BUILD_ROOT"
