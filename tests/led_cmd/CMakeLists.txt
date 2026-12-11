# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(test_led_cmd)

# Módulo bajo prueba (el mismo archivo que usa el firmware)
set(APP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

target_include_directories(app PRIVATE ${APP_SRC})
target_sources(app PRIVATE
  src/test_led_cmd.c
  ${APP_SRC}/led_cmd.c
  ${APP_SRC}/rgb_led.c
)
