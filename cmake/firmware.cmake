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
    ${_fw_src}/libraries/OmniSpoolProtocol/src/*)
# id (esptool chip name), FQBN; ESP32: UART0 plus USB-Serial/JTAG
# RP2040/RP2350: one build per chip, also for the W boards
# avr: Uno and Nano share one image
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
    ra4m1_wifi arduino:renesas_uno:unor4wifi)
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
