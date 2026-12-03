cmake_minimum_required(VERSION 3.20)
project(YamahaA1InlineEQProxy VERSION 0.4.0 LANGUAGES CXX)

if (NOT WIN32)
    message(FATAL_ERROR "YamahaA1InlineEQProxy is Windows-only")
endif()

set(ASIO_SDK_DIR "" CACHE PATH
    "Path to ASIO SDK subset root containing common/asio.h and common/asiosys.h")

foreach(req asio.h asiosys.h)
    if (NOT EXISTS "${ASIO_SDK_DIR}/common/${req}")
        message(FATAL_ERROR "Missing ${ASIO_SDK_DIR}/common/${req}")
    endif()
endforeach()

add_library(YamahaA1InlineEQProxy SHARED
    src/YamahaA1InlineEQProxy.cpp
    src/YamahaA1InlineEQProxy.h
    src/InlineEqControl.h
        src/YamahaA1InlineEQProxy.def
)

target_include_directories(YamahaA1InlineEQProxy PRIVATE
    src
    "${ASIO_SDK_DIR}/common"
)

target_compile_features(YamahaA1InlineEQProxy PRIVATE cxx_std_17)

target_compile_definitions(YamahaA1InlineEQProxy PRIVATE
    _CRT_SECURE_NO_WARNINGS
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)

if (MSVC)
    target_compile_options(YamahaA1InlineEQProxy PRIVATE
        /W4 /permissive- /EHsc
    )
    target_link_options(YamahaA1InlineEQProxy PRIVATE
        "/DEF:${CMAKE_CURRENT_SOURCE_DIR}/src/YamahaA1InlineEQProxy.def"
    )
endif()

target_link_libraries(YamahaA1InlineEQProxy PRIVATE
    ole32
    advapi32
)

set_target_properties(YamahaA1InlineEQProxy PROPERTIES
    OUTPUT_NAME "YamahaA1InlineEQProxy"
)


add_executable(YamahaInlineEQControl
    src/YamahaInlineEQControl.cpp
    src/InlineEqControl.h
)

target_compile_features(YamahaInlineEQControl PRIVATE cxx_std_17)
target_compile_definitions(YamahaInlineEQControl PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)

if (MSVC)
    target_compile_options(YamahaInlineEQControl PRIVATE /W4 /permissive- /EHsc)
endif()
