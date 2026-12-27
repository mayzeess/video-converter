cmake_minimum_required(VERSION 3.21)
project(Nokia206Converter VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_add_executable(Nokia206Converter WIN32)
else()
    add_executable(Nokia206Converter WIN32 .gitignore)
endif()
target_sources(Nokia206Converter PRIVATE
    assets/branding.qrc
    src/main.cpp src/window.cpp src/window.h
    src/converter.cpp src/converter.h src/profile.cpp src/profile.h)
target_link_libraries(Nokia206Converter PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
if(MSVC)
    target_compile_options(Nokia206Converter PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/W4>")
endif()

if(WIN32)
    enable_language(RC)
    target_sources(Nokia206Converter PRIVATE assets/app.rc)
    target_include_directories(Nokia206Converter PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/assets")
    set_source_files_properties(assets/app.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/app.ico")
    target_link_libraries(Nokia206Converter PRIVATE dwmapi)
    set(NOKIA_FFMPEG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tools" CACHE PATH
        "Directory containing ffmpeg.exe and ffprobe.exe")
    foreach(tool ffmpeg ffprobe)
        if(NOT EXISTS "${NOKIA_FFMPEG_DIR}/${tool}.exe")
            message(FATAL_ERROR "${tool}.exe is missing from ${NOKIA_FFMPEG_DIR}. Extract the entire project ZIP.")
        endif()
    endforeach()
    add_custom_target(nokia_media_tools
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:Nokia206Converter>/tools"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${NOKIA_FFMPEG_DIR}/ffmpeg.exe" "${NOKIA_FFMPEG_DIR}/ffprobe.exe"
            "$<TARGET_FILE_DIR:Nokia206Converter>/tools"
        VERBATIM)
    add_dependencies(Nokia206Converter nokia_media_tools)
endif()
