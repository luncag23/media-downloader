cmake_minimum_required(VERSION 3.20)
project(MediaDownloader LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

add_executable(MediaDownloader WIN32
    src/main.cpp
    src/Config.h
    src/Config.cpp
    src/Downloader.h
    src/Downloader.cpp
    src/MainWindow.h
    src/MainWindow.cpp
 "src/Config.h" "src/Config.cpp" "src/Downloader.h" "src/Downloader.cpp")

target_link_libraries(MediaDownloader PRIVATE
    Qt6::Widgets
    Qt6::Network
)

if(WIN32)
    get_target_property(_qmake_executable Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qmake_executable}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")

    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET MediaDownloader POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                --no-translations
                --no-opengl-sw
                "$<TARGET_FILE:MediaDownloader>"
            COMMENT "Copiere DLL-uri Qt necesare cu windeployqt..."
        )
    endif()
endif()