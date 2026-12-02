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
    Device.cpp
    Element.cpp
    ElementManager.cpp
    Globals.cpp
    GraphicsPipeline.cpp
    Main.cpp
    Methods.cpp
    QueueFamilyIndices.cpp
    Swapchain.cpp
    Vertex.cpp
    VulkanInstance.cpp
    Window.cpp
)

target_link_libraries(unify-material-lab PRIVATE
    Vulkan::Vulkan
    glfw
    glm::glm
)