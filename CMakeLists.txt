cmake_minimum_required(VERSION 3.24)
project(Shoal LANGUAGES CXX)
if(NOT WIN32)
    message(FATAL_ERROR "Shoal requires Windows and the Windows SDK")
endif()
# Both the distributed source tree and the local studio build use one shared
# collection of scene data. Never copy a model archive into the source tree.
set(_scene "${CMAKE_CURRENT_SOURCE_DIR}/../palace")
if(NOT EXISTS "${_scene}/materials.txt" AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../archive/palace/materials.txt")
    set(_scene "${CMAKE_CURRENT_SOURCE_DIR}/../archive/palace")
endif()
set(SHOAL_SCENE_DIR "${_scene}" CACHE PATH "Directory with the prepared scene meshes and textures")
foreach(_asset IN ITEMS materials.txt palace.mesh pyramid.mesh QueenForest0.mesh rock7.mesh testshape.mesh arcade.txt arcade.mesh arc_sponza_floor_a_diff.png)
    if(NOT EXISTS "${SHOAL_SCENE_DIR}/${_asset}")
        message(FATAL_ERROR "Missing ${_asset}. Set SHOAL_SCENE_DIR to the supplied palace directory.")
    endif()
endforeach()
# file(COPY) preserves timestamps, so incremental builds can check the
# large library for missing or changed files without reading every texture.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/stage-models.cmake"
    "file(COPY \"\${SCENE}/\" DESTINATION \"\${OUT}\")\n")
include(Physics.cmake)
file(GLOB CONFIG_SOURCES CONFIGURE_DEPENDS "src/*.cpp")
add_executable(Shoal WIN32 src/shared.h ${CONFIG_SOURCES})
include(Ray.cmake)
set_target_properties(Shoal PROPERTIES LINKER_LANGUAGE CXX)
target_compile_features(Shoal PRIVATE cxx_std_20)
target_compile_definitions(Shoal PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _USE_MATH_DEFINES)
target_compile_options(Shoal PRIVATE /MP /EHsc /utf-8 /permissive- /Zc:__cplusplus /fp:fast /arch:AVX2)
target_link_libraries(Shoal PRIVATE Jolt d3d11 dxgi d3dcompiler d2d1 dwrite windowscodecs winmm ole32 shell32)
add_custom_target(ShoalAssets
 COMMAND ${CMAKE_COMMAND} "-DSCENE=${SHOAL_SCENE_DIR}" "-DOUT=$<TARGET_FILE_DIR:Shoal>/palace"
         -P "${CMAKE_CURRENT_BINARY_DIR}/stage-models.cmake"
 COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/shaders" "$<TARGET_FILE_DIR:Shoal>/shaders"
 COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:Shoal>/assets"
 COMMAND ${CMAKE_COMMAND} -E copy_if_different "${joltphysics_SOURCE_DIR}/LICENSE" "$<TARGET_FILE_DIR:Shoal>/Jolt-LICENSE.txt"
 VERBATIM)
add_dependencies(Shoal ShoalAssets)

if(DEFINED SHOAL_TEST_DIR)
    target_include_directories(Shoal PRIVATE "${SHOAL_TEST_DIR}")
    target_compile_definitions(Shoal PRIVATE SHOAL_QA)
endif()
