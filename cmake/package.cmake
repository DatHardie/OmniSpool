# cmake --install, cpack (docs/building.md#packages)
# Programs look there: datafiles::shipped()
if(POLICY CMP0177)
    cmake_policy(SET CMP0177 NEW) # DESTINATION . is fine
endif()
if(APPLE)
    set(_contents OmniSpool.app/Contents)
    set(_bin ${_contents}/MacOS)
    set(_share ${_contents}/Resources)
    set(_texts ${_share}/licenses)
elseif(WIN32)
    set(_bin .)
    set(_share .)
    set(_tools .)
    set(_texts licenses)
else()
    include(GNUInstallDirs)
    set(_bin ${CMAKE_INSTALL_BINDIR})
    set(_share ${CMAKE_INSTALL_DATADIR}/omnispool)
    set(_tools ${CMAKE_INSTALL_LIBEXECDIR}/omnispool)
    set(_texts ${CMAKE_INSTALL_DOCDIR})
endif()

install(TARGETS OmniSpool omnispool-cli RUNTIME DESTINATION ${_bin} BUNDLE DESTINATION .)
install(DIRECTORY ${OMNISPOOL_ORIGINALS} DESTINATION ${_share}/data)
install(FILES data/GPL-3.0.txt DESTINATION ${_share}/data)
install(DIRECTORY ${_fw_images}/ DESTINATION ${_share}/firmware)
if(_fw_stamps)
    install(DIRECTORY ${_fw_dir}/ DESTINATION ${_share}/firmware)
endif()
install(FILES LICENSE THIRD_PARTY_NOTICES.md cmake/licenses/qt/LGPL-3.0-only.txt DESTINATION ${_texts})
foreach(_tool ${OMNISPOOL_TOOL_DIRS})
    if(APPLE)
        # Helpers holds only programs, or signing fails
        get_filename_component(_name ${_tool} NAME)
        install(PROGRAMS ${_tool}/${_name} DESTINATION ${_contents}/Helpers)
        install(DIRECTORY ${_tool}/ DESTINATION ${_texts}/${_name} FILES_MATCHING PATTERN "COPYING*" PATTERN "LICENSE*")
        install(DIRECTORY ${_tool}/ DESTINATION ${_share} FILES_MATCHING PATTERN "*.conf")
    else()
        install(DIRECTORY ${_tool} DESTINATION ${_tools} USE_SOURCE_PERMISSIONS)
    endif()
endforeach()
if(OMNISPOOL_SODIUM_DLL)
    install(FILES ${OMNISPOOL_SODIUM_DLL} DESTINATION ${_bin})
endif()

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

# Qt for both programs
if(APPLE)
    set(_deploy_options [=[EXECUTABLE OmniSpool.app ADDITIONAL_EXECUTABLES OmniSpool.app/Contents/MacOS/omnispool-cli]=])
elseif(WIN32)
    # No drivers of others; the app needs none
    set(_deploy_options [=[EXECUTABLE OmniSpool.exe ADDITIONAL_EXECUTABLES omnispool-cli.exe
    DEPLOY_TOOL_OPTIONS --no-opengl-sw --no-system-d3d-compiler --no-system-dxc-compiler
    EXCLUDE_PLUGIN_TYPES generic imageformats networkinformation]=])
else()
    # QtKeychain loads libsecret itself, where there is one
    # RPATH, not RUNPATH: also for libraries of libraries
    foreach(_program OmniSpool omnispool-cli)
        target_link_options(${_program} PRIVATE LINKER:--as-needed,--disable-new-dtags)
    endforeach()
    # Besides Qt what not every desktop has
    set(_deploy_options [=[EXECUTABLE "$<TARGET_FILE:OmniSpool>"
    POST_INCLUDE_REGEXES "/lib(Qt6|icu|xkbcommon|SM|ICE|bsd|md|xcb-(cursor|icccm|image|keysyms|randr|render|shape|shm|sync|util|xfixes|xkb))[^/]*$"
    POST_EXCLUDE_REGEXES "."
    INCLUDE_PLUGINS qoffscreen qwayland
    EXCLUDE_PLUGINS qeglfs qlinuxfb qminimal qminimalegl qvkkhrdisplay qvnc
    EXCLUDE_PLUGIN_TYPES egldeviceintegrations generic iconengines imageformats networkinformation printsupport]=])
endif()
if(APPLE)
    set(_deploy_texts "set(QT_DEPLOY_TRANSLATIONS_DIR OmniSpool.app/Contents/Resources/translations)")
endif()
qt_generate_deploy_script(TARGET OmniSpool OUTPUT_SCRIPT _deploy CONTENT "
qt_deploy_runtime_dependencies(
    ${_deploy_options}
    GENERATE_QT_CONF
    NO_TRANSLATIONS
)
${_deploy_texts}
qt_deploy_translations(CATALOGS qtbase LOCALES de)
")
install(CODE "set(CMAKE_POLICY_DEFAULT_CMP0207 NEW)") # no warnings from Qt's script
install(SCRIPT ${_deploy})
if(APPLE)
    # Last: every later change breaks the signature
    install(SCRIPT cmake/sign_bundle.cmake)
endif()

set(_cpu ${CMAKE_SYSTEM_PROCESSOR})
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_VERBATIM_VARIABLES ON)
set(CPACK_PACKAGE_VENDOR OmniSpool)
set(CPACK_PACKAGE_INSTALL_DIRECTORY OmniSpool)
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Write, read and link the NFC tags of filament spools")
set(CPACK_PACKAGE_HOMEPAGE_URL https://github.com/DatHardie/OmniSpool)
if(APPLE)
    set(_system macos)
    set(CPACK_GENERATOR DragNDrop)
    set(CPACK_DMG_VOLUME_NAME OmniSpool)
elseif(WIN32)
    set(_system windows)
    set(_cpu x86_64)
    set(CPACK_GENERATOR ZIP INNOSETUP)
    set(CPACK_PACKAGE_EXECUTABLES OmniSpool OmniSpool)
    set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE)
    set(CPACK_INNOSETUP_ARCHITECTURE x64)
    # Also Windows 11 on ARM, it runs them
    set(CPACK_INNOSETUP_SETUP_ArchitecturesAllowed x64compatible)
    set(CPACK_INNOSETUP_SETUP_ArchitecturesInstallIn64BitMode x64compatible)
    set(CPACK_INNOSETUP_LANGUAGES english german)
    set(CPACK_INNOSETUP_ICON_FILE ${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/omnispool.ico)
    set(CPACK_INNOSETUP_SETUP_AppId ${OMNISPOOL_APP_ID}) # an update replaces the old one
    set(CPACK_INNOSETUP_SETUP_PrivilegesRequired lowest) # only for this user
    set(CPACK_INNOSETUP_SETUP_UninstallDisplayIcon "{app}\\OmniSpool.exe")
else()
    set(_system linux)
    set(CPACK_GENERATOR TGZ)
endif()
set(CPACK_PACKAGE_FILE_NAME OmniSpool-${PROJECT_VERSION}-${_system}-${_cpu})
include(CPack)
