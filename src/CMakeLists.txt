set(PUBLIC_HEADERS_DIR ${PROJECT_SOURCE_DIR}/include/vglx)
set(VENDOR_DIR ${PROJECT_SOURCE_DIR}/vendor)

set(SOURCE_CODE
    "cameras/camera.cpp"
    "cameras/orthographic_camera.cpp"
    "cameras/perspective_camera.cpp"
    "canvas/canvas.cpp"
    "canvas/font.cpp"
    "canvas/node2d.cpp"
    "canvas/sprite.cpp"
    "canvas/text.cpp"
    "core/canvas_render_list.cpp"
    "core/canvas_render_list.hpp"
    "core/identity.cpp"
    "core/program_attributes.cpp"
    "core/program_attributes.hpp"
    "core/render_lists.cpp"
    "core/render_lists.hpp"
    "core/render_target.cpp"
    "core/renderer.cpp"
    "core/shader_library.cpp"
    "core/shader_library.hpp"
    "core/window.cpp"
    "core/window_impl.cpp"
    "core/window_impl.hpp"
    "events/event_dispatcher.hpp"
    "geometries/buffer_attribute.cpp"
    "geometries/generate_attributes.cpp"
    "geometries/generate_attributes.hpp"
    "geometries/vertex_streams.cpp"
    "geometries/vertex_streams.hpp"
    "geometries/geometry.cpp"
    "geometries/wireframe_geometry.cpp"
    "helpers/arrow.cpp"
    "helpers/bounding_box.cpp"
    "helpers/bounding_plane.cpp"
    "helpers/bounding_sphere.cpp"
    "helpers/grid.cpp"
    "helpers/orbit_controls.cpp"
    "lights/directional_light.cpp"
    "lights/point_light.cpp"
    "lights/spot_light.cpp"
    "loaders/detail/bmfont_import.cpp"
    "loaders/detail/bmfont_import.hpp"
    "loaders/detail/gltf_import.cpp"
    "loaders/detail/gltf_import.hpp"
    "loaders/detail/image_import.cpp"
    "loaders/detail/image_import.hpp"
    "loaders/detail/obj_import.cpp"
    "loaders/detail/obj_import.hpp"
    "loaders/detail/texture_ref.hpp"
    "loaders/load_cube_texture.cpp"
    "loaders/load_font.cpp"
    "loaders/load_image.cpp"
    "loaders/load_mesh.cpp"
    "loaders/load_texture.cpp"
    "materials/shader_material.cpp"
    "primitives/box_geometry.cpp"
    "primitives/cone_geometry.cpp"
    "primitives/cylinder_geometry.cpp"
    "primitives/plane_geometry.cpp"
    "primitives/sphere_geometry.cpp"
    "primitives/torus_knot_geometry.cpp"
    "scene/billboard.cpp"
    "scene/instanced_mesh.cpp"
    "scene/mesh.cpp"
    "scene/node.cpp"
    "scene/renderable.cpp"
    "scene/scene.cpp"
    "textures/dynamic_texture_2d.cpp"
    "utilities/assert.hpp"
    "utilities/data_series.hpp"
    "utilities/hash.hpp"
    "utilities/logger.cpp"
    "utilities/logger.hpp"
    "utilities/scoped_timer.hpp"
    "utilities/stats.cpp"
    "utilities/thread_pool.cpp"
    "utilities/thread_pool.hpp"
    "utilities/timer.cpp"
)

