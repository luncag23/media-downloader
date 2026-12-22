cmake_minimum_required(VERSION 3.20)
project(MediaDownloader VERSION 1.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

set(PROJECT_SOURCES
    src/main.cpp
    src/Config.h
    src/Config.cpp
    src/Downloader.h
    src/Downloader.cpp
    src/MainWindow.h
    src/MainWindow.cpp
)

if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/app.rc")
    list(APPEND PROJECT_SOURCES assets/app.rc)
endif()

qt_add_executable(MediaDownloader
    MANUAL_FINALIZATION
    ${PROJECT_SOURCES}
)

target_link_libraries(MediaDownloader PRIVATE
    Qt6::Widgets
    Qt6::Network
)

set_target_properties(MediaDownloader PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

qt_finalize_executable(MediaDownloader)

if(WIN32)
    get_target_property(_qmake_executable Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qmake_executable}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")

    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET MediaDownloader POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                --no-system-d3d-compiler
                --no-translations
                "$<TARGET_FILE:MediaDownloader>"
            COMMENT "Running windeployqt..."
        )
    endif()
endif()