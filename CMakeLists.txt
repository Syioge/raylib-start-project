cmake_minimum_required(VERSION 4.2)

project(raylib_starter VERSION 1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(RAYLIB_INSTALL_DIR "D:/game_engine_libraries/raylib" CACHE PATH
    "Root directory of the raylib installation")
set(RAYGUI_INSTALL_DIR "D:/game_engine_libraries/raygui" CACHE PATH
    "Root directory of the raygui installation")
find_package(raylib 6.2 CONFIG REQUIRED
    PATHS "${RAYLIB_INSTALL_DIR}/lib/cmake/raylib"
    NO_DEFAULT_PATH
)

find_package(raygui 5.0 CONFIG REQUIRED
    PATHS "${RAYGUI_INSTALL_DIR}/lib/cmake/raygui"
    NO_DEFAULT_PATH
)

add_executable(raylib_starter
    src/main.c
    src/game.c
)
target_link_libraries(raylib_starter PRIVATE
    raylib
    raygui::raygui
)

include(CTest)
if(BUILD_TESTING)
    add_executable(cardstorm_logic_tests
        tests/game_test.c
        src/game.c
    )
    target_include_directories(cardstorm_logic_tests PRIVATE src)
    target_link_libraries(cardstorm_logic_tests PRIVATE raylib)
    add_test(NAME cardstorm_logic_tests COMMAND cardstorm_logic_tests)
endif()

add_custom_target(raylib_starter_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:raylib_starter>/assets"
    COMMENT "Copying runtime assets"
)
add_dependencies(raylib_starter raylib_starter_assets)