set(VULKAN_SOURCES
    "renderer/vulkan/driver/vk_buffers.cpp"
    "renderer/vulkan/driver/vk_commands.cpp"
    "renderer/vulkan/driver/vk_descriptors.cpp"
    "renderer/vulkan/driver/vk_device.cpp"
    "renderer/vulkan/driver/vk_driver.cpp"
    "renderer/vulkan/driver/vk_driver.hpp"
    "renderer/vulkan/driver/vk_graphics_pipeline.cpp"
    "renderer/vulkan/driver/vk_images.cpp"
    "renderer/vulkan/driver/vk_instance.cpp"
    "renderer/vulkan/driver/vk_surface.cpp"
    "renderer/vulkan/driver/vk_swapchain.cpp"
    "renderer/vulkan/driver/vk_types.hpp"
    "renderer/vulkan/vk_descriptor_pool_allocator.cpp"
    "renderer/vulkan/vk_descriptor_pool_allocator.hpp"
    "renderer/vulkan/vk_frame.cpp"
    "renderer/vulkan/vk_frame.hpp"
    "renderer/vulkan/vk_geometry_buffers.cpp"
    "renderer/vulkan/vk_geometry_buffers.hpp"
    "renderer/vulkan/vk_images.cpp"
    "renderer/vulkan/vk_images.hpp"
    "renderer/vulkan/vk_materials.cpp"
    "renderer/vulkan/vk_materials.hpp"
    "renderer/vulkan/vk_pipelines.cpp"
    "renderer/vulkan/vk_pipelines.hpp"
    "renderer/vulkan/vk_programs.cpp"
    "renderer/vulkan/vk_programs.hpp"
    "renderer/vulkan/vk_renderer_impl.cpp"
    "renderer/vulkan/vk_renderer_impl.hpp"
    "renderer/vulkan/vk_samplers.cpp"
    "renderer/vulkan/vk_samplers.hpp"
    "renderer/vulkan/vk_shaders.cpp"
    "renderer/vulkan/vk_shaders.hpp"
    "renderer/vulkan/vk_staging_buffer_allocator.cpp"
    "renderer/vulkan/vk_staging_buffer_allocator.hpp"
    "renderer/vulkan/vk_uniform_buffer_allocator.cpp"
    "renderer/vulkan/vk_uniform_buffer_allocator.hpp"
    "renderer/vulkan/vk_uniforms.hpp"
    "renderer/vulkan/vk_vma.cpp"
    "renderer/vulkan/vk_volk.cpp"
)

set(GL_SOURCES
    "renderer/gl/gl_background_pass.cpp"
    "renderer/gl/gl_background_pass.hpp"
    "renderer/gl/gl_binding_state.cpp"
    "renderer/gl/gl_binding_state.hpp"
    "renderer/gl/gl_device.cpp"
    "renderer/gl/gl_device.hpp"
    "renderer/gl/gl_environment.cpp"
    "renderer/gl/gl_environment.hpp"
    "renderer/gl/gl_framebuffers.cpp"
    "renderer/gl/gl_framebuffers.hpp"
    "renderer/gl/gl_lights.cpp"
    "renderer/gl/gl_lights.hpp"
    "renderer/gl/gl_present_pass.cpp"
    "renderer/gl/gl_present_pass.hpp"
    "renderer/gl/gl_program.cpp"
    "renderer/gl/gl_program.hpp"
    "renderer/gl/gl_programs.cpp"
    "renderer/gl/gl_programs.hpp"
    "renderer/gl/gl_renderer_impl.cpp"
    "renderer/gl/gl_renderer_impl.hpp"
    "renderer/gl/gl_scene_buffer.cpp"
    "renderer/gl/gl_scene_buffer.hpp"
    "renderer/gl/gl_shadow_maps.cpp"
    "renderer/gl/gl_shadow_maps.hpp"
    "renderer/gl/gl_state.cpp"
    "renderer/gl/gl_state.hpp"
    "renderer/gl/gl_textures.cpp"
    "renderer/gl/gl_textures.hpp"
    "renderer/gl/gl_uniform.cpp"
    "renderer/gl/gl_uniform.hpp"
    "renderer/gl/gl_uniform_buffer.cpp"
    "renderer/gl/gl_uniform_buffer.hpp"
    "renderer/gl/gl_buffers.cpp"
    "renderer/gl/gl_buffers.hpp"
)

