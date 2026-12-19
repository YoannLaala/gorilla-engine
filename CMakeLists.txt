cmake_minimum_required(VERSION 3.23)
project(gorilla-engine LANGUAGES C CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}>")

set(GORILLA_WORKSPACE "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH "Directory containing the Gorilla repositories")
option(GORILLA_ENGINE_TOOLS "Build the host asset cookers and enable live cooking" ON)
set(GORILLA_ASSET_TOOLS ${GORILLA_ENGINE_TOOLS})
set(GORILLA_GRAPHICS_TOOLS ${GORILLA_ENGINE_TOOLS})

enable_testing()
foreach(repo IN ITEMS core math asset graphics)
    add_subdirectory("${GORILLA_WORKSPACE}/gorilla-${repo}" "gorilla-${repo}")
endforeach()

add_library(gorilla-engine
    src/engine/component/component.cpp
    src/engine/component/camera/camera.cpp
    src/engine/component/script/camera/camera_free.cpp
    src/engine/component/script/camera/camera_orbital.cpp
    src/engine/world/world.cpp
    src/engine/world/world_data.cpp
)
target_compile_features(gorilla-engine PUBLIC cxx_std_20)
target_include_directories(gorilla-engine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/engine")
target_link_libraries(gorilla-engine PUBLIC gorilla-core gorilla-math gorilla-asset gorilla-graphics)

add_executable(gorilla-game src/engine/viewer/viewer.cpp)
target_link_libraries(gorilla-game PRIVATE gorilla-engine)

add_executable(gorilla-viewer src/engine/viewer/viewer.cpp)
target_link_libraries(gorilla-viewer PRIVATE gorilla-engine)

add_executable(unit-tests EXCLUDE_FROM_ALL tests/unit_tests.cpp)
target_link_libraries(unit-tests PRIVATE gorilla-engine)
add_test(NAME engine.world COMMAND unit-tests world)
add_test(NAME engine.camera COMMAND unit-tests camera)
add_test(NAME engine.native_component COMMAND unit-tests native_component)
add_dependencies(unit-tests gorilla-core-unit-tests gorilla-math-unit-tests gorilla-asset-unit-tests gorilla-graphics-unit-tests)

if(GORILLA_ENGINE_TOOLS)
    add_library(gorilla-engine-tools tools/cookers.cpp)
    target_link_libraries(gorilla-engine-tools PUBLIC gorilla-engine gorilla-asset-tools PRIVATE gorilla-graphics-tools)
    target_include_directories(gorilla-engine-tools PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/tools")

    target_link_libraries(gorilla-viewer PRIVATE gorilla-engine-tools)
    target_compile_definitions(gorilla-viewer PRIVATE GORILLA_LIVE_COOKING)

    add_executable(gorilla-pack tools/pack.cpp)
    target_link_libraries(gorilla-pack PRIVATE gorilla-engine-tools)

    set(asset_root "${CMAKE_CURRENT_SOURCE_DIR}/resources/asset")
    set(cooked "${CMAKE_CURRENT_BINARY_DIR}/resources/cooked")
    set(asset_inputs
        world/viewer.world
        mesh/sphere.glb
        texture/environment/viewer.cmb
        effect/view.hlsli
        effect/viewer_vert.hlsl
        effect/viewer_frag.hlsl
    )
    set(cooked_outputs ${asset_inputs})
    list(REMOVE_ITEM cooked_outputs effect/view.hlsli)
    foreach(face IN ITEMS positive_x negative_x positive_y negative_y positive_z negative_z)
        list(APPEND asset_inputs texture/environment/${face}.ppm)
    endforeach()
    list(TRANSFORM cooked_outputs PREPEND "${cooked}/")
    list(TRANSFORM asset_inputs PREPEND "${asset_root}/")
    add_custom_command(OUTPUT ${cooked_outputs}
        COMMAND gorilla-pack "${asset_root}" "${cooked}"
        DEPENDS gorilla-pack ${asset_inputs}
        VERBATIM
    )
    add_custom_target(cook-assets DEPENDS ${cooked_outputs})
    add_dependencies(gorilla-viewer cook-assets)
    add_dependencies(unit-tests gorilla-game cook-assets)
    add_test(NAME engine.cooked_frame COMMAND gorilla-game --offscreen --cooked "${cooked}"
        --capture "${CMAKE_CURRENT_BINARY_DIR}/cooked_frame.ppm")
    add_test(NAME engine.live_frame COMMAND gorilla-viewer --offscreen --live "${asset_root}"
        --cooked "${CMAKE_CURRENT_BINARY_DIR}/test_live_assets" --capture "${CMAKE_CURRENT_BINARY_DIR}/live_frame.ppm")
    set_tests_properties(engine.live_frame PROPERTIES DEPENDS engine.cooked_frame)
    add_test(NAME engine.frame_pixels COMMAND unit-tests pixels
        "${CMAKE_CURRENT_BINARY_DIR}/cooked_frame.ppm"
        "${CMAKE_CURRENT_BINARY_DIR}/live_frame.ppm")
    set_tests_properties(engine.frame_pixels PROPERTIES DEPENDS engine.live_frame)
    add_dependencies(unit-tests gorilla-viewer)

    set(package "${CMAKE_CURRENT_BINARY_DIR}/package")
    add_custom_target(package-game
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${package}/resources/cooked"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:gorilla-game>" "${package}/$<TARGET_FILE_NAME:gorilla-game>"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${cooked}" "${package}/resources/cooked"
        DEPENDS gorilla-game cook-assets
        VERBATIM
    )
endif()

option(GORILLA_ENGINE_RUNTIME "Build the optional runtime libraries and media player" OFF)
if(GORILLA_ENGINE_RUNTIME)
    set(GORILLA_ANIMATION_TOOLS ON)
    foreach(repo IN ITEMS animation physics audio media)
        add_subdirectory("${GORILLA_WORKSPACE}/gorilla-${repo}" "gorilla-${repo}")
        add_dependencies(unit-tests gorilla-${repo}-unit-tests)
    endforeach()

    add_library(gorilla-engine-media src/engine/media/media_player.cpp)
    target_include_directories(gorilla-engine-media PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/engine")
    target_link_libraries(gorilla-engine-media PUBLIC gorilla-media gorilla-graphics PRIVATE gorilla-audio)

    add_executable(gorilla-engine-media-tests EXCLUDE_FROM_ALL tests/media_tests.cpp)
    target_link_libraries(gorilla-engine-media-tests PRIVATE gorilla-engine-media)
    add_dependencies(unit-tests gorilla-engine-media-tests)
    add_test(NAME engine.media_playback COMMAND gorilla-engine-media-tests "${CMAKE_CURRENT_BINARY_DIR}/test_player.mkv")

    add_executable(gorilla-player src/engine/media/player_main.cpp)
    target_link_libraries(gorilla-player PRIVATE gorilla-engine-media)
endif()
