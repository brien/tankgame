# Fetch Google Test
include(FetchContent)
FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.14.0
)

# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Enable testing
enable_testing()

# Collect source files needed for testing (exclude main.cpp)
set(TEST_SOURCES ${GAME_SOURCES})

# Create test executable
add_executable(tankgame_tests
    test_browser_lifecycle.cpp
    test_game_task_state.cpp
    test_game_settings.cpp
    test_scene_data.cpp
    test_font_atlas.cpp
    test_targeting_line.cpp
    test_hud_layout.cpp
    test_debug_lines.cpp
    test_terrain_geometry.cpp
    test_enemy_renderer.cpp
    test_effect_renderer.cpp
    test_modern_effect_rendering.cpp
    test_event_lifecycle.cpp
    test_glb_loader.cpp
    test_geometry.cpp
    test_geometry_buffer.cpp
    test_graphics_capabilities.cpp
    test_matrix4.cpp
    test_material_texture.cpp
    test_level_metadata.cpp
    test_gameplay_definitions.cpp
    test_gameplay_definition_json.cpp
    test_tank_jump.cpp
    test_bullet_special.cpp
    test_logger.cpp
    test_main.cpp
    test_player.cpp
    test_tank_data_extractor.cpp
    test_player_manager_regression.cpp
    test_resource_manager.cpp
    test_viewport_manager.cpp
    test_video_startup.cpp
    ${TEST_SOURCES}
)

# Include directories for tests
target_include_directories(tankgame_tests PRIVATE
    ${SDL2_INCLUDE_DIRS}
    ${OPENGL_INCLUDE_DIR}
)

# Keep the project's math.h available to quoted includes without allowing it
# to shadow the C library <math.h> used by Clang/GCC standard library headers.
if(CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
    target_compile_options(tankgame_tests PRIVATE
        "-iquote${CMAKE_SOURCE_DIR}/src"
    )
else()
    target_include_directories(tankgame_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )
endif()

# FindSDL2 can include SDL2main in this variable on Windows. Tests provide a
# normal main function, so link SDL2 itself without SDL2main's SDL_main shim.
set(TEST_SDL2_LIBRARIES ${SDL2_LIBRARIES})
list(FILTER TEST_SDL2_LIBRARIES EXCLUDE REGEX "SDL2main")

# Link test executable with gtest and required libraries
target_link_libraries(tankgame_tests
    GTest::gtest
    GTest::gtest_main
    nlohmann_json::nlohmann_json
    ${TEST_SDL2_LIBRARIES}
    tankgame_sdl2_mixer
    tankgame_sdl2_ttf
    tankgame_opengl
    ${CMAKE_DL_LIBS}
)

# Discover tests for CTest
include(GoogleTest)
gtest_discover_tests(tankgame_tests
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/runtime")

target_compile_definitions(tankgame_tests PRIVATE TANKGAME_TEST_FONT="${CMAKE_SOURCE_DIR}/runtime/fonts/DroidSansMono.ttf")

# Verify platform policy in fresh processes under historical launch settings.
# TANKGAME_RENDERER no longer participates in context or shader selection.
if(NOT EMSCRIPTEN)
    add_test(NAME GraphicsPolicy.Default COMMAND ${CMAKE_COMMAND} -E env
        --unset=TANKGAME_RENDERER $<TARGET_FILE:tankgame_tests> --gtest_filter=GraphicsCapabilities.*)
    add_test(NAME GraphicsPolicy.ExplicitModern COMMAND ${CMAKE_COMMAND} -E env
        TANKGAME_RENDERER=modern $<TARGET_FILE:tankgame_tests> --gtest_filter=GraphicsCapabilities.*)
    add_test(NAME GraphicsPolicy.LegacyOverrideIgnored COMMAND ${CMAKE_COMMAND} -E env
        TANKGAME_RENDERER=compatibility $<TARGET_FILE:tankgame_tests> --gtest_filter=GraphicsCapabilities.*)
    add_test(NAME GraphicsPolicy.EmptyOverride COMMAND ${CMAKE_COMMAND} -E env
        TANKGAME_RENDERER= $<TARGET_FILE:tankgame_tests> --gtest_filter=GraphicsCapabilities.*)
    add_test(NAME GraphicsPolicy.UnknownOverride COMMAND ${CMAKE_COMMAND} -E env
        TANKGAME_RENDERER=unknown $<TARGET_FILE:tankgame_tests> --gtest_filter=GraphicsCapabilities.*)
endif()

if(NOT EMSCRIPTEN)
    if(APPLE)
        set(GAMEPLAY_CLI_TARGET tankgame-mac)
    else()
        set(GAMEPLAY_CLI_TARGET tankgame-linux)
    endif()
    add_test(NAME GameplayConfiguration.CommandLine
        COMMAND ${CMAKE_COMMAND} -DGAME=$<TARGET_FILE:${GAMEPLAY_CLI_TARGET}>
            -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/test_gameplay_configuration_cli.cmake)
endif()

if(NOT EMSCRIPTEN)
    foreach(LOGGING_SETTING 0 1)
        add_test(NAME LoggingPolicy.Environment${LOGGING_SETTING}
            COMMAND ${CMAKE_COMMAND} -E env
                TANKGAME_VERBOSE_LOGGING=${LOGGING_SETTING}
                $<TARGET_FILE:tankgame_tests> --gtest_filter=LoggerPolicy.ReadsEnvironmentOverride)
    endforeach()
endif()

# The charging core runs without the game, SDL, graphics, or application services.
add_executable(special_controller_tests test_special_controller.cpp
    ../src/special/SpecialController.cpp ../src/special/SpecialPresentation.cpp)
target_link_libraries(special_controller_tests GTest::gtest_main)
gtest_discover_tests(special_controller_tests)
