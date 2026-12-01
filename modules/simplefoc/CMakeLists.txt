# Copyright (c) 2026 Cody Gu <gujiaqi@iscas.ac.cn>
#
# SPDX-License-Identifier: Apache-2.0

if(NOT DEFINED SIMPLEFOC_UPSTREAM_DIR)
  get_filename_component(
    SIMPLEFOC_UPSTREAM_DIR "${ZEPHYR_BASE}/../modules/lib/simplefoc"
    ABSOLUTE
  )
endif()

if(NOT EXISTS "${SIMPLEFOC_UPSTREAM_DIR}/src/BLDCMotor.cpp")
  message(FATAL_ERROR
    "SimpleFOC upstream source not found at ${SIMPLEFOC_UPSTREAM_DIR}. "
    "Run 'west update simplefoc' from the workspace root."
  )
endif()

if(CONFIG_SIMPLEFOC)
  zephyr_library()

  zephyr_library_sources(
    ${SIMPLEFOC_UPSTREAM_DIR}/src/BLDCMotor.cpp
    ${SIMPLEFOC_UPSTREAM_DIR}/src/common/foc_utils.cpp
    ${SIMPLEFOC_UPSTREAM_DIR}/src/common/pid.cpp
    ${SIMPLEFOC_UPSTREAM_DIR}/src/common/lowpass_filter.cpp
    ${SIMPLEFOC_UPSTREAM_DIR}/src/common/base_classes/Sensor.cpp
    ${SIMPLEFOC_UPSTREAM_DIR}/src/common/base_classes/FOCMotor.cpp
    ${SIMPLEFOC_UPSTREAM_DIR}/src/common/base_classes/CurrentSense.cpp
    port/arduino_compat.cpp
    port/zephyr_bldc_driver3pwm.cpp
    port/zephyr_as5600_sensor.cpp
  )

  zephyr_library_include_directories(
    ${SIMPLEFOC_UPSTREAM_DIR}/src
    ${SIMPLEFOC_UPSTREAM_DIR}/src/common
    ${SIMPLEFOC_UPSTREAM_DIR}/src/common/base_classes
    ${SIMPLEFOC_UPSTREAM_DIR}/src/communication
    port
  )

  # SimpleFOC upstream uses double literals in several float expressions.
  zephyr_library_compile_options(
    -Wno-double-promotion
    -Wno-narrowing
    -Wno-unused-variable
  )
  zephyr_library_compile_definitions(SIMPLEFOC_DISABLE_DEBUG)
endif()