set(PUBLIC_HEADERS
    "${PUBLIC_HEADERS_DIR}/cameras/camera.hpp"
    "${PUBLIC_HEADERS_DIR}/cameras/orthographic_camera.hpp"
    "${PUBLIC_HEADERS_DIR}/cameras/perspective_camera.hpp"
    "${PUBLIC_HEADERS_DIR}/canvas/canvas.hpp"
    "${PUBLIC_HEADERS_DIR}/canvas/font.hpp"
    "${PUBLIC_HEADERS_DIR}/canvas/node2d.hpp"
    "${PUBLIC_HEADERS_DIR}/canvas/renderable2d.hpp"
    "${PUBLIC_HEADERS_DIR}/canvas/sprite.hpp"
    "${PUBLIC_HEADERS_DIR}/canvas/text.hpp"
    "${PUBLIC_HEADERS_DIR}/core/disposable.hpp"
    "${PUBLIC_HEADERS_DIR}/core/identity.hpp"
    "${PUBLIC_HEADERS_DIR}/core/render_target.hpp"
    "${PUBLIC_HEADERS_DIR}/core/renderer.hpp"
    "${PUBLIC_HEADERS_DIR}/core/window.hpp"
    "${PUBLIC_HEADERS_DIR}/events/event.hpp"
    "${PUBLIC_HEADERS_DIR}/events/gamepad_event.hpp"
    "${PUBLIC_HEADERS_DIR}/events/keyboard_event.hpp"
    "${PUBLIC_HEADERS_DIR}/events/mouse_event.hpp"
    "${PUBLIC_HEADERS_DIR}/geometries/buffer_attribute.hpp"
    "${PUBLIC_HEADERS_DIR}/geometries/geometry.hpp"
    "${PUBLIC_HEADERS_DIR}/geometries/wireframe_geometry.hpp"
    "${PUBLIC_HEADERS_DIR}/helpers/arrow.hpp"
    "${PUBLIC_HEADERS_DIR}/helpers/bounding_box.hpp"
    "${PUBLIC_HEADERS_DIR}/helpers/bounding_plane.hpp"
    "${PUBLIC_HEADERS_DIR}/helpers/bounding_sphere.hpp"
    "${PUBLIC_HEADERS_DIR}/helpers/grid.hpp"
    "${PUBLIC_HEADERS_DIR}/helpers/orbit_controls.hpp"
    "${PUBLIC_HEADERS_DIR}/lights/ambient_light.hpp"
    "${PUBLIC_HEADERS_DIR}/lights/directional_light.hpp"
    "${PUBLIC_HEADERS_DIR}/lights/light.hpp"
    "${PUBLIC_HEADERS_DIR}/lights/point_light.hpp"
    "${PUBLIC_HEADERS_DIR}/lights/spot_light.hpp"
    "${PUBLIC_HEADERS_DIR}/materials/billboard_material.hpp"
    "${PUBLIC_HEADERS_DIR}/materials/depth_material.hpp"
    "${PUBLIC_HEADERS_DIR}/materials/material.hpp"
    "${PUBLIC_HEADERS_DIR}/materials/pbr_material.hpp"
    "${PUBLIC_HEADERS_DIR}/materials/phong_material.hpp"
    "${PUBLIC_HEADERS_DIR}/materials/shader_material.hpp"
    "${PUBLIC_HEADERS_DIR}/materials/unlit_material.hpp"
    "${PUBLIC_HEADERS_DIR}/math/box3.hpp"
    "${PUBLIC_HEADERS_DIR}/math/color.hpp"
    "${PUBLIC_HEADERS_DIR}/math/constants.hpp"
    "${PUBLIC_HEADERS_DIR}/math/detail/tables.hpp"
    "${PUBLIC_HEADERS_DIR}/math/euler.hpp"
    "${PUBLIC_HEADERS_DIR}/math/frustum.hpp"
    "${PUBLIC_HEADERS_DIR}/math/matrix3.hpp"
    "${PUBLIC_HEADERS_DIR}/math/matrix4.hpp"
    "${PUBLIC_HEADERS_DIR}/math/plane.hpp"
    "${PUBLIC_HEADERS_DIR}/math/quaternion.hpp"
    "${PUBLIC_HEADERS_DIR}/math/rect.hpp"
    "${PUBLIC_HEADERS_DIR}/math/sphere.hpp"
    "${PUBLIC_HEADERS_DIR}/math/spherical.hpp"
    "${PUBLIC_HEADERS_DIR}/math/transform2.hpp"
    "${PUBLIC_HEADERS_DIR}/math/transform3.hpp"
    "${PUBLIC_HEADERS_DIR}/math/utilities.hpp"
    "${PUBLIC_HEADERS_DIR}/math/vector2.hpp"
    "${PUBLIC_HEADERS_DIR}/math/vector3.hpp"
    "${PUBLIC_HEADERS_DIR}/math/vector4.hpp"
    "${PUBLIC_HEADERS_DIR}/primitives/box_geometry.hpp"
    "${PUBLIC_HEADERS_DIR}/primitives/cone_geometry.hpp"
    "${PUBLIC_HEADERS_DIR}/primitives/cylinder_geometry.hpp"
    "${PUBLIC_HEADERS_DIR}/primitives/plane_geometry.hpp"
    "${PUBLIC_HEADERS_DIR}/primitives/sphere_geometry.hpp"
    "${PUBLIC_HEADERS_DIR}/primitives/torus_knot_geometry.hpp"
    "${PUBLIC_HEADERS_DIR}/scene/billboard.hpp"
    "${PUBLIC_HEADERS_DIR}/scene/fog.hpp"
    "${PUBLIC_HEADERS_DIR}/scene/instanced_mesh.hpp"
    "${PUBLIC_HEADERS_DIR}/scene/mesh.hpp"
    "${PUBLIC_HEADERS_DIR}/scene/node.hpp"
    "${PUBLIC_HEADERS_DIR}/scene/renderable.hpp"
    "${PUBLIC_HEADERS_DIR}/scene/scene.hpp"
    "${PUBLIC_HEADERS_DIR}/textures/cube_texture.hpp"
    "${PUBLIC_HEADERS_DIR}/textures/dynamic_texture_2d.hpp"
    "${PUBLIC_HEADERS_DIR}/textures/image.hpp"
    "${PUBLIC_HEADERS_DIR}/textures/texture.hpp"
    "${PUBLIC_HEADERS_DIR}/textures/texture_2d.hpp"
    "${PUBLIC_HEADERS_DIR}/utilities/frame_timer.hpp"
    "${PUBLIC_HEADERS_DIR}/utilities/logging.hpp"
    "${PUBLIC_HEADERS_DIR}/utilities/stats.hpp"
    "${PUBLIC_HEADERS_DIR}/utilities/timer.hpp"
)

