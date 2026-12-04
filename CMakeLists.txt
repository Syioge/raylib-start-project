cmake_minimum_required(VERSION 3.15)

project(raylib_starter VERSION 1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(RAYLIB_INSTALL_DIR "D:/game_engine_libraries/raylib" CACHE PATH
    "Root directory of the raylib installation")

find_package(raylib 6.2 CONFIG REQUIRED
    PATHS "${RAYLIB_INSTALL_DIR}/lib/cmake/raylib"
    NO_DEFAULT_PATH
)

add_executable(raylib_starter src/main.c)
target_link_libraries(raylib_starter PRIVATE raylib)
