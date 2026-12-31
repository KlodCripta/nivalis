# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.21)
project(Nivalis VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
# Avoid copy relocations for Qt globals across shared library versions.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-fPIC)
endif()
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Quick Qml Positioning Location Sql)

add_library(nivalis_store STATIC src/LocalStore.cpp src/LocalStore.h)
target_include_directories(nivalis_store PUBLIC src)
target_link_libraries(nivalis_store PUBLIC Qt6::Core Qt6::Sql)

add_executable(nivalis src/main.cpp)
target_link_libraries(nivalis PRIVATE nivalis_store Qt6::Gui Qt6::Quick Qt6::Qml
    Qt6::Positioning)
target_compile_definitions(nivalis PRIVATE NIVALIS_VERSION="${PROJECT_VERSION}-dev")
qt_add_resources(nivalis "desktop" PREFIX "/" FILES ui/Main.qml assets/nivalis.png)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    add_executable(test_store tests/StoreTest.cpp)
    target_link_libraries(test_store PRIVATE nivalis_store Qt6::Test)
    add_test(NAME history COMMAND test_store)
    add_executable(test_ui tests/UiTest.cpp)
    target_link_libraries(test_ui PRIVATE nivalis_store Qt6::Quick Qt6::Qml Qt6::Test)
    qt_add_resources(test_ui "ui_test" PREFIX "/" FILES ui/Main.qml assets/nivalis.png)
    add_test(NAME desktop COMMAND test_ui)
    set_tests_properties(desktop PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 25)
endif()
