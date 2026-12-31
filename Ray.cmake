# NVIDIA OptiX host API is provided by the installed display driver. Only the
# small public headers are downloaded. Keep PTX and all intermediates out of src.
include(FetchContent)
find_program(CUDAToolkit_NVCC_EXECUTABLE nvcc
    HINTS "${CUDAToolkit_ROOT}/bin" "$ENV{CUDA_PATH}/bin"
        "C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v12.8/bin" REQUIRED)
get_filename_component(_shoal_cuda_bin "${CUDAToolkit_NVCC_EXECUTABLE}" DIRECTORY)
get_filename_component(_shoal_cuda "${_shoal_cuda_bin}" DIRECTORY)
find_library(_shoal_cudart cudart_static PATHS "${_shoal_cuda}/lib/x64" NO_DEFAULT_PATH REQUIRED)
FetchContent_Declare(shoal_optix
    URL https://codeload.github.com/NVIDIA/optix-dev/zip/refs/tags/v9.0.0
    URL_HASH SHA256=461664fda99a901d364996bf048a3dae399ce1162c725e5c1855c336c6c9d0a8
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(shoal_optix)
set(_shoal_ray_src "${CMAKE_CURRENT_LIST_DIR}/src")
set(_shoal_optix_inc "${shoal_optix_SOURCE_DIR}/include")
set(_shoal_ptx "${CMAKE_CURRENT_BINARY_DIR}/rt_device.ptx")
get_filename_component(_shoal_cxx_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
add_custom_command(OUTPUT "${_shoal_ptx}"
    COMMAND "${CUDAToolkit_NVCC_EXECUTABLE}" --ptx --std=c++17
        --gpu-architecture=compute_89 --use_fast_math -O3 -lineinfo
        -ccbin "${_shoal_cxx_bin}" "-I${_shoal_optix_inc}"
        "${_shoal_ray_src}/rt_device.cu" -o "${_shoal_ptx}"
    DEPENDS "${_shoal_ray_src}/rt_device.cu" "${_shoal_ray_src}/rt_shared.h" "${_shoal_ray_src}/coast_rt.cuh" "${_shoal_ray_src}/strand.h" "${_shoal_ray_src}/flame.cuh" "${_shoal_ray_src}/velvet.cuh" "${_shoal_ray_src}/reservoir.cuh" "${_shoal_ray_src}/forest_rt.cuh" "${_shoal_ray_src}/port.cuh" "${_shoal_ray_src}/runswell.h"
    VERBATIM)
add_custom_target(ShoalRays
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_shoal_ptx}" "$<TARGET_FILE_DIR:Shoal>/rt_device.ptx"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${shoal_optix_SOURCE_DIR}/LICENSE.txt" "$<TARGET_FILE_DIR:Shoal>/OptiX-LICENSE.txt"
    DEPENDS "${_shoal_ptx}" VERBATIM)
add_dependencies(Shoal ShoalRays)
target_include_directories(Shoal SYSTEM PRIVATE "${_shoal_optix_inc}" "${_shoal_cuda}/include")
target_link_libraries(Shoal PRIVATE "${_shoal_cudart}")
target_compile_definitions(Shoal PRIVATE SHOAL_OPTIX=1)
# cudart_static requests LIBCMT. Shoal and Jolt both use the DLL CRT (/MD),
# so keep only the selected runtime when linking the static CUDA archive.
if(MSVC)
    target_link_options(Shoal PRIVATE /NODEFAULTLIB:LIBCMT)
endif()
