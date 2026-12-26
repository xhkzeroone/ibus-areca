cmake_minimum_required(VERSION 3.20)
project(ibus-areca VERSION 0.1.34 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)
include(CTest)

# compile_commands.json cho clang-tidy và editor; đặt trước mọi target.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Tắt mặc định để build thường không chậm đi. Bật thì clang-tidy chạy kèm
# mỗi file C++ khi compile, theo .clang-tidy ở gốc repo.
option(ARECA_CLANG_TIDY "Run clang-tidy on C++ sources while building" OFF)
if(ARECA_CLANG_TIDY)
    find_program(CLANG_TIDY_EXECUTABLE NAMES clang-tidy REQUIRED)
    set(CMAKE_CXX_CLANG_TIDY "${CLANG_TIDY_EXECUTABLE}")
endif()
find_package(PkgConfig REQUIRED)
find_program(GO_EXECUTABLE go REQUIRED)
pkg_check_modules(GLIB REQUIRED IMPORTED_TARGET glib-2.0)

set(BAMBOO_BRIDGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/bamboo-bridge")
set(BAMBOO_ARCHIVE "${CMAKE_CURRENT_BINARY_DIR}/libareca-bamboo.a")
file(GLOB BAMBOO_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/bamboo/bamboo-core/*.go")

add_custom_command(
    OUTPUT "${BAMBOO_ARCHIVE}" "${CMAKE_CURRENT_BINARY_DIR}/libareca-bamboo.h"
    COMMAND "${CMAKE_COMMAND}" -E env
            "GOCACHE=${CMAKE_CURRENT_BINARY_DIR}/go-build-cache"
            "${GO_EXECUTABLE}" build -buildvcs=false -buildmode=c-archive
            -o "${BAMBOO_ARCHIVE}" .
    WORKING_DIRECTORY "${BAMBOO_BRIDGE_DIR}"
    DEPENDS
        "${BAMBOO_BRIDGE_DIR}/go.mod"
        "${BAMBOO_BRIDGE_DIR}/main.go"
        ${BAMBOO_CORE_SOURCES}
    VERBATIM)
add_custom_target(areca-bamboo-bridge DEPENDS "${BAMBOO_ARCHIVE}")

add_library(areca-bamboo STATIC IMPORTED GLOBAL)
set_target_properties(areca-bamboo PROPERTIES IMPORTED_LOCATION "${BAMBOO_ARCHIVE}")
add_dependencies(areca-bamboo areca-bamboo-bridge)

# Phần logic không phụ thuộc IBus, dùng chung cho engine và test.
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)
# Tuỳ chọn: đọc focus X11 để nhận ra ứng dụng Wine. Thiếu thì bỏ qua.
pkg_check_modules(XCB QUIET IMPORTED_TARGET xcb)
pkg_check_modules(DBUS REQUIRED IMPORTED_TARGET dbus-1)
pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)
pkg_check_modules(LIBINPUT REQUIRED IMPORTED_TARGET libinput)
pkg_check_modules(UDEV REQUIRED IMPORTED_TARGET libudev)
pkg_check_modules(LIBEI REQUIRED IMPORTED_TARGET libei-1.0>=1.0)
pkg_check_modules(LIBPORTAL REQUIRED IMPORTED_TARGET libportal>=0.7.1)
find_package(Threads REQUIRED)

add_executable(ibus-areca-mouse-monitor tools/mouse_monitor.cpp)
target_compile_options(ibus-areca-mouse-monitor PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(ibus-areca-mouse-monitor PRIVATE PkgConfig::LIBINPUT PkgConfig::UDEV)
install(TARGETS ibus-areca-mouse-monitor DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}")

add_library(areca-core STATIC
    src/im/action.cpp
    src/im/event.cpp
    src/im/input_context.cpp
    src/im/key.cpp
    src/im/log_writer.cpp
    src/im/raw_config.cpp
    src/atspi/atspi_accessible.cpp
    src/atspi/atspi_connection.cpp
    src/bamboo_engine_adapter.cpp
    src/browser_autocomplete.cpp
    src/emoji_dictionary.cpp
    src/forward_backspace_backend.cpp
    src/input_scheduler.cpp
    src/input_type_detector.cpp
    src/mouse_click_tracker.cpp
    src/native_device.cpp
    src/preedit_logic.cpp
    src/preedit_mode.cpp
    src/program_compatibility.cpp
    src/redirect_mode.cpp
    src/rewrite_mode.cpp
    src/sentence_capitalizer.cpp
    src/surrounding_text_backend.cpp
    src/surrounding_text_restore.cpp
    src/uinput_backspace_backend.cpp
    src/uinput_device.cpp
    src/uinput_shift_select_backend.cpp
    src/window_focus_tracker.cpp
    src/x11_focus_probe.cpp
    src/word_segment.cpp
    src/native_backspace_backend.cpp
    src/native_shift_select_backend.cpp
    src/phrase_suggestion.cpp
)
target_include_directories(areca-core PUBLIC src)
target_compile_options(areca-core PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(areca-core PRIVATE
    ARECA_MOUSE_HELPER_PATH="${CMAKE_INSTALL_FULL_LIBEXECDIR}/ibus-areca-mouse-monitor")
target_link_libraries(areca-core PUBLIC
    areca-bamboo Threads::Threads PkgConfig::GLIB PkgConfig::GIO
    PkgConfig::XKBCOMMON PkgConfig::DBUS PkgConfig::LIBEI PkgConfig::LIBPORTAL
    dl m)
if(XCB_FOUND)
    target_link_libraries(areca-core PUBLIC PkgConfig::XCB)
    target_compile_definitions(areca-core PUBLIC ARECA_HAS_XCB=1)
endif()
if(LIBPORTAL_VERSION VERSION_GREATER_EQUAL 0.8)
    target_compile_definitions(areca-core PRIVATE ARECA_LIBPORTAL_PERSIST=1)
endif()
add_dependencies(areca-core ibus-areca-mouse-monitor)

# Lõi engine dùng chung mọi input context, phụ thuộc host trừu tượng nên test
# được khi chưa có IBus.
add_library(areca-engine STATIC
    src/areca_engine.cpp
    src/areca_engine_actions.cpp
    src/areca_engine_backend.cpp
    src/areca_engine_backend_menu.cpp
    src/areca_engine_config.cpp
    src/areca_engine_emoji.cpp
    src/areca_engine_phrase.cpp
    src/notification/dynamic_island_announcement.cpp
)
target_compile_options(areca-engine PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(areca-engine PRIVATE
    ARECA_PHRASE_DATA_PATH="${CMAKE_INSTALL_FULL_DATADIR}/ibus-areca/phrase-suggestions.tsv"
    ARECA_PHRASE_EN_DATA_PATH="${CMAKE_INSTALL_FULL_DATADIR}/ibus-areca/phrase-suggestions-en.tsv"
    ARECA_PHRASE_IDIOM_DATA_PATH="${CMAKE_INSTALL_FULL_DATADIR}/ibus-areca/phrase-idioms.tsv"
    ARECA_TELEX_EN_DATA_PATH="${CMAKE_INSTALL_FULL_DATADIR}/ibus-areca/telex-english.tsv"
    ARECA_SETTINGS_PATH="${CMAKE_INSTALL_FULL_BINDIR}/ibus-areca-settings")
target_link_libraries(areca-engine PUBLIC areca-core)

if(BUILD_TESTING)
    add_executable(mouse_click_tracker_helper tests/mouse_click_tracker_helper.cpp)
    file(GLOB ARECA_TESTS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/tests"
        CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*_test.cpp")
    foreach(file ${ARECA_TESTS})
        string(REPLACE ".cpp" "" name "${file}")
        add_executable(${name} tests/${name}.cpp)
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)
        target_link_libraries(${name} PRIVATE areca-core)
        add_test(NAME ${name} COMMAND ${name})
    endforeach()
    target_link_libraries(areca_engine_test PRIVATE areca-engine)
    # Logic menu dbusmenu của khay không cần session bus nên test được trực tiếp.
    target_sources(status_notifier_test PRIVATE src/ibus/status_notifier.cpp)
    # Biên dịch lại tracker để trỏ tới helper giả thay vì đường dẫn cài đặt.
    target_sources(mouse_click_tracker_test PRIVATE src/mouse_click_tracker.cpp)
    add_dependencies(mouse_click_tracker_test mouse_click_tracker_helper)
    target_compile_definitions(mouse_click_tracker_test PRIVATE
        ARECA_MOUSE_HELPER_PATH="$<TARGET_FILE:mouse_click_tracker_helper>")
    target_compile_definitions(phrase_suggestion_test PRIVATE
        ARECA_SOURCE_PHRASE_DATA_PATH="${CMAKE_CURRENT_SOURCE_DIR}/data/phrase-suggestions.tsv"
        ARECA_SOURCE_PHRASE_EN_DATA_PATH="${CMAKE_CURRENT_SOURCE_DIR}/data/phrase-suggestions-en.tsv"
        ARECA_SOURCE_PHRASE_IDIOM_DATA_PATH="${CMAKE_CURRENT_SOURCE_DIR}/data/phrase-idioms.tsv"
        ARECA_SOURCE_TELEX_EN_DATA_PATH="${CMAKE_CURRENT_SOURCE_DIR}/data/telex-english.tsv")
endif()

# Engine IBus chỉ build khi có libibus, để phần logic vẫn test được trên máy
# chưa cài IBus.
pkg_check_modules(IBUS QUIET IMPORTED_TARGET ibus-1.0)
if(IBUS_FOUND)
    set(ARECA_EXEC_PATH "${CMAKE_INSTALL_FULL_LIBEXECDIR}/ibus-engine-areca")
    add_executable(ibus-engine-areca
        src/ibus/ibus_emoji_loader.cpp
        src/ibus/ibus_engine.cpp
        src/ibus/ibus_host.cpp
        src/ibus/ibus_input_context.cpp
        src/ibus/main.cpp
        src/ibus/status_notifier.cpp
    )
    target_compile_options(ibus-engine-areca PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(ibus-engine-areca PRIVATE
        ARECA_VERSION="${PROJECT_VERSION}"
        ARECA_EXEC_PATH="${ARECA_EXEC_PATH}"
        ARECA_SETTINGS_PATH="${CMAKE_INSTALL_FULL_BINDIR}/ibus-areca-settings")
    target_link_libraries(ibus-engine-areca PRIVATE areca-engine PkgConfig::IBUS)
    install(TARGETS ibus-engine-areca DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}")

    configure_file(data/areca.xml.in "${CMAKE_CURRENT_BINARY_DIR}/areca.xml" @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/areca.xml"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/ibus/component")
else()
    message(STATUS "libibus not found: skipping ibus-engine-areca")
endif()

# App cài đặt GTK sửa thẳng các file conf; engine tự nạp lại khi file đổi.
install(FILES data/phrase-suggestions.tsv data/phrase-suggestions-en.tsv
        data/phrase-idioms.tsv data/telex-english.tsv
        data/phrase-suggestions-sources.md
        DESTINATION "${CMAKE_INSTALL_DATADIR}/ibus-areca")
# Dựng lại data/telex-english.tsv khi đổi dữ liệu tiếng Anh hay Bamboo; không
# build mặc định.
add_executable(areca-build-telex-english EXCLUDE_FROM_ALL
    scripts/build_telex_english.cpp)
target_link_libraries(areca-build-telex-english PRIVATE areca-core)
install(FILES gtk-settings/areca_settings.py gtk-settings/icon_library.py
        DESTINATION "${CMAKE_INSTALL_DATADIR}/ibus-areca/gtk-settings")
install(DIRECTORY gtk-settings/assets
        DESTINATION "${CMAKE_INSTALL_DATADIR}/ibus-areca/gtk-settings")
install(FILES "icons/hicolor/scalable/apps/ibus-areca-settings.svg"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/ibus-areca/icons/hicolor/scalable/apps")
install(DIRECTORY icons/hicolor DESTINATION "${CMAKE_INSTALL_DATADIR}/icons")
configure_file(data/areca-settings-launcher.in ibus-areca-settings @ONLY)
install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/ibus-areca-settings"
        DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES "data/areca-settings.desktop"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/applications"
        RENAME "io.github.areca.IBusSettings.desktop")
# GNOME Settings mở nút Preferences của engine bằng file này, tên theo engine.
install(FILES "data/ibus-setup-areca.desktop"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")

# Quyền /dev/uinput cho backend Backspace/Shift-select phần cứng và quyền đọc
# chuột cho ibus-areca-mouse-monitor.
install(FILES data/70-areca-pointer.rules data/70-areca-uinput.rules
        DESTINATION "lib/udev/rules.d")
# Bản cũ cài 99-uinput-areca.rules với GROUP=input; cài đè bằng cmake thì
# xoá nó. Bỏ qua khi đóng gói (DESTDIR) vì gói tự xoá file cũ của nó.
install(CODE [[
  if(NOT DEFINED ENV{DESTDIR} OR "$ENV{DESTDIR}" STREQUAL "")
    file(REMOVE "${CMAKE_INSTALL_PREFIX}/lib/udev/rules.d/99-uinput-areca.rules")
  endif()
]])

# Chạy clang-tidy một lượt trên toàn bộ src/, tests/, tools/:
#   cmake --build build --target clang-tidy
find_program(RUN_CLANG_TIDY_EXECUTABLE NAMES run-clang-tidy run-clang-tidy.py)
if(RUN_CLANG_TIDY_EXECUTABLE)
    add_custom_target(clang-tidy
        COMMAND "${RUN_CLANG_TIDY_EXECUTABLE}" -quiet
                -p "${CMAKE_CURRENT_BINARY_DIR}"
                "/(src|tests|tools)/.*\\.cpp$"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        USES_TERMINAL
        VERBATIM)
endif()
