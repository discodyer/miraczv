# Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
#
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

set(MIRACZV_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(SIMPLEFOC_MODULE_DIR ${MIRACZV_ROOT}/modules/simplefoc)
get_filename_component(SIMPLEFOC_UPSTREAM_DIR
  "${MIRACZV_ROOT}/../modules/lib/simplefoc" ABSOLUTE
)

list(APPEND ZEPHYR_EXTRA_MODULES
  ${MIRACZV_ROOT}/module
  ${SIMPLEFOC_MODULE_DIR}
)

list(APPEND DTS_ROOT
  ${MIRACZV_ROOT}/module
)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(miraczv_simplefoc)

zephyr_include_directories(
  ${SIMPLEFOC_UPSTREAM_DIR}/src
  ${SIMPLEFOC_UPSTREAM_DIR}/src/common
  ${SIMPLEFOC_UPSTREAM_DIR}/src/common/base_classes
  ${SIMPLEFOC_MODULE_DIR}/port
)

target_sources(app PRIVATE src/main.cpp)
