# Collect all source files recursively
file(GLOB_RECURSE SOURCES
    "*.cpp"
)

# Remove example files that shouldn't be compiled
list(FILTER SOURCES EXCLUDE REGEX ".*_example\\.cpp$")

set(GAME_SOURCES ${SOURCES})
list(FILTER GAME_SOURCES EXCLUDE REGEX "/main\\.cpp$")
set(GAME_SOURCES ${GAME_SOURCES} PARENT_SCOPE)

# Set executable name based on platform
if(APPLE)
    set(EXECUTABLE_NAME "tankgame-mac")
else()
    set(EXECUTABLE_NAME "tankgame-linux")
endif()

# Create the executable
add_executable(${EXECUTABLE_NAME} ${SOURCES})

set(TANKGAME_GAMEPLAY_CONFIG "" CACHE FILEPATH "Gameplay JSON snapshot packaged into the browser build")
if(EMSCRIPTEN)
    if(TANKGAME_GAMEPLAY_CONFIG)
        get_filename_component(GAMEPLAY_CONFIG_SOURCE "${TANKGAME_GAMEPLAY_CONFIG}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
        if(NOT EXISTS "${GAMEPLAY_CONFIG_SOURCE}")
            message(FATAL_ERROR "Gameplay configuration does not exist: ${GAMEPLAY_CONFIG_SOURCE}")
        endif()
    else()
        set(GAMEPLAY_CONFIG_SOURCE "${CMAKE_SOURCE_DIR}/runtime/gameplay.json")
    endif()
    # Match native startup: the normal file is gameplay.json. A deployment can
    # replace its contents; missing default assets use runtime fallback.
    if(EXISTS "${GAMEPLAY_CONFIG_SOURCE}")
        set(GAMEPLAY_CONFIG_ASSET "${CMAKE_CURRENT_BINARY_DIR}/browser-assets/gameplay.json")
        configure_file("${GAMEPLAY_CONFIG_SOURCE}" "${GAMEPLAY_CONFIG_ASSET}" COPYONLY)
        target_link_options(${EXECUTABLE_NAME} PRIVATE "--preload-file=${GAMEPLAY_CONFIG_ASSET}@/gameplay.json")
        set_property(TARGET ${EXECUTABLE_NAME} APPEND PROPERTY LINK_DEPENDS "${GAMEPLAY_CONFIG_ASSET}")
    endif()
    # An .html executable suffix asks Emscripten to emit its standard canvas
    # shell together with the JavaScript, WebAssembly, and preload data files.
    set_target_properties(${EXECUTABLE_NAME} PROPERTIES SUFFIX ".html")

    # Stage level names containing '@' so file_packager never parses them as
    # source/destination delimiters. Include every shipped level and metadata.
    set(BROWSER_LEVEL_ASSETS "${CMAKE_CURRENT_BINARY_DIR}/browser-assets/levels")
    file(REMOVE_RECURSE "${BROWSER_LEVEL_ASSETS}")
    file(MAKE_DIRECTORY "${BROWSER_LEVEL_ASSETS}")
    file(GLOB BROWSER_LEVEL_FILES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/runtime/levels/*.txt"
        "${CMAKE_SOURCE_DIR}/runtime/levels/*.json")
    foreach(BROWSER_LEVEL_FILE IN LISTS BROWSER_LEVEL_FILES)
        get_filename_component(BROWSER_LEVEL_NAME "${BROWSER_LEVEL_FILE}" NAME)
        configure_file("${BROWSER_LEVEL_FILE}" "${BROWSER_LEVEL_ASSETS}/${BROWSER_LEVEL_NAME}" COPYONLY)
    endforeach()
    # Only codecs/assets actually referenced by SoundTask are needed.
    set(BROWSER_SOUND_ASSETS "${CMAKE_CURRENT_BINARY_DIR}/browser-assets/sounds")
    file(MAKE_DIRECTORY "${BROWSER_SOUND_ASSETS}")
    foreach(BROWSER_SOUND_FILE TGTest3.ogg cowbell.wav shatter.wav shatter2.wav
            hit3.wav shot.wav xphone.wav gain.wav jump.wav land.wav elastik.wav)
        configure_file("${CMAKE_SOURCE_DIR}/runtime/sounds/${BROWSER_SOUND_FILE}"
            "${BROWSER_SOUND_ASSETS}/${BROWSER_SOUND_FILE}" COPYONLY)
    endforeach()
    file(GLOB BROWSER_MODEL_FILES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/runtime/models/*.glb")
    file(GLOB_RECURSE BROWSER_STATIC_ASSETS CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/runtime/fonts/*"
        "${CMAKE_SOURCE_DIR}/runtime/texture/*"
        "${BROWSER_SOUND_ASSETS}/*")
    set_property(TARGET ${EXECUTABLE_NAME} APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_SOURCE_DIR}/web/shell.html" ${BROWSER_LEVEL_FILES} ${BROWSER_STATIC_ASSETS} ${BROWSER_MODEL_FILES}
        "${CMAKE_SOURCE_DIR}/runtime/settings.txt"
        "${CMAKE_SOURCE_DIR}/runtime/nowbody.gsm" "${CMAKE_SOURCE_DIR}/runtime/nowturret.gsm"
        "${CMAKE_SOURCE_DIR}/runtime/body.gsm")

    foreach(BROWSER_MODEL_FILE IN LISTS BROWSER_MODEL_FILES)
        get_filename_component(BROWSER_MODEL_NAME "${BROWSER_MODEL_FILE}" NAME)
        target_link_options(${EXECUTABLE_NAME} PRIVATE
            "--preload-file=${BROWSER_MODEL_FILE}@/models/${BROWSER_MODEL_NAME}")
    endforeach()

    # Resource recovery uses C++ exceptions to report shader/upload failures.
    target_compile_options(${EXECUTABLE_NAME} PRIVATE "-fexceptions")
    target_link_options(${EXECUTABLE_NAME} PRIVATE
        "-fexceptions"
        "--shell-file=${CMAKE_SOURCE_DIR}/web/shell.html"
        "--preload-file=${BROWSER_SOUND_ASSETS}@/sounds"
        "--preload-file=${CMAKE_SOURCE_DIR}/runtime/fonts@/fonts"
        "--preload-file=${CMAKE_SOURCE_DIR}/runtime/texture@/texture"
        "--preload-file=${CMAKE_SOURCE_DIR}/runtime/settings.txt@/settings.txt"
        "--preload-file=${BROWSER_LEVEL_ASSETS}@/levels"
        "--preload-file=${CMAKE_SOURCE_DIR}/runtime/nowbody.gsm@/nowbody.gsm"
        "--preload-file=${CMAKE_SOURCE_DIR}/runtime/nowturret.gsm@/nowturret.gsm"
        "--preload-file=${CMAKE_SOURCE_DIR}/runtime/body.gsm@/body.gsm"
        "-sALLOW_MEMORY_GROWTH=1"
        # SceneData contains 128 KiB of terrain maps, and BuildScene also
        # needs a terrain temporary. The default 64 KiB WASM stack overflows
        # on the first frame; memory growth only grows the heap, not the stack.
        "-sSTACK_SIZE=1048576"
    )
endif()

# Include directories
target_include_directories(${EXECUTABLE_NAME} PRIVATE
    ${SDL2_INCLUDE_DIRS}
    ${OPENGL_INCLUDE_DIR}
)

# Keep the project's math.h available to quoted includes without allowing it
# to shadow the C library <math.h> used by Clang/GCC standard library headers.
if(CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
    target_compile_options(${EXECUTABLE_NAME} PRIVATE
        "-iquote${CMAKE_CURRENT_SOURCE_DIR}"
    )
else()
    target_include_directories(${EXECUTABLE_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
endif()

# Link libraries
target_link_libraries(${EXECUTABLE_NAME}
    nlohmann_json::nlohmann_json
    ${SDL2_LIBRARIES}
    tankgame_sdl2_mixer
    tankgame_sdl2_ttf
    tankgame_opengl
    ${CMAKE_DL_LIBS}
)