set(HEADER_BUNDLES
    "${PUBLIC_HEADERS_DIR}/cameras.hpp"
    "${PUBLIC_HEADERS_DIR}/core.hpp"
    "${PUBLIC_HEADERS_DIR}/events.hpp"
    "${PUBLIC_HEADERS_DIR}/geometries.hpp"
    "${PUBLIC_HEADERS_DIR}/helpers.hpp"
    "${PUBLIC_HEADERS_DIR}/lights.hpp"
    "${PUBLIC_HEADERS_DIR}/loaders.hpp"
    "${PUBLIC_HEADERS_DIR}/materials.hpp"
    "${PUBLIC_HEADERS_DIR}/math.hpp"
    "${PUBLIC_HEADERS_DIR}/primitives.hpp"
    "${PUBLIC_HEADERS_DIR}/scene.hpp"
    "${PUBLIC_HEADERS_DIR}/textures.hpp"
    "${PUBLIC_HEADERS_DIR}/utilities.hpp"
    "${PUBLIC_HEADERS_DIR}/vglx.hpp"
)

include("${PROJECT_SOURCE_DIR}/cmake/ShaderProcessor.cmake")

add_library(
    ${PROJECT_NAME}
    ${PUBLIC_HEADERS}
    ${HEADER_BUNDLES}
    ${SOURCE_CODE}
    ${VENDOR_SOURCES}
)

