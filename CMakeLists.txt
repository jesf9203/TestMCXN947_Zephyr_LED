# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(dual_button_led)

target_sources(app PRIVATE
  src/main.c
  src/led_cmd.c
  src/rgb_led.c
  src/tsi_clock.c
)
