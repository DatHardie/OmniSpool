# Reader firmware: firmware/images or arduino-cli
set(_fw_src ${CMAKE_CURRENT_SOURCE_DIR}/firmware)
set(_fw_images ${_fw_src}/images)
set(_fw_dir ${CMAKE_BINARY_DIR}/firmware-build/ship)
file(GLOB _fw_inputs
    ${_fw_src}/OmniSpool/*
    ${_fw_src}/libraries/OmniSpoolProtocol/src/*
    ${_fw_src}/libraries/OmniSpoolReaders/src/*)
# Display boards: LVGL beside its lv_conf.h
set(_fw_display_ids esp32s3_lcdwiki_es3c40p)
file(GLOB_RECURSE _fw_display_inputs
    ${_fw_src}/libraries/OmniSpoolDevice/src/*
    ${_fw_src}/libraries/OmniSpoolDevice/extras/*)
set(_fw_lvgl)
# id (chip or board), FQBN; ESP32: UART0 plus USB-Serial/JTAG
# RP2040/RP2350: one build per chip, also for the W boards
# avr: Uno and Nano share one image
# Maker boards: one image per board; Due: Programming Port
set(_fw_targets
    esp8266_d1mini esp8266:esp8266:d1_mini
    esp32 esp32:esp32:esp32
    esp32s2 esp32:esp32:esp32s2:CDCOnBoot=default
    esp32s3 esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default
    esp32c3 esp32:esp32:esp32c3:CDCOnBoot=default
    esp32c5 esp32:esp32:esp32c5:CDCOnBoot=default
    esp32c6 esp32:esp32:esp32c6:CDCOnBoot=default
    esp32h2 esp32:esp32:esp32h2:CDCOnBoot=default
    esp32p4 esp32:esp32:esp32p4:USBMode=hwcdc,CDCOnBoot=default
    esp32s31 esp32:esp32:esp32s31:USBMode=hwcdc,CDCOnBoot=default
    # Display boards: own image, own FW_VERSION_<ID>
    esp32s3_lcdwiki_es3c40p esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,PSRAM=opi,FlashSize=16M,FlashMode=qio,PartitionScheme=app3M_fat9M_16MB+OMNISPOOL_BOARD_ES3C40P
    rp2040 rp2040:rp2040:rpipico
    rp2350 rp2040:rp2040:rpipico2
    avr arduino:avr:uno
    atmega2560 arduino:avr:mega
    atmega32u4 arduino:avr:leonardo
    atmega4809 arduino:megaavr:nona4809
    ra4m1 arduino:renesas_uno:minima
    ra4m1_wifi arduino:renesas_uno:unor4wifi
    samd21_feather_m0 adafruit:samd:adafruit_feather_m0_express
    samd21_qtpy_m0 adafruit:samd:adafruit_qtpy_m0
    samd21_xiao Seeeduino:samd:seeed_XIAO_m0
    samd21_mkrwifi1010 arduino:samd:mkrwifi1010
    samd21_nano33iot arduino:samd:nano_33_iot
    samd51_feather_m4 adafruit:samd:adafruit_feather_m4
    samd51_itsybitsy_m4 adafruit:samd:adafruit_itsybitsy_m4
    samd51_metro_m4 adafruit:samd:adafruit_metro_m4
    nrf52840_feather adafruit:nrf52:feather52840
    nrf52840_xiao Seeeduino:nrf52:xiaonRF52840
    sam3x8e arduino:sam:arduino_due_x_dbg
    stm32f401_blackpill STMicroelectronics:stm32:GenF4:pnum=BLACKPILL_F401CC,usb=CDCgen
    stm32f411_blackpill STMicroelectronics:stm32:GenF4:pnum=BLACKPILL_F411CE,usb=CDCgen
    # Toolhead boards: generic chip entry plus board define
    stm32g0b1_fysetc_h36_v13 STMicroelectronics:stm32:GenG0:pnum=GENERIC_G0B1CBTX,usb=CDCgen+OMNISPOOL_BOARD_H36_V13
    stm32g0b1_btt_sb2209 STMicroelectronics:stm32:GenG0:pnum=GENERIC_G0B1CBTX,usb=CDCgen+OMNISPOOL_BOARD_SB2209
    stm32g0b1_btt_sb2240 STMicroelectronics:stm32:GenG0:pnum=GENERIC_G0B1CBTX,usb=CDCgen+OMNISPOOL_BOARD_SB2240
    stm32g0b1_btt_ebb36_v1 STMicroelectronics:stm32:GenG0:pnum=GENERIC_G0B1CBTX,usb=CDCgen+OMNISPOOL_BOARD_EBB36_V1
    stm32g0b1_btt_ebb42_v1 STMicroelectronics:stm32:GenG0:pnum=GENERIC_G0B1CBTX,usb=CDCgen+OMNISPOOL_BOARD_EBB42_V1
    stm32g0b1_btt_ebb36_gen2 STMicroelectronics:stm32:GenG0:pnum=GENERIC_G0B1CBTX,usb=CDCgen+OMNISPOOL_BOARD_EBB36_GEN2
    stm32g0b1_btt_ebb42_gen2 STMicroelectronics:stm32:GenG0:pnum=GENERIC_G0B1CBTX,usb=CDCgen+OMNISPOOL_BOARD_EBB42_GEN2
    stm32g0b1_ldo_nitehawk_sb_v2 STMicroelectronics:stm32:GenG0:pnum=GENERIC_G0B1CBTX,usb=CDCgen+OMNISPOOL_BOARD_NITEHAWK_SB_V2
    stm32g431_fysetc_h36_v2 STMicroelectronics:stm32:GenG4:pnum=GENERIC_G431CBTX,usb=CDCgen+OMNISPOOL_BOARD_H36_V2
    stm32h723_btt_ebb_pro STMicroelectronics:stm32:GenH7:pnum=GENERIC_H723VGTX,usb=CDCgen,xusb=HSFS+OMNISPOOL_BOARD_EBB_PRO
    rp2040_mellow_sb2040_v3 rp2040:rp2040:generic+OMNISPOOL_BOARD_SB2040_V3
    rp2040_mellow_sb2040_v1 rp2040:rp2040:generic+OMNISPOOL_BOARD_SB2040_V1
    rp2040_mellow_sht36_v3 rp2040:rp2040:generic+OMNISPOOL_BOARD_SHT36_V3
    rp2040_ldo_nitehawk_sb_v1 rp2040:rp2040:generic+OMNISPOOL_BOARD_NITEHAWK_SB_V1
    rp2040_btt_sb2209_usb rp2040:rp2040:generic+OMNISPOOL_BOARD_SB2209_USB
    rp2040_mks_thr rp2040:rp2040:generic+OMNISPOOL_BOARD_MKS_THR)
# Not redistributable here: Renesas FSP, ST SLA0044
set(_fw_no_image "^(ra4m1|stm32)")
set(_fw_stamps)
set(_fw_skipped)
set(_fw_ids)
set(_fw_missing)
if(OMNISPOOL_BUILD_FIRMWARE)
    find_program(OMNISPOOL_ARDUINO_CLI arduino-cli)
    if(OMNISPOOL_ARDUINO_CLI)
        execute_process(COMMAND ${OMNISPOOL_ARDUINO_CLI} core list
                        OUTPUT_VARIABLE _fw_cores ERROR_QUIET)
    else()
        message(STATUS "OmniSpool: no arduino-cli - the reader firmware is not built")
    endif()
endif()
# Versions: general, and boards with own count
file(STRINGS ${_fw_src}/OmniSpool/OmniSpool.ino _fw_version REGEX "FW_VERSION = [0-9]+")
string(REGEX REPLACE ".*FW_VERSION = ([0-9]+).*" "\\1" _fw_version "${_fw_version}")
file(STRINGS ${_fw_src}/OmniSpool/OmniSpool.ino _fw_own REGEX "^#define FW_VERSION_[A-Z0-9_]+ +[0-9]+")
list(LENGTH _fw_targets _fw_count)
math(EXPR _fw_last "${_fw_count} - 1")
foreach(_i RANGE 0 ${_fw_last} 2)
    math(EXPR _j "${_i} + 1")
    list(GET _fw_targets ${_i} _id)
    list(GET _fw_targets ${_j} _fqbn)
    if(NOT _id MATCHES "${_fw_no_image}")
        list(APPEND _fw_ids ${_id})
    endif()
    string(REGEX MATCH "^[^:]+:[^:]+" _core "${_fqbn}")
    if(NOT "\n${_fw_cores}" MATCHES "\n${_core} ")
        list(APPEND _fw_skipped ${_id})
        continue()
    endif()
    set(_extra)
    set(_inputs ${_fw_inputs})
    if(_id IN_LIST _fw_display_ids)
        if(NOT _fw_lvgl)
            include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/download.cmake)
            omnispool_fetch_library(_fw_lvgl lvgl-9.6.1
                https://github.com/lvgl/lvgl/archive/refs/tags/v9.6.1.tar.gz
                5ceff62b9d773b9c7b6e4f5ff062433c38283a5cc902ebff31dcc8ff19d9d7b8)
        endif()
        if(NOT _fw_lvgl)
            list(APPEND _fw_skipped ${_id}) # shipped image instead
            continue()
        endif()
        configure_file(${_fw_src}/libraries/OmniSpoolDevice/extras/lv_conf.h
                       ${_fw_lvgl}/lv_conf.h COPYONLY)
        set(_extra -DEXTRA_LIBRARIES=${_fw_lvgl})
        list(APPEND _inputs ${_fw_display_inputs})
    endif()
    set(_stamp ${CMAKE_BINARY_DIR}/firmware-build/${_id}.stamp)
    add_custom_command(OUTPUT ${_stamp}
        COMMAND ${CMAKE_COMMAND}
                -DARDUINO_CLI=${OMNISPOOL_ARDUINO_CLI}
                ${_extra}
                -DSOURCE_DIR=${_fw_src}
                -DWORK_DIR=${CMAKE_BINARY_DIR}/firmware-build
                -DOUT_DIR=${_fw_dir}
                -DFW_ID=${_id}
                -DFQBN=${_fqbn}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/build_firmware.cmake
        DEPENDS ${_inputs} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/build_firmware.cmake
        COMMENT "Building the reader firmware (${_id})"
        VERBATIM
    )
    list(APPEND _fw_stamps ${_stamp})
    # Own count: renew just this image
    string(TOUPPER "${_id}" _key)
    if(";${_fw_own}" MATCHES ";#define FW_VERSION_${_key} +[0-9]+")
        add_custom_target(update_firmware_image_${_id}
            COMMAND ${CMAKE_COMMAND} -DIDS=${_id} -DONLY=ON -DFW_DIR=${_fw_dir}
                    -DIMAGES_DIR=${_fw_images}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/update_firmware_images.cmake
            DEPENDS ${_stamp}
            COMMENT "Renewing firmware/images for ${_id}"
            VERBATIM
        )
    endif()
endforeach()

# Images older than the sources?
set(_fw_old)
foreach(_id ${_fw_skipped})
    if(_id MATCHES "${_fw_no_image}")
        list(APPEND _fw_missing ${_id})
        continue()
    endif()
    set(_json)
    if(EXISTS ${_fw_images}/OmniSpool-${_id}.json)
        file(READ ${_fw_images}/OmniSpool-${_id}.json _json)
    endif()
    set(_want ${_fw_version})
    string(TOUPPER "${_id}" _key)
    if(";${_fw_own}" MATCHES ";#define FW_VERSION_${_key} +([0-9]+)")
        set(_want ${CMAKE_MATCH_1})
    endif()
    if(NOT _json MATCHES "\"fw\":${_want},")
        list(APPEND _fw_old "${_id} v${_want}")
    endif()
endforeach()
if(_fw_old)
    list(JOIN _fw_old ", " _fw_old)
    message(WARNING "OmniSpool: firmware/images lacks the current firmware: ${_fw_old}. "
                    "-DOMNISPOOL_BUILD_FIRMWARE=ON builds it with arduino-cli, the target "
                    "update_firmware_images (or update_firmware_image_<id>) renews firmware/images.")
endif()

set(_fw_built)
if(_fw_stamps)
    add_custom_target(omnispool_firmware ALL DEPENDS ${_fw_stamps})
    add_dependencies(OmniSpool omnispool_firmware)
    set(_fw_built COMMAND ${CMAKE_COMMAND} -E copy_directory ${_fw_dir} $<TARGET_FILE_DIR:OmniSpool>/firmware)
    string(REPLACE ";" "," _fw_ids "${_fw_ids}")
    add_custom_target(update_firmware_images
        COMMAND ${CMAKE_COMMAND} -DIDS=${_fw_ids} -DFW_DIR=${_fw_dir} -DIMAGES_DIR=${_fw_images}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/update_firmware_images.cmake
        DEPENDS ${_fw_stamps}
        COMMENT "Renewing firmware/images"
        VERBATIM
    )
    message(STATUS "OmniSpool: reader firmware is built with ${OMNISPOOL_ARDUINO_CLI}")
endif()
if(_fw_skipped)
    message(STATUS "OmniSpool: reader firmware v${_fw_version} from firmware/images "
                   "(board images: own count)")
endif()
if(_fw_missing)
    message(STATUS "OmniSpool: not in firmware/images, built only with -DOMNISPOOL_BUILD_FIRMWARE=ON "
                   "and the Arduino core: ${_fw_missing}")
endif()
# Every build, not only on relink; no stale firmware
add_custom_target(omnispool_firmware_copy ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory ${_fw_dir}
    COMMAND ${CMAKE_COMMAND} -E remove_directory $<TARGET_FILE_DIR:OmniSpool>/firmware
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${_fw_images} $<TARGET_FILE_DIR:OmniSpool>/firmware
    ${_fw_built}
    VERBATIM
)
add_dependencies(omnispool_firmware_copy OmniSpool)
