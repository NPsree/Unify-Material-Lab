cmake_minimum_required(VERSION 3.20)

project(UnifyMaterialLab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(IOS)
    enable_language(OBJCXX)

    set(MVK_ROOT "" CACHE PATH "MoltenVK distribution root")
    set(GLM_INCLUDE "" CACHE PATH "GLM include directory")
    set(UNIFY_BUNDLE_ID "com.npsree.UnifyMaterialLab" CACHE STRING "iOS bundle identifier")

    set(MVK_LIB "${MVK_ROOT}/static/MoltenVK.xcframework/ios-arm64/libMoltenVK.a")

    if(NOT EXISTS "${MVK_LIB}")
        message(FATAL_ERROR "iOS MoltenVK static library not found: ${MVK_LIB}")
    endif()

    if(NOT EXISTS "${MVK_ROOT}/include/vulkan/vulkan.h")
        message(FATAL_ERROR "MoltenVK Vulkan headers not found!")
    endif()

    if(NOT EXISTS "${GLM_INCLUDE}/glm/glm.hpp")
        message(FATAL_ERROR "GLM headers not found!")
    endif()

    find_program(Vulkan_GLSLC_EXECUTABLE glslc REQUIRED NO_CMAKE_FIND_ROOT_PATH)

else()
    find_package(Vulkan REQUIRED)
    find_package(glfw3 REQUIRED)
    find_package(glm QUIET)

    if(NOT TARGET glm::glm)
        find_path(GLM_INCLUDE_DIR
            NAMES glm/glm.hpp
            HINTS ${Vulkan_INCLUDE_DIRS}
            REQUIRED
        )

        add_library(glm::glm INTERFACE IMPORTED)
        set_target_properties(glm::glm PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${GLM_INCLUDE_DIR}")

        message(STATUS "Using GLM headers: ${GLM_INCLUDE_DIR}")
    endif()
endif()

add_executable(unify-material-lab
    Application.cpp
    Blur.cpp
    Composition.cpp
    Device.cpp
    Element.cpp
    ElementManager.cpp
    Globals.cpp
    GraphicsPipeline.cpp
    Main.cpp
    Methods.cpp
    QueueFamilyIndices.cpp
    Swapchain.cpp
    VulkanInstance.cpp
    ShaderProfile.cpp
    NoiseCache.cpp
    FieldCache.cpp
    RippleCache.cpp
    ThinFilmCache.cpp
    MetalCache.cpp
    RefractionCache.cpp
    ShapeCache.cpp
    SpatialShapeCache.cpp
    SurfaceCoordinateCache.cpp
    FilmThicknessCache.cpp
    ElementDisturbanceCache.cpp
    MaterialDisturbanceCache.cpp
    BlendedDisturbanceCache.cpp
    EmbossCache.cpp
    SurfaceCache.cpp
)

if(IOS)
    target_sources(unify-material-lab PRIVATE
        Apple/Phone.mm
    )

    target_include_directories(unify-material-lab PRIVATE
        "${MVK_ROOT}/include"
        "${GLM_INCLUDE}"
    )

    target_compile_definitions(unify-material-lab PRIVATE
        UNIFY_IOS=1
    )

    target_link_libraries(unify-material-lab PRIVATE
        "${MVK_LIB}"
        "-framework UIKit"
        "-framework Metal"
        "-framework Foundation"
        "-framework CoreFoundation"
        "-framework QuartzCore"
        "-framework CoreGraphics"
        "-framework IOSurface"
    )

    set_target_properties(unify-material-lab PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Apple/Info.plist"
        OBJCXX_STANDARD 20
        OBJCXX_STANDARD_REQUIRED YES
        XCODE_GENERATE_SCHEME TRUE
        XCODE_SCHEME_LAUNCH_CONFIGURATION Release
        XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC YES
        XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${UNIFY_BUNDLE_ID}"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1"
        XCODE_ATTRIBUTE_SUPPORTS_MACCATALYST NO
    )

else()
    target_sources(unify-material-lab PRIVATE
        Window.cpp
    )

    target_link_libraries(unify-material-lab PRIVATE
        Vulkan::Vulkan
        glfw
        glm::glm
    )
endif()

# ================================
# Shader compilation
# ================================

if(NOT Vulkan_GLSLC_EXECUTABLE)
    message(FATAL_ERROR "glslc shader compiler not found!")
endif()

set(SHADER_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Shaders")
set(SHADER_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/Shaders")

set(SHADER_OPTIMIZATION "-O" CACHE STRING
    "Shader optimization level"
)

set(SHADER_TARGET_ENV "vulkan1.0" CACHE STRING
    "Vulkan shader target environment"
)

file(MAKE_DIRECTORY "${SHADER_BINARY_DIR}")

option(UNIFY_SHADER_PROFILE "Enable shader clock profiling" OFF)
option(UNIFY_PROFILE_NOISE "Profile procedural noise functions" OFF)
option(UNIFY_NOISE_CACHE "Enable experimental noise lattice cache" OFF)
option(UNIFY_VULKAN_PORTABILITY "Enable Vulkan portability extensions" ${APPLE})
option(UNIFY_SHARED_SAMPLERS "Enable shared texture samplers" ${APPLE})

if(UNIFY_SHADER_PROFILE)
    target_compile_definitions(unify-material-lab PRIVATE UNIFY_SHADER_PROFILE=1)
    set(SHADER_PROFILE_FLAGS -DUNIFY_SHADER_PROFILE=1)
    if(UNIFY_PROFILE_NOISE)
        target_compile_definitions(unify-material-lab PRIVATE UNIFY_PROFILE_NOISE=1)
        list(APPEND SHADER_PROFILE_FLAGS -DUNIFY_PROFILE_NOISE=1)
    endif()
endif()

if(UNIFY_NOISE_CACHE)
    target_compile_definitions(unify-material-lab PRIVATE UNIFY_NOISE_CACHE=1)
    list(APPEND SHADER_PROFILE_FLAGS -DUNIFY_NOISE_CACHE=1)
endif()

if(UNIFY_VULKAN_PORTABILITY)
    target_compile_definitions(unify-material-lab PRIVATE UNIFY_VULKAN_PORTABILITY=1)
endif()

if(UNIFY_SHARED_SAMPLERS)
    target_compile_definitions(unify-material-lab PRIVATE UNIFY_SHARED_SAMPLERS=1)
    set(SHARED_SAMPLER_FLAGS -DUNIFY_SHARED_SAMPLERS=1)
endif()

function(compile_shader SOURCE OUTPUT)
    set(SRC "${SHADER_SOURCE_DIR}/${SOURCE}")
    set(DST "${SHADER_BINARY_DIR}/${OUTPUT}")
    set(DEP "${CMAKE_CURRENT_BINARY_DIR}/${OUTPUT}.d")

    add_custom_command(
        OUTPUT "${DST}"

        COMMAND "${Vulkan_GLSLC_EXECUTABLE}"
            --target-env=${SHADER_TARGET_ENV}
            ${SHADER_OPTIMIZATION}
            ${ARGN}
            -I "${SHADER_SOURCE_DIR}"
            -MD -MF "${DEP}"
            -c "${SRC}"
            -o "${DST}"

        DEPENDS "${SRC}"
        DEPFILE "${DEP}"

        COMMENT "Compiling shader: ${SOURCE}"
        VERBATIM
    )
endfunction()

compile_shader(shader.vert vert.spv)
compile_shader(shader.frag frag.spv ${SHADER_PROFILE_FLAGS} ${SHARED_SAMPLER_FLAGS})
compile_shader(blur.comp blur.spv)
compile_shader(present.vert present_vert.spv)
compile_shader(present.frag present_frag.spv ${SHARED_SAMPLER_FLAGS})
compile_shader(matmap.comp matmap.spv)
compile_shader(matmap.comp matmap_lattice.spv -DUNIFY_ANIMATION_LATTICE=1)
compile_shader(ripple.comp ripple.spv)
compile_shader(ripple.comp ripple_composed.spv -DUNIFY_COMPOSE_COORDINATES=1)
compile_shader(thinFilm.comp thinFilm.spv)
compile_shader(metal.comp metal.spv)
compile_shader(refraction.comp refraction.spv)
compile_shader(shape.comp shape.spv)
compile_shader(spatialShape.comp spatialShape.spv)
compile_shader(surfaceCoordinates.comp surfaceCoordinates.spv)
compile_shader(filmThickness.comp filmThickness.spv)
compile_shader(filmThickness.comp filmThicknessAnimated.spv -DUNIFY_BAKED_ANIMATION=1)
compile_shader(disturbance.comp disturbance.spv)
compile_shader(disturbance.comp disturbance_temporal.spv -DUNIFY_TEMPORAL_MARBLE=1)
compile_shader(disturbance.comp disturbance_lattice.spv -DUNIFY_TEMPORAL_MARBLE=2)
compile_shader(blendedDisturbance.comp blendedDisturbance.spv)
compile_shader(emboss.comp emboss.spv)
compile_shader(surface.comp surface.spv ${SHARED_SAMPLER_FLAGS})
compile_shader(irradiance.comp irradiance.spv)
compile_shader(fibres.comp fibres.spv)

add_custom_target(unify-shaders DEPENDS
    "${SHADER_BINARY_DIR}/vert.spv"
    "${SHADER_BINARY_DIR}/frag.spv"
    "${SHADER_BINARY_DIR}/blur.spv"
    "${SHADER_BINARY_DIR}/present_vert.spv"
    "${SHADER_BINARY_DIR}/present_frag.spv"
    "${SHADER_BINARY_DIR}/matmap.spv"
    "${SHADER_BINARY_DIR}/matmap_lattice.spv"
    "${SHADER_BINARY_DIR}/ripple.spv"
    "${SHADER_BINARY_DIR}/ripple_composed.spv"
    "${SHADER_BINARY_DIR}/thinFilm.spv"
    "${SHADER_BINARY_DIR}/metal.spv"
    "${SHADER_BINARY_DIR}/refraction.spv"
    "${SHADER_BINARY_DIR}/shape.spv"
    "${SHADER_BINARY_DIR}/spatialShape.spv"
    "${SHADER_BINARY_DIR}/surfaceCoordinates.spv"
    "${SHADER_BINARY_DIR}/filmThickness.spv"
    "${SHADER_BINARY_DIR}/filmThicknessAnimated.spv"
    "${SHADER_BINARY_DIR}/disturbance.spv"
    "${SHADER_BINARY_DIR}/disturbance_temporal.spv"
    "${SHADER_BINARY_DIR}/disturbance_lattice.spv"
    "${SHADER_BINARY_DIR}/blendedDisturbance.spv"
    "${SHADER_BINARY_DIR}/emboss.spv"
    "${SHADER_BINARY_DIR}/surface.spv"
    "${SHADER_BINARY_DIR}/irradiance.spv"
    "${SHADER_BINARY_DIR}/fibres.spv"
)

add_dependencies(unify-material-lab unify-shaders)

if(IOS)
    target_compile_definitions(unify-material-lab PRIVATE
        UNIFY_SHADER_DIR="Shaders"
    )

    set(UNIFY_BUNDLE "$<TARGET_BUNDLE_DIR:unify-material-lab>")

    add_custom_command(TARGET unify-material-lab POST_BUILD

        COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${UNIFY_BUNDLE}/Assets"

        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/Assets/test.jpg"
            "${CMAKE_CURRENT_SOURCE_DIR}/Assets/back.jpg"
            "${UNIFY_BUNDLE}/Assets"

        COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${SHADER_BINARY_DIR}"
            "${UNIFY_BUNDLE}/Shaders"

        VERBATIM
    )

else()
    target_compile_definitions(unify-material-lab PRIVATE
        UNIFY_SHADER_DIR="${SHADER_BINARY_DIR}"
    )
endif()