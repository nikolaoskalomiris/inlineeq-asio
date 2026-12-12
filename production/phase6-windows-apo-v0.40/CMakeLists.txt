cmake_minimum_required(VERSION 3.20)
# VERSION 0.40.0 rather than 0.40: CMake leaves PROJECT_VERSION_PATCH empty
# for a two-component version, which makes rc.exe fail with
# "FILEVERSION 0,40,,0". A three-component version is required here.
project(InlineEqWindowsApoPhase6 VERSION 0.40.0 LANGUAGES CXX)

option(
    INLINEEQ_APO_REGISTER
    "Register the neutral APO in the current user's HKCR during the build"
    OFF
)

if (NOT WIN32)
    message(FATAL_ERROR "InlineEQ Windows APO is Windows-only")
endif()

set(WINSDK_UM "" CACHE PATH
    "Windows SDK um include directory containing audioenginebaseapo.h")

if (WINSDK_UM STREQUAL "")
    file(GLOB _winsdk_versions
        LIST_DIRECTORIES true
        "C:/Program Files (x86)/Windows Kits/10/Include/*")
    list(LENGTH _winsdk_versions _winsdk_count)
    if (_winsdk_count EQUAL 0)
        message(FATAL_ERROR
            "Could not locate a Windows SDK Include directory. Pass -DWINSDK_UM=...")
    endif()

    list(SORT _winsdk_versions)
    list(GET _winsdk_versions -1 _winsdk_latest)
    set(WINSKD_UM "${_winsdk_latest}/um")
else()
    set(WINSKD_UM "${WINSDK_UM}")
endif()

foreach(req audioenginebaseapo.h baseaudioprocessingobject.h audiomediatype.h)
    if (NOT EXISTS "${WINSKD_UM}/${req}")
        message(FATAL_ERROR "Windows SDK um directory is missing ${req}: ${WINSKD_UM}")
    endif()
endforeach()

message(STATUS "InlineEQ APO Windows SDK um: ${WINSKD_UM}")

set(INLINEEQ_ICON_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../resources/InlineEQ.ico" CACHE PATH
    "Project-owned release branding icon")

if (NOT EXISTS "${INLINEEQ_ICON_SOURCE}")
    message(FATAL_ERROR "Missing branding icon: ${INLINEEQ_ICON_SOURCE}")
endif()

configure_file(
    src/InlineEqNeutralApoResources.rc.in
    "${CMAKE_CURRENT_BINARY_DIR}/InlineEqNeutralApoResources.rc"
    @ONLY
)

# ---------------------------------------------------------------------------
# The neutral pass-through APO.
#
# Built as a real DLL with a .def export list so the shipping shape is
# exercised from the first step, rather than discovered later.
# ---------------------------------------------------------------------------
add_library(InlineEqApoV040 SHARED
    src/InlineEqNeutralApo.cpp
    src/InlineEqNeutralApo.h
    src/InlineEqApoIdentifiers.h
    src/InlineEqNeutralApo.def
    "${CMAKE_CURRENT_BINARY_DIR}/InlineEqNeutralApoResources.rc"
)

target_include_directories(InlineEqApoV040 PRIVATE
    src
    "${WINSKD_UM}"
)

target_compile_features(InlineEqApoV040 PRIVATE cxx_std_17)

target_compile_definitions(InlineEqApoV040 PRIVATE
    _CRT_SECURE_NO_WARNINGS
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
    UNICODE
    _UNICODE
)

if (MSVC)
    target_compile_options(InlineEqApoV040 PRIVATE /W4 /permissive- /EHsc)
    target_link_options(InlineEqApoV040 PRIVATE
        "/DEF:${CMAKE_CURRENT_SOURCE_DIR}/src/InlineEqNeutralApo.def"
    )
endif()

target_link_libraries(InlineEqApoV040 PRIVATE
    ole32
    advapi32
)

# ---------------------------------------------------------------------------
# Deterministic offline contract probe. No audiodg, no endpoint mutation.
# ---------------------------------------------------------------------------
add_executable(InlineEqNeutralApoProbe
    src/InlineEqNeutralApoProbe.cpp
)

target_include_directories(InlineEqNeutralApoProbe PRIVATE
    src
    "${WINSKD_UM}"
)

target_compile_features(InlineEqNeutralApoProbe PRIVATE cxx_std_17)

target_compile_definitions(InlineEqNeutralApoProbe PRIVATE
    _CRT_SECURE_NO_WARNINGS
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
    UNICODE
    _UNICODE
)

if (MSVC)
    target_compile_options(InlineEqNeutralApoProbe PRIVATE /W4 /permissive- /EHsc)
endif()

target_link_libraries(InlineEqNeutralApoProbe PRIVATE
    ole32
)

# ---------------------------------------------------------------------------
# Deterministic gate.
# ---------------------------------------------------------------------------
add_custom_command(TARGET InlineEqNeutralApoProbe POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E echo
        "Running the neutral APO offline contract probe..."
    COMMAND $<TARGET_FILE:InlineEqNeutralApoProbe>
)

if (INLINEEQ_APO_REGISTER)
    add_custom_command(TARGET InlineEqApoV040 POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E echo
            "InlineEqApoV040 registration requested but not yet automated in this phase."
    )
endif()