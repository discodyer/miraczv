#!/bin/sh

# Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
#
# SPDX-License-Identifier: Apache-2.0

set -eu

BUILD_DIR=${1:-"$(west topdir)/build/simplefoc/ram"}
ELF="$BUILD_DIR/zephyr/zephyr.elf"

if [ ! -f "$ELF" ]; then
	echo "RAM ELF not found: $ELF" >&2
	echo "Run apps/simplefoc/scripts/build-matrix.sh first." >&2
	exit 1
fi

entry=$(readelf -h "$ELF" | awk '/Entry point address:/ { print $4 }')
if [ -z "$entry" ]; then
	echo "Could not determine RAM image entry point" >&2
	exit 1
fi

echo "Flashing RAM image and resuming at $entry"
west flash -d "$BUILD_DIR" --cmd-post-verify="resume $entry"
