cmake_minimum_required(VERSION 3.21)

# Use the modern CMake MSVC runtime selection model. The policy must be set
# before project() enables the MSVC compiler.
cmake_policy(SET CMP0091 NEW)
project(HillsAndRiversRemain LANGUAGES C CXX)

# Ship Windows executables without a separate Visual C++ Redistributable
# install. This also applies to SDL3 fetched below, so all static libraries
# use the same CRT and do not introduce /MD vs /MT link mismatches.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(HNR_BUILD_SDL3_PLATFORM "Build the SDL3 application/window/input adapter" OFF)

if(APPLE)
    enable_language(OBJCXX)
    find_library(FOUNDATION_FRAMEWORK Foundation REQUIRED)

    add_library(hnr_apple_game_suspend_store STATIC
        platform/apple/nsuserdefaults_game_suspend_store.mm)
    target_include_directories(hnr_apple_game_suspend_store
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(hnr_apple_game_suspend_store
        PUBLIC ${FOUNDATION_FRAMEWORK})
    target_compile_options(hnr_apple_game_suspend_store PRIVATE
        $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)

    add_executable(test_apple_game_suspend_store
        tests/apple/test_nsuserdefaults_game_suspend_store.mm)
    target_link_libraries(test_apple_game_suspend_store
        PRIVATE hnr_apple_game_suspend_store)
    target_compile_options(test_apple_game_suspend_store PRIVATE
        $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)

    enable_testing()
    add_test(NAME apple-game-suspend-preference-store
        COMMAND test_apple_game_suspend_store)
endif()

if(HNR_BUILD_SDL3_PLATFORM)
    include(FetchContent)
    if(NOT WIN32)
        find_package(SDL3 CONFIG QUIET)
    endif()

    if(NOT SDL3_FOUND)
        set(SDL_SHARED OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC ON CACHE BOOL "" FORCE)
        FetchContent_Declare(SDL3
            GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
            GIT_TAG release-3.4.20
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(SDL3)
    endif()

    if(NOT TARGET SDL3::SDL3)
        message(FATAL_ERROR "SDL3::SDL3 target was not provided by the SDL3 package")
    endif()

    add_library(hnr_sdl3_platform STATIC
        platform/sdl3/sdl3_application.cpp
        platform/sdl3/game_application.cpp
        platform/sdl3/windows_m4a_decoder.cpp
        platform/sdl3/sdl3_png_texture.cpp
        core/resources/png_image.cpp
        core/resources/pvr_texture_image.cpp
        third_party/pvrtc/PVRTDecompress.cpp)
    target_include_directories(hnr_sdl3_platform
        PUBLIC \${CMAKE_CURRENT_SOURCE_DIR}/platform/sdl3)
    target_link_libraries(hnr_sdl3_platform PUBLIC SDL3::SDL3)
    if(APPLE)
        target_link_libraries(hnr_sdl3_platform
            PUBLIC hnr_apple_game_suspend_store)
    endif()
    target_compile_features(hnr_sdl3_platform PUBLIC cxx_std_17)
    if(WIN32)
        # Prevent Win32 min/max macros from breaking std::min/std::max in
        # shared engine headers and their SDL3 application consumers.
        target_compile_definitions(hnr_sdl3_platform
            PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
        target_link_libraries(hnr_sdl3_platform
            PUBLIC gdi32 mfplat mfreadwrite mfuuid ole32)
    endif()

    # The original Skip/Log controls are Apple CgBI PNGs. Decode them at
    # build time with Python's standard library and embed RGBA data in the
    # Windows executable; no SDL_image or runtime Python dependency is added.
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    set(HNR_EVENT_TEXT_BUTTON_GENERATED_DIR
        ${CMAKE_CURRENT_BINARY_DIR}/generated/event_text_buttons)
    set(HNR_EVENT_TEXT_BUTTON_HEADER
        ${HNR_EVENT_TEXT_BUTTON_GENERATED_DIR}/event_text_button_images.hpp)
    add_custom_command(
        OUTPUT ${HNR_EVENT_TEXT_BUTTON_HEADER}
        COMMAND ${CMAKE_COMMAND} -E make_directory
            ${HNR_EVENT_TEXT_BUTTON_GENERATED_DIR}
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_cgbi_event_text_buttons.py
            ${CMAKE_CURRENT_SOURCE_DIR}/resources/sdl3/event_text_buttons/skip_button.png
            ${CMAKE_CURRENT_SOURCE_DIR}/resources/sdl3/event_text_buttons/log_button.png
            ${HNR_EVENT_TEXT_BUTTON_HEADER}
        DEPENDS
            tools/generate_cgbi_event_text_buttons.py
            resources/sdl3/event_text_buttons/skip_button.png
            resources/sdl3/event_text_buttons/log_button.png
        VERBATIM)
    add_custom_target(hnr_event_text_button_assets
        DEPENDS ${HNR_EVENT_TEXT_BUTTON_HEADER})

    # EventText's page icon is a 16x16 subregion of the original 128x128
    # CommonWindow atlas. Decode Apple's CgBI source only at build time.
    set(HNR_EVENT_TEXT_WINDOW_GENERATED_DIR
        ${CMAKE_CURRENT_BINARY_DIR}/generated/event_text_window)
    set(HNR_EVENT_TEXT_WINDOW_HEADER
        ${HNR_EVENT_TEXT_WINDOW_GENERATED_DIR}/event_text_window_image.hpp)
    add_custom_command(
        OUTPUT ${HNR_EVENT_TEXT_WINDOW_HEADER}
        COMMAND ${CMAKE_COMMAND} -E make_directory
            ${HNR_EVENT_TEXT_WINDOW_GENERATED_DIR}
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_cgbi_event_text_window.py
            ${CMAKE_CURRENT_SOURCE_DIR}/resources/sdl3/event_text/window_serihu.png
            ${HNR_EVENT_TEXT_WINDOW_HEADER}
        DEPENDS
            tools/generate_cgbi_event_text_window.py
            tools/generate_cgbi_event_text_buttons.py
            resources/sdl3/event_text/window_serihu.png
        VERBATIM)
    add_custom_target(hnr_event_text_window_assets
        DEPENDS ${HNR_EVENT_TEXT_WINDOW_HEADER})

    # The seven named Free Map portraits are preserved in their original
    # ZIP-LZMA/Store entries. Extract and decode them at build time.
    set(HNR_EVENT_TEXT_FACE_GENERATED_DIR
        ${CMAKE_CURRENT_BINARY_DIR}/generated/event_text_faces)
    set(HNR_EVENT_TEXT_FACE_HEADER
        ${HNR_EVENT_TEXT_FACE_GENERATED_DIR}/event_text_face_images.hpp)
    add_custom_command(
        OUTPUT ${HNR_EVENT_TEXT_FACE_HEADER}
        COMMAND ${CMAKE_COMMAND} -E make_directory
            ${HNR_EVENT_TEXT_FACE_GENERATED_DIR}
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_cgbi_event_text_faces.py
            ${CMAKE_CURRENT_SOURCE_DIR}/resources/sdl3/event_text/freemap_faces.zip
            ${HNR_EVENT_TEXT_FACE_HEADER}
        DEPENDS
            tools/generate_cgbi_event_text_faces.py
            tools/generate_cgbi_event_text_buttons.py
            resources/sdl3/event_text/freemap_faces.zip
        VERBATIM)
    add_custom_target(hnr_event_text_face_assets
        DEPENDS ${HNR_EVENT_TEXT_FACE_HEADER})

    # Original YAS atlases are optional in the reduced source archive. When
    # their exact PNGs are supplied, decode/embed premultiplied RGBA at build
    # time; absent files become null views and keep the SDL geometry fallback.
    set(HNR_YAS_ATLAS_SOURCE_DIR
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/sdl3/yas_atlases)
    file(GLOB HNR_YAS_ATLAS_INPUTS CONFIGURE_DEPENDS
        "${HNR_YAS_ATLAS_SOURCE_DIR}/*.png")
    set(HNR_YAS_ATLAS_GENERATED_DIR
        ${CMAKE_CURRENT_BINARY_DIR}/generated/yas_atlases)
    set(HNR_YAS_ATLAS_HEADER
        ${HNR_YAS_ATLAS_GENERATED_DIR}/yas_atlas_images.hpp)
    add_custom_command(
        OUTPUT ${HNR_YAS_ATLAS_HEADER}
        COMMAND ${CMAKE_COMMAND} -E make_directory
            ${HNR_YAS_ATLAS_GENERATED_DIR}
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_cgbi_yas_atlas_images.py
            ${HNR_YAS_ATLAS_SOURCE_DIR}
            ${HNR_YAS_ATLAS_HEADER}
        DEPENDS
            tools/generate_cgbi_yas_atlas_images.py
            tools/generate_cgbi_event_text_buttons.py
            ${HNR_YAS_ATLAS_INPUTS}
        VERBATIM)
    add_custom_target(hnr_yas_atlas_assets
        DEPENDS ${HNR_YAS_ATLAS_HEADER})

    # free_map_view_host.hpp is shared by the viewer and SDL application
    # regression tests. Publish generated headers and build dependencies
    # through the platform library so every consumer compiles identically.
    add_dependencies(hnr_sdl3_platform
        hnr_event_text_button_assets hnr_event_text_window_assets
        hnr_event_text_face_assets hnr_yas_atlas_assets)
    target_include_directories(hnr_sdl3_platform
        PUBLIC
            ${HNR_EVENT_TEXT_BUTTON_GENERATED_DIR}
            ${HNR_EVENT_TEXT_WINDOW_GENERATED_DIR}
            ${HNR_EVENT_TEXT_FACE_GENERATED_DIR}
            ${HNR_YAS_ATLAS_GENERATED_DIR})

    # Primary Windows application: title menu and Story campaign entry.
    # The Free Map viewer remains a separate post-story/diagnostic executable.
    add_executable(hnr_sdl3_game
        apps/sdl3/game.cpp)
    add_dependencies(hnr_sdl3_game
        hnr_event_text_button_assets hnr_event_text_window_assets
        hnr_event_text_face_assets hnr_yas_atlas_assets)
    target_include_directories(hnr_sdl3_game
        PRIVATE ${HNR_EVENT_TEXT_BUTTON_GENERATED_DIR})
    target_link_libraries(hnr_sdl3_game PRIVATE hnr_sdl3_platform)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(hnr_sdl3_game PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(hnr_sdl3_free_map_viewer
        apps/sdl3/free_map_viewer.cpp)
    add_dependencies(hnr_sdl3_free_map_viewer
        hnr_event_text_button_assets hnr_event_text_window_assets
        hnr_event_text_face_assets hnr_yas_atlas_assets)
    target_include_directories(hnr_sdl3_free_map_viewer
        PRIVATE ${HNR_EVENT_TEXT_BUTTON_GENERATED_DIR})
    target_link_libraries(hnr_sdl3_free_map_viewer
        PRIVATE hnr_sdl3_platform)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(hnr_sdl3_free_map_viewer PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_sdl3_platform_events tests/cpp/test_sdl3_platform_events.cpp)
    target_link_libraries(test_sdl3_platform_events PRIVATE hnr_sdl3_platform)

    add_executable(test_game_application_host tests/cpp/test_game_application_host.cpp)
    target_link_libraries(test_game_application_host PRIVATE hnr_sdl3_platform)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_game_application_host PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_game_application tests/cpp/test_game_application.cpp)
    add_dependencies(test_game_application
        hnr_event_text_button_assets hnr_event_text_window_assets
        hnr_event_text_face_assets)
    target_link_libraries(test_game_application PRIVATE hnr_sdl3_platform)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_game_application PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_sdl3_save_data_skip_file_store
        tests/cpp/test_sdl3_save_data_skip_file_store.cpp)
    target_link_libraries(test_sdl3_save_data_skip_file_store
        PRIVATE hnr_sdl3_platform)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_sdl3_save_data_skip_file_store PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_deferred_map_tap
        tests/cpp/test_native_deferred_map_tap.cpp)
    target_compile_features(test_native_deferred_map_tap PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_deferred_map_tap PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_bomb_animation
        tests/cpp/test_native_bomb_animation.cpp)
    target_compile_features(test_native_bomb_animation PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_bomb_animation PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_cannon_animation
        tests/cpp/test_native_cannon_animation.cpp)
    target_compile_features(test_native_cannon_animation PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_cannon_animation PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_teleporter_animation
        tests/cpp/test_native_teleporter_animation.cpp)
    target_compile_features(test_native_teleporter_animation PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_teleporter_animation PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_item_effect_asset_catalog
        tests/cpp/test_native_item_effect_asset_catalog.cpp)
    target_compile_features(test_native_item_effect_asset_catalog
        PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_item_effect_asset_catalog
            PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_item_effect_animation
        tests/cpp/test_native_item_effect_animation.cpp)
    target_compile_features(test_native_item_effect_animation
        PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_item_effect_animation
            PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_item_effect_positions
        tests/cpp/test_native_item_effect_positions.cpp)
    target_compile_features(test_native_item_effect_positions
        PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_item_effect_positions
            PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_game_engine_runtime
        tests/cpp/test_game_engine_runtime.cpp)
    target_compile_features(test_game_engine_runtime PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_game_engine_runtime
            PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_base_hit_test
        tests/cpp/test_native_base_hit_test.cpp)
    target_compile_features(test_native_base_hit_test PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_base_hit_test PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_yas_animation_resource
        tests/cpp/test_yas_animation_resource.cpp)
    target_compile_features(test_yas_animation_resource PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_yas_animation_resource PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_png_image
        tests/cpp/test_png_image.cpp
        core/resources/png_image.cpp)
    target_compile_features(test_png_image PRIVATE cxx_std_17)

    add_executable(test_pvr_texture_image
        tests/cpp/test_pvr_texture_image.cpp)
    target_link_libraries(test_pvr_texture_image PRIVATE hnr_sdl3_platform)
    target_compile_features(test_pvr_texture_image PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_pvr_texture_image PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_sdl3_audio_volume_preference_store
        tests/cpp/test_sdl3_audio_volume_preference_store.cpp)
    target_link_libraries(test_sdl3_audio_volume_preference_store
        PRIVATE hnr_sdl3_platform)
    target_compile_features(test_sdl3_audio_volume_preference_store
        PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_sdl3_audio_volume_preference_store PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_config_layout
        tests/cpp/test_native_config_layout.cpp)
    target_compile_features(test_native_config_layout PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_config_layout PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_audio_assets
        tests/cpp/test_native_audio_assets.cpp)
    target_link_libraries(test_native_audio_assets PRIVATE hnr_sdl3_platform)
    target_compile_features(test_native_audio_assets PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_audio_assets PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_sound_effect_catalog
        tests/cpp/test_native_sound_effect_catalog.cpp)
    target_compile_features(test_native_sound_effect_catalog
        PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_sound_effect_catalog
            PRIVATE -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_event_face_coordinates
        tests/cpp/test_event_face_coordinates.cpp)
    target_compile_features(test_event_face_coordinates PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_event_face_coordinates PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    if(WIN32)
        add_executable(test_windows_event_text_rasterizer
            tests/cpp/test_windows_event_text_rasterizer.cpp)
        target_compile_features(test_windows_event_text_rasterizer
            PRIVATE cxx_std_17)
        target_compile_definitions(test_windows_event_text_rasterizer
            PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
        target_include_directories(test_windows_event_text_rasterizer
            PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/platform/sdl3)
        target_link_libraries(test_windows_event_text_rasterizer
            PRIVATE gdi32)
    endif()

    add_executable(test_story_resources
        tests/cpp/test_story_resources.cpp)
    target_compile_features(test_story_resources PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_story_resources PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_title_menu_help_text
        tests/cpp/test_title_menu_help_text.cpp)
    target_compile_features(test_title_menu_help_text PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_title_menu_help_text PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_free_map_stage_config
        tests/cpp/test_native_free_map_stage_config.cpp)
    target_compile_features(test_native_free_map_stage_config PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_free_map_stage_config PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_native_item_drop_replacement
        tests/cpp/test_native_item_drop_replacement.cpp)
    target_compile_features(test_native_item_drop_replacement PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_native_item_drop_replacement PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_event_name_id_lookup
        tests/cpp/test_event_name_id_lookup.cpp)
    target_compile_features(test_event_name_id_lookup PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_event_name_id_lookup PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    add_executable(test_script_yes_no_choice
        tests/cpp/test_script_yes_no_choice.cpp)
    target_compile_features(test_script_yes_no_choice PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_script_yes_no_choice PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    # Platform-independent EventText parsing, table routing and resource loading
    # must also be exercised by the target Windows/MSVC build.
    add_executable(test_script_event_text_runtime
        tests/cpp/test_script_event_text_runtime.cpp)
    target_compile_features(test_script_event_text_runtime PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(test_script_event_text_runtime PRIVATE
            -Wall -Wextra -Werror -pedantic)
    endif()

    enable_testing()
    add_test(NAME sdl3-platform-events COMMAND test_sdl3_platform_events)
    add_test(NAME game-application-host COMMAND test_game_application_host)
    add_test(NAME game-application-bootstrap COMMAND test_game_application)
    add_test(NAME sdl3-save-data-skip-file-store COMMAND test_sdl3_save_data_skip_file_store)
    add_test(NAME script-event-text-runtime COMMAND test_script_event_text_runtime)
    add_test(NAME script-yes-no-choice COMMAND test_script_yes_no_choice)
    add_test(NAME story-map-stage-resources COMMAND test_story_resources)
    add_test(NAME title-menu-help-text COMMAND test_title_menu_help_text)
    add_test(NAME native-free-map-stage-config
        COMMAND test_native_free_map_stage_config)
    add_test(NAME native-item-drop-replacement
        COMMAND test_native_item_drop_replacement)
    add_test(NAME event-name-id-lookup COMMAND test_event_name_id_lookup)
    add_test(NAME sdl3-audio-volume-preference-store
        COMMAND test_sdl3_audio_volume_preference_store)
    add_test(NAME native-config-layout COMMAND test_native_config_layout)
    add_test(NAME native-sound-effect-catalog
        COMMAND test_native_sound_effect_catalog)
    add_test(NAME event-text-face-coordinates COMMAND test_event_face_coordinates)
    add_test(NAME yas-animation-resource COMMAND test_yas_animation_resource)
    add_test(NAME native-item-effect-asset-catalog
        COMMAND test_native_item_effect_asset_catalog)
    add_test(NAME native-item-effect-animation
        COMMAND test_native_item_effect_animation)
    add_test(NAME native-item-effect-positions
        COMMAND test_native_item_effect_positions)
    add_test(NAME game-engine-runtime COMMAND test_game_engine_runtime)
    add_test(NAME native-base-hit-test
        COMMAND test_native_base_hit_test)
    add_test(NAME png-image COMMAND test_png_image)
    add_test(NAME pvr-texture-image COMMAND test_pvr_texture_image)
    add_test(NAME native-teleporter-animation COMMAND test_native_teleporter_animation)
    add_test(NAME native-cannon-animation COMMAND test_native_cannon_animation)
    add_test(NAME native-bomb-animation COMMAND test_native_bomb_animation)
    add_test(NAME native-deferred-map-tap COMMAND test_native_deferred_map_tap)
    if(WIN32)
        add_test(NAME windows-event-text-rasterizer
            COMMAND test_windows_event_text_rasterizer)
    endif()
endif()
