cmake_minimum_required(VERSION 3.20)

project(UnifyMaterialLab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)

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
    Window.cpp
    ShaderProfile.cpp
    NoiseCache.cpp
)

target_link_libraries(unify-material-lab PRIVATE
    Vulkan::Vulkan
    glfw
    glm::glm
)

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
option(UNIFY_FAST_RIPPLES "Enable precomputed ripple coefficients" OFF)
option(UNIFY_CPU_RIPPLES "Enable CPU-precomputed ripple coefficients" OFF)
option(UNIFY_RIPPLE_UBO "Read prepared ripple coefficients from UBO" OFF)
option(UNIFY_COMPACT_RIPPLES "Enable compact active ripple UBO" OFF)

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

if(UNIFY_CPU_RIPPLES)
    target_compile_definitions(unify-material-lab PRIVATE UNIFY_CPU_RIPPLES=1)
    set(RIPPLE_FLAGS -DUNIFY_CPU_RIPPLES=1 -DUNIFY_FAST_RIPPLES=1)
elseif(UNIFY_FAST_RIPPLES)
    set(RIPPLE_FLAGS -DUNIFY_FAST_RIPPLES=1)
endif()

if(UNIFY_RIPPLE_UBO)
    if(NOT UNIFY_CPU_RIPPLES)
        message(FATAL_ERROR "UNIFY_RIPPLE_UBO requires UNIFY_CPU_RIPPLES")
    endif()

    target_compile_definitions(unify-material-lab PRIVATE UNIFY_RIPPLE_UBO=1)
    list(APPEND RIPPLE_FLAGS -DUNIFY_RIPPLE_UBO=1)
endif()

if(UNIFY_COMPACT_RIPPLES)
    if(NOT UNIFY_CPU_RIPPLES OR UNIFY_RIPPLE_UBO)
        message(FATAL_ERROR "Compact ripples require CPU ripples and the original UBO path disabled")
    endif()

    target_compile_definitions(unify-material-lab PRIVATE UNIFY_COMPACT_RIPPLES=1)
    list(APPEND RIPPLE_FLAGS -DUNIFY_COMPACT_RIPPLES=1)
endif()

function(compile_shader SOURCE OUTPUT)
    set(SRC "${SHADER_SOURCE_DIR}/${SOURCE}")
    set(DST "${SHADER_BINARY_DIR}/${OUTPUT}")

    add_custom_command(
        OUTPUT "${DST}"

        COMMAND "${Vulkan_GLSLC_EXECUTABLE}"
            --target-env=${SHADER_TARGET_ENV}
            ${SHADER_OPTIMIZATION}
            ${ARGN}
            -I "${SHADER_SOURCE_DIR}"
            -MD -MF "${DST}.d"
            -c "${SRC}"
            -o "${DST}"

        DEPENDS "${SRC}"
        DEPFILE "${DST}.d"

        COMMENT "Compiling shader: ${SOURCE}"
        VERBATIM
    )
endfunction()

compile_shader(shader.vert vert.spv ${RIPPLE_FLAGS})
compile_shader(shader.frag frag.spv ${SHADER_PROFILE_FLAGS} ${RIPPLE_FLAGS})
compile_shader(blur.comp blur.spv)
compile_shader(present.vert present_vert.spv)
compile_shader(present.frag present_frag.spv)

add_custom_target(unify-shaders DEPENDS
    "${SHADER_BINARY_DIR}/vert.spv"
    "${SHADER_BINARY_DIR}/frag.spv"
    "${SHADER_BINARY_DIR}/blur.spv"
    "${SHADER_BINARY_DIR}/present_vert.spv"
    "${SHADER_BINARY_DIR}/present_frag.spv"
)

add_dependencies(unify-material-lab unify-shaders)

target_compile_definitions(unify-material-lab PRIVATE
    UNIFY_SHADER_DIR="${SHADER_BINARY_DIR}"
)