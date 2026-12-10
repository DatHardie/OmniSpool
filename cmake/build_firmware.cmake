# Builds one firmware; failures only warn
# Inputs: ARDUINO_CLI, SOURCE_DIR, WORK_DIR, OUT_DIR
set(_name OmniSpool-esp8266_d1mini)
file(REMOVE ${OUT_DIR}/${_name}.bin ${OUT_DIR}/${_name}.json ${WORK_DIR}/esp8266_d1mini.stamp)
file(MAKE_DIRECTORY ${OUT_DIR} ${WORK_DIR})

execute_process(
    COMMAND ${ARDUINO_CLI} compile --fqbn esp8266:esp8266:d1_mini
            --libraries ${SOURCE_DIR}/libraries
            --build-path ${WORK_DIR}/esp8266_d1mini
            --output-dir ${WORK_DIR}/esp8266_d1mini-out
            ${SOURCE_DIR}/esp8266/OmniSpool
    RESULT_VARIABLE _rc
    OUTPUT_VARIABLE _out
    ERROR_VARIABLE _err)
if(NOT _rc EQUAL 0 OR NOT EXISTS ${WORK_DIR}/esp8266_d1mini-out/OmniSpool.ino.bin)
    message(WARNING "OmniSpool: reader firmware not built (arduino-cli: ${_rc}). "
                    "Flashing then asks for a file; -DOMNISPOOL_BUILD_FIRMWARE=OFF skips this step.\n${_err}")
    return()
endif()

# Versions for the check after flashing
file(STRINGS ${SOURCE_DIR}/esp8266/OmniSpool/OmniSpool.ino _fw REGEX "FW_VERSION = [0-9]+")
string(REGEX REPLACE ".*FW_VERSION = ([0-9]+).*" "\\1" _fw "${_fw}")
file(STRINGS ${SOURCE_DIR}/libraries/OmniSpoolProtocol/src/OmniSpoolProtocol.h _proto
     REGEX "^#define SP_PROTOCOL_VERSION [0-9]+")
string(REGEX REPLACE ".*SP_PROTOCOL_VERSION ([0-9]+).*" "\\1" _proto "${_proto}")
if(NOT _fw MATCHES "^[0-9]+$" OR NOT _proto MATCHES "^[0-9]+$")
    message(WARNING "OmniSpool: firmware version not found, firmware not shipped")
    return()
endif()

execute_process(COMMAND ${CMAKE_COMMAND} -E copy
    ${WORK_DIR}/esp8266_d1mini-out/OmniSpool.ino.bin ${OUT_DIR}/${_name}.bin)
file(WRITE ${OUT_DIR}/${_name}.json
     "{\"mcu\":\"esp8266_d1mini\",\"fw\":${_fw},\"proto\":${_proto}}\n")
file(WRITE ${WORK_DIR}/esp8266_d1mini.stamp "${_fw}\n")
message(STATUS "OmniSpool: reader firmware v${_fw} (protocol ${_proto}) built")
