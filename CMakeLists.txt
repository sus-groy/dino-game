cmake_minimum_required(VERSION 3.16)

project(DinoRunEndless VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia)

set(GAME_CORE_SOURCES
    src/GameEngine.cpp
    src/GameEngine.h
    src/TerrainSystem.cpp
    src/TerrainSystem.h
    src/EntitySystem.cpp
    src/EntitySystem.h
)

set(GAME_UI_SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/MainWindow.h
    src/GameWidget.cpp
    src/GameWidget.h
    src/PixelSprites.cpp
    src/PixelSprites.h
    src/PixelRenderer.cpp
    src/PixelRenderer.h
    src/RetroAudio.cpp
    src/RetroAudio.h
)

qt_add_executable(DinoRunEndless
    ${GAME_CORE_SOURCES}
    ${GAME_UI_SOURCES}
)

target_include_directories(DinoRunEndless PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(DinoRunEndless PRIVATE Qt6::Widgets Qt6::Multimedia)

# Automated test target for terrain, physics, hazards, and upgrades
find_package(Qt6 QUIET COMPONENTS Test)
if(Qt6Test_FOUND)
    enable_testing()
    qt_add_executable(DinoRunTests
        tests/test_engine.cpp
        ${GAME_CORE_SOURCES}
        src/PixelSprites.cpp
        src/PixelSprites.h
        src/PixelRenderer.cpp
        src/PixelRenderer.h
    )
    target_include_directories(DinoRunTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(DinoRunTests PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
    add_test(NAME DinoRunTests COMMAND DinoRunTests)
    set_tests_properties(DinoRunTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
