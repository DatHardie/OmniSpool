# esptool, avrdude, dfu-util, bossac binaries for "Flash firmware"
include(${CMAKE_CURRENT_LIST_DIR}/download.cmake)
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _at_cpu)
if(APPLE)
    list(LENGTH CMAKE_OSX_ARCHITECTURES _at_archs)
    if(_at_archs EQUAL 1)
        string(TOLOWER "${CMAKE_OSX_ARCHITECTURES}" _at_cpu)
    endif()
endif()
set(_at_platform "")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND _at_cpu MATCHES "^(x86_64|amd64)$")
    set(_at_platform linux-x64)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND _at_cpu MATCHES "^(aarch64|arm64)$")
    set(_at_platform linux-arm64)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND _at_cpu MATCHES "^armv7")
    set(_at_platform linux-armv7)
elseif(APPLE AND _at_cpu MATCHES "^(x86_64|amd64)$")
    set(_at_platform macos-x64)
elseif(APPLE AND _at_cpu MATCHES "^(arm64|aarch64)$")
    set(_at_platform macos-arm64)
elseif(WIN32 AND _at_cpu MATCHES "^(x86_64|amd64)$")
    set(_at_platform windows-x64)
elseif(WIN32 AND _at_cpu MATCHES "^(arm64|aarch64)$")
    set(_at_platform windows-arm64)
endif()

# Downloads one tool; keeps FILES and licenses
# ASSETS: platform asset sha ...
# licenses/NAME: its texts, unless in FILES
function(omnispool_fetch_tool)
    cmake_parse_arguments(T "" "NAME;VERSION;URL" "ASSETS;FILES" ${ARGN})
    set(_asset "")
    list(LENGTH T_ASSETS _n)
    math(EXPR _last "${_n} - 1")
    foreach(_i RANGE 0 ${_last} 3)
        list(GET T_ASSETS ${_i} _p)
        if(_p STREQUAL _at_platform)
            math(EXPR _a "${_i} + 1")
            math(EXPR _s "${_i} + 2")
            list(GET T_ASSETS ${_a} _asset)
            list(GET T_ASSETS ${_s} _sha)
        endif()
    endforeach()
    if(NOT _asset)
        message(STATUS "OmniSpool: no ${T_NAME} binary for ${CMAKE_SYSTEM_NAME}/${_at_cpu} - flashing uses ${T_NAME} from PATH")
        return()
    endif()
    set(_dir ${CMAKE_BINARY_DIR}/flashtools-download/${T_NAME})
    set(_out ${_dir}/${T_NAME})
    set(_stamp ${_dir}/stamp.sha256)
    set(_licenses ${CMAKE_CURRENT_LIST_DIR}/licenses/${T_NAME})
    if(EXISTS ${_stamp})
        file(READ ${_stamp} _done)
        if(_done STREQUAL _sha)
            if(EXISTS ${_licenses}) # may be newer than the download
                file(COPY ${_licenses}/ DESTINATION ${_out})
            endif()
            message(STATUS "OmniSpool: ${T_NAME} ${T_VERSION} (${_asset}) is shipped for flashing")
            set(OMNISPOOL_TOOL_DIRS ${OMNISPOOL_TOOL_DIRS} ${_out} PARENT_SCOPE)
            return()
        endif()
    endif()
    file(REMOVE_RECURSE ${_dir})
    file(MAKE_DIRECTORY ${_dir}/unpack ${_out})
    message(STATUS "OmniSpool: downloading ${_asset}")
    omnispool_download(${T_URL}/${_asset} ${_dir}/${_asset} ${_sha} _st)
    if(_st)
        file(REMOVE_RECURSE ${_dir})
        message(${OMNISPOOL_MISSING} "OmniSpool: ${T_NAME} download failed (${_st}) - flashing uses ${T_NAME} from PATH")
        return()
    endif()
    execute_process(COMMAND ${CMAKE_COMMAND} -E tar xf ${_dir}/${_asset}
                    WORKING_DIRECTORY ${_dir}/unpack RESULT_VARIABLE _rc)
    set(_globs)
    foreach(_f ${T_FILES})
        list(APPEND _globs ${_dir}/unpack/${_f})
    endforeach()
    file(GLOB_RECURSE _files ${_globs})
    # The program itself, never without its license
    if(NOT _rc EQUAL 0 OR NOT "${_files}" MATCHES "/${T_NAME}(\\.exe)?(;|$)"
       OR (NOT EXISTS ${_licenses} AND NOT "${_files}" MATCHES "/LICENSE(;|$)"))
        file(REMOVE_RECURSE ${_dir})
        message(${OMNISPOOL_MISSING} "OmniSpool: ${_asset} could not be unpacked - flashing uses ${T_NAME} from PATH")
        return()
    endif()
    file(COPY ${_files} DESTINATION ${_out})
    if(EXISTS ${_licenses}) # not in the archive
        file(COPY ${_licenses}/ DESTINATION ${_out})
    endif()
    file(REMOVE_RECURSE ${_dir}/unpack ${_dir}/${_asset})
    file(WRITE ${_stamp} "${_sha}")
    message(STATUS "OmniSpool: ${T_NAME} ${T_VERSION} (${_asset}) is shipped for flashing")
    set(OMNISPOOL_TOOL_DIRS ${OMNISPOOL_TOOL_DIRS} ${_out} PARENT_SCOPE)
