cmake_minimum_required(VERSION 3.16)
# MSVC: no default /GR, so /GR- wins
if(POLICY CMP0117)
    cmake_policy(SET CMP0117 NEW)
endif()

project(OmniSpool VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(OMNISPOOL_PACKAGE "Make a complete package with cmake --install or cpack" OFF)
# Before Qt, which reads them
if(WIN32)
    set(CMAKE_INSTALL_BINDIR .)
elseif(OMNISPOOL_PACKAGE)
    set(CMAKE_INSTALL_LIBDIR lib) # also where lib64 is usual
endif()
if(OMNISPOOL_PACKAGE)
    set(OpenGL_GL_PREFERENCE LEGACY) # not every desktop has libOpenGL
else()
    set(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON) # finds the Qt used here
endif()
find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Widgets Network SerialPort LinguistTools)

qt_standard_project_setup(REQUIRES 6.7
    I18N_SOURCE_LANGUAGE en
    I18N_TRANSLATED_LANGUAGES de
)

# Packages: Qt inside, missing parts are errors
set(OMNISPOOL_MISSING WARNING)
if(OMNISPOOL_PACKAGE)
    set(OMNISPOOL_MISSING SEND_ERROR)
endif()
# Optional: system password store, encrypted password export
option(OMNISPOOL_WITH_KEYCHAIN "Use QtKeychain for the NTAG passwords if found" ON)
option(OMNISPOOL_WITH_SODIUM "Use libsodium for the encrypted password export if found" ON)
# Packages build their own
if(OMNISPOOL_WITH_KEYCHAIN AND NOT OMNISPOOL_PACKAGE)
    find_package(Qt6Keychain CONFIG QUIET)
endif()
if(OMNISPOOL_WITH_SODIUM AND NOT OMNISPOOL_PACKAGE)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(SODIUM QUIET IMPORTED_TARGET libsodium>=1.0.13)
    endif()
    if(NOT SODIUM_FOUND)
        # E.g. Windows: point CMAKE_PREFIX_PATH at the libsodium package
        find_path(SODIUM_INCLUDE_DIR sodium.h)
        find_library(SODIUM_LIBRARY NAMES sodium libsodium)
    endif()
endif()
option(OMNISPOOL_FETCH_LIBRARIES "Download QtKeychain and libsodium if not installed, LVGL and Noto Sans for the display tests" ON)
if(OMNISPOOL_FETCH_LIBRARIES)
    include(cmake/libraries.cmake)
endif()

