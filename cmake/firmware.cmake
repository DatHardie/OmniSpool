# Reader firmware next to the app (arduino-cli)
find_program(OMNISPOOL_ARDUINO_CLI arduino-cli)
if(NOT OMNISPOOL_ARDUINO_CLI)
    message(STATUS "OmniSpool: no arduino-cli - no firmware is shipped, flashing asks for a file")
    return()
endif()

set(_fw_src ${CMAKE_CURRENT_SOURCE_DIR}/firmware)
set(_fw_dir ${CMAKE_BINARY_DIR}/firmware-build/ship)
file(GLOB _fw_inputs
    ${_fw_src}/esp8266/OmniSpool/*
    ${_fw_src}/libraries/OmniSpoolProtocol/src/*)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/firmware-build/esp8266_d1mini.stamp
    COMMAND ${CMAKE_COMMAND}
            -DARDUINO_CLI=${OMNISPOOL_ARDUINO_CLI}
            -DSOURCE_DIR=${_fw_src}
            -DWORK_DIR=${CMAKE_BINARY_DIR}/firmware-build
            -DOUT_DIR=${_fw_dir}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/build_firmware.cmake
    DEPENDS ${_fw_inputs} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/build_firmware.cmake
    COMMENT "Building the reader firmware (ESP8266 D1 mini)"
    VERBATIM
)
add_custom_target(omnispool_firmware ALL
    DEPENDS ${CMAKE_BINARY_DIR}/firmware-build/esp8266_d1mini.stamp)
add_dependencies(OmniSpool omnispool_firmware)
# No stale firmware after a failed build
add_custom_command(TARGET OmniSpool POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory ${_fw_dir}
    COMMAND ${CMAKE_COMMAND} -E remove_directory $<TARGET_FILE_DIR:OmniSpool>/firmware
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${_fw_dir} $<TARGET_FILE_DIR:OmniSpool>/firmware
)
message(STATUS "OmniSpool: reader firmware is built with ${OMNISPOOL_ARDUINO_CLI}")