endfunction()

# SHA-256 from the GitHub release asset digests
set(OMNISPOOL_TOOL_DIRS)
if(OMNISPOOL_FETCH_ESPTOOL)
    omnispool_fetch_tool(NAME esptool VERSION 5.7.0
        URL https://github.com/espressif/esptool/releases/download/v5.7.0
        ASSETS
            linux-x64 esptool-v5.7.0-linux-amd64.tar.gz f35ac7ab299b1fcdcf2a583ef447705dcc2409c48ecf34178bb30587253b042b
            linux-arm64 esptool-v5.7.0-linux-aarch64.tar.gz fdfca2b662987d76c0c22acee8ef0f07cb57e2e3a54d374cf17409bc14778e07
            linux-armv7 esptool-v5.7.0-linux-armv7.tar.gz 1028dc5b24040c3d9147d6a2f99b3a5a07f5108bd945c963f208a91decd04270
            macos-x64 esptool-v5.7.0-macos-amd64.tar.gz a4774eb68d458e8159e3035fd0c4a18542b7fca5bd06482cf258b33f587a77a9
            macos-arm64 esptool-v5.7.0-macos-arm64.tar.gz 91ed98320f1f591ba9c2895bf3b85bdda1a64542447fc314547dbd67cd43623c
            windows-x64 esptool-v5.7.0-windows-amd64.zip c97911246149141eab535b3a6dd5367cd3c16ba17098bce27ac6af780708c9e9
        FILES esptool esptool.exe LICENSE)
