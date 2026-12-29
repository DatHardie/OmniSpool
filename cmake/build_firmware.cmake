# Builds one firmware; failures only warn
# Inputs: ARDUINO_CLI, SOURCE_DIR, WORK_DIR, OUT_DIR, FW_ID, FQBN
# Optional: EXTRA_LIBRARIES (e.g. LVGL for display boards), DATA_FROM_ORIGIN
# "FQBN+DEFINE": board define on a shared core entry
set(_define)
if(FQBN MATCHES "^([^+]+)\\+([A-Za-z0-9_]+)$")
    set(FQBN ${CMAKE_MATCH_1})
    set(_define ${CMAKE_MATCH_2})
endif()
set(_name OmniSpool-${FW_ID})
file(REMOVE ${OUT_DIR}/${_name}.bin ${OUT_DIR}/${_name}.uf2 ${OUT_DIR}/${_name}.hex ${OUT_DIR}/${_name}.json
            ${WORK_DIR}/${FW_ID}.stamp)
file(MAKE_DIRECTORY ${OUT_DIR} ${WORK_DIR})

# A copy: the ESP32 core writes <sketch>/build
set(_sketch ${WORK_DIR}/${FW_ID}-sketch/OmniSpool)
file(REMOVE_RECURSE ${WORK_DIR}/${FW_ID}-sketch)
file(COPY ${SOURCE_DIR}/OmniSpool/ DESTINATION ${_sketch} PATTERN build EXCLUDE)

# Without --jobs each board takes all CPU cores
set(_cli ${ARDUINO_CLI} compile --fqbn ${FQBN} --warnings all --jobs 4
         --libraries ${SOURCE_DIR}/libraries
         --build-path ${WORK_DIR}/${FW_ID})
if(EXTRA_LIBRARIES)
    list(APPEND _cli --libraries ${EXTRA_LIBRARIES})
endif()
set(_flags)
if(_define)
    set(_flags "-D${_define}")
endif()
if(DATA_FROM_ORIGIN)
    set(_flags "${_flags} -DOSC_DATA_FROM_ORIGIN=1")
endif()
# 2026-01-01 00:00 UTC for __DATE__ and __TIME__
set(ENV{SOURCE_DATE_EPOCH} 1767225600)
# No local paths in the images
# ESP32 images also hash paths of debug data
set(_c_flags)
if(FQBN MATCHES "^(esp32:|rp2040:)")
    execute_process(COMMAND ${ARDUINO_CLI} config get directories.data
                    OUTPUT_VARIABLE _data ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_data)
        # The ESP32 core puts a slash in front
        set(_c_flags "\"-ffile-prefix-map=${_data}=arduino\" \"-ffile-prefix-map=/${_data}=arduino\"")
    endif()
    if(EXTRA_LIBRARIES)
        set(_c_flags "${_c_flags} \"-ffile-prefix-map=${EXTRA_LIBRARIES}=libraries\"")
    endif()
    # GCC tries the last one first
    set(_c_flags "${_c_flags} \"-ffile-prefix-map=${SOURCE_DIR}=firmware\" \"-ffile-prefix-map=${WORK_DIR}=build\"")
elseif(FQBN MATCHES "^arduino:renesas_uno:")
    # Its crash trace names this, else the path
    set(_flags "-UPROJECT_NAME -DPROJECT_NAME=OmniSpool")
endif()
if(_c_flags)
    list(APPEND _cli --build-property "compiler.c.extra_flags=${_c_flags}")
    set(_flags "${_flags} ${_c_flags}")
endif()
if(_flags)
    list(APPEND _cli --build-property "compiler.cpp.extra_flags=${_flags}")
endif()
# 32 KB less: nothing here catches exceptions
if(FQBN MATCHES "^esp32:")
    list(APPEND _cli --build-property "compiler.optimization_flags=-Os -fno-exceptions")
endif()
# Two 6.25 MB app slots; no menu entry
if(FQBN MATCHES "^esp32:.*FlashSize=16M")
    list(APPEND _cli --build-property build.partitions=default_16MB
                     --build-property upload.maximum_size=6553600)
endif()
# The compiler notes its working directory
execute_process(
    COMMAND ${_cli} --output-dir ${WORK_DIR}/${FW_ID}-out ${_sketch}
    WORKING_DIRECTORY ${WORK_DIR}
    RESULT_VARIABLE _rc
    OUTPUT_VARIABLE _out
    ERROR_VARIABLE _err)
# Only our files, not cores and LVGL
string(REPLACE ";" "," _lines "${_out}\n${_err}")
string(REGEX MATCHALL "[^\n]+" _lines "${_lines}")
foreach(_line ${_lines})
    string(FIND "${_line}" "${SOURCE_DIR}/libraries/" _library)
    string(FIND "${_line}" "${_sketch}/" _own)
    if(_line MATCHES " warning: " AND (_library EQUAL 0 OR _own EQUAL 0))
        message("OmniSpool: ${FW_ID}: ${_line}")
    endif()
