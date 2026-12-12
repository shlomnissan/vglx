add_subdirectory("glad")
add_subdirectory("glfw")

if (VGLX_EXPERIMENTAL_VULKAN)
    function(vglx_add_glslang)
        set(BUILD_SHARED_LIBS OFF)
        set(BUILD_EXTERNAL OFF)
        set(CMAKE_POSITION_INDEPENDENT_CODE ON)
        set(ENABLE_SPIRV ON)
        set(ENABLE_GLSLANG_BINARIES OFF)
        set(ENABLE_GLSLANG_JS OFF)
        set(ENABLE_HLSL OFF)
        set(ENABLE_OPT OFF)
        set(GLSLANG_TESTS OFF)
        set(GLSLANG_ENABLE_INSTALL OFF)
        add_subdirectory("glslang" EXCLUDE_FROM_ALL)
    endfunction()

    vglx_add_glslang()
    add_subdirectory("spirv-reflect")

    if (VGLX_INSTALL AND NOT BUILD_SHARED_LIBS)
        install(TARGETS glslang glslang-default-resource-limits spirv-reflect EXPORT vglx
            ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
        )
    endif()
endif()
