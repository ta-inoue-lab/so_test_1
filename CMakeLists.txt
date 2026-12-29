cmake_minimum_required(VERSION 3.20)
project(vk_soccer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(EMSCRIPTEN)
    add_executable(vk_soccer_web
        src/main_web.cpp
    )
    target_include_directories(vk_soccer_web PRIVATE core)

    target_compile_options(vk_soccer_web PRIVATE
        "--use-port=emdawnwebgpu"
    )
    target_link_options(vk_soccer_web PRIVATE
        "--use-port=emdawnwebgpu"
        "-sWASM=1"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sNO_EXIT_RUNTIME=1"
    )
    set_target_properties(vk_soccer_web PROPERTIES SUFFIX ".html")
else()
    add_executable(vk_soccer_desktop
        src/main_desktop.cpp
    )
    target_include_directories(vk_soccer_desktop PRIVATE core)
endif()
