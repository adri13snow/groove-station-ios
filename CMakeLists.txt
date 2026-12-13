cmake_minimum_required(VERSION 3.21)

# The name lives here and ONLY here: the target, the executable and the
# Android library are all derived from PROJECT_NAME.
project(GroveStation2
    VERSION 2.0.0
    DESCRIPTION "Groovebox and FX station built with Qt Quick"
    LANGUAGES CXX
)

# QML module URI. main.cpp loads the UI through it, so it is kept apart from
# the project name: renaming the app must not break the QML import.
set(APP_QML_URI GrooveApp)

# ---- Guard rails ----
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Use: cmake -S . -B build")
endif()

# Audio code is very slow without optimisation, so on single-config generators
# (Makefiles, Ninja) don't fall back to a build with no flags at all.
get_property(_is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT _is_multi_config AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # for clangd / IDEs

# ---- Qt ----
# One list drives both find_package() and target_link_libraries()
set(APP_QT_COMPONENTS Core Gui Qml Quick)
if(NOT ANDROID AND NOT IOS)
    # Only to try the app on a computer: Android plays through Oboe,
    # iOS through CoreAudio (src/audio/audiooutput_ios.mm)
    list(APPEND APP_QT_COMPONENTS Multimedia)
endif()
find_package(Qt6 6.8 REQUIRED COMPONENTS ${APP_QT_COMPONENTS})
qt_standard_project_setup(REQUIRES 6.8)   # also turns AUTOMOC on

# ---- Executable ----
qt_add_executable(${PROJECT_NAME}
    src/main.cpp

    src/audio/audiooutput.cpp
    src/audio/audiooutput.h

    src/control/controlobject.cpp
    src/control/controlobject.h
    src/control/controlpotmeter.h
    src/control/controlpushbutton.h
    src/control/persistentstate.cpp
    src/control/persistentstate.h
    src/control/qmlcontrolproxy.cpp
    src/control/qmlcontrolproxy.h

    src/engine/fxstation/fxstation.cpp
    src/engine/fxstation/fxstation.h
    src/engine/fxstation/fxstationdsp.h
    src/engine/fxstation/fxstationinstruments.cpp
    src/engine/fxstation/fxstationinstruments.h
    src/engine/fxstation/groovestation.cpp
    src/engine/fxstation/groovestation.h
    src/engine/fxstation/groovesynth.cpp
    src/engine/fxstation/groovesynth.h

    src/util/types.h
)
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

# Warnings on, but only fatal when asked: -DAPP_WARNINGS_AS_ERRORS=ON (CI)
option(APP_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
    if(APP_WARNINGS_AS_ERRORS)
        target_compile_options(${PROJECT_NAME} PRIVATE /WX)
    endif()
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra)
    if(APP_WARNINGS_AS_ERRORS)
        target_compile_options(${PROJECT_NAME} PRIVATE -Werror)
    endif()
endif()

# ---- QML ----
# The files go to the root of the module, so that Main, GrooveStation,
# FxStation and FxStationKnob find each other by name
set(APP_QML_FILES
    qml/Main.qml
    qml/GrooveStation.qml
    qml/FxStation.qml
    qml/FxStationKnob.qml
)
foreach(_qml_file IN LISTS APP_QML_FILES)
    cmake_path(GET _qml_file FILENAME _qml_name)
    set_source_files_properties("${_qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${_qml_name}")
endforeach()

# NO_CACHEGEN: `import Mixxx 1.0` is a type registered by main.cpp, which the
# QML compiler can't see at build time. For the same reason NO_LINT.
qt_add_qml_module(${PROJECT_NAME}
    URI ${APP_QML_URI}
    VERSION 1.0
    NO_CACHEGEN
    NO_LINT
    QML_FILES ${APP_QML_FILES}
)

# ---- Sounds: in the resources, as :/samples/... ----
file(GLOB_RECURSE APP_SAMPLE_FILES
    RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
    CONFIGURE_DEPENDS
    "samples/*.wav"
)
if(APP_SAMPLE_FILES)
    qt_add_resources(${PROJECT_NAME} "samples"
        PREFIX "/"
        BASE "${CMAKE_CURRENT_SOURCE_DIR}"
        FILES ${APP_SAMPLE_FILES}
    )
else()
    message(WARNING "No .wav files found in samples/: ${PROJECT_NAME} will build without sounds")
endif()

# ---- Linking ----
list(TRANSFORM APP_QT_COMPONENTS PREPEND "Qt6::" OUTPUT_VARIABLE APP_QT_LIBS)
target_link_libraries(${PROJECT_NAME} PRIVATE ${APP_QT_LIBS})

# ---- Android ----
if(ANDROID)
    # Qt 6.8 itself requires API 28 (Android 9). Oboe is happy with less: it
    # uses AAudio from API 27 and falls back to OpenSL ES below.
    set(APP_ANDROID_MIN_SDK    28 CACHE STRING "Android minimum SDK version")
    set(APP_ANDROID_TARGET_SDK 35 CACHE STRING "Android target SDK version")

    # 1.0.0 -> 10000, 1.2.3 -> 10203: grows with every release, no manual bump
    math(EXPR APP_ANDROID_VERSION_CODE
        "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")

    # Oboe: static library built from third_party/oboe (see cmake/oboe.cmake)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/oboe.cmake")
    target_link_libraries(${PROJECT_NAME} PRIVATE oboe::oboe log)
    # Android package id (= app identity on the phone). Different from the
    # first release (org.grovestation2.app) so both can be installed together.
    # Keep it equal to the `package` attribute of android/AndroidManifest.xml,
    # which takes precedence over this property.
    set(APP_ANDROID_PACKAGE_NAME "org.grovestation2.app.v20")

    set_target_properties(${PROJECT_NAME} PROPERTIES
        QT_ANDROID_PACKAGE_NAME       "${APP_ANDROID_PACKAGE_NAME}"
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_MIN_SDK_VERSION    ${APP_ANDROID_MIN_SDK}
        QT_ANDROID_TARGET_SDK_VERSION ${APP_ANDROID_TARGET_SDK}
        QT_ANDROID_VERSION_NAME       ${PROJECT_VERSION}
        QT_ANDROID_VERSION_CODE       ${APP_ANDROID_VERSION_CODE}
    )
endif()

# ---- iOS ----
# Build on macOS only (Xcode): see IOS.md. Configure with Qt's qt-cmake:
#   qt-cmake -G Xcode -S . -B build-ios
if(IOS)
    set(APP_IOS_BUNDLE_ID "com.example.groovestation" CACHE STRING
        "iOS bundle identifier: must be unique, use your own (reverse domain)")
    set(APP_IOS_TEAM_ID "" CACHE STRING "Apple Developer Team ID (for signing)")
    set(APP_IOS_DEPLOYMENT_TARGET "16.0" CACHE STRING "iOS minimum version (Qt 6.8 needs 16)")

    set(APP_IOS_SOURCES
        src/audio/audiooutput_ios.mm
        src/platform/ios_support.mm
        src/platform/ios_support.h
    )
    target_sources(${PROJECT_NAME} PRIVATE ${APP_IOS_SOURCES})
    set_source_files_properties(${APP_IOS_SOURCES} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(${PROJECT_NAME} PRIVATE
        "-framework AudioToolbox"
        "-framework AVFoundation"
        "-framework UIKit"
    )
    set_target_properties(${PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST            "${CMAKE_CURRENT_SOURCE_DIR}/ios/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER        "${APP_IOS_BUNDLE_ID}"
        MACOSX_BUNDLE_BUNDLE_NAME           "Groove Station"
        MACOSX_BUNDLE_SHORT_VERSION_STRING  "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION        "${PROJECT_VERSION_MAJOR}${PROJECT_VERSION_MINOR}${PROJECT_VERSION_PATCH}"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY       "1,2"
        XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET   "${APP_IOS_DEPLOYMENT_TARGET}"
        XCODE_ATTRIBUTE_DEVELOPMENT_TEAM             "${APP_IOS_TEAM_ID}"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER    "${APP_IOS_BUNDLE_ID}"
    )
endif()