# Qt-free core (firmware/libraries/OmniSpoolCore)
file(GLOB_RECURSE OMNISPOOL_CORELIB_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/firmware/libraries/OmniSpoolCore/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/firmware/libraries/OmniSpoolCore/src/*.h
)
add_library(omnispool_corelib STATIC ${OMNISPOOL_CORELIB_SOURCES})
target_include_directories(omnispool_corelib PUBLIC firmware/libraries/OmniSpoolCore/src
    PRIVATE firmware/libraries/OmniSpoolProtocol/src)
# No RTTI, as Arduino builds it
if(MSVC)
    target_compile_options(omnispool_corelib PRIVATE /GR- /utf-8)
else()
    target_compile_options(omnispool_corelib PRIVATE -fno-rtti)
endif()

# Qt layer without widgets for GUI, CLI, tests
qt_add_library(omnispool_core STATIC
    src/core/bambudumpstore.cpp src/core/bambudumpstore.h
    src/core/bambuclone.cpp src/core/bambuclone.h
    src/core/bamburead.cpp src/core/bamburead.h
    src/core/commandsequence.cpp src/core/commandsequence.h
    src/core/corebridge.h
    src/core/databases.cpp src/core/databases.h
    src/core/databasesender.cpp src/core/databasesender.h
    src/core/databasetransfer.cpp src/core/databasetransfer.h
    src/core/databaseupdate.cpp src/core/databaseupdate.h
    src/core/datafiles.cpp src/core/datafiles.h
    src/core/exportcrypto.cpp src/core/exportcrypto.h
    src/core/filamentcheck.cpp src/core/filamentcheck.h
    src/core/filamentcolors.cpp src/core/filamentcolors.h
    src/core/filamentdb.cpp src/core/filamentdb.h
    src/core/firmwareflasher.cpp src/core/firmwareflasher.h
    src/core/firmwaresender.cpp src/core/firmwaresender.h
    src/core/firmwareupdate.cpp src/core/firmwareupdate.h
    src/core/hardware.cpp src/core/hardware.h
    src/core/language.cpp src/core/language.h
    src/core/mfc.h
    src/core/mfcndefjob.cpp src/core/mfcndefjob.h
    src/core/tagkeys.cpp src/core/tagkeys.h
    src/core/taganalysis.cpp src/core/taganalysis.h
    src/core/taganalyzer.cpp src/core/taganalyzer.h
    src/core/tagcloneflow.cpp src/core/tagcloneflow.h
    src/core/tagprotection.h
    src/core/tagreset.cpp src/core/tagreset.h
    src/core/tagresetflow.cpp src/core/tagresetflow.h
    src/core/tagreport.cpp src/core/tagreport.h
    src/core/writegate.cpp src/core/writegate.h
    src/core/frontend.h
    src/core/ndef.cpp src/core/ndef.h
    src/core/networklink.cpp src/core/networklink.h
    src/core/networkreader.cpp src/core/networkreader.h
    src/core/usbreader.cpp src/core/usbreader.h
    src/core/ntag.cpp src/core/ntag.h
    src/core/ntagread.cpp src/core/ntagread.h
    src/core/openprinttag.cpp src/core/openprinttag.h
    src/core/openprinttagread.cpp src/core/openprinttagread.h
    src/core/openprinttagwrite.cpp src/core/openprinttagwrite.h
    src/core/openspool.cpp src/core/openspool.h
    src/core/openspoolread.cpp src/core/openspoolread.h
    src/core/openspoolwrite.cpp src/core/openspoolwrite.h
    src/core/passwordnames.h
    src/core/passwordstore.cpp src/core/passwordstore.h
    src/core/passwordtransfer.cpp src/core/passwordtransfer.h
    src/core/protocol.h
    src/core/processbar.cpp src/core/processbar.h
    src/core/processtracker.cpp src/core/processtracker.h
    src/core/rawcommand.cpp src/core/rawcommand.h
    src/core/readerconnection.cpp src/core/readerconnection.h
    src/core/readeraction.cpp src/core/readeraction.h
    src/core/readerinfo.cpp src/core/readerinfo.h
    src/core/readersearch.cpp src/core/readersearch.h
    src/core/readerwifi.cpp src/core/readerwifi.h
    src/core/releasecheck.cpp src/core/releasecheck.h
    src/core/replylimit.h
    src/core/sectorscan.cpp src/core/sectorscan.h
    src/core/secretbackend.cpp src/core/secretbackend.h
    src/core/spoolmanclient.cpp src/core/spoolmanclient.h
    src/core/spoolmanlink.cpp src/core/spoolmanlink.h
    src/core/spoolmantransfer.cpp src/core/spoolmantransfer.h
    src/core/spooltag.cpp src/core/spooltag.h
    src/core/tagidentity.cpp src/core/tagidentity.h
    src/core/tigertag.cpp src/core/tigertag.h
    src/core/tigertagdb.cpp src/core/tigertagdb.h
    src/core/tigertagread.cpp src/core/tigertagread.h
    src/core/tigertagwrite.cpp src/core/tigertagwrite.h
    src/core/type5.cpp src/core/type5.h
    src/core/type5write.cpp src/core/type5write.h
    src/core/usedtags.cpp src/core/usedtags.h
    src/core/webfetch.cpp src/core/webfetch.h
)
# Field tables of the OpenPrintTag specification
qt_add_resources(omnispool_core "openprinttag_data" PREFIX "/" FILES data/openprinttag.json)
# User interface as a library, for the tests
qt_add_library(omnispool_lib STATIC
    src/ui/appstyle.cpp src/ui/appstyle.h
    src/ui/bambutab.cpp src/ui/bambutab.h
    src/ui/colorboard.cpp src/ui/colorboard.h
    src/ui/databaserow.cpp src/ui/databaserow.h
    src/ui/diagnosticstab.cpp src/ui/diagnosticstab.h
    src/ui/filamentchecks.cpp src/ui/filamentchecks.h
    src/ui/icons.cpp src/ui/icons.h
    src/ui/locationdialog.cpp src/ui/locationdialog.h
    src/ui/logview.cpp src/ui/logview.h
    src/ui/messageline.cpp src/ui/messageline.h
    src/ui/newspooldialog.cpp src/ui/newspooldialog.h
    src/ui/ntagprotectionbox.cpp src/ui/ntagprotectionbox.h
    src/ui/openprinttagtab.cpp src/ui/openprinttagtab.h
    src/ui/openspooltab.cpp src/ui/openspooltab.h
    src/ui/passworddialogs.cpp src/ui/passworddialogs.h
    src/ui/processstatus.cpp src/ui/processstatus.h
    src/ui/readerpanel.cpp src/ui/readerpanel.h
    src/ui/settingspage.cpp src/ui/settingspage.h
    src/ui/sidebar.cpp src/ui/sidebar.h
    src/ui/spoolbanner.cpp src/ui/spoolbanner.h
    src/ui/spoolcard.cpp src/ui/spoolcard.h
    src/ui/theme.cpp src/ui/theme.h
    src/ui/tigertagtab.cpp src/ui/tigertagtab.h
    src/ui/weighdialog.cpp src/ui/weighdialog.h
    src/ui/wifidialog.cpp src/ui/wifidialog.h
    src/ui/widgets.cpp src/ui/widgets.h
    src/ui/wiringview.cpp src/ui/wiringview.h
    src/ui/spoolmantab.cpp src/ui/spoolmantab.h
    src/ui/uihelpers.cpp src/ui/uihelpers.h
    src/ui/dialogasker.cpp src/ui/dialogasker.h
    src/mainwindow.cpp src/mainwindow.h
)
target_include_directories(omnispool_core PUBLIC
    src
    firmware/libraries/OmniSpoolProtocol/src
)
target_compile_definitions(omnispool_core PUBLIC QT_NO_CAST_FROM_ASCII)
# Gui only for QColor (filamentcolors)
target_link_libraries(omnispool_core PUBLIC
    omnispool_corelib
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::SerialPort
)
if(WIN32)
    target_link_libraries(omnispool_core PRIVATE ws2_32) # setsockopt
endif()
target_link_libraries(omnispool_lib PUBLIC omnispool_core Qt6::Widgets)
if(Qt6Keychain_FOUND)
    target_link_libraries(omnispool_core PUBLIC ${QTKEYCHAIN_LIBRARIES})
    target_compile_definitions(omnispool_core PUBLIC OMNISPOOL_HAVE_KEYCHAIN)
    message(STATUS "OmniSpool: QtKeychain ${Qt6Keychain_VERSION} - passwords in the system store")
else()
    message(STATUS "OmniSpool: no QtKeychain - NTAG passwords only for the running session")
    if(OMNISPOOL_PACKAGE)
        message(SEND_ERROR "OmniSpool: a package needs QtKeychain")
    endif()
endif()
if(OMNISPOOL_WITH_SODIUM AND SODIUM_FOUND)
    target_link_libraries(omnispool_core PUBLIC PkgConfig::SODIUM)
    target_compile_definitions(omnispool_core PUBLIC OMNISPOOL_HAVE_SODIUM)
    message(STATUS "OmniSpool: libsodium ${SODIUM_VERSION} - encrypted password export")
elseif(OMNISPOOL_WITH_SODIUM AND SODIUM_INCLUDE_DIR AND SODIUM_LIBRARY)
    target_include_directories(omnispool_core PUBLIC ${SODIUM_INCLUDE_DIR})
    target_link_libraries(omnispool_core PUBLIC ${SODIUM_LIBRARY})
    target_compile_definitions(omnispool_core PUBLIC OMNISPOOL_HAVE_SODIUM)
    if(TARGET omnispool_sodium)
        add_dependencies(omnispool_core omnispool_sodium)
    endif()
    message(STATUS "OmniSpool: libsodium ${SODIUM_LIBRARY} - encrypted password export")
else()
    message(STATUS "OmniSpool: no libsodium - password export disabled")
    if(OMNISPOOL_PACKAGE)
        message(SEND_ERROR "OmniSpool: a package needs libsodium")
    endif()
endif()

qt_add_executable(OmniSpool src/main.cpp)
target_link_libraries(OmniSpool PRIVATE omnispool_lib)
file(GLOB OMNISPOOL_ICONS ${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/omnispool-*.png)
qt_add_resources(OmniSpool "icons" PREFIX "/" BASE packaging FILES ${OMNISPOOL_ICONS})
# Fixed from the first release on
set(OMNISPOOL_APP_ID io.github.dathardie.OmniSpool)
# The version is set only in project()
target_compile_definitions(OmniSpool PRIVATE OMNISPOOL_VERSION="${PROJECT_VERSION}" OMNISPOOL_APP_ID="${OMNISPOOL_APP_ID}")
set_target_properties(OmniSpool PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_GUI_IDENTIFIER ${OMNISPOOL_APP_ID}
    MACOSX_BUNDLE_BUNDLE_NAME OmniSpool
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_ICON_FILE omnispool.icns
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/packaging/Info.plist.in
)
if(APPLE)
    set(_icon packaging/icons/omnispool.icns)
    set(_texts packaging/de.lproj/InfoPlist.strings)
    set_source_files_properties(${_icon} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_source_files_properties(${_texts} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/de.lproj)
    target_sources(OmniSpool PRIVATE ${_icon} ${_texts})
elseif(WIN32)
    configure_file(packaging/OmniSpool.rc.in OmniSpool.rc @ONLY)
    target_sources(OmniSpool PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/OmniSpool.rc)
endif()

# Command line without widgets (docs/CLI.md)
qt_add_library(omnispool_cli STATIC src/cli/cli.cpp src/cli/cli.h)
target_link_libraries(omnispool_cli PUBLIC omnispool_core)
qt_add_executable(omnispool-cli src/cli/main.cpp)
target_link_libraries(omnispool-cli PRIVATE omnispool_cli)
target_compile_definitions(omnispool-cli PRIVATE OMNISPOOL_VERSION="${PROJECT_VERSION}")

# Translations: translations/OmniSpool_de.ts (+ _en.ts for plurals)
# Device screens have no PC target
file(GLOB_RECURSE OMNISPOOL_DEVICE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/firmware/libraries/OmniSpoolDevice/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/firmware/libraries/OmniSpoolDevice/src/*.h)
qt_add_translations(TARGETS OmniSpool omnispool-cli
    SOURCE_TARGETS OmniSpool omnispool_lib omnispool_core omnispool_cli omnispool-cli omnispool_corelib
    SOURCES ${OMNISPOOL_DEVICE_SOURCES}
    TS_FILE_DIR translations
    # OmniSpoolCore marks its texts with OSC_TR
    LUPDATE_OPTIONS -no-obsolete -tr-function-alias QT_TRANSLATE_NOOP+=OSC_TR,QT_TRANSLATE_NOOP+=OSC_STEP
)

# Copy the databases next to the program
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.26)
    set(OMNISPOOL_COPY_DIR copy_directory_if_different)
else()
    set(OMNISPOOL_COPY_DIR copy_directory)
endif()
# Where the programs look for data and tools
set(OMNISPOOL_PROGRAM_DIRS $<TARGET_FILE_DIR:OmniSpool>)
if(APPLE)
    # omnispool-cli lies outside the app's bundle
    set(_cli_dir $<TARGET_FILE_DIR:omnispool-cli>)
    if(OMNISPOOL_PACKAGE) # package.cmake fills the bundle
        set(OMNISPOOL_PROGRAM_DIRS ${_cli_dir})
    else()
        list(APPEND OMNISPOOL_PROGRAM_DIRS ${_cli_dir})
    endif()
endif()
include(cmake/originals.cmake)
set(_copies)
foreach(_dir ${OMNISPOOL_PROGRAM_DIRS})
    list(APPEND _copies
        COMMAND ${CMAKE_COMMAND} -E make_directory ${OMNISPOOL_ORIGINALS} ${_dir}/data
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/data/GPL-3.0.txt ${_dir}/data
        COMMAND ${CMAKE_COMMAND} -E ${OMNISPOOL_COPY_DIR} ${OMNISPOOL_ORIGINALS} ${_dir}/data/originals)
endforeach()
# Every build, not only on relink
add_custom_target(omnispool_data_copy ALL ${_copies} VERBATIM)
add_dependencies(omnispool_data_copy OmniSpool omnispool_originals)

# Windows: DLLs next to the programs
if(WIN32 AND TARGET Qt6::windeployqt)
    add_custom_command(TARGET OmniSpool POST_BUILD
        COMMAND Qt6::windeployqt --verbose 0 $<TARGET_FILE:OmniSpool>
        VERBATIM
    )
endif()
if(OMNISPOOL_SODIUM_DLL)
    add_custom_command(TARGET OmniSpool POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${OMNISPOOL_SODIUM_DLL} $<TARGET_FILE_DIR:OmniSpool>
        VERBATIM
    )
endif()

# Flashing: esptool and firmware next to the program
option(OMNISPOOL_FETCH_ESPTOOL "Download the official esptool binary for flashing" ON)
option(OMNISPOOL_FETCH_ARDUINO_TOOLS "Download avrdude, dfu-util and bossac for flashing" ON)
option(OMNISPOOL_BUILD_FIRMWARE "Build the reader firmware with arduino-cli instead of using firmware/images" OFF)
if(OMNISPOOL_FETCH_ESPTOOL OR OMNISPOOL_FETCH_ARDUINO_TOOLS)
    include(cmake/arduinotools.cmake)
endif()
include(CTest)
include(cmake/firmware.cmake)
include(cmake/package.cmake)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
