# Loads the databases; failures only warn
# Inputs: LOADER, SOURCES, FOLDER, STAMP, QT_BIN
if(CMAKE_HOST_WIN32)
    set(ENV{PATH} "${QT_BIN};$ENV{PATH}") # Qt's DLLs
endif()
file(REMOVE ${STAMP}) # with an old one Ninja would stop trying
file(MAKE_DIRECTORY ${FOLDER})
# Not beside deployed DLLs of Qt
execute_process(COMMAND ${LOADER} ${SOURCES} ${FOLDER} WORKING_DIRECTORY ${FOLDER} RESULT_VARIABLE _rc ERROR_VARIABLE _err)
if(NOT _rc EQUAL 0)
    message(WARNING "OmniSpool: databases not complete, the next build goes on. "
                    "-DOMNISPOOL_FETCH_DATA=OFF skips this step.\n${_err}")
    return()
endif()
configure_file(${SOURCES} ${STAMP} COPYONLY)
