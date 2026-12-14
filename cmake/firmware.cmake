# Reader firmware next to the app (arduino-cli)
find_program(OMNISPOOL_ARDUINO_CLI arduino-cli)
if(NOT OMNISPOOL_ARDUINO_CLI)
    message(STATUS "OmniSpool: no arduino-cli - no firmware is shipped, flashing asks for a file")
    return()
endif()

set(_fw_src ${CMAKE_CURRENT_SOURCE_DIR}/firmware)
set(_fw_dir ${CMAKE_BINARY_DIR}/firmware-build/ship)
file(GLOB _fw_inputs
    ${_fw_src}/OmniSpool/*
    ${_fw_src}/libraries/OmniSpoolProtocol/src/*
    ${_fw_src}/libraries/OmniSpoolReaders/src/*)
# id (esptool chip name), FQBN; ESP32: UART0 plus USB-Serial/JTAG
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
execute_process(COMMAND ${OMNISPOOL_ARDUINO_CLI} core list
                OUTPUT_VARIABLE _fw_cores ERROR_QUIET)
set(_fw_stamps)
set(_fw_skipped)
list(LENGTH _fw_targets _fw_count)
math(EXPR _fw_last "${_fw_count} - 1")
foreach(_i RANGE 0 ${_fw_last} 2)
    math(EXPR _j "${_i} + 1")
    list(GET _fw_targets ${_i} _id)
    list(GET _fw_targets ${_j} _fqbn)
    string(REGEX MATCH "^[^:]+:[^:]+" _core "${_fqbn}")
    if(NOT "\n${_fw_cores}" MATCHES "\n${_core} ")
        list(APPEND _fw_skipped ${_id})
        continue()
    endif()
    set(_stamp ${CMAKE_BINARY_DIR}/firmware-build/${_id}.stamp)
    add_custom_command(OUTPUT ${_stamp}
        COMMAND ${CMAKE_COMMAND}
                -DARDUINO_CLI=${OMNISPOOL_ARDUINO_CLI}
                -DSOURCE_DIR=${_fw_src}
                -DWORK_DIR=${CMAKE_BINARY_DIR}/firmware-build
                -DOUT_DIR=${_fw_dir}
                -DFW_ID=${_id}
                -DFQBN=${_fqbn}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/build_firmware.cmake
        DEPENDS ${_fw_inputs} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/build_firmware.cmake
        COMMENT "Building the reader firmware (${_id})"
        VERBATIM
    )
    list(APPEND _fw_stamps ${_stamp})
endforeach()
if(_fw_skipped)
    message(STATUS "OmniSpool: no Arduino core for firmware ${_fw_skipped}")
endif()
if(NOT _fw_stamps)
    return()
endif()
add_custom_target(omnispool_firmware ALL DEPENDS ${_fw_stamps})
add_dependencies(OmniSpool omnispool_firmware)
# Every build, not only on relink; no stale firmware
add_custom_target(omnispool_firmware_copy ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory ${_fw_dir}
    COMMAND ${CMAKE_COMMAND} -E remove_directory $<TARGET_FILE_DIR:OmniSpool>/firmware
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${_fw_dir} $<TARGET_FILE_DIR:OmniSpool>/firmware
    VERBATIM
)
add_dependencies(omnispool_firmware_copy OmniSpool)
message(STATUS "OmniSpool: reader firmware is built with ${OMNISPOOL_ARDUINO_CLI}")
