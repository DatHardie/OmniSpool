# cmake --install, cpack (docs/building.md#packages)
# Programs look there: datafiles::shipped()
include(GNUInstallDirs)
set(_share ${CMAKE_INSTALL_DATADIR}/omnispool)

install(TARGETS OmniSpool omnispool-cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
install(DIRECTORY ${OMNISPOOL_ORIGINALS} DESTINATION ${_share}/data)
install(FILES data/GPL-3.0.txt DESTINATION ${_share}/data)
install(DIRECTORY ${_fw_images}/ DESTINATION ${_share}/firmware)
if(_fw_stamps)
    install(DIRECTORY ${_fw_dir}/ DESTINATION ${_share}/firmware)
endif()
if(OMNISPOOL_TOOL_DIRS)
    install(DIRECTORY ${OMNISPOOL_TOOL_DIRS} DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/omnispool USE_SOURCE_PERMISSIONS)
endif()
install(FILES LICENSE THIRD_PARTY_NOTICES.md cmake/licenses/qt/LGPL-3.0-only.txt DESTINATION ${CMAKE_INSTALL_DOCDIR})

if(UNIX AND NOT APPLE)
    install(FILES packaging/${OMNISPOOL_APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    set(_icons ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
    install(FILES packaging/icons/omnispool.svg DESTINATION ${_icons}/scalable/apps RENAME ${OMNISPOOL_APP_ID}.svg)
    foreach(_icon ${OMNISPOOL_ICONS})
        string(REGEX REPLACE ".*-([0-9]+)\\.png$" "\\1" _size ${_icon})
        install(FILES ${_icon} DESTINATION ${_icons}/${_size}x${_size}/apps RENAME ${OMNISPOOL_APP_ID}.png)
    endforeach()
endif()

if(NOT OMNISPOOL_PACKAGE)
    return()
endif()
if(NOT UNIX OR APPLE)
    message(FATAL_ERROR "OmniSpool: OMNISPOOL_PACKAGE works only on Linux so far")
endif()
# QtKeychain loads libsecret itself, where there is one
foreach(_program OmniSpool omnispool-cli)
    target_link_options(${_program} PRIVATE LINKER:--as-needed)
endforeach()
# Qt for both programs, nothing else
qt_generate_deploy_script(TARGET OmniSpool OUTPUT_SCRIPT _deploy CONTENT [=[
qt_deploy_runtime_dependencies(
    EXECUTABLE "$<TARGET_FILE:OmniSpool>"
    GENERATE_QT_CONF
    NO_TRANSLATIONS
    POST_INCLUDE_REGEXES "/lib(Qt6|icu)[^/]*$"
    POST_EXCLUDE_REGEXES "."
    INCLUDE_PLUGINS qoffscreen qwayland
    EXCLUDE_PLUGINS qeglfs qlinuxfb qminimal qminimalegl qvkkhrdisplay qvnc
    EXCLUDE_PLUGIN_TYPES egldeviceintegrations generic iconengines imageformats networkinformation printsupport
)
qt_deploy_translations(CATALOGS qtbase LOCALES de)
]=])
install(CODE "set(CMAKE_POLICY_DEFAULT_CMP0207 NEW)") # no warnings from Qt's script
install(SCRIPT ${_deploy})

string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}" _system)
set(CPACK_GENERATOR TGZ)
set(CPACK_PACKAGE_FILE_NAME OmniSpool-${PROJECT_VERSION}-${_system})
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_VERBATIM_VARIABLES ON)
include(CPack)
