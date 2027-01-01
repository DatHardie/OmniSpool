# ENVIRONMENT_MODIFICATION, or the tests find no Qt
if(WIN32 AND CMAKE_VERSION VERSION_LESS 3.22)
    message(FATAL_ERROR "OmniSpool: the tests need CMake 3.22 on Windows, -DBUILD_TESTING=OFF builds without them")
endif()
find_package(Qt6 REQUIRED COMPONENTS Test)

# Never the user's keychain, scans or databases
set(_test_env "QT_QPA_PLATFORM=offscreen" "OMNISPOOL_NO_KEYCHAIN=1"
    "OMNISPOOL_BAMBU_SCANS_DIR=${CMAKE_CURRENT_BINARY_DIR}/no-scans"
    "OMNISPOOL_ORIGINALS_DIR=${CMAKE_CURRENT_BINARY_DIR}/no-originals"
    "OMNISPOOL_SHIPPED_ORIGINALS_DIR=${CMAKE_CURRENT_BINARY_DIR}/no-originals")
if(WIN32)
    # Without a console Qt hides the output
    # The offscreen plugin finds no fonts itself
    file(TO_CMAKE_PATH "$ENV{SystemRoot}/Fonts" _fonts)
    list(APPEND _test_env "QT_FORCE_STDERR_LOGGING=1" "QT_QPA_FONTDIR=${_fonts}")
endif()
# windeployqt leaves out the offscreen plugin
if(WIN32 AND TARGET Qt6::QOffscreenIntegrationPlugin)
    list(APPEND _test_env
        "QT_QPA_PLATFORM_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::QOffscreenIntegrationPlugin>")
endif()

# Starts a test program outside ctest
set(_run ${CMAKE_COMMAND} -E env)
if(WIN32 AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.25)
    # Qt's DLLs, as ctest gets them
    list(APPEND _run --modify "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Test>")
endif()

function(omnispool_add_test name)
    qt_add_executable(${name} ${name}.cpp loopbackdevice.h)
    target_link_libraries(${name} PRIVATE omnispool_lib Qt6::Test)
    target_compile_definitions(${name} PRIVATE
        OMNISPOOL_QM_DIR="${PROJECT_BINARY_DIR}"
    )
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${_test_env}")
    if(WIN32)
        # windeployqt leaves out Qt6Test.dll
        set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Test>")
    endif()
endfunction()

# Reads the databases the build loaded
function(omnispool_use_originals name)
    target_sources(${name} PRIVATE realoriginals.h)
    target_compile_definitions(${name} PRIVATE OMNISPOOL_ORIGINALS="${OMNISPOOL_ORIGINALS}"
        OMNISPOOL_SOURCES_JSON="${PROJECT_SOURCE_DIR}/data/sources.json")
    add_dependencies(${name} omnispool_originals)
endfunction()

set(_osr ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolReaders/src)

omnispool_add_test(tst_corelib)
# The sketch's tag tables and checks, to compare
set(_ino ${PROJECT_SOURCE_DIR}/firmware/OmniSpool/OmniSpool.ino)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_ino})
file(READ ${_ino} _ino_text)
set(_ino_code "")
foreach(_re "enum PiccType [^\n]*" "struct NtagModel {[^}]*}[^\n]*"
        "static const char NTAG213_NAME[^\n]*" "static const char NTAG215_NAME[^\n]*"
        "static const char NTAG216_NAME[^\n]*"
        "static const NtagModel NTAG_MODELS[^\n]*\n[^\n]*\n[^\n]*\n[^\n]*\n}[^\n]*"
        "static PiccType piccType.byte sak. {[^}]*}[^}]*}" "static byte sectorCount.. {[^}]*}"
        "static byte sectorOf.byte blockAddr. {[^}]*}" "static int mfcBlockCount.. {[^}]*}"
        "static bool isTrailer.int block. {[^}]*}" "static bool accessBitsValid[^{]*{[^}]*}")
    string(REGEX MATCH "${_re}" _part "${_ino_text}")
    if("${_part}" STREQUAL "")
        message(FATAL_ERROR "OmniSpool.ino: \"${_re}\" not found, used by tst_corelib")
    endif()
    string(APPEND _ino_code "${_part}\n")
endforeach()
file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/sketch/sketchtables.h CONTENT "${_ino_code}")
target_include_directories(tst_corelib PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/sketch)
# Session of the display boards, without LVGL
set(_osds ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolDevice/src/session)
omnispool_add_test(tst_device)
target_sources(tst_device PRIVATE fakedevice.h fakeoriginals.h fakewifi.h fakenfcv.h fakereaderv.h ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp
    ${_osds}/OsdCard.cpp ${_osds}/OsdCloneMode.cpp ${_osds}/OsdDumps.cpp ${_osds}/OsdFilament.cpp ${_osds}/OsdMode.cpp ${_osds}/OsdPasswords.cpp ${_osds}/OsdReader.cpp
    ${_osds}/OsdSecrets.cpp ${_osds}/OsdSession.cpp ${_osds}/OsdSounds.cpp ${_osds}/OsdTiger.cpp ${_osds}/../data/OsdFilaments.cpp
    ${_osds}/../data/OsdFilamentData.cpp
    ${_osds}/../data/OsdTigerTagData.cpp
    ${_osds}/../data/OsdOpenPrintTag.cpp ${_osds}/../data/OsdOpenPrintTagData.cpp)
