# Databases: files of the projects in data/sources.json
option(OMNISPOOL_FETCH_DATA "Load the databases of data/sources.json from their projects" ON)
set(OMNISPOOL_ORIGINALS ${CMAKE_BINARY_DIR}/data/originals)
if(CMAKE_CROSSCOMPILING)
    message(STATUS "OmniSpool: cross compiling - copy data/originals from a native build to ${OMNISPOOL_ORIGINALS}")
    add_custom_target(omnispool_originals)
    return()
endif()
# Without omnispool_core: that needs more DLLs
qt_add_executable(omnispool_load_originals EXCLUDE_FROM_ALL tools/loadoriginals.cpp
    src/core/corebridge.h
    src/core/databasetransfer.cpp src/core/databasetransfer.h
    src/core/databaseupdate.cpp src/core/databaseupdate.h
    src/core/datafiles.cpp src/core/datafiles.h
    src/core/language.cpp src/core/language.h
    src/core/webfetch.cpp src/core/webfetch.h)
target_include_directories(omnispool_load_originals PRIVATE $<TARGET_PROPERTY:omnispool_core,INCLUDE_DIRECTORIES>)
target_compile_definitions(omnispool_load_originals PRIVATE QT_NO_CAST_FROM_ASCII)
target_link_libraries(omnispool_load_originals PRIVATE omnispool_corelib Qt6::Core Qt6::Network)
set_target_properties(omnispool_load_originals PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tools)
if(NOT OMNISPOOL_FETCH_DATA)
    message(STATUS "OmniSpool: databases not loaded, only those in ${OMNISPOOL_ORIGINALS}")
    add_custom_target(omnispool_originals)
    return()
endif()
# Written last, names the commits that are there
set(_stamp ${OMNISPOOL_ORIGINALS}/sources.json)
set(_sources ${CMAKE_CURRENT_SOURCE_DIR}/data/sources.json)
set(_script ${CMAKE_CURRENT_SOURCE_DIR}/cmake/load_originals.cmake)
# Without the stamp the next build tries again
add_custom_command(OUTPUT ${_stamp}
    COMMAND ${CMAKE_COMMAND} -DLOADER=$<TARGET_FILE:omnispool_load_originals> -DSOURCES=${_sources}
            -DFOLDER=${OMNISPOOL_ORIGINALS} -DSTAMP=${_stamp} -DQT_BIN=$<TARGET_FILE_DIR:Qt6::Core>
            -DMISSING=${OMNISPOOL_MISSING}
            -P ${_script}
    DEPENDS omnispool_load_originals ${_sources} ${_script}
    COMMENT "Loading the databases of the original projects"
    VERBATIM)
add_custom_target(omnispool_originals ALL DEPENDS ${_stamp})
