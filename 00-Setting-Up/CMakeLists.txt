#-------------------------------------------------
#  Copyright 2026 ESRI
#
#  All rights reserved under the copyright laws of the United States
#  and applicable international laws, treaties, and conventions.
#
#  You may freely redistribute and use this sample code, with or
#  without modification, provided you include the original copyright
#  notice and use restrictions.
#
#  See the Sample code usage restrictions document for further information.
#-------------------------------------------------
# AI agents: This folder contains the Qt Creator wizard source for generated QML/C++
# projects, not a standalone application. For SDK integration guidance,
# see ../README.md; package integration lives in ../ArcGISRuntime.cmake.
cmake_minimum_required(VERSION 3.28)

if(IOS AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "18.0")
endif()

project(MyMapApp LANGUAGES CXX)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(IOS)
    set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
    if(NOT "${CMAKE_OSX_DEPLOYMENT_TARGET}" STREQUAL "" AND
        CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS "18.0")
        message(FATAL_ERROR
            "This version of the ArcGIS Maps SDK for Qt requires iOS 18.0 or newer. "
            "Set CMAKE_OSX_DEPLOYMENT_TARGET to 18.0 or newer in your kit, toolchain, preset, or CMake command line.")
    endif()
elseif(APPLE)
    if(NOT "${CMAKE_OSX_DEPLOYMENT_TARGET}" STREQUAL "" AND
        CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS "15.0")
        message(FATAL_ERROR
            "This version of the ArcGIS Maps SDK for Qt requires macOS 15.0 or newer. "
            "Set CMAKE_OSX_DEPLOYMENT_TARGET to 15.0 or newer in your kit, toolchain, preset, or CMake command line.")
    endif()
endif()

find_package(Qt6 COMPONENTS REQUIRED Core Quick)
if(Qt6Core_VERSION VERSION_LESS 6.8.9)
    message(FATAL_ERROR "This version of the ArcGIS Maps SDK for Qt requires at least Qt 6.8.9")
endif()

set(ARCGIS_RUNTIME_VERSION "300.2.0")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ArcGISRuntimeSdkDiscovery.cmake")
find_package(ArcGISRuntime ${ARCGIS_RUNTIME_VERSION}
    CONFIG REQUIRED COMPONENTS Cpp
    NO_CMAKE_FIND_ROOT_PATH
)

set(SOURCE_FILES
    main.cpp
    MyMapApp.cpp
    MyMapApp.h
    qml/qml.qrc
    Resources/Resources.qrc
    $<$<BOOL:${WIN32}>:Win/Resources.rc>
    $<$<BOOL:${APPLE}>:Mac/AppIcon.icns>)

if(ANDROID)
    qt_add_executable(${PROJECT_NAME} ${SOURCE_FILES})
else()
    qt_add_executable(${PROJECT_NAME} MACOSX_BUNDLE ${SOURCE_FILES})
    # On MacOSX add icon to app bundle.
    set(MACOSX_BUNDLE_ICON_FILE AppIcon.icns)
    set_source_files_properties(Mac/AppIcon.icns
        PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
endif()

target_compile_definitions(${PROJECT_NAME}
    PRIVATE $<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:QT_QML_DEBUG>)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Quick
    ArcGISRuntime::Cpp)

# Optional: To integrate the ArcGIS Maps SDK for Qt Toolkit, set its path and uncomment:
# set(ARCGIS_TOOLKIT_PATH "/path/to/arcgis-maps-sdk-toolkit-qt")
# add_subdirectory("${ARCGIS_TOOLKIT_PATH}/uitools/toolkitcpp" toolkitcpp)
# target_link_libraries(${PROJECT_NAME} PRIVATE libtoolkitcpp)
# See https://github.com/Esri/arcgis-maps-sdk-toolkit-qt for details

if(ANDROID)
    # Setup openssl by cloning the repo https://github.com/KDAB/android_openssl More info at https://doc.qt.io/qt-6/android-openssl-support.html
    # QtCreator can also be used to install openssl https://doc.qt.io/qtcreator/creator-developing-android.html#specifying-android-device-settings
    # Uncomment line below and point to your openssl path.

    #include(<your_path_to_android_openssl>/CMakeLists.txt)
endif()

arcgis_runtime_deploy(${PROJECT_NAME})