endif()
if(OMNISPOOL_FETCH_ARDUINO_TOOLS)
    omnispool_fetch_tool(NAME avrdude VERSION 8.3
        URL https://github.com/avrdudes/avrdude/releases/download/v8.3
        ASSETS
            linux-x64 avrdude_v8.3_Linux_64bit.tar.gz ef7461a5e09d666dcbeedb9bcb451cb21d0f1ce1c885a6700462bb6c9518fb46
            linux-arm64 avrdude_v8.3_Linux_ARM64.tar.gz 3644f7e43b0e65697ae02ed118e0691bee10439993b6026c9e0072dd44fe2983
            linux-armv7 avrdude_v8.3_Linux_ARMv6.tar.gz 06778d5d2abd4558db5e87748031c52c4537c19d5ba0c0c9e66e97b4d924bcf9
            macos-x64 avrdude_v8.3_macOS_64bit.tar.gz ad0268e2d24dd4ade1366c783a5c1f25386d0a737b4b07494246a1eedbdfc9eb
            windows-x64 avrdude-v8.3-windows-x64.zip 8630c7d8bb9682a1685aaa9ad42550ae1131c9d13528f0d20975368ba615e9b0
            windows-arm64 avrdude-v8.3-windows-arm64.zip 6fffcecd9b87d2d14c6b9983c4cd41ac3963896c58efd18d630c307c9520620e
        FILES avrdude avrdude.exe avrdude.conf)
    omnispool_fetch_tool(NAME dfu-util VERSION 0.11-arduino6
        URL https://github.com/arduino/dfu-util/releases/download/v0.11-arduino6
        ASSETS
            linux-x64 dfu-util-0.11-arduino6-linux_amd64.tar.gz 4fcf15936c76ecad2d32cd451ebc932274a714076053736a58cf3cb6a335e268
            linux-arm64 dfu-util-0.11-arduino6-linux_arm64.tar.gz e88ce1fa7b75405552df82688777fb32e17fd1d74c1bc7a9563596f1c6e830e0
            linux-armv7 dfu-util-0.11-arduino6-linux_arm.tar.gz 9eb78d56bff7ee1e8e9d5dd9f7c0c171f8d14b7f1d8d9ad9a3423a5234db1c98
            macos-x64 dfu-util-0.11-arduino6-darwin_amd64.tar.gz e8d51a8ec8d3709534b6a8cceb7187a1bad3904e80048a013c2ec926843ea774
            macos-arm64 dfu-util-0.11-arduino6-darwin_arm64.tar.gz 25ff88faf26779bae11101d04d1b2449822f27a6c1523f5197f0a295c75ab9f7
            windows-x64 dfu-util-0.11-arduino6-windows_amd64.tar.gz d8f449c90520b015503b1116b4482e7cde3a22f1f329685298b29d00f506d2a0
            windows-arm64 dfu-util-0.11-arduino6-windows_arm64.tar.gz c4f3566f739d1ac52dc622d8ff7211872dda3fcbbcd3dc5d30cbac73aa5aecb8
        FILES dfu-util dfu-util.exe)
    omnispool_fetch_tool(NAME bossac VERSION 1.9.1-arduino7
        URL https://github.com/arduino/BOSSA/releases/download/1.9.1-arduino7
        ASSETS
            linux-x64 bossac-1.9.1-arduino7-linux_amd64.tar.gz 1de9ca047dfdd85e73ffbbf4aff9eef0bdeb7295bb56794862fa7f6e1be69e72
            linux-arm64 bossac-1.9.1-arduino7-linux_arm64.tar.gz 485726288c5aa2acea1074b27d0f7dd2f9386dc9d8dd71241b30904062e1f2a4
            linux-armv7 bossac-1.9.1-arduino7-linux_arm.tar.gz 6831d830af16ae93f46e3304470a41884ceeec68db0cbe67e9e1ac57edba1cb3
            macos-x64 bossac-1.9.1-arduino7-darwin_amd64.tar.gz 24907025cf4f2bb0ad17342f35339334f8cf83d05d3d21762797bc7485cadca5
            macos-arm64 bossac-1.9.1-arduino7-darwin_arm64.tar.gz c3f7261a75bf759b6bcc5ae73a8b79eb9d1ebd546a05a41b6537f6b18d770781
            windows-x64 bossac-1.9.1-arduino7-windows_amd64.tar.gz 5ea8efbe9126f45279547763af6c84f373e78aa26c116c7fccb9d203291bc3ba
            windows-arm64 bossac-1.9.1-arduino7-windows_arm64.tar.gz ee97cd94ddfda1558c249b7ba7385ff87c488107fd6ced6d2c34fc3d174060b7
        FILES bossac bossac.exe)
endif()

set(_copies)
foreach(_d ${OMNISPOOL_TOOL_DIRS})
    get_filename_component(_n ${_d} NAME)
    foreach(_dir ${OMNISPOOL_PROGRAM_DIRS})
        list(APPEND _copies COMMAND ${CMAKE_COMMAND} -E ${OMNISPOOL_COPY_DIR} ${_d} ${_dir}/${_n})
    endforeach()
endforeach()
if(_copies)
    # Every build, not only on relink
    add_custom_target(omnispool_tools_copy ALL ${_copies} VERBATIM)
    add_dependencies(omnispool_tools_copy OmniSpool)
endif()
