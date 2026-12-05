cmake_minimum_required(VERSION 3.22.1)
project(oculusgame C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB GAME_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/game/*.cpp)
file(GLOB XR_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/xr/*.cpp)
file(GLOB RENDER_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/render/*.cpp)
file(GLOB AUDIO_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/audio/*.cpp)

add_library(oculusgame SHARED
        native_main.cpp
        ${CMAKE_ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c
        ${GAME_SOURCES}
        ${XR_SOURCES}
        ${RENDER_SOURCES}
        ${AUDIO_SOURCES})

target_include_directories(oculusgame PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_ANDROID_NDK}/sources/android/native_app_glue)

# OpenXR headers and loader come from the org.khronos.openxr:openxr_loader_for_android prefab AAR.
find_package(OpenXR REQUIRED CONFIG)

target_link_libraries(oculusgame
        android
        log
        EGL
        GLESv3
        aaudio
        OpenXR::openxr_loader)
