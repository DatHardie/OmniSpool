# QtKeychain and libsodium, downloaded if not installed
include(${CMAKE_CURRENT_LIST_DIR}/download.cmake)

# OUT: unpacked folder, empty on failure
function(omnispool_fetch_library OUT NAME URL SHA)
    set(${OUT} "" PARENT_SCOPE)
    set(_dir ${CMAKE_BINARY_DIR}/libraries-download/${NAME})
    set(_stamp ${_dir}/stamp.sha256)
    set(_done "")
    if(EXISTS ${_stamp})
        file(READ ${_stamp} _done)
    endif()
    if(NOT _done STREQUAL SHA)
        file(REMOVE_RECURSE ${_dir})
        file(MAKE_DIRECTORY ${_dir}/unpack)
        message(STATUS "OmniSpool: downloading ${NAME}")
        omnispool_download(${URL} ${_dir}/archive.tar.gz ${SHA} _st)
        set(_rc 1)
        if(NOT _st)
            execute_process(COMMAND ${CMAKE_COMMAND} -E tar xf ${_dir}/archive.tar.gz
                            WORKING_DIRECTORY ${_dir}/unpack RESULT_VARIABLE _rc)
        endif()
        if(NOT _rc EQUAL 0)
            file(REMOVE_RECURSE ${_dir})
            message(WARNING "OmniSpool: ${NAME} download failed (${_st}) - building without it")
            return()
        endif()
        file(REMOVE ${_dir}/archive.tar.gz)
        file(WRITE ${_stamp} "${SHA}")
    endif()
    set(${OUT} ${_dir}/unpack PARENT_SCOPE)
endfunction()

# Static library qt6keychain from source
function(omnispool_add_keychain)
    if(UNIX AND NOT APPLE)
        find_package(Qt6DBus QUIET)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(OMNISPOOL_LIBSECRET QUIET libsecret-1>=0.18.0)
        endif()
        if(NOT Qt6DBus_FOUND OR NOT OMNISPOOL_LIBSECRET_FOUND)
            message(STATUS "OmniSpool: building QtKeychain needs Qt D-Bus and libsecret")
            return()
        endif()
    endif()
    omnispool_fetch_library(_src qtkeychain-0.18.0
        https://github.com/frankosterfeld/qtkeychain/archive/refs/tags/0.18.0.tar.gz
        837af59f2b950760a73eff81ccae817f7d3051183b447438dc610bb984a41691)
    if(NOT _src)
        return()
    endif()
    # Only for this folder; it calls moc itself
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_TRANSLATIONS OFF)
    set(BUILD_TESTING OFF)
    set(CMAKE_AUTOMOC OFF)
    add_subdirectory(${_src}/qtkeychain-0.18.0 ${CMAKE_BINARY_DIR}/libraries-build/qtkeychain EXCLUDE_FROM_ALL)
    # Include path as in an installed QtKeychain
    set(_include ${CMAKE_BINARY_DIR}/libraries-build/include)
    file(WRITE ${_include}/qt6keychain/keychain.h "#include <qtkeychain/keychain.h>\n")
    target_include_directories(qt6keychain INTERFACE $<BUILD_INTERFACE:${_include}>)
    set(Qt6Keychain_FOUND ON PARENT_SCOPE)
    set(Qt6Keychain_VERSION 0.18.0 PARENT_SCOPE)
    set(QTKEYCHAIN_LIBRARIES qt6keychain PARENT_SCOPE)
endfunction()

# MinGW: release DLL; Linux, macOS: from source
function(omnispool_add_sodium)
    set(_url https://github.com/jedisct1/libsodium/releases/download/1.0.22-RELEASE)
    if(MINGW AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64)$" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
        omnispool_fetch_library(_src libsodium-1.0.22-mingw ${_url}/libsodium-1.0.22-mingw.tar.gz
            1d99e0afaf27bce664249232e9dc628ae6bb7b49f0ab53ad6db372b028a35d9d)
        if(_src)
            set(SODIUM_INCLUDE_DIR ${_src}/libsodium-win64/include PARENT_SCOPE)
            set(SODIUM_LIBRARY ${_src}/libsodium-win64/lib/libsodium.dll.a PARENT_SCOPE)
            set(OMNISPOOL_SODIUM_DLL ${_src}/libsodium-win64/bin/libsodium-26.dll PARENT_SCOPE)
        endif()
        return()
    endif()
    find_program(OMNISPOOL_MAKE NAMES gmake make)
    if(NOT UNIX OR CMAKE_CROSSCOMPILING OR NOT OMNISPOOL_MAKE)
        message(STATUS "OmniSpool: libsodium must be installed on this platform")
        return()
    endif()
    omnispool_fetch_library(_src libsodium-1.0.22 ${_url}/libsodium-1.0.22.tar.gz
        adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349)
    if(NOT _src)
        return()
    endif()
    set(_prefix ${CMAKE_BINARY_DIR}/libraries-build/libsodium)
    file(MAKE_DIRECTORY ${_prefix}/include)
    include(ExternalProject)
    ExternalProject_Add(omnispool_sodium
        PREFIX ${_prefix}/build
        SOURCE_DIR ${_src}/libsodium-1.0.22
        CONFIGURE_COMMAND <SOURCE_DIR>/configure --prefix=${_prefix} --libdir=${_prefix}/lib
                          --disable-shared --enable-static --with-pic
        BUILD_COMMAND ${OMNISPOOL_MAKE} -j4
        INSTALL_COMMAND ${OMNISPOOL_MAKE} install
        BUILD_BYPRODUCTS ${_prefix}/lib/libsodium.a
        LOG_CONFIGURE ON LOG_BUILD ON LOG_INSTALL ON)
    set(SODIUM_INCLUDE_DIR ${_prefix}/include PARENT_SCOPE)
    set(SODIUM_LIBRARY ${_prefix}/lib/libsodium.a PARENT_SCOPE)
endfunction()

if(OMNISPOOL_WITH_KEYCHAIN AND NOT Qt6Keychain_FOUND)
    omnispool_add_keychain()
endif()
if(OMNISPOOL_WITH_SODIUM AND NOT SODIUM_FOUND AND NOT (SODIUM_INCLUDE_DIR AND SODIUM_LIBRARY))
    omnispool_add_sodium()
endif()
