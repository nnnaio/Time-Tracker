cmake_minimum_required(VERSION 3.16)
project(AppUsageMonitor VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 COMPONENTS Core Gui Widgets Core5Compat REQUIRED)

set(SOURCES
    main.cpp
    AppMonitor.cpp
    MainWindow.cpp
)

set(HEADERS
    AppMonitor.h
    MainWindow.h
)

add_executable(AppUsageMonitor ${SOURCES} ${HEADERS}
    mainwindow.h mainwindow.cpp)

target_link_libraries(AppUsageMonitor
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Core5Compat
)

if(WIN32)
    target_link_libraries(AppUsageMonitor
        psapi
        user32
    )
endif()
