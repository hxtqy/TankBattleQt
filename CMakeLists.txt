cmake_minimum_required(VERSION 3.16)

project(TankBattleQt VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Qt6 is preferred; Qt5 Widgets remains as a fallback for teammates.
find_package(Qt6 COMPONENTS Widgets QUIET)
if(TARGET Qt6::Widgets)
    set(TANK_QT_WIDGETS Qt6::Widgets)
    message(STATUS "TankBattleQt: using Qt6 Widgets (${Qt6_VERSION})")
else()
    find_package(Qt5 COMPONENTS Widgets REQUIRED)
    set(TANK_QT_WIDGETS Qt5::Widgets)
    message(STATUS "TankBattleQt: using Qt5 Widgets (${Qt5_VERSION})")
endif()

# Optional in a later phase:
# find_package(Qt6 COMPONENTS Network QUIET)

# Pure C++17 simulation core: no Qt headers or Qt links.
add_library(TankCore STATIC
    src/core/Maze.cpp
    src/core/Maze.h
    src/core/Tank.cpp
    src/core/Tank.h
    src/core/Bullet.cpp
    src/core/Bullet.h
    src/core/Raycast.h
    src/core/GameWorld.cpp
    src/core/GameWorld.h
    src/core/BotController.cpp
    src/core/BotController.h
)
target_include_directories(TankCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(TankCore PUBLIC cxx_std_17)

add_executable(TankBattleQt
    src/main.cpp
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    src/render/GameCanvas.cpp
    src/render/GameCanvas.h
    src/ui/ControlSettings.h
    src/ui/SettingsDialog.cpp
    src/ui/SettingsDialog.h
    src/core/GameConfig.h
    src/core/GameState.h
)

target_include_directories(TankBattleQt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(TankBattleQt PRIVATE TankCore ${TANK_QT_WIDGETS})

if(MSVC)
    target_compile_options(TankBattleQt PRIVATE /utf-8)
else()
    target_compile_options(TankBattleQt PRIVATE -finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

if(WIN32)
    set_target_properties(TankBattleQt PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

# Headless pure-C++17 core tests; deliberately links no Qt modules.
add_executable(TankCoreTests
    tests/core_tests.cpp
)
target_link_libraries(TankCoreTests PRIVATE TankCore)
