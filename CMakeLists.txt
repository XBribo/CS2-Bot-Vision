cmake_minimum_required(VERSION 3.20)
project(BotVision VERSION 0.5.0 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_subdirectory(src/core/cs2_sdk)

cs2_sdk_add_plugin(${PROJECT_NAME}
    SOURCES
        src/plugin.cpp
        src/features/vision/BotVision.cpp
        src/features/smoke/SmokeVision.cpp
        src/features/smoke/SmokeDensity.cpp
        src/features/smoke/SmokeCapture.cpp
        src/features/smoke/SmokeBindings.cpp
        src/features/smoke/SmokeEffects.cpp
        src/core/commands.cpp
        src/core/config.cpp
        src/core/game_time.cpp
        src/utils/memory.cpp
    RESOURCES
        gamedata.json
        config.json
)
