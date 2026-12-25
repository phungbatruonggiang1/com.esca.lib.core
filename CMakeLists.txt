cmake_minimum_required(VERSION 3.16)
project(esca-core VERSION 0.1.0 LANGUAGES CXX)

# libesca-core: the frame every ESCA service is built on (SDD-01).
#   esca::Service    event loop, READY/WATCHDOG, signals, reload, state reports
#   esca::Config     layered INI configuration
#   esca::log        journald with ESCA fields
#   esca::error      the platform's D-Bus error names
#   esca::GuardClient, esca::LevelWatcher   esca-guardd from the service side
#   esca::Sha256

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDBUSCPP REQUIRED IMPORTED_TARGET sdbus-c++)
pkg_check_modules(SYSTEMD REQUIRED IMPORTED_TARGET libsystemd)

add_library(esca-core SHARED
    src/config.cpp
    src/errors.cpp
    src/guard.cpp
    src/log.cpp
    src/service.cpp
    src/sha256.cpp)
target_include_directories(esca-core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(esca-core PUBLIC PkgConfig::SDBUSCPP PRIVATE PkgConfig::SYSTEMD)
target_compile_options(esca-core PRIVATE -Wall -Wextra)
set_target_properties(esca-core PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION 1)

install(TARGETS esca-core LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/esca DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
configure_file(data/esca-core.pc.in esca-core.pc @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/esca-core.pc DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)

option(ESCA_CORE_TESTS "Build the tests" ON)
if(ESCA_CORE_TESTS)
    add_executable(esca-core-test test/core_test.cpp)
    target_link_libraries(esca-core-test PRIVATE esca-core)
    enable_testing()
    add_test(NAME esca-core-test COMMAND esca-core-test)
endif()
