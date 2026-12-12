add_library(spirv-reflect STATIC
    spirv_reflect.c
    spirv_reflect.h
    include/spirv/unified1/spirv.h
)

target_include_directories(spirv-reflect PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
)

set_target_properties(spirv-reflect PROPERTIES
    C_VISIBILITY_PRESET hidden
    POSITION_INDEPENDENT_CODE ON
)
