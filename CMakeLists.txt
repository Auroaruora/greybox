cmake_minimum_required(VERSION 3.16)

project(greybox LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

find_package(OpenGL REQUIRED)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(external/glfw EXCLUDE_FROM_ALL)

set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
add_subdirectory(external/glm EXCLUDE_FROM_ALL)

add_library(glew STATIC external/glew/src/glew.c)
target_include_directories(glew PUBLIC external/glew/include)
target_compile_definitions(glew PUBLIC GLEW_STATIC GLEW_NO_GLU)
target_link_libraries(glew PUBLIC OpenGL::GL)
if (UNIX AND NOT APPLE)
    find_package(X11 REQUIRED)
    target_link_libraries(glew PUBLIC X11::X11)
endif()

if (NOT EXISTS ${CMAKE_SOURCE_DIR}/external/imgui/imgui.h)
    message(FATAL_ERROR "external/imgui is empty. Run: git submodule update --init --recursive")
endif()
file(READ ${CMAKE_SOURCE_DIR}/external/imgui/imgui.h IMGUI_HEADER)
if (NOT IMGUI_HEADER MATCHES "IMGUI_HAS_VIEWPORT")
    message(FATAL_ERROR "external/imgui is not on the docking branch. Run: git submodule update --init --recursive")
endif()

add_library(imgui STATIC
    external/imgui/imgui.cpp
    external/imgui/imgui_draw.cpp
    external/imgui/imgui_tables.cpp
    external/imgui/imgui_widgets.cpp
    external/imgui/backends/imgui_impl_glfw.cpp
    external/imgui/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC external/imgui external/imgui/backends)
target_include_directories(imgui PRIVATE external/glfw/include)

add_library(miniaudio STATIC external/miniaudio/miniaudio.c)
target_include_directories(miniaudio PUBLIC external/miniaudio)
target_compile_definitions(miniaudio PUBLIC MA_NO_ENCODING MA_NO_GENERATION)
if (UNIX AND NOT APPLE)
    target_link_libraries(miniaudio PRIVATE m pthread dl)
endif()

add_executable(${PROJECT_NAME}
    src/main.cpp
    src/app.cpp
    src/app.h
    src/window.cpp
    src/window.h

    src/animation/animator.cpp
    src/animation/animator.h

    src/audio/audio.cpp
    src/audio/audio.h

    src/camera/camera.cpp
    src/camera/camera.h
    src/camera/camerapath.cpp
    src/camera/camerapath.h
    src/camera/camerapose.h
    src/camera/camerasystem.cpp
    src/camera/camerasystem.h
    src/camera/cameracontroller.cpp
    src/camera/cameracontroller.h
    src/camera/debugcontroller.cpp
    src/camera/debugcontroller.h
    src/camera/pathcontroller.cpp
    src/camera/pathcontroller.h
    src/camera/seatedcontroller.cpp
    src/camera/seatedcontroller.h

    src/debug/capture.cpp
    src/debug/capture.h
    src/debug/debug.cpp
    src/debug/debug.h
    src/debug/debugcontext.h
    src/debug/debuglayout.cpp
    src/debug/debuglayout.h
    src/debug/debugui.cpp
    src/debug/debugui.h
    src/debug/screenshot.cpp
    src/debug/screenshot.h

    src/debug/panels/audiopanel.cpp
    src/debug/panels/audiopanel.h
    src/debug/panels/camerapanel.cpp
    src/debug/panels/camerapanel.h
    src/debug/panels/infopanel.cpp
    src/debug/panels/infopanel.h
    src/debug/panels/lightingpanel.cpp
    src/debug/panels/lightingpanel.h
    src/debug/panels/postprocessingpanel.cpp
    src/debug/panels/postprocessingpanel.h
    src/debug/panels/renderingpanel.cpp
    src/debug/panels/renderingpanel.h
    src/debug/panels/screenspanel.cpp
    src/debug/panels/screenspanel.h

    src/gl/framebuffer.cpp
    src/gl/framebuffer.h
    src/gl/mesh.cpp
    src/gl/mesh.h
    src/gl/meshcache.cpp
    src/gl/meshcache.h
    src/gl/quad.cpp
    src/gl/quad.h
    src/gl/shaderprogram.cpp
    src/gl/shaderprogram.h
    src/gl/shadowmap.cpp
    src/gl/shadowmap.h
    src/gl/texture2d.cpp
    src/gl/texture2d.h
    src/gl/texture3d.cpp
    src/gl/texture3d.h
    src/gl/texturecache.cpp
    src/gl/texturecache.h

    src/input/actions.h
    src/input/bindings.cpp
    src/input/bindings.h
    src/input/cursor.cpp
    src/input/cursor.h
    src/input/input.cpp
    src/input/input.h

    src/interaction/aabb.cpp
    src/interaction/aabb.h
    src/interaction/interactable.cpp
    src/interaction/interactable.h
    src/interaction/interactionsystem.cpp
    src/interaction/interactionsystem.h
    src/interaction/lightswitch.cpp
    src/interaction/lightswitch.h
    src/interaction/monitor.cpp
    src/interaction/monitor.h
    src/interaction/mug.cpp
    src/interaction/mug.h
    src/interaction/ray.h

    src/render/postprocess/depthviewpass.cpp
    src/render/postprocess/depthviewpass.h
    src/render/postprocess/fogpass.cpp
    src/render/postprocess/fogpass.h
    src/render/postprocess/gradepass.cpp
    src/render/postprocess/gradepass.h
    src/render/postprocess/kuwaharapass.cpp
    src/render/postprocess/kuwaharapass.h
    src/render/postprocess/pass.cpp
    src/render/postprocess/pass.h
    src/render/postprocess/postprocessor.cpp
    src/render/postprocess/postprofile.h
    src/render/postprocess/postprocessor.h
    src/render/postprocess/shadowviewpass.cpp
    src/render/postprocess/shadowviewpass.h
    src/render/phongprogram.cpp
    src/render/phongprogram.h
    src/render/scenerenderer.cpp
    src/render/scenerenderer.h
    src/render/shadingprogram.cpp
    src/render/shadingprogram.h
    src/render/shadowpass.cpp
    src/render/shadowpass.h
    src/render/shadowviews.cpp
    src/render/shadowviews.h
    src/render/spriterenderer.cpp
    src/render/spriterenderer.h
    src/render/toonprogram.cpp
    src/render/toonprogram.h

    src/screen/hillscreen.cpp
    src/screen/hillscreen.h
    src/screen/roomscreen.cpp
    src/screen/roomscreen.h
    src/screen/scene.cpp
    src/screen/scene.h
    src/screen/screen.cpp
    src/screen/screen.h


    src/utils/animationdata.h
    src/utils/animationreader.cpp
    src/utils/animationreader.h
    src/utils/audiodata.h
    src/utils/audioreader.cpp
    src/utils/audioreader.h
    src/utils/assetreader.cpp
    src/utils/assetreader.h
    src/utils/imageloader.cpp
    src/utils/imageloader.h
    src/utils/lutloader.cpp
    src/utils/lutloader.h
    src/utils/objloader.cpp
    src/utils/objloader.h
    src/utils/paths.cpp
    src/utils/paths.h
    src/utils/scenedata.h
    src/utils/sceneparser.cpp
    src/utils/sceneparser.h
    src/utils/scenereader.cpp
    src/utils/scenereader.h
    src/utils/shaderloader.cpp
    src/utils/shaderloader.h
    src/utils/tangent.cpp
    src/utils/tangent.h
)

target_include_directories(${PROJECT_NAME} PRIVATE external/json external/stb)
if (MSVC)
    target_include_directories(${PROJECT_NAME} PRIVATE src)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -iquote ${CMAKE_SOURCE_DIR}/src)
endif()

target_compile_definitions(${PROJECT_NAME} PRIVATE
    GLFW_INCLUDE_NONE
    GLM_ENABLE_EXPERIMENTAL
    ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"
    $<$<NOT:$<CONFIG:Release>>:DEBUG_TOOLS>
)


target_link_libraries(${PROJECT_NAME} PRIVATE
    glfw
    glm::glm
    glew
    imgui
    miniaudio
)

if (APPLE)
    target_compile_definitions(imgui PRIVATE GL_SILENCE_DEPRECATION)
endif()
