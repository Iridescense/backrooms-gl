cmake_minimum_required(VERSION 3.16)
project(BackroomsGL VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
    add_compile_options(/utf-8 /W3 /MP)
endif()

# ---- GLFW (vendored source) ----
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND  OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)

# ---- GLAD (vendored loader) ----
add_library(glad STATIC third_party/glad/src/glad.c)
target_include_directories(glad PUBLIC third_party/glad/include)

# ---- executable ----
add_executable(backrooms
    src/main.cpp
    src/world.cpp
    src/textures.cpp
    src/hud.cpp
    src/capture.cpp
)

target_include_directories(backrooms PRIVATE
    third_party/glm
    third_party/glad/include
    src
)

target_link_libraries(backrooms PRIVATE glfw glad)
if (WIN32)
    target_link_libraries(backrooms PRIVATE opengl32 gdi32 user32 shell32)
endif()

# copy shaders next to the executable so the program can read them from disk at runtime
add_custom_command(TARGET backrooms POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/shaders
        $<TARGET_FILE_DIR:backrooms>/shaders
    COMMENT "Copying GLSL shader files"
)
