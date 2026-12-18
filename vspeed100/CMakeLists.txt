cmake_minimum_required(VERSION 3.28)
project(vspeed100 VERSION 1.0 LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "vspeed100 is a 64-bit Windows DLL. Configure with: cmake --preset release")
endif()

set(VSPEED_FACTOR 100 CACHE STRING "Speed multiplier for the player's vehicle")
set(VSPEED_TITLE_EXE "${CMAKE_SOURCE_DIR}/../../game/game_scarlett_master.exe" CACHE FILEPATH
    "Game executable the tests map (read-only, never executed)")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -fno-exceptions -fno-rtti -fno-strict-aliasing)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

# Everything except DllMain, so the tests can link it.
add_library(vspeed_core OBJECT src/game.cpp src/speed.cpp)
target_include_directories(vspeed_core PUBLIC src)
target_compile_definitions(vspeed_core PUBLIC VSPEED_FACTOR=${VSPEED_FACTOR})

# vspeed100.dll: applies the mod when loaded by any means.
add_library(vspeed100 SHARED src/dllmain.cpp)
target_link_libraries(vspeed100 PRIVATE vspeed_core)
target_link_options(vspeed100 PRIVATE -Wl,--exclude-all-symbols)

# The same code as a stand-in for a DLL the game already loads.
add_library(vspeed_proxy SHARED src/dllmain.cpp src/proxy.def)
target_link_libraries(vspeed_proxy PRIVATE vspeed_core)
set_target_properties(vspeed_proxy PROPERTIES
    OUTPUT_NAME amd_fidelityfx_loader_xbox
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/proxy")

foreach(dll vspeed100 vspeed_proxy)
    target_link_options(${dll} PRIVATE -static -s)
    set_target_properties(${dll} PROPERTIES PREFIX "")
endforeach()

include(CTest)
if(BUILD_TESTING)
    add_executable(image_test tests/image_test.cpp)
    target_link_libraries(image_test PRIVATE vspeed_core)
    add_executable(load_test tests/load_test.cpp)
    foreach(exe image_test load_test)
        target_link_options(${exe} PRIVATE -static -municode)
    endforeach()

    add_test(NAME title_image COMMAND image_test "Z:${VSPEED_TITLE_EXE}")
    add_test(NAME stays_inert_elsewhere COMMAND load_test "Z:$<TARGET_FILE:vspeed100>")

    # The original is found in the program's own folder, so the test program goes there too.
    set_target_properties(load_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/proxy")
    cmake_path(GET VSPEED_TITLE_EXE PARENT_PATH title_dir)
    cmake_path(NORMAL_PATH title_dir)
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/proxy")
    file(CREATE_LINK "${title_dir}/amd_fidelityfx_loader_xbox.dll"
        "${CMAKE_BINARY_DIR}/proxy/amd_fidelityfx_loader_xbox_orig.dll" SYMBOLIC)
    add_test(NAME proxy_forwards COMMAND load_test "Z:$<TARGET_FILE:vspeed_proxy>"
        ffxConfigure ffxCreateContext ffxDestroyContext ffxDispatch ffxQuery)

    set_tests_properties(title_image stays_inert_elsewhere proxy_forwards PROPERTIES TIMEOUT 120)
endif()