endforeach()
# AVR: avrdude writes the .hex
set(_ext bin)
if(FQBN MATCHES "^arduino:(avr|megaavr):")
    set(_ext hex)
endif()
if(NOT _rc EQUAL 0 OR NOT EXISTS ${WORK_DIR}/${FW_ID}-out/OmniSpool.ino.${_ext})
    message(WARNING "OmniSpool: reader firmware ${FW_ID} not built (arduino-cli: ${_rc}). "
                    "The app then offers the image of firmware/images, if there is one; "
                    "-DOMNISPOOL_BUILD_FIRMWARE=OFF skips this step.\n${_err}")
    return()
endif()

# ESP32: the core's merge step, without padding
set(_image ${WORK_DIR}/${FW_ID}-out/OmniSpool.ino.${_ext})
if(FQBN MATCHES "^rp2040:")
    # RP2040/RP2350: the core's UF2, for the drive
    set(_image ${WORK_DIR}/${FW_ID}-out/OmniSpool.ino.uf2)
    set(_ext uf2)
    if(NOT EXISTS ${_image})
        message(WARNING "OmniSpool: no UF2 image for firmware ${FW_ID}, not shipped")
        return()
    endif()
elseif(FQBN MATCHES "^esp32:")
    execute_process(
        COMMAND ${_cli} --show-properties=expanded ${_sketch}
        OUTPUT_VARIABLE _props
        ERROR_QUIET)
    string(REGEX MATCH "\nrecipe\\.hooks\\.objcopy\\.postobjcopy\\.3\\.pattern=([^\r\n]*)" _m "\n${_props}")
    set(_merge "${CMAKE_MATCH_1}")
    set(_image ${WORK_DIR}/${FW_ID}-image.bin)
    string(REGEX REPLACE " --pad-to-size [^ ]+" "" _merge "${_merge}")
    string(REGEX REPLACE "-o \"[^\"]*\"" "-o \"${_image}\"" _merge "${_merge}")
    if(NOT _merge MATCHES " merge-bin -o ")
        message(WARNING "OmniSpool: no merge step in the ESP32 core, firmware ${FW_ID} not shipped")
        return()
    endif()
    separate_arguments(_merge NATIVE_COMMAND "${_merge}")
    file(REMOVE ${_image})
    execute_process(COMMAND ${_merge} RESULT_VARIABLE _rc OUTPUT_QUIET ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0 OR NOT EXISTS ${_image})
        message(WARNING "OmniSpool: firmware image ${FW_ID} not merged (${_rc}).\n${_err}")
        return()
    endif()
endif()

# Versions: check after flashing; hash: downloads
file(STRINGS ${SOURCE_DIR}/OmniSpool/OmniSpool.ino _fw REGEX "FW_VERSION = [0-9]+")
string(REGEX REPLACE ".*FW_VERSION = ([0-9]+).*" "\\1" _fw "${_fw}")
# Board images count on their own
string(TOUPPER "${FW_ID}" _fw_key)
file(STRINGS ${SOURCE_DIR}/OmniSpool/OmniSpool.ino _own REGEX "^#define FW_VERSION_${_fw_key} +[0-9]+")
if(_own MATCHES "^#define FW_VERSION_${_fw_key} +([0-9]+)")
    set(_fw ${CMAKE_MATCH_1})
endif()
file(STRINGS ${SOURCE_DIR}/libraries/OmniSpoolProtocol/src/OmniSpoolProtocol.h _proto
     REGEX "^#define SP_PROTOCOL_VERSION [0-9]+")
string(REGEX REPLACE ".*SP_PROTOCOL_VERSION ([0-9]+).*" "\\1" _proto "${_proto}")
if(NOT _fw MATCHES "^[0-9]+$" OR NOT _proto MATCHES "^[0-9]+$")
    message(WARNING "OmniSpool: firmware version not found, firmware not shipped")
    return()
endif()

execute_process(COMMAND ${CMAKE_COMMAND} -E copy ${_image} ${OUT_DIR}/${_name}.${_ext})
file(SIZE ${_image} _size)
file(SHA256 ${_image} _sha256)
file(WRITE ${OUT_DIR}/${_name}.json
     "{\"mcu\":\"${FW_ID}\",\"fw\":${_fw},\"proto\":${_proto},\"size\":${_size},\"sha256\":\"${_sha256}\"}\n")
file(WRITE ${WORK_DIR}/${FW_ID}.stamp "${_fw}\n")
message(STATUS "OmniSpool: reader firmware ${FW_ID} v${_fw} (protocol ${_proto}) built")
