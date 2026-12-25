cmake_minimum_required(VERSION 3.20)
project(SignalFront VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(MSVC)
    add_compile_options(/utf-8 /permissive-)
endif()
include(CTest)
option(TBS_STRATEGY_TEST_ONLY "Build only the graphics-independent strategy rules" OFF)
if(BUILD_TESTING)
    add_executable(sfml_tbs_strategy_systems_tests tests/strategy_systems_tests.cpp)
    target_include_directories(sfml_tbs_strategy_systems_tests PRIVATE src)
    add_test(NAME strategy_systems_tests COMMAND sfml_tbs_strategy_systems_tests)
endif()
if(TBS_STRATEGY_TEST_ONLY)
    return()
endif()

find_package(Threads REQUIRED)
find_package(SFML 3 CONFIG REQUIRED COMPONENTS Graphics Window System Audio)
find_path(CAIRO_INCLUDE_DIR NAMES cairo.h PATH_SUFFIXES cairo REQUIRED)
find_library(CAIRO_LIBRARY NAMES cairo cairo-2 REQUIRED)

add_library(sfml_tbs_game STATIC
    src/Tactics.cpp src/TacticalMap.cpp src/TacticalEconomy.cpp
    src/AIController.cpp src/Action.cpp src/Astar.cpp src/AutoCombat.cpp
    src/BuildingDefinition.cpp src/CombatBehavior.cpp src/Effects.cpp
    src/GameBalance.cpp src/GameBuildingPlacement.cpp src/GameCombat.cpp
    src/GameEconomy.cpp src/GameInput.cpp src/GameLifecycle.cpp src/GameMapState.cpp
    src/GameOperations.cpp src/GamePathing.cpp src/GameProduction.cpp src/GameRewards.cpp
    src/GameSpatial.cpp src/GameStrategy.cpp src/GameUnitMastery.cpp src/GameUpdate.cpp
    src/GameWorkers.cpp src/Map.cpp src/MoveableUnit.cpp src/PathfindingService.cpp
    src/PerkMechanics.cpp src/PolicyModel.cpp src/ScriptedPlan.cpp src/UnitDefinition.cpp
    src/UnitStatsResolver.cpp src/UnitUpgradeDefinition.cpp src/Viewport.cpp)
target_include_directories(sfml_tbs_game PUBLIC src)
target_link_libraries(sfml_tbs_game PUBLIC SFML::Graphics Threads::Threads)

add_library(frontend STATIC src/GameRender.cpp src/GameHudRender.cpp src/GameOverlayRender.cpp
    src/GameWorldRender.cpp src/FieldPresentation.cpp src/FieldTerrain.cpp src/ArtAssets.cpp
    src/FieldCombat.cpp src/SoldierAnimation.cpp src/TacticalView.cpp)
target_include_directories(frontend PUBLIC ${CAIRO_INCLUDE_DIR})
target_link_libraries(frontend PUBLIC sfml_tbs_game ${CAIRO_LIBRARY})

add_executable(sfml_tbs src/SoundPlayer.cpp src/main.cpp src/Game.cpp src/PolicyTrainer.cpp src/SimulationRunner.cpp)
target_link_libraries(sfml_tbs PRIVATE frontend SFML::Audio)
add_executable(sfml_tbs_balance_lab EXCLUDE_FROM_ALL tools/balance_lab.cpp)
target_link_libraries(sfml_tbs_balance_lab PRIVATE sfml_tbs_game)
add_executable(sfml_tbs_performance_lab EXCLUDE_FROM_ALL tools/performance_lab.cpp)
target_link_libraries(sfml_tbs_performance_lab PRIVATE frontend)
add_executable(sfml_tbs_frontend_preview tools/frontend_preview.cpp)
target_link_libraries(sfml_tbs_frontend_preview PRIVATE frontend)

# Optional artwork workflow. Keep the editable SVGs authoritative. Players
# and CI can use the checked-in PNGs without installing an SVG converter.
find_program(RSVG_CONVERT rsvg-convert)
if(RSVG_CONVERT)
    add_custom_target(refresh_sprites)
    file(GLOB SPRITE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/art/svg/*.svg")
    foreach(source IN LISTS SPRITE_SOURCES)
        get_filename_component(stem "${source}" NAME_WE)
        add_custom_command(TARGET refresh_sprites POST_BUILD
            COMMAND "${RSVG_CONVERT}" -w 144 -h 144 -o "${CMAKE_CURRENT_SOURCE_DIR}/data/art/png/${stem}.png" "${source}"
            VERBATIM)
    endforeach()
    add_custom_command(TARGET refresh_sprites POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DART=${CMAKE_CURRENT_SOURCE_DIR}/data/art" "-DRSVG=${RSVG_CONVERT}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/assemble_parts.cmake" VERBATIM)
endif()

if(APPLE)
    set_target_properties(sfml_tbs PROPERTIES
        MACOSX_BUNDLE TRUE OUTPUT_NAME SignalFront MACOSX_BUNDLE_BUNDLE_NAME "烽火前线"
        MACOSX_BUNDLE_GUI_IDENTIFIER "game.signalfront.desktop"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_ICON_FILE SignalFront.icns)
    target_link_libraries(sfml_tbs PRIVATE "-framework CoreGraphics")
    file(GLOB SPRITES CONFIGURE_DEPENDS "data/art/png/*.png")
    file(GLOB FOLEY CONFIGURE_DEPENDS "data/audio/*.wav")
    set_source_files_properties(${FOLEY} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/data/audio)
    target_sources(sfml_tbs PRIVATE ${FOLEY} data/art/SignalFront.icns data/art/frontier.jpg ${SPRITES})
    set_source_files_properties(data/art/SignalFront.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_source_files_properties(data/art/frontier.jpg PROPERTIES MACOSX_PACKAGE_LOCATION Resources/data/art)
    set_source_files_properties(${SPRITES} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/data/art/png)
    set_property(TARGET sfml_tbs APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/data/art/SignalFront.icns" "${CMAKE_CURRENT_SOURCE_DIR}/data/art/frontier.jpg" ${SPRITES} ${FOLEY})
    set(ASSET_ROOT "$<TARGET_BUNDLE_DIR:sfml_tbs>/Contents/Resources")
    # Retain the existing command-line entry point alongside the Finder app.
    add_custom_command(TARGET sfml_tbs POST_BUILD
        COMMAND /usr/bin/codesign --force --sign - --timestamp=none "$<TARGET_BUNDLE_DIR:sfml_tbs>"
        COMMAND ${CMAKE_COMMAND} -E create_symlink "SignalFront.app/Contents/MacOS/SignalFront" "sfml_tbs"
        WORKING_DIRECTORY "$<TARGET_BUNDLE_DIR:sfml_tbs>/.." VERBATIM)
else()
    set(ASSET_ROOT "$<TARGET_FILE_DIR:sfml_tbs>")
    add_custom_target(game_assets ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/data/audio" "$<TARGET_FILE_DIR:sfml_tbs>/data/audio"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/data/art/png" "$<TARGET_FILE_DIR:sfml_tbs>/data/art/png"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/data/art/frontier.jpg" "$<TARGET_FILE_DIR:sfml_tbs>/data/art/"
        VERBATIM)
    add_dependencies(sfml_tbs game_assets)
endif()

if(BUILD_TESTING)
    foreach(name astar map realtime_config pathfinding_service game_operation unit_definition viewport button command tactics)
        add_executable(sfml_tbs_${name}_tests tests/${name}_tests.cpp)
        target_link_libraries(sfml_tbs_${name}_tests PRIVATE sfml_tbs_game)
        add_test(NAME ${name}_tests COMMAND sfml_tbs_${name}_tests)
    endforeach()
    add_test(NAME scripted_match COMMAND sfml_tbs --simulate-plan balanced 1200 --simulate-dt 0.1)
    set_tests_properties(scripted_match PROPERTIES ENVIRONMENT "TBS_MAP_SEED=303"
        PASS_REGULAR_EXPRESSION "won by (signal link|HQ)" TIMEOUT 60)
    add_test(NAME frontend_render COMMAND sfml_tbs_frontend_preview "${CMAKE_CURRENT_BINARY_DIR}/previews")
    set_tests_properties(frontend_render PROPERTIES WORKING_DIRECTORY "${ASSET_ROOT}")
    add_executable(sfml_tbs_combat_animation_tests tests/combat_animation_tests.cpp)
    target_link_libraries(sfml_tbs_combat_animation_tests PRIVATE frontend)
    add_test(NAME combat_animation_tests COMMAND sfml_tbs_combat_animation_tests)
endif()
