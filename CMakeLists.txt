cmake_minimum_required(VERSION 4.2)

project(raylib_starter VERSION 1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(RAYLIB_INSTALL_DIR "D:/game_engine_libraries/raylib" CACHE PATH
    "Root directory of the raylib installation")
set(RAYGUI_INSTALL_DIR "D:/game_engine_libraries/raygui" CACHE PATH
    "Root directory of the raygui installation")
set(FLECS_INSTALL_DIR "D:/game_engine_libraries/flecs" CACHE PATH
    "Root directory of the Flecs installation")
set(BOX2D_INSTALL_DIR "D:/game_engine_libraries/box2d" CACHE PATH
    "Root directory of the Box2D installation")

find_package(raylib 6.2 CONFIG REQUIRED
    PATHS "${RAYLIB_INSTALL_DIR}/lib/cmake/raylib"
    NO_DEFAULT_PATH
)

find_package(raygui 5.0 CONFIG REQUIRED
    PATHS "${RAYGUI_INSTALL_DIR}/lib/cmake/raygui"
    NO_DEFAULT_PATH
)

find_package(flecs CONFIG REQUIRED
    PATHS "${FLECS_INSTALL_DIR}/lib/cmake/flecs"
    NO_DEFAULT_PATH
)

find_package(box2d 3.3 CONFIG REQUIRED
    PATHS "${BOX2D_INSTALL_DIR}/lib/cmake/box2d"
    NO_DEFAULT_PATH
)

add_executable(raylib_starter src/main.c)
target_link_libraries(raylib_starter PRIVATE
    raylib
    raygui::raygui
    flecs::flecs_static
    box2d::box2d
)

add_custom_target(raylib_starter_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:raylib_starter>/assets"
    COMMENT "Copying runtime assets"
)
add_dependencies(raylib_starter raylib_starter_assets)