target_include_directories(tst_device PRIVATE ${_osr} ${_osds})
omnispool_use_originals(tst_device)
# Data of the tag types on its card
omnispool_add_test(tst_devicedata)
target_sources(tst_devicedata PRIVATE fakearchive.h fakedata.h fakedevice.h fakefiles.h fakegit.h fakeoriginals.h fakeprojects.h ${_osds}/OsdDatabases.cpp ${_osds}/OsdDataInbox.cpp
    ${_osds}/OsdDumps.cpp ${_osds}/OsdLists.cpp ${_osds}/OsdTiger.cpp
    ${_osds}/../data/OsdFilaments.cpp ${_osds}/../data/OsdFilamentData.cpp ${_osds}/../data/OsdFilamentList.cpp)
target_include_directories(tst_devicedata PRIVATE ${_osr} ${_osds})
target_compile_definitions(tst_devicedata PRIVATE PROJECT_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/projects"
    TIGERTAG_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/tigertag")
omnispool_add_test(tst_devicewifi)
target_sources(tst_devicewifi PRIVATE fakedevice.h fakewifi.h ${_osds}/OsdSecrets.cpp ${_osds}/OsdWifi.cpp)
target_include_directories(tst_devicewifi PRIVATE ${_osr} ${_osds})
omnispool_add_test(tst_devicepasswords)
target_sources(tst_devicepasswords PRIVATE fakedevice.h fakehttp.h fakepasswords.h fakewifi.h ${_osds}/OsdDumps.cpp
    ${_osds}/OsdPasswordFiles.cpp ${_osds}/OsdPasswords.cpp ${_osds}/OsdSecrets.cpp ${_osds}/OsdSpoolman.cpp
    ${_osds}/OsdTransfer.cpp ${_osds}/../data/OsdFilaments.cpp ${_osds}/../data/OsdFilamentData.cpp)
target_include_directories(tst_devicepasswords PRIVATE ${_osr} ${_osds})
omnispool_add_test(tst_deviceupdate)
target_sources(tst_deviceupdate PRIVATE fakeupdate.h ${_osds}/OsdUpdate.cpp)
target_include_directories(tst_deviceupdate PRIVATE ${_osds})
omnispool_add_test(tst_devicesounds)
target_sources(tst_devicesounds PRIVATE ${_osds}/OsdSounds.cpp)
target_include_directories(tst_devicesounds PRIVATE ${_osr} ${_osds})
omnispool_add_test(tst_devicespoolman)
target_sources(tst_devicespoolman PRIVATE fakedevice.h fakewifi.h fakehttp.h ${_osds}/OsdSecrets.cpp
    ${_osds}/OsdSpoolman.cpp ${_osds}/../data/OsdFilaments.cpp
    ${_osds}/../data/OsdFilamentData.cpp)
target_include_directories(tst_devicespoolman PRIVATE ${_osr} ${_osds})
omnispool_add_test(tst_readerconnection)
omnispool_add_test(tst_readerinfo)
omnispool_add_test(tst_bambudumpstore)
target_sources(tst_bambudumpstore PRIVATE fakearchive.h fakefiles.h fakegit.h fakeoriginals.h fakeprojects.h)
# Key derivation checked against the loaded dumps
omnispool_use_originals(tst_bambudumpstore)
omnispool_add_test(tst_openspool)
# Type mapping of all materials of SpoolmanDB
omnispool_use_originals(tst_openspool)
omnispool_add_test(tst_filamentcolors)
target_sources(tst_filamentcolors PRIVATE fakearchive.h fakefiles.h fakegit.h fakeoriginals.h fakeprojects.h)
omnispool_add_test(tst_tigertagdb)
target_sources(tst_tigertagdb PRIVATE fakearchive.h fakefiles.h fakegit.h fakeoriginals.h fakeprojects.h)
target_compile_definitions(tst_tigertagdb PRIVATE TIGERTAG_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/tigertag")
omnispool_use_originals(tst_tigertagdb)
omnispool_add_test(tst_databases)
target_sources(tst_databases PRIVATE fakearchive.h fakedatacard.h fakefiles.h fakefwreader.h fakegit.h fakeoriginals.h fakeprojects.h)
target_compile_definitions(tst_databases PRIVATE PROJECT_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/projects")
omnispool_add_test(tst_shippedfiles)
omnispool_add_test(tst_releasecheck)
target_sources(tst_releasecheck PRIVATE fakefiles.h)
omnispool_add_test(tst_originals)
target_sources(tst_originals PRIVATE fakearchive.h fakegit.h)
omnispool_add_test(tst_originalsuse)
target_sources(tst_originalsuse PRIVATE fakearchive.h)
target_compile_definitions(tst_originalsuse PRIVATE TIGERTAG_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/tigertag"
    PROJECT_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/projects")
if(TARGET omnispool_load_originals)
    # The build's step that loads the databases
    omnispool_add_test(tst_loadoriginals)
    target_sources(tst_loadoriginals PRIVATE fakearchive.h fakefiles.h fakegit.h fakeoriginals.h fakeprojects.h)
    target_compile_definitions(tst_loadoriginals PRIVATE LOADER="$<TARGET_FILE:omnispool_load_originals>"
        LOAD_SCRIPT="${PROJECT_SOURCE_DIR}/cmake/load_originals.cmake" CMAKE_PROGRAM="${CMAKE_COMMAND}"
        QT_BIN="$<TARGET_FILE_DIR:Qt6::Core>")
    add_dependencies(tst_loadoriginals omnispool_load_originals)
endif()
omnispool_add_test(tst_passwordstore)
target_sources(tst_passwordstore PRIVATE fakeserial.h)
omnispool_add_test(tst_keychain)
omnispool_add_test(tst_spoolman)
target_sources(tst_spoolman PRIVATE fakeserial.h fakespoolman.h)
omnispool_add_test(tst_mfc)
omnispool_add_test(tst_tagreset)
target_sources(tst_tagreset PRIVATE fakearchive.h fakefiles.h fakegit.h fakeoriginals.h fakeprojects.h)
omnispool_add_test(tst_tagidentity)
omnispool_add_test(tst_hardware)
target_compile_definitions(tst_hardware PRIVATE OMNISPOOL_FIRMWARE_INO="${PROJECT_SOURCE_DIR}/firmware/OmniSpool/OmniSpool.ino")
# Only on request: ctest says "Skipped", not "Passed"
set_tests_properties(tst_keychain tst_hardware PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP   : Test(Hardware::initTestCase|Keychain::writeReadRemove)")
omnispool_add_test(tst_mainwindow)
target_sources(tst_mainwindow PRIVATE certifiedtiger.h)
# Window sizes again, on simulated screens
get_test_property(tst_mainwindow ENVIRONMENT _window_env)
function(add_window_size_test name width height)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/${name}.json
        "{\"screens\":[{\"name\":\"Screen\",\"x\":0,\"y\":0,\"width\":${width},\"height\":${height},\"logicalDpi\":96,\"logicalBaseDpi\":96,\"dpr\":1}]}")
    add_test(NAME ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMAND tst_mainwindow startSize fitsFullHd dialogsFitFullHd questionsFitFullHd formsShowWholeNames
            formsUseTheWidth formsScroll formsFitAtStart tabsShowWrappedTextInFull longEntries)
    # Relative: Qt splits the value at every colon
    string(REPLACE "QT_QPA_PLATFORM=offscreen" "QT_QPA_PLATFORM=offscreen:configfile=${name}.json" _env
        "${_window_env}")
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${_env};OMNISPOOL_TEST_SCREEN=${width}x${height}")
    if(WIN32)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Test>")
    endif()
endfunction()
add_window_size_test(tst_mainwindow_fullhd 1920 1080)
# Full HD at 150 %
add_window_size_test(tst_mainwindow_fullhd150 1280 720)
omnispool_add_test(tst_firmwareupdate)
target_sources(tst_firmwareupdate PRIVATE fakefwreader.h)
target_compile_definitions(tst_firmwareupdate PRIVATE OMNISPOOL_FIRMWARE_IMAGES="${PROJECT_SOURCE_DIR}/firmware/images")
omnispool_add_test(tst_readerwifi)
target_sources(tst_readerwifi PRIVATE fakefwreader.h)
omnispool_add_test(tst_network)
target_sources(tst_network PRIVATE fakefwreader.h fakenetreader.h)
omnispool_add_test(tst_firmwareflasher)
# Firmware pin tables against the app
target_compile_definitions(tst_firmwareflasher PRIVATE
    OMNISPOOL_FIRMWARE_INO="${PROJECT_SOURCE_DIR}/firmware/OmniSpool/OmniSpool.ino"
    OMNISPOOL_FIRMWARE_CMAKE="${PROJECT_SOURCE_DIR}/cmake/firmware.cmake"
    OMNISPOOL_FIRMWARE_IMAGES="${PROJECT_SOURCE_DIR}/firmware/images")
omnispool_use_originals(tst_firmwareflasher) # numbers in the README
# Firmware reader drivers against chip models
target_sources(tst_mainwindow PRIVATE fakearchive.h fakedatacard.h fakefiles.h fakefwreader.h fakegit.h fakenetreader.h fakenfcv.h
    fakeoriginals.h fakeprojects.h fakereaderv.h fakeserial.h fakespoolman.h ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp)
target_include_directories(tst_mainwindow PRIVATE ${_osr})
target_compile_definitions(tst_mainwindow PRIVATE TIGERTAG_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/tigertag")
omnispool_add_test(tst_readers)
target_sources(tst_readers PRIVATE fakerc522.h readerchecks.h ${_osr}/OsrReader.cpp
    ${_osr}/OsrMfrc522.cpp)
target_include_directories(tst_readers PRIVATE ${_osr})
omnispool_add_test(tst_i15)
target_sources(tst_i15 PRIVATE fakenfcv.h ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp)
target_include_directories(tst_i15 PRIVATE ${_osr})
omnispool_add_test(tst_type5)
target_sources(tst_type5 PRIVATE fakenfcv.h fakereaderv.h ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp)
target_include_directories(tst_type5 PRIVATE ${_osr})
omnispool_add_test(tst_openprinttag)
target_compile_definitions(tst_openprinttag PRIVATE OPT_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/openprinttag")
target_sources(tst_openprinttag PRIVATE fakenfcv.h fakereaderv.h ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp)
target_include_directories(tst_openprinttag PRIVATE ${_osr})
omnispool_add_test(tst_tagclone)
target_sources(tst_tagclone PRIVATE fakenfcv.h fakereaderv.h ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp)
target_include_directories(tst_tagclone PRIVATE ${_osr})
omnispool_add_test(tst_pn532)
target_sources(tst_pn532 PRIVATE fakerc522.h readerchecks.h fakepn532.h ${_osr}/OsrReader.cpp ${_osr}/OsrPn532.cpp)
target_include_directories(tst_pn532 PRIVATE ${_osr})
omnispool_add_test(tst_clrc663)
target_sources(tst_clrc663 PRIVATE fakerc522.h readerchecks.h fakeclrc663.h fakenfcv.h ${_osr}/OsrReader.cpp
    ${_osr}/OsrClrc663.cpp ${_osr}/OsrI15.cpp)
target_include_directories(tst_clrc663 PRIVATE ${_osr})
omnispool_add_test(tst_pn5180)
target_sources(tst_pn5180 PRIVATE fakerc522.h readerchecks.h fakepn5180.h fakenfcv.h ${_osr}/OsrReader.cpp
    ${_osr}/OsrPn5180.cpp ${_osr}/OsrI15.cpp)
target_include_directories(tst_pn5180 PRIVATE ${_osr})
omnispool_add_test(tst_pn71xx)
target_sources(tst_pn71xx PRIVATE fakerc522.h readerchecks.h fakepn71xx.h fakenfcv.h ${_osr}/OsrReader.cpp
    ${_osr}/OsrPn71xx.cpp ${_osr}/OsrI15.cpp)
target_include_directories(tst_pn71xx PRIVATE ${_osr})
omnispool_add_test(tst_st25r3916)
target_sources(tst_st25r3916 PRIVATE fakerc522.h fakecrypto1.h fakest25r3916.h ${_osr}/OsrReader.cpp
    ${_osr}/OsrCrypto1.cpp ${_osr}/OsrSt25r3916.cpp)
target_include_directories(tst_st25r3916 PRIVATE ${_osr})
# The unchanged sketch on a simulated board (arduino/)
set(_osrall ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp ${_osr}/OsrMfrc522.cpp ${_osr}/OsrPn532.cpp ${_osr}/OsrClrc663.cpp
    ${_osr}/OsrPn5180.cpp ${_osr}/OsrPn71xx.cpp ${_osr}/OsrCrypto1.cpp ${_osr}/OsrSt25r3916.cpp)
function(omnispool_add_sketch_test name)
    omnispool_add_test(${name})
    target_sources(${name} PRIVATE sketchboard.h fakewires.h noise.h readerchecks.h arduino/sim.h arduino/sketch.cpp ${_osrall})
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/arduino
        ${PROJECT_SOURCE_DIR}/firmware/OmniSpool ${_osr})
    target_compile_definitions(${name} PRIVATE
        OMNISPOOL_PROTOCOL_MD="${PROJECT_SOURCE_DIR}/firmware/PROTOCOL.md")
endfunction()
omnispool_add_sketch_test(tst_sketch)
# The flows, also through this sketch
omnispool_add_sketch_test(tst_coreflow)
target_sources(tst_coreflow PRIVATE fakenfcv.h fakereaderv.h noisyreader.h noisyreader.cpp)
if(NOT MSVC) # OmniSpoolUpdate.cpp uses strcasecmp
    # As ESP32, with its network, updates and USB
    set(_osu ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolUpdate/src)
    omnispool_add_sketch_test(tst_sketchnet)
    target_sources(tst_sketchnet PRIVATE sketchesp.h arduino/esp32/esp32.h arduino/esp32/hal/usb_serial_jtag_ll.h
        ${_osu}/OmniSpoolUpdate.cpp ${_osu}/OsuNet.cpp ${_osu}/OsuRelease.cpp ${_osu}/OsuStation.cpp)
    target_include_directories(tst_sketchnet PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/arduino/esp32 ${_osu})
    target_compile_definitions(tst_sketchnet PRIVATE ARDUINO_ARCH_ESP32 ARDUINO_USB_MODE=1)
    # As the display board, with imitated screens
    omnispool_add_sketch_test(tst_sketchdisplay)
    target_sources(tst_sketchdisplay PRIVATE sketchesp.h fakecard.h fakehttp.h fakewifi.h arduino/esp32/esp32.h
        arduino/esp32/hal/usb_serial_jtag_ll.h ${_osu}/OmniSpoolUpdate.cpp ${_osu}/OsuNet.cpp ${_osu}/OsuRelease.cpp
        ${_osds}/OsdPasswords.cpp ${_osds}/OsdSecrets.cpp ${_osds}/OsdSpoolman.cpp ${_osds}/OsdTransfer.cpp
        ${_osds}/OsdDataInbox.cpp ${_osds}/OsdDumps.cpp fakedata.h
        ${_osds}/../data/OsdFilaments.cpp ${_osds}/../data/OsdFilamentData.cpp)
    target_include_directories(tst_sketchdisplay PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/arduino/esp32 ${_osu} ${_osds}
        ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolDevice/src)
    target_compile_definitions(tst_sketchdisplay PRIVATE ARDUINO_ARCH_ESP32 ARDUINO_USB_MODE=1 OMNISPOOL_BOARD_ES3C40P)
else()
    message(STATUS "OmniSpool: no tst_sketchnet and tst_sketchdisplay with MSVC")
endif()

# Tool for data/openprinttag.json, its parser
# An older one may come first in PATH
find_package(Python3 3.12 COMPONENTS Interpreter)
set(_python_ok ${Python3_Interpreter_FOUND})
if(_python_ok)
    # The comment rule of CONTRIBUTING.md
    add_test(NAME tst_comments COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tst_comments.py)
    # PyYAML is often only in the system's Python
    foreach(_python ${Python3_EXECUTABLE} python3 python)
        execute_process(COMMAND ${_python} -c "import pathlib, sys, yaml; assert sys.version_info >= (3, 12); print(pathlib.Path(sys.executable).as_posix())"
            RESULT_VARIABLE _no_yaml OUTPUT_VARIABLE _yaml_python OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(_no_yaml EQUAL 0)
            break()
        endif()
    endforeach()
    if(_no_yaml EQUAL 0)
        add_test(NAME tst_sources COMMAND ${_yaml_python} ${CMAKE_CURRENT_SOURCE_DIR}/tst_sources.py)
    else()
        message(WARNING "OmniSpool: no Python with PyYAML - tst_sources skips the OpenPrintTag parser")
        add_test(NAME tst_sources COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tst_sources.py)
    endif()
else()
    message(WARNING "OmniSpool: no Python 3.12 or newer - tst_comments, tst_sources and tst_release do not run")
endif()

# Reader with a simulated tag, for tst_release
qt_add_executable(fake_reader fake_reader.cpp fakenfcv.h fakereaderv.h ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp)
target_link_libraries(fake_reader PRIVATE omnispool_lib)
target_include_directories(fake_reader PRIVATE ${_osr})
if(_python_ok)
    add_test(NAME tst_release COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tst_release.py
             $<TARGET_FILE:omnispool-cli> $<TARGET_FILE:fake_reader> $<TARGET_FILE:tst_hardware>)
    set_tests_properties(tst_release PROPERTIES ENVIRONMENT "${_test_env}")
    if(WIN32)
        set_tests_properties(tst_release PROPERTIES ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Test>")
    endif()
endif()

# Stand-in for esptool, never touches a port
add_executable(fake_esptool fake_esptool.cpp)
foreach(test tst_mainwindow tst_firmwareflasher tst_firmwareupdate)
    target_compile_definitions(${test} PRIVATE FAKE_ESPTOOL="$<TARGET_FILE:fake_esptool>")
    add_dependencies(${test} fake_esptool)
endforeach()
omnispool_add_test(tst_translations)
omnispool_add_test(tst_dialogasker)
omnispool_add_test(tst_widgets)
omnispool_add_test(tst_cli)
target_sources(tst_cli PRIVATE certifiedtiger.h fakearchive.h fakedatacard.h fakefiles.h fakefwreader.h fakegit.h fakenetreader.h
    fakenfcv.h fakeoriginals.h fakeprojects.h fakereaderv.h fakespoolman.h ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp)
target_include_directories(tst_cli PRIVATE ${_osr})
target_link_libraries(tst_cli PRIVATE omnispool_cli)
target_compile_definitions(tst_cli PRIVATE OMNISPOOL_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    FAKE_ESPTOOL="$<TARGET_FILE:fake_esptool>"
    OMNISPOOL_CLI="$<TARGET_FILE:omnispool-cli>"
    TIGERTAG_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/tigertag")
add_dependencies(tst_cli fake_esptool omnispool-cli)
add_dependencies(tst_translations release_translations)
add_dependencies(tst_mainwindow release_translations)
target_compile_definitions(tst_translations PRIVATE OMNISPOOL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

# README screenshots: needs the databases next to it
omnispool_add_test(tst_screenshots)
target_sources(tst_screenshots PRIVATE fakespoolman.h)
omnispool_use_originals(tst_screenshots)
set_target_properties(tst_screenshots PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
add_dependencies(tst_screenshots omnispool_data_copy release_translations)
add_custom_target(update_screenshots
    COMMAND ${_run} ${_test_env} OMNISPOOL_UPDATE_SCREENSHOTS=1
            "OMNISPOOL_SCREENSHOT_DIR=${PROJECT_SOURCE_DIR}/docs/screenshots"
            $<TARGET_FILE:tst_screenshots>
    DEPENDS tst_screenshots
    COMMENT "Rendering docs/screenshots/*.png"
    VERBATIM
)

# Device texts: table from translations/OmniSpool_de.ts
set(_osd ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolDevice/src/i18n)
omnispool_add_test(tst_devicetexts)
target_sources(tst_devicetexts PRIVATE ${PROJECT_SOURCE_DIR}/tools/devicetexts.cpp
    ${PROJECT_SOURCE_DIR}/tools/devicetexts.h ${_osd}/OsdTexts.cpp ${_osd}/OsdTexts.h ${_osd}/OsdTextsDe.cpp)
target_include_directories(tst_devicetexts PRIVATE ${PROJECT_SOURCE_DIR}/tools ${_osd})
target_compile_definitions(tst_devicetexts PRIVATE OMNISPOOL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_custom_target(update_device_texts
    COMMAND ${_run} OMNISPOOL_UPDATE_DEVICE_TEXTS=1
            $<TARGET_FILE:tst_devicetexts> tableIsCurrent
    DEPENDS tst_devicetexts
    COMMENT "Writing firmware/libraries/OmniSpoolDevice/src/i18n/OsdTextsDe.cpp"
    VERBATIM
)

# Display boards: filament table from SpoolmanDB
set(_osdd ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolDevice/src/data)
omnispool_add_test(tst_devicefilaments)
target_sources(tst_devicefilaments PRIVATE ${PROJECT_SOURCE_DIR}/tools/devicefilaments.cpp
    ${PROJECT_SOURCE_DIR}/tools/devicefilaments.h ${PROJECT_SOURCE_DIR}/tools/devicetexts.cpp
    ${PROJECT_SOURCE_DIR}/tools/devicetexts.h ${_osdd}/OsdFilaments.cpp ${_osdd}/OsdFilaments.h
    ${_osdd}/OsdFilamentData.cpp ${_osdd}/OsdFilamentList.cpp ${_osdd}/OsdFilamentList.h
    fakearchive.h fakefiles.h fakegit.h fakeoriginals.h fakeprojects.h)
target_include_directories(tst_devicefilaments PRIVATE ${PROJECT_SOURCE_DIR}/tools ${_osdd})
target_compile_definitions(tst_devicefilaments PRIVATE OMNISPOOL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
omnispool_use_originals(tst_devicefilaments)
add_custom_target(update_device_filaments
    COMMAND ${_run} OMNISPOOL_UPDATE_DEVICE_FILAMENTS=1
            $<TARGET_FILE:tst_devicefilaments> tableIsCurrent
    DEPENDS tst_devicefilaments
    COMMENT "Writing firmware/libraries/OmniSpoolDevice/src/data/OsdFilamentData.cpp"
    VERBATIM
)

# OpenPrintTag of the display boards: tables from data/openprinttag.json
omnispool_add_test(tst_deviceopenprinttag)
target_sources(tst_deviceopenprinttag PRIVATE ${PROJECT_SOURCE_DIR}/tools/deviceopenprinttag.cpp
    ${PROJECT_SOURCE_DIR}/tools/deviceopenprinttag.h ${PROJECT_SOURCE_DIR}/tools/devicetexts.cpp
    ${PROJECT_SOURCE_DIR}/tools/devicetexts.h ${_osdd}/OsdOpenPrintTag.cpp ${_osdd}/OsdOpenPrintTag.h
    ${_osdd}/OsdOpenPrintTagData.cpp)
target_include_directories(tst_deviceopenprinttag PRIVATE ${PROJECT_SOURCE_DIR}/tools ${_osdd})
target_compile_definitions(tst_deviceopenprinttag PRIVATE OMNISPOOL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_custom_target(update_device_openprinttag
    COMMAND ${_run} OMNISPOOL_UPDATE_DEVICE_OPENPRINTTAG=1
            $<TARGET_FILE:tst_deviceopenprinttag> tableIsCurrent
    DEPENDS tst_deviceopenprinttag
    COMMENT "Writing firmware/libraries/OmniSpoolDevice/src/data/OsdOpenPrintTagData.cpp"
    VERBATIM
)

# TigerTag names of the display boards
omnispool_add_test(tst_devicetigertag)
target_sources(tst_devicetigertag PRIVATE fakedevice.h fakeoriginals.h ${PROJECT_SOURCE_DIR}/tools/devicetigertag.cpp
    ${PROJECT_SOURCE_DIR}/tools/devicetigertag.h ${PROJECT_SOURCE_DIR}/tools/devicetexts.cpp
    ${PROJECT_SOURCE_DIR}/tools/devicetexts.h ${_osdd}/OsdTigerTag.h ${_osdd}/OsdTigerTagData.cpp
    ${_osds}/OsdDumps.cpp ${_osds}/OsdTiger.cpp)
target_include_directories(tst_devicetigertag PRIVATE ${PROJECT_SOURCE_DIR}/tools ${_osr} ${_osds} ${_osdd})
target_compile_definitions(tst_devicetigertag PRIVATE OMNISPOOL_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    TIGERTAG_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/tigertag")
omnispool_use_originals(tst_devicetigertag)
add_custom_target(update_device_tigertag
    COMMAND ${_run} OMNISPOOL_UPDATE_DEVICE_TIGERTAG=1
            $<TARGET_FILE:tst_devicetigertag> tableIsCurrent
    DEPENDS tst_devicetigertag
    COMMENT "Writing firmware/libraries/OmniSpoolDevice/src/data/OsdTigerTagData.cpp"
    VERBATIM
)

# Display screens, with the firmware's LVGL
if(_fw_lvgl AND _fw_font)
    enable_language(C)
    file(GLOB_RECURSE _lvgl_sources ${_fw_lvgl}/lvgl-${_fw_lvgl_version}/src/*.c)
    add_library(omnispool_lvgl STATIC EXCLUDE_FROM_ALL ${_lvgl_sources} ${_fw_font})
    target_include_directories(omnispool_lvgl SYSTEM PUBLIC ${_fw_lvgl} ${_fw_lvgl}/lvgl-${_fw_lvgl_version}
        ${_fw_lvgl}/OmniSpoolFont/src)
    target_compile_definitions(omnispool_lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
    set(_osdu ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolDevice/src/ui)
    omnispool_add_test(tst_deviceui)
    target_sources(tst_deviceui PRIVATE fakedevice.h fakehttp.h fakepasswords.h fakedata.h fakeoriginals.h fakeupdate.h fakewifi.h fakenfcv.h fakereaderv.h
        ${_osr}/OsrReader.cpp ${_osr}/OsrI15.cpp
        ${_osds}/OsdCard.cpp ${_osds}/OsdCloneMode.cpp ${_osds}/OsdDumps.cpp ${_osds}/OsdFilament.cpp ${_osds}/OsdMode.cpp ${_osds}/OsdReader.cpp
        ${_osds}/OsdPasswordFiles.cpp ${_osds}/OsdPasswords.cpp ${_osds}/OsdSecrets.cpp ${_osds}/OsdTransfer.cpp ${_osds}/OsdUpdate.cpp ${_osds}/OsdSession.cpp
        ${_osds}/OsdSounds.cpp ${_osds}/OsdSpoolman.cpp ${_osds}/OsdTiger.cpp
        ${_osds}/OsdDatabases.cpp ${_osds}/OsdDataInbox.cpp ${_osds}/OsdLists.cpp
        ${_osds}/OsdWifi.cpp ${_osdd}/OsdFilaments.cpp ${_osdd}/OsdFilamentData.cpp ${_osdd}/OsdFilamentList.cpp
        ${_osdd}/OsdOpenPrintTag.cpp ${_osdd}/OsdOpenPrintTagData.cpp ${_osdd}/OsdTigerTagData.cpp
        ${_osdu}/OsdFonts.cpp ${_osdu}/OsdFormat.cpp ${_osdu}/OsdKeys.cpp ${_osdu}/OsdList.cpp ${_osdu}/OsdScroll.cpp ${_osdu}/OsdSent.cpp
        ${_osdu}/OsdUi.cpp ${_osdu}/OsdUiBambu.cpp ${_osdu}/OsdUiDatabases.cpp ${_osdu}/OsdUiForm.cpp
        ${_osdu}/OsdUiPasswords.cpp ${_osdu}/OsdUiSetup.cpp ${_osdu}/OsdUiSounds.cpp ${_osdu}/OsdUiSpoolman.cpp ${_osdu}/OsdUiTiger.cpp ${_osdu}/OsdUiUpdate.cpp ${_osdu}/OsdUiWifi.cpp
        ${_osdu}/OsdWidgets.cpp
        ${_osd}/OsdTexts.cpp ${_osd}/OsdTextsDe.cpp)
    target_include_directories(tst_deviceui PRIVATE ${_osr} ${_osds} ${_osdu} ${_osd} ${_osdd})
    target_compile_definitions(tst_deviceui PRIVATE TIGERTAG_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/tigertag")
    target_link_libraries(tst_deviceui PRIVATE omnispool_lvgl)
    # As the display image: without the PC features
    get_target_property(_ui_sources tst_deviceui SOURCES)
    set(_display_sources ${OMNISPOOL_CORELIB_SOURCES})
    foreach(_source ${_ui_sources})
        if(_source MATCHES "/OmniSpoolDevice/src/.*\\.cpp$")
            list(APPEND _display_sources ${_source})
        endif()
    endforeach()
    add_library(omnispool_display_check OBJECT ${_display_sources})
    target_compile_definitions(omnispool_display_check PRIVATE OSC_FEATURE_DEFAULT=0)
    target_include_directories(omnispool_display_check PRIVATE ${_osr} ${_osds} ${_osdu} ${_osd} ${_osdd}
        $<TARGET_PROPERTY:omnispool_corelib,INCLUDE_DIRECTORIES>)
    target_link_libraries(omnispool_display_check PRIVATE omnispool_lvgl)
    add_dependencies(tst_deviceui omnispool_display_check)
    # Their ESP32 layer, on imitations of ESP-IDF
    set(_osdp ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolDevice/src/port)
    set(_port_sources ${_osdp}/OsdAudio.cpp ${_osdp}/OsdDataLoad.cpp ${_osdp}/OsdDevice.cpp ${_osdp}/OsdHttp.cpp ${_osdp}/OsdJson.cpp
        ${_osdp}/OsdKdf.cpp ${_osdp}/OsdLink.cpp ${_osdp}/OsdMemory.cpp ${_osdp}/OsdOta.cpp ${_osdp}/OsdPanel.cpp
        ${_osdp}/OsdRadio.cpp ${_osdp}/OsdSd.cpp ${_osdp}/OsdUnpack.cpp ${_osdp}/OsdVault.cpp)
    if(NOT UNIX)
        message(STATUS "OmniSpool: tst_deviceport and tst_devicescript need Linux or macOS")
    elseif(NOT (OMNISPOOL_WITH_SODIUM AND (SODIUM_FOUND OR (SODIUM_INCLUDE_DIR AND SODIUM_LIBRARY))))
        message(WARNING "OmniSpool: no libsodium - tst_deviceport and tst_devicescript do not run")
    else()
        # The headers they include lead to the imitations
        set(_esp ${CMAKE_CURRENT_BINARY_DIR}/esp)
        foreach(_header Arduino.h Preferences.h Stream.h driver/i2c_master.h driver/i2s_std.h driver/sdmmc_host.h
                driver/spi_master.h esp32-hal-i2c.h esp_core_dump.h esp_crt_bundle.h esp_event.h esp_heap_caps.h
                esp_http_client.h esp_lcd_io_spi.h esp_lcd_panel_io.h esp_netif.h esp_ota_ops.h esp_random.h
                esp_rom_crc.h esp_task_wdt.h esp_timer.h esp_vfs_fat.h esp_wifi.h freertos/FreeRTOS.h
                freertos/idf_additions.h freertos/queue.h freertos/stream_buffer.h freertos/task.h
                mbedtls/platform.h mbedtls/ssl.h mbedtls/x509_crt.h miniz.h nvs.h psa/crypto.h sdkconfig.h)
            file(GENERATE OUTPUT ${_esp}/${_header} CONTENT "#include <fakeesp.h>\n")
        endforeach()
        file(GENERATE OUTPUT ${_esp}/cJSON.h CONTENT "#include <fakecjson.h>\n")
        file(GENERATE OUTPUT ${_esp}/sdmmc_cmd.h CONTENT "#include <fakesdcard.h>\n")
        file(GENERATE OUTPUT ${_esp}/lwip/netdb.h CONTENT "#include <fakenetdb.h>\n")
        file(GENERATE OUTPUT ${_esp}/lwip/sockets.h CONTENT "#include <fakesockets.h>\n")
        set(_port_dirs ${_esp} ${CMAKE_CURRENT_SOURCE_DIR} ${_osr} ${_osds} ${_osdu} ${_osd} ${_osdd} ${_osdp}
            ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolDevice/src
            ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolUpdate/src
            ${PROJECT_SOURCE_DIR}/firmware/libraries/OmniSpoolProtocol/src)
        set(_port_fakes fakecjson.cpp fakecjson.h fakeesp.cpp fakeesp.h fakenetdb.h fakeosu.h fakesdcard.h fakesockets.h)

        omnispool_add_test(tst_deviceport)
        set(_parts ${_port_sources})
        list(REMOVE_ITEM _parts ${_osdp}/OsdDevice.cpp) # the other program
        target_sources(tst_deviceport PRIVATE ${_port_fakes} fakearchive.h fakecard.h fakeoriginals.h ${_parts}
            ${_osds}/OsdDumps.cpp ${_osds}/OsdSecrets.cpp ${_osds}/OsdSounds.cpp
            ${_osds}/OsdSpoolman.cpp ${_osds}/OsdTiger.cpp ${_osdd}/OsdFilaments.cpp ${_osdd}/OsdFilamentData.cpp
            ${_osds}/OsdDatabases.cpp ${_osds}/OsdLists.cpp ${_osdd}/OsdFilamentList.cpp
            ${_osdu}/OsdScroll.cpp ${_osdu}/OsdSent.cpp)
        target_compile_definitions(tst_deviceport PRIVATE ARDUINO_ARCH_ESP32
            PROJECT_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/projects" TIGERTAG_VECTORS="${CMAKE_CURRENT_SOURCE_DIR}/tigertag")

        # Test build with OSD_SCRIPT, all of the screens
        omnispool_add_test(tst_devicescript)
        set(_parts ${_display_sources})
        list(REMOVE_ITEM _parts ${OMNISPOOL_CORELIB_SOURCES})
        target_sources(tst_devicescript PRIVATE ${_port_fakes} device_script.py fakecard.h fakeoriginals.h
            ${_port_sources} ${_parts})
        target_compile_definitions(tst_devicescript PRIVATE ARDUINO_ARCH_ESP32 OSD_SCRIPT
            DEVICE_SCRIPT="${CMAKE_CURRENT_SOURCE_DIR}/device_script.py")
        if(_python_ok)
            target_compile_definitions(tst_devicescript PRIVATE PYTHON="${Python3_EXECUTABLE}")
        endif()

        find_package(Threads REQUIRED)
        foreach(_test tst_deviceport tst_devicescript)
            target_include_directories(${_test} BEFORE PRIVATE ${_port_dirs})
            target_link_libraries(${_test} PRIVATE omnispool_lvgl Threads::Threads)
        endforeach()

        # As the display image: without the PC features
        add_library(omnispool_port_check OBJECT ${_port_sources})
        target_compile_definitions(omnispool_port_check PRIVATE OSC_FEATURE_DEFAULT=0 ARDUINO_ARCH_ESP32)
        target_include_directories(omnispool_port_check BEFORE PRIVATE ${_port_dirs})
        target_link_libraries(omnispool_port_check PRIVATE omnispool_core omnispool_lvgl) # for libsodium
        add_dependencies(tst_deviceport omnispool_port_check)
    endif()
    # Pictures of docs/hardware/lcdwiki-es3c40p.md
    set(_screens ${PROJECT_BINARY_DIR}/device-screens)
    set(_shots ${PROJECT_SOURCE_DIR}/docs/screenshots)
    add_custom_target(update_device_screenshots
        COMMAND ${CMAKE_COMMAND} -E make_directory ${_screens}
        COMMAND ${_run} ${_test_env} "OMNISPOOL_DEVICE_SCREENSHOT_DIR=${_screens}"
                $<TARGET_FILE:tst_deviceui>
        COMMAND ${CMAKE_COMMAND} -E copy ${_screens}/start-all-modes-en.png ${_shots}/device-start.png
        COMMAND ${CMAKE_COMMAND} -E copy ${_screens}/form-en.png ${_shots}/device-openspool.png
        COMMAND ${CMAKE_COMMAND} -E copy ${_screens}/spoolman-spool-linked-en.png ${_shots}/device-spoolman.png
        DEPENDS tst_deviceui
        COMMENT "Rendering docs/screenshots/device-*.png"
        VERBATIM
    )
else()
    message(WARNING "OmniSpool: no LVGL or Noto Sans - tst_deviceui, tst_deviceport and tst_devicescript do not run")
endif()