add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})

target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_23)

if (MSVC)
    string(REGEX REPLACE "(^|[ \t])[-/]EHsc([ \t]|$)" "\\1\\2" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    target_compile_options(${PROJECT_NAME} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/EHs-c->)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE $<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang,AppleClang>:-fno-exceptions>)
endif()

if (MSVC OR CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
    target_compile_definitions(${PROJECT_NAME} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:_HAS_EXCEPTIONS=0>)
endif()

target_include_directories(${PROJECT_NAME} PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${VENDOR_DIR}>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_include_directories(${PROJECT_NAME} PRIVATE
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>
)

target_compile_definitions(${PROJECT_NAME} PRIVATE GLFW_INCLUDE_NONE)

if (VGLX_EXPERIMENTAL_VULKAN)
    target_sources(${PROJECT_NAME} PRIVATE ${VULKAN_SOURCES})
    target_include_directories(${PROJECT_NAME} PRIVATE
        $<BUILD_INTERFACE:${VENDOR_DIR}/vulkan-headers/include>
        $<BUILD_INTERFACE:${VENDOR_DIR}/vulkan-utility-libraries/include>
        $<BUILD_INTERFACE:${VENDOR_DIR}/volk>
    )
    target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE $<BUILD_INTERFACE:${VENDOR_DIR}/vma>)
    target_link_libraries(${PROJECT_NAME} PRIVATE glfw glslang glslang-default-resource-limits spirv-reflect ${CMAKE_DL_LIBS})
    target_compile_definitions(${PROJECT_NAME} PRIVATE VGLX_RENDERER_VULKAN VK_NO_PROTOTYPES VOLK_NAMESPACE)

    if (APPLE AND VGLX_STATIC_MOLTENVK)
        include(FetchContent)
        FetchContent_Declare(
            moltenvk
            URL https://github.com/KhronosGroup/MoltenVK/releases/download/v1.4.2/MoltenVK-macos.tar
            URL_HASH SHA256=f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e
        )
        FetchContent_MakeAvailable(moltenvk)

        set(MOLTENVK_LIBRARY "${moltenvk_SOURCE_DIR}/MoltenVK/static/MoltenVK.xcframework/macos-arm64_x86_64/libMoltenVK.a")
        if (NOT EXISTS "${MOLTENVK_LIBRARY}")
            message(FATAL_ERROR "MoltenVK static library not found at ${MOLTENVK_LIBRARY}")
        endif()

        target_link_libraries(${PROJECT_NAME} PRIVATE
            "$<BUILD_INTERFACE:${MOLTENVK_LIBRARY}>$<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${CMAKE_INSTALL_LIBDIR}/libMoltenVK.a>"
            "-framework Metal"
            "-framework IOSurface"
            "-framework QuartzCore"
            "-framework CoreGraphics"
            "-framework Foundation"
            "-framework AppKit"
        )

        target_compile_definitions(${PROJECT_NAME} PRIVATE VGLX_STATIC_MOLTENVK)

        if (VGLX_INSTALL AND NOT BUILD_SHARED_LIBS)
            install(FILES "${MOLTENVK_LIBRARY}" DESTINATION "${CMAKE_INSTALL_LIBDIR}")
        endif()
    endif()
else()
    target_sources(${PROJECT_NAME} PRIVATE ${GL_SOURCES})
    target_link_libraries(${PROJECT_NAME} PRIVATE glad glfw)
    target_compile_definitions(${PROJECT_NAME} PRIVATE VGLX_RENDERER_OPENGL)
    target_compile_definitions(${PROJECT_NAME} PUBLIC VGLX_DEPTH_NEGATIVE_ONE_TO_ONE)
endif()

if (VGLX_BUILD_IMGUI)
    set(IMGUI_SOURCES
        ${VENDOR_DIR}/imgui/imgui.cpp
        ${VENDOR_DIR}/imgui/imgui_draw.cpp
        ${VENDOR_DIR}/imgui/imgui_tables.cpp
        ${VENDOR_DIR}/imgui/imgui_widgets.cpp
        ${VENDOR_DIR}/imgui/backends/imgui_impl_glfw.cpp
        ${VENDOR_DIR}/imgui/backends/imgui_impl_opengl3.cpp
    )

    target_sources(${PROJECT_NAME} PRIVATE ${IMGUI_SOURCES} core/imgui_integration.hpp)

    if (BUILD_SHARED_LIBS)
        if(WIN32)
            target_compile_definitions(${PROJECT_NAME} PRIVATE "IMGUI_API=__declspec(dllexport)")
        else()
            set_source_files_properties(${IMGUI_SOURCES} PROPERTIES COMPILE_FLAGS "-fvisibility=default")
        endif()
    endif()

    target_include_directories(${PROJECT_NAME} PRIVATE
        $<BUILD_INTERFACE:${VENDOR_DIR}/imgui>
    )

    target_compile_definitions(${PROJECT_NAME} PUBLIC VGLX_USE_IMGUI=ON)
endif()

if(VGLX_LOG_LEVEL STREQUAL "")
    set(vglx_log_level "$<IF:$<CONFIG:Debug>,3,1>")
else()
    set(vglx_log_level "${VGLX_LOG_LEVEL}")
endif()

target_compile_definitions(${PROJECT_NAME} PRIVATE VGLX_LOG_LEVEL=${vglx_log_level})

set_target_properties(${PROJECT_NAME} PROPERTIES
    CXX_EXTENSIONS OFF
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
    POSITION_INDEPENDENT_CODE ON
    VERSION ${vglx_VERSION_MAJOR}.${vglx_VERSION_MINOR}.${vglx_VERSION_PATCH}
    SOVERSION ${vglx_VERSION_MAJOR}
)

include(GenerateExportHeader)
generate_export_header(${PROJECT_NAME})

if (NOT BUILD_SHARED_LIBS)
    target_compile_definitions(${PROJECT_NAME} PUBLIC VGLX_STATIC_DEFINE)
endif()

configure_file(
    ${PROJECT_SOURCE_DIR}/cmake/version.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/version.hpp
    @ONLY
)

if (NOT VGLX_INSTALL)
    return()
endif()

include(CMakePackageConfigHelpers)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
    VERSION ${vglx_VERSION_MAJOR}.${vglx_VERSION_MINOR}.${vglx_VERSION_PATCH}
    COMPATIBILITY SameMinorVersion
)

set(CONFIG_INSTALL_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME})
configure_package_config_file(
    ${PROJECT_SOURCE_DIR}/cmake/Config.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
    INSTALL_DESTINATION ${CONFIG_INSTALL_DIR}
)

install(TARGETS ${PROJECT_NAME}
    EXPORT ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}/$<CONFIG>
        COMPONENT ${PROJECT_NAME}_runtime
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
        COMPONENT ${PROJECT_NAME}_runtime
        NAMELINK_COMPONENT ${PROJECT_NAME}_development
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY ${PUBLIC_HEADERS_DIR}/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}
    FILES_MATCHING PATTERN "*.hpp"
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/vglx_export.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}/version.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
    DESTINATION ${CONFIG_INSTALL_DIR}
    COMPONENT development
)

if (VGLX_BUILD_IMGUI)
    install(DIRECTORY ${VENDOR_DIR}/imgui/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}/imgui
        FILES_MATCHING
            PATTERN "*.h"
            PATTERN "backends" EXCLUDE
    )
endif()

install(
    EXPORT ${PROJECT_NAME}
    DESTINATION ${CONFIG_INSTALL_DIR}
    NAMESPACE ${PROJECT_NAME}::
)
