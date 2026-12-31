include(FetchContent)
# Keep Jolt on the same runtime as the application, using CMake's normal MSVC defaults.
foreach(option_name IN ITEMS OVERRIDE_CXX_FLAGS USE_STATIC_MSVC_RUNTIME_LIBRARY
        GENERATE_DEBUG_SYMBOLS INTERPROCEDURAL_OPTIMIZATION FLOATING_POINT_EXCEPTIONS_ENABLED
        ENABLE_ALL_WARNINGS PROFILER_IN_DEBUG_AND_RELEASE DEBUG_RENDERER_IN_DEBUG_AND_RELEASE
        ENABLE_OBJECT_STREAM ENABLE_INSTALL)
    set(${option_name} OFF CACHE BOOL "" FORCE)
endforeach()
set(SHOAL_JOLT_ARCHIVE "https://codeload.github.com/jrouwe/JoltPhysics/zip/refs/tags/v5.4.0" CACHE STRING "Jolt 5.4.0 archive URL or local archive")
FetchContent_Declare(JoltPhysics
    URL "${SHOAL_JOLT_ARCHIVE}"
    URL_HASH SHA256=a0d6ce05bc1be14a9e596de10abbaf4b6fbbb1237125d14afc8974b542bb2dec
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR Build)
FetchContent_MakeAvailable(JoltPhysics)
if(MSVC)
    target_compile_options(Jolt PRIVATE /MP)
endif()

