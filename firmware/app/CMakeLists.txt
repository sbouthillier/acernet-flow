# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20.0)

# Le board acer_core (module ESP32-S3 + SX1262) est fourni par le dépôt
# acernet-core, ajouté ici comme module Zephyr externe. Par défaut on le
# cherche à côté de ce dépôt (même disposition sur l'hôte et dans le
# Dev Container) ; sinon : west build ... -- -DACERNET_CORE_DIR=/chemin/Firmware
if(NOT DEFINED ACERNET_CORE_DIR)
  if(DEFINED ENV{ACERNET_CORE_DIR})
    set(ACERNET_CORE_DIR $ENV{ACERNET_CORE_DIR})
  else()
    get_filename_component(ACERNET_CORE_DIR
      ${CMAKE_CURRENT_LIST_DIR}/../../../acernet-core/Firmware ABSOLUTE)
  endif()
endif()
if(NOT EXISTS ${ACERNET_CORE_DIR}/zephyr/module.yml)
  message(FATAL_ERROR "Module acernet-core introuvable : ${ACERNET_CORE_DIR}\n"
                      "Définir ACERNET_CORE_DIR vers acernet-core/Firmware")
endif()
set(ACERNET_CORE_DIR ${ACERNET_CORE_DIR} CACHE PATH "Dossier Firmware du dépôt acernet-core")
list(APPEND ZEPHYR_EXTRA_MODULES ${ACERNET_CORE_DIR})

# Le protocole LoRa vient du dépôt voisin acernet-protocol, de la même façon.
# Autre emplacement : ACERNET_PROTOCOL_DIR (env ou -D)
if(NOT DEFINED ACERNET_PROTOCOL_DIR)
  if(DEFINED ENV{ACERNET_PROTOCOL_DIR})
    set(ACERNET_PROTOCOL_DIR $ENV{ACERNET_PROTOCOL_DIR})
  else()
    get_filename_component(ACERNET_PROTOCOL_DIR
      ${CMAKE_CURRENT_LIST_DIR}/../../../acernet-protocol ABSOLUTE)
  endif()
endif()
if(NOT EXISTS ${ACERNET_PROTOCOL_DIR}/zephyr/module.yml)
  message(FATAL_ERROR "Module acernet-protocol introuvable : ${ACERNET_PROTOCOL_DIR}\n"
                      "Définir ACERNET_PROTOCOL_DIR vers le dépôt acernet-protocol")
endif()
set(ACERNET_PROTOCOL_DIR ${ACERNET_PROTOCOL_DIR} CACHE PATH "Dépôt acernet-protocol")
list(APPEND ZEPHYR_EXTRA_MODULES ${ACERNET_PROTOCOL_DIR})

# Board par défaut : AcerCore, avec l'overlay AcerFlow de app/boards/
set(BOARD acer_core/esp32s3/procpu CACHE STRING "")

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(acer_flow_app)

target_sources(app PRIVATE
  src/main.c
  src/led.c
  src/button.c
  src/vext.c
  src/battery.c
  src/temperature.c
  src/sonar.c
  src/tank.c
  src/params.c
  src/report.c
  src/uplink.c
  src/lora_node.c
  src/measure.c
  src/shell_cmds.c
)
