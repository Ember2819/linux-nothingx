cmake_minimum_required(VERSION 3.21)
project(nothingx LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB nothingx_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM nothingx_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(nothingx_core STATIC ${nothingx_sources})
target_include_directories(nothingx_core PUBLIC src)
target_link_libraries(nothingx_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus bluetooth)
target_compile_options(nothingx_core PUBLIC -Wall -Wextra)

add_executable(nothingx src/main.cpp src/resources.qrc)
target_link_libraries(nothingx PRIVATE nothingx_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(nothingx_tests tests/nothingx_tests.cpp src/resources.qrc)
target_link_libraries(nothingx_tests PRIVATE nothingx_core Qt6::Test)
add_test(NAME nothingx_tests COMMAND nothingx_tests)
set_tests_properties(nothingx_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

add_executable(protocol_tests tests/protocol_tests.cpp)
target_link_libraries(protocol_tests PRIVATE nothingx_core Qt6::Test)
add_test(NAME protocol_tests COMMAND protocol_tests)

add_executable(bluez_tests tests/bluez_tests.cpp src/resources.qrc)
target_link_libraries(bluez_tests PRIVATE nothingx_core Qt6::Test)
target_link_options(bluez_tests PRIVATE -Wl,--wrap=socket -Wl,--wrap=connect)
add_test(NAME bluez_tests COMMAND dbus-run-session -- $<TARGET_FILE:bluez_tests>)
set_tests_properties(bluez_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=generic;QT_NO_XDG_DESKTOP_PORTAL=1")

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS nothingx RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/nothingx.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/nothingx.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE NOTICE assets/buds/provenance.json DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/nothingx)
