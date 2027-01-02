cmake_minimum_required(VERSION 3.16)
project(PRIMEngine CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # (the C++ runtime inside the program: a built game runs on any Windows 10/11 without installing anything)

# World + game logic: plain C++, no Windows code (also builds and tests on Linux).
add_library(primcore STATIC
    src/core/png.cpp src/core/pak.cpp src/core/vfs.cpp src/core/noise.cpp src/core/json.cpp src/core/unzip.cpp src/core/logfile.cpp src/world/library.cpp src/world/blocks.cpp src/world/shapes.cpp src/world/storage.cpp src/world/world.cpp src/world/terrain.cpp src/world/mesher.cpp src/world/facing.cpp src/world/smooth.cpp src/world/visibility.cpp src/world/lod.cpp
    src/game/game.cpp src/game/demo.cpp src/game/weather.cpp src/game/environment.cpp src/game/project.cpp src/game/brush.cpp src/game/objects.cpp src/game/meshmodel.cpp src/game/platform.cpp src/game/particles.cpp src/game/events.cpp src/game/sound.cpp src/game/clipsounds.cpp src/game/roomsound.cpp src/game/breakable.cpp src/game/materials.cpp src/game/anim.cpp src/game/folders.cpp src/game/options.cpp src/game/assets.cpp src/game/looks.cpp src/game/surfaces.cpp src/game/buildmodes.cpp src/game/cook.cpp src/game/ambient.cpp src/game/musicloop.cpp src/game/glowanim.cpp src/game/physics.cpp src/game/heroanim.cpp src/game/ledge.cpp src/game/climb.cpp src/game/bodyshape.cpp src/game/weapons.cpp src/game/combat.cpp src/game/deathfin.cpp src/game/titlescreen.cpp src/game/optionsmenu.cpp src/game/gamepad.cpp src/game/hud.cpp src/game/items.cpp src/game/savegame.cpp src/game/armor.cpp src/game/keeperlook.cpp src/game/quests.cpp src/game/worldmap.cpp src/game/mapnotes.cpp src/game/npcs.cpp src/game/npcmove.cpp src/game/swallowed.cpp src/game/talk.cpp src/game/heropicture.cpp src/game/interact.cpp src/game/loadzone.cpp src/game/contraption.cpp src/game/enemy.cpp src/game/enemypack.cpp src/game/shifter.cpp src/game/packs.cpp src/game/mech.cpp src/game/mechfoe.cpp src/game/cockpit.cpp src/game/hangar.cpp src/game/destruct.cpp src/game/screens.cpp src/game/twin.cpp src/game/lumenlight.cpp src/game/cape.cpp src/game/cutscene.cpp src/game/hiplantern.cpp src/game/stairs.cpp src/game/headlook.cpp src/game/spells.cpp src/game/skills.cpp src/game/skillweb.cpp src/game/codex.cpp src/game/archery.cpp src/game/casting.cpp src/game/flicker.cpp src/game/forest.cpp src/game/replay.cpp src/game/cable.cpp src/game/shadowplan.cpp src/game/gamebuild.cpp)
find_package(Threads REQUIRED)
target_link_libraries(primcore PUBLIC Threads::Threads)
if(MSVC)
    target_compile_options(primcore PUBLIC /W3 /utf-8 /MP /bigobj /Zi /FS)   # (/Zi: symbols, so a crash report names functions and lines)   # (/bigobj: main.cpp has outgrown the default object file)
    target_compile_definitions(primcore PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX)
endif()

enable_testing()
foreach(t world_test mesher_test facing_test game_test library_test shapes_test terrain_test)
    add_executable(${t} tests/${t}.cpp)
    target_link_libraries(${t} primcore)
    target_compile_definitions(${t} PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    if(MSVC)
        target_link_options(${t} PRIVATE /STACK:8388608)   # (as much as on Linux: game_test's one long main has over 1 MB of locals)
    endif()
    add_test(NAME ${t} COMMAND ${t})
endforeach()

# which build this is (shown in F3 and the benchmark reports): the commit GitHub built, else "local"
if(DEFINED ENV{GITHUB_SHA})
    string(SUBSTRING "$ENV{GITHUB_SHA}" 0 7 PRIM_BUILD)
else()
    set(PRIM_BUILD "local")
endif()

if(WIN32)
    set(IMGUI third_party/imgui)
    file(GLOB APP_PARTS ${CMAKE_CURRENT_SOURCE_DIR}/src/app/app_*.cpp)   # App, by topic (app.h: the class) - compiled side by side
    add_executable(PRIMEngine WIN32
        src/app/main.cpp src/app/media.cpp src/app/primengine.rc ${APP_PARTS}
        ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp ${IMGUI}/imgui_stdlib.cpp
        ${IMGUI}/backends/imgui_impl_win32.cpp ${IMGUI}/backends/imgui_impl_dx11.cpp)
    target_compile_definitions(PRIMEngine PRIVATE PRIM_BUILD="${PRIM_BUILD}")
    if(MSVC)
        target_link_options(PRIMEngine PRIVATE /DEBUG /OPT:REF /OPT:ICF)   # (PRIMEngine.pdb: the symbols for crash.txt; still fully optimised)
    endif()
    target_include_directories(PRIMEngine PRIVATE ${IMGUI})
    target_precompile_headers(PRIMEngine PRIVATE src/app/pch.h)   # (Windows, Direct3D, ImGui and the engine's headers: read once, not by each part of App)
    set_source_files_properties(src/app/media.cpp ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp ${IMGUI}/imgui_stdlib.cpp
        ${IMGUI}/backends/imgui_impl_win32.cpp ${IMGUI}/backends/imgui_impl_dx11.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(PRIMEngine primcore d3d11 dxgi d3dcompiler comdlg32 shell32 shlwapi xaudio2 ole32 windowscodecs mfplat mfreadwrite mfuuid)
    # controllers (Xbox, PlayStation, the Switch Pro Controller...): SDL3, fetched when building - only its controller parts, built in
    option(PRIM_GAMEPADS "Controllers through SDL3 (fetched when building)" ON)
    if(PRIM_GAMEPADS)
        include(FetchContent)
        foreach(o SDL_SHARED SDL_TEST_LIBRARY SDL_TESTS SDL_EXAMPLES SDL_INSTALL SDL_AUDIO SDL_VIDEO SDL_GPU SDL_RENDER SDL_CAMERA SDL_DIALOG SDL_TRAY SDL_POWER)
            set(${o} OFF CACHE BOOL "" FORCE)
        endforeach()
        foreach(o SDL_STATIC SDL_JOYSTICK SDL_HIDAPI SDL_HAPTIC SDL_SENSOR)
            set(${o} ON CACHE BOOL "" FORCE)
        endforeach()
        FetchContent_Declare(SDL3 URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-3.4.22.tar.gz DOWNLOAD_EXTRACT_TIMESTAMP ON)
        FetchContent_MakeAvailable(SDL3)
        target_link_libraries(PRIMEngine SDL3::SDL3-static)
        target_compile_definitions(PRIMEngine PRIVATE PRIM_GAMEPADS=1)
    endif()
    add_custom_command(TARGET PRIMEngine POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:PRIMEngine>/shaders
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:PRIMEngine>/assets)
endif()
