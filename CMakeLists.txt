cmake_minimum_required(VERSION 3.22)
project(Phos LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick Widgets DBus)
find_package(KF6Config REQUIRED)
find_package(KF6CoreAddons REQUIRED)
find_package(KF6WindowSystem REQUIRED)
find_package(KF6StatusNotifierItem REQUIRED)
find_package(LayerShellQt REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(Epoxy REQUIRED IMPORTED_TARGET epoxy)
find_path(KWIN_INCLUDE effect/effect.h PATH_SUFFIXES kwin REQUIRED)
find_library(KWIN_LIBRARY kwin REQUIRED)

# Keep the original internal ID so existing installations retain settings.
add_library(grappa MODULE effect.cpp shader.qrc)
target_include_directories(grappa PRIVATE ${KWIN_INCLUDE})
target_link_libraries(grappa PRIVATE ${KWIN_LIBRARY} Qt6::Quick Qt6::Widgets
    Qt6::DBus KF6::CoreAddons KF6::ConfigCore KF6::WindowSystem PkgConfig::Epoxy)
set_target_properties(grappa PROPERTIES PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/kwin/effects/plugins")

add_executable(phos-panel panel.cpp tray.h panel.qrc)
target_link_libraries(phos-panel PRIVATE Qt6::Widgets Qt6::DBus
    KF6::StatusNotifierItem LayerShellQt::Interface)
