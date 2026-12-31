# COLD GOLD -- winter sports: ski jumping and ski flying, downhill, bobsleigh and curling. Easy to pick up, hard to
# master. C++20 on raylib, for Windows and Linux (Steam Deck), like Sunstreak and Grave Prix.
cmake_minimum_required( VERSION 3.22 )   # 3.22: Ubuntu 22.04, the Steam Deck's build box

# raylib 5.5 and its GLFW still ask for old CMake versions; CMake 4 refuses those without this floor. The static
# runtime must reach raylib too, whose cmake_minimum_required leaves CMP0091 unset.
set( CMAKE_POLICY_VERSION_MINIMUM 3.5 )
set( CMAKE_POLICY_DEFAULT_CMP0091 NEW )
set( CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" )

project( ColdGold VERSION 0.6.0 LANGUAGES C CXX )

set( CMAKE_CXX_STANDARD 20 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )
set( CMAKE_CXX_EXTENSIONS OFF )

set( COLDGOLD_BIN_DIR "" CACHE PATH "where the game is copied after each build (bin/<preset>)" )

include( FetchContent )
set( COLDGOLD_EXTRACT_TIMESTAMP "" )
if( CMAKE_VERSION VERSION_GREATER_EQUAL 3.24 )
    set( COLDGOLD_EXTRACT_TIMESTAMP DOWNLOAD_EXTRACT_TIMESTAMP TRUE )
endif()
set( BUILD_EXAMPLES OFF CACHE BOOL "" FORCE )
set( BUILD_GAMES OFF CACHE BOOL "" FORCE )
set( BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE )
# raylib 5.5's sources travel with the game in third_party/raylib, so a build needs no network; without that folder
# the tag is fetched.
if( EXISTS ${CMAKE_SOURCE_DIR}/third_party/raylib/CMakeLists.txt )
    set( FETCHCONTENT_SOURCE_DIR_RAYLIB ${CMAKE_SOURCE_DIR}/third_party/raylib )
endif()
FetchContent_Declare( raylib
    URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
    ${COLDGOLD_EXTRACT_TIMESTAMP} )
FetchContent_MakeAvailable( raylib )
# The menu's pictures are JPEGs, which raylib leaves out by itself.
target_compile_definitions( raylib PRIVATE SUPPORT_FILEFORMAT_JPG=1 )

# The font and the translated languages' tables (lang/, src/Lang.cpp) are built into the program as byte arrays, so the
# game stays one file.
set( COLDGOLD_ASSETS ${CMAKE_SOURCE_DIR}/assets/fonts/Barlow-Regular.ttf ${CMAKE_SOURCE_DIR}/lang/fr.tsv
     ${CMAKE_SOURCE_DIR}/lang/it.tsv ${CMAKE_SOURCE_DIR}/lang/no.tsv )
set( COLDGOLD_EMBEDDED ${CMAKE_BINARY_DIR}/generated/EmbeddedAssets.cpp )
add_custom_command( OUTPUT ${COLDGOLD_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUT=${COLDGOLD_EMBEDDED} "-DFILES=${COLDGOLD_ASSETS}" -P ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    DEPENDS ${COLDGOLD_ASSETS} ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    COMMENT "Embedding assets" VERBATIM )

function( coldgold_options target )
    if( MSVC )
        target_compile_options( ${target} PRIVATE /W4 /permissive- /utf-8 /wd4244 /wd4267 /wd4305 /MP )
        target_compile_definitions( ${target} PRIVATE _CRT_SECURE_NO_WARNINGS )
    else()
        target_compile_options( ${target} PRIVATE -Wall -Wextra -Wno-missing-field-initializers )
    endif()
endfunction()

# Everything but main() is a library, so the tests run the same code the game runs.
file( GLOB COLDGOLD_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp ${CMAKE_SOURCE_DIR}/src/*.h )
list( FILTER COLDGOLD_SOURCES EXCLUDE REGEX ".*/main\\.cpp$" )
add_library( coldgold_core STATIC ${COLDGOLD_SOURCES} ${COLDGOLD_EMBEDDED} )
target_include_directories( coldgold_core PUBLIC ${CMAKE_SOURCE_DIR}/src )
target_link_libraries( coldgold_core PUBLIC raylib )
# The assets (the figure and its motion capture) are read from beside the program, else from the source tree.
target_compile_definitions( coldgold_core PUBLIC COLDGOLD_VERSION="${PROJECT_VERSION}" COLDGOLD_ROOT="${CMAKE_SOURCE_DIR}" )
coldgold_options( coldgold_core )

# Steamworks (achievements, leaderboards): only with the SDK from partner.steamgames.com and the game's App ID.
#   cmake --preset msvc -DCOLDGOLD_STEAM=ON -DSTEAMWORKS_SDK=C:/sdk/steamworks/sdk
# Without it src/Steam.cpp does nothing and the achievements stay in the settings file only.
option( COLDGOLD_STEAM "Build with Steamworks" OFF )
set( STEAMWORKS_SDK "" CACHE PATH "The Steamworks SDK's sdk folder" )
if( COLDGOLD_STEAM )
    if( NOT EXISTS "${STEAMWORKS_SDK}/public/steam/steam_api.h" )
        message( FATAL_ERROR "COLDGOLD_STEAM: STEAMWORKS_SDK does not point at the SDK's sdk folder" )
    endif()
    if( WIN32 )
        set( STEAM_LIB "${STEAMWORKS_SDK}/redistributable_bin/win64/steam_api64.lib" )
        set( STEAM_DLL "${STEAMWORKS_SDK}/redistributable_bin/win64/steam_api64.dll" )
    else()
        set( STEAM_LIB "${STEAMWORKS_SDK}/redistributable_bin/linux64/libsteam_api.so" )
        set( STEAM_DLL "${STEAM_LIB}" )
    endif()
    target_include_directories( coldgold_core PUBLIC "${STEAMWORKS_SDK}/public" )
    target_compile_definitions( coldgold_core PUBLIC COLDGOLD_STEAM=1 )
    target_link_libraries( coldgold_core PUBLIC "${STEAM_LIB}" )
endif()

add_executable( ColdGold WIN32 src/main.cpp )
target_link_libraries( ColdGold PRIVATE coldgold_core )
coldgold_options( ColdGold )
if( WIN32 )
    # The program's icon in Explorer and on the taskbar (tools/make_icon.py draws it).
    # Explorer's version page comes with it; the manifest makes UTF-8 the narrow code page (folders with any letters).
    target_sources( ColdGold PRIVATE ${CMAKE_SOURCE_DIR}/res/coldgold.rc ${CMAKE_SOURCE_DIR}/res/coldgold.manifest )
    set_source_files_properties( ${CMAKE_SOURCE_DIR}/res/coldgold.rc PROPERTIES COMPILE_DEFINITIONS
        "COLDGOLD_RC_VERSION=${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0" )
endif()
if( MSVC )
    # A window program without a console that still starts in main().
    target_link_options( ColdGold PRIVATE /ENTRY:mainCRTStartup )
else()
    # The C++ runtime inside, so the binary runs on SteamOS and other distributions without matching libstdc++.
    target_link_options( ColdGold PRIVATE -static-libstdc++ -static-libgcc )
endif()

if( COLDGOLD_BIN_DIR )
    add_custom_command( TARGET ColdGold POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${COLDGOLD_BIN_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:ColdGold> "${COLDGOLD_BIN_DIR}" )
endif()
if( COLDGOLD_STEAM )
    # The Steam library beside the program.
    add_custom_command( TARGET ColdGold POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${STEAM_DLL}" $<TARGET_FILE_DIR:ColdGold> )
endif()

enable_testing()
# The checks without a window (src/Sim.cpp), one test per part: every hill with computer jumpers, every downhill
# course and bob track with the computer racer and crew, curling's physics, rules and a computer game, the settings.
foreach( suite jumping downhill bob curling settings race biathlon slalom skicross skating freestyle skimo eisstock snowboard career party core sbx slopestyle figureskating )
    add_test( NAME ${suite} COMMAND ColdGold --sim --check --suite ${suite} )
endforeach()
# The resort pool's checks (unique keys, nations, styles, panorama files; src/Resort.cpp, no window).
add_test( NAME resorts COMMAND ColdGold --resort-check )
# A short random player through the real menus and sports (needs a window: hidden; exit code 3 on a soft-lock or a bad number).
if( WIN32 )
    add_test( NAME fuzz_kurz COMMAND ColdGold --fuzz 20 7 --mute )
endif()
# A quick look at real pictures (hidden): the menus and four sports rendered fresh, each picture checked by itself (not
# one colour, not too dark or bright, the right size, not frozen); needs Python 3 with numpy and Pillow (tools/sweep.py).
find_package( Python3 COMPONENTS Interpreter QUIET )
if( WIN32 AND Python3_FOUND )
    execute_process( COMMAND ${Python3_EXECUTABLE} -c "import numpy, PIL" RESULT_VARIABLE COLDGOLD_PY_OK OUTPUT_QUIET ERROR_QUIET )
    # The test runs with its own APPDATA (below), where Python would not find packages installed for the user: their
    # folder is passed on as PYTHONUSERBASE.
    execute_process( COMMAND ${Python3_EXECUTABLE} -c "import site; print(site.getuserbase())" OUTPUT_VARIABLE COLDGOLD_PY_USERBASE
                     OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET )
    if( COLDGOLD_PY_OK EQUAL 0 )
        add_test( NAME bild_kurz COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/sweep.py check ${CMAKE_BINARY_DIR}/bild_kurz
                  --exe $<TARGET_FILE:ColdGold> )
        # ... and does the snow look like snow (light and shade, ripples, tracks), or is it one flat white?
        add_test( NAME schnee_kurz COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/snow_look.py check ${CMAKE_BINARY_DIR}/schnee_kurz
                  --exe $<TARGET_FILE:ColdGold> )
    endif()
endif()
# Every test keeps its own settings folder in the build tree, so a test run never touches the player's settings,
# records or caches (the fuzz test walks the real menus and would save them).
set( COLDGOLD_TEST_HOME "${CMAKE_BINARY_DIR}/testhome" )
file( MAKE_DIRECTORY "${COLDGOLD_TEST_HOME}" )
get_property( COLDGOLD_TESTS DIRECTORY PROPERTY TESTS )
set_tests_properties( ${COLDGOLD_TESTS} PROPERTIES ENVIRONMENT "APPDATA=${COLDGOLD_TEST_HOME};XDG_CONFIG_HOME=${COLDGOLD_TEST_HOME}" )
if( TEST bild_kurz )
    set_tests_properties( bild_kurz schnee_kurz PROPERTIES ENVIRONMENT
                          "APPDATA=${COLDGOLD_TEST_HOME};XDG_CONFIG_HOME=${COLDGOLD_TEST_HOME};PYTHONUSERBASE=${COLDGOLD_PY_USERBASE}" )
endif()
