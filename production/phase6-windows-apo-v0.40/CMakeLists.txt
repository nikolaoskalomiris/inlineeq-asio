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

if (NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "InlineEQ Windows APO requires 64-bit Windows")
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

# The SDK's base APO implementation library provides RegisterAPO /
# UnregisterAPO (declared extern in audioenginebaseapo.h, which this phase
# already includes) and the CBaseAudioProcessingObject implementation. The
# earlier note that those live only in a separate WDK installation was wrong:
# audiobaseprocessingobject.lib ships in the SDK next to the headers.
# Derive its directory from the detected SDK: Include/<ver>/um -> Lib/<ver>/um/x64.
get_filename_component(_winsdk_inc "${WINSKD_UM}" DIRECTORY)      # .../Include/<ver>
get_filename_component(_winsdk_ver "${_winsdk_inc}" NAME)         # <ver>
get_filename_component(_winsdk_root "${_winsdk_inc}" DIRECTORY)   # .../Include
get_filename_component(_winsdk_kit "${_winsdk_root}" DIRECTORY)   # .../Windows Kits/10
set(AUDIOBASEAPO_LIB "${_winsdk_kit}/Lib/${_winsdk_ver}/um/x64/audiobaseprocessingobject.lib")
if (NOT EXISTS "${AUDIOBASEAPO_LIB}")
    message(FATAL_ERROR "audiobaseprocessingobject.lib not found: ${AUDIOBASEAPO_LIB}")
endif()
message(STATUS "InlineEQ APO base APO lib: ${AUDIOBASEAPO_LIB}")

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
    src/LinearAudioFormat.h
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
    "${AUDIOBASEAPO_LIB}"
    # audiobaseprocessingobject.lib's aporegistration.obj was compiled against
    # the legacy stdio interface and references _vsnwprintf; the UCRT import
    # library that provides it is legacy_stdio_definitions (verified with
    # dumpbin /linkermember; legacy_stdio_wide_specifiers does NOT contain it).
    legacy_stdio_definitions
)

# ---------------------------------------------------------------------------
# Deterministic offline contract probe. No audiodg, no endpoint mutation.
# ---------------------------------------------------------------------------
add_executable(InlineEqNeutralApoProbe
    src/InlineEqNeutralApoProbe.cpp
    src/NeutralProcessingTests.cpp
)
add_dependencies(InlineEqNeutralApoProbe InlineEqApoV040)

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

# Never exercise a device as part of the build or the test suite.
add_executable(InlineEqWasapiProbe src/WasapiProbe.cpp src/RenderSessions.cpp src/LinearAudioFormat.h)
target_include_directories(InlineEqWasapiProbe PRIVATE "${WINSKD_UM}")
target_compile_features(InlineEqWasapiProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqWasapiProbe PRIVATE
    WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00 WINVER=0x0A00 UNICODE _UNICODE)
if (MSVC)
    target_compile_options(InlineEqWasapiProbe PRIVATE /W4 /permissive- /EHsc)
endif()
target_link_libraries(InlineEqWasapiProbe PRIVATE ole32)

option(INLINEEQ_APO_C1 "Diagnostic-only per-instance counters and live test host" OFF)
if (INLINEEQ_APO_C1)
    if (INLINEEQ_APO_REGISTER)
        message(FATAL_ERROR "C1 builds must not auto-register")
    endif()
    target_sources(InlineEqApoV040 PRIVATE src/C1Observation.cpp src/C1Observation.h)
    target_compile_definitions(InlineEqApoV040 PRIVATE INLINEEQ_APO_C1=1)
    target_sources(InlineEqNeutralApoProbe PRIVATE src/C1Live.cpp src/C1Trace.cpp)
    target_compile_definitions(InlineEqNeutralApoProbe PRIVATE INLINEEQ_APO_C1=1 NTDDI_VERSION=0x0A00000A)
    target_link_libraries(InlineEqNeutralApoProbe PRIVATE advapi32 mmdevapi)
endif()

# Only the isolated C2 build contains the test-only child injection export.
option(INLINEEQ_APO_C2_OFFLINE "Exercise single and paired stage ownership with test doubles" OFF)
if (INLINEEQ_APO_C2_OFFLINE)
    if (INLINEEQ_APO_REGISTER OR INLINEEQ_APO_C1)
        message(FATAL_ERROR "C2 offline cannot be combined with registration or live diagnostics")
    endif()
    target_compile_definitions(InlineEqApoV040 PRIVATE INLINEEQ_APO_C2_OFFLINE=1)
    target_compile_definitions(InlineEqNeutralApoProbe PRIVATE INLINEEQ_APO_C2_OFFLINE=1)
    target_sources(InlineEqApoV040 PRIVATE src/C2RenderPlan.h)
    target_sources(InlineEqNeutralApoProbe PRIVATE src/C2ChildTests.cpp src/C2TestGraph.h src/C2RenderPlan.h)
endif()

option(INLINEEQ_APO_C2_JBL "Research: native JBL SFX with one fixed original WM effect" OFF)
if (INLINEEQ_APO_C2_JBL)
    if (NOT INLINEEQ_APO_C1 OR INLINEEQ_APO_C2_OFFLINE OR INLINEEQ_APO_REGISTER)
        message(FATAL_ERROR "Native JBL diagnostics require C1, no injection and no registration")
    endif()
    target_compile_definitions(InlineEqApoV040 PRIVATE INLINEEQ_APO_C2_JBL=1)
    target_compile_definitions(InlineEqNeutralApoProbe PRIVATE INLINEEQ_APO_C2_JBL=1)
    target_sources(InlineEqApoV040 PRIVATE src/JblChild.cpp)
endif()
if (INLINEEQ_APO_C2_JBL OR INLINEEQ_APO_C2_OFFLINE)
    target_sources(InlineEqApoV040 PRIVATE src/OriginalChild.cpp src/OriginalChild.h)
    target_compile_definitions(InlineEqApoV040 PRIVATE INLINEEQ_APO_CHILD=1)
endif()

# Separate, manually invoked process. Never call it from a build or CTest.
option(INLINEEQ_APO_C2_HOST "Build the isolated JBL WM pre-mix comparison host" OFF)
if (INLINEEQ_APO_C2_HOST)
    if (NOT INLINEEQ_APO_C2_OFFLINE AND NOT INLINEEQ_APO_C2_JBL)
        message(FATAL_ERROR "The host requires a non-registering C2 test DLL")
    endif()
    add_executable(InlineEqC2Host src/C2Host.cpp)
    if (INLINEEQ_APO_C2_JBL)
        target_compile_definitions(InlineEqC2Host PRIVATE INLINEEQ_APO_C2_JBL=1)
    endif()
    add_dependencies(InlineEqC2Host InlineEqApoV040)
    target_include_directories(InlineEqC2Host PRIVATE "${WINSKD_UM}")
    target_compile_features(InlineEqC2Host PRIVATE cxx_std_17)
    target_compile_definitions(InlineEqC2Host PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX
        _WIN32_WINNT=0x0A00 WINVER=0x0A00 NTDDI_VERSION=0x0A00000A UNICODE _UNICODE)
    if (MSVC)
        target_compile_options(InlineEqC2Host PRIVATE /W4 /permissive- /EHsc)
    endif()
    target_link_libraries(InlineEqC2Host PRIVATE ole32 propsys mmdevapi)
endif()

# C2.4: compile the v3 wrapper directly into a separate manual host. Its
# two test roles and synchronous counter access never enter any DLL target.
option(INLINEEQ_APO_C2_PAIR_HOST "Build the synthetic-input WM v3 pair comparison executable" OFF)
option(INLINEEQ_APO_C2_PAIR_TRACE "Add private C2.6 v4 ETW and optional Chrome input to the manual pair EXE" OFF)
if (INLINEEQ_APO_C2_PAIR_TRACE AND NOT INLINEEQ_APO_C2_PAIR_HOST)
    message(FATAL_ERROR "Pair telemetry is restricted to the isolated pair host")
endif()
if (INLINEEQ_APO_C2_PAIR_HOST)
    if (INLINEEQ_APO_REGISTER OR INLINEEQ_APO_C2_OFFLINE OR INLINEEQ_APO_C2_JBL OR INLINEEQ_APO_C2_HOST OR INLINEEQ_APO_C1)
        message(FATAL_ERROR "Use a separate non-registering tree for the WM pair host")
    endif()
    add_executable(InlineEqC2PairHost src/C2Host.cpp src/C2PairHost.h src/C2PairFactory.h src/C2WmRoles.h
        src/InlineEqNeutralApo.cpp src/OriginalChild.cpp src/JblChild.cpp src/C1Observation.cpp)
    add_dependencies(InlineEqC2PairHost InlineEqApoV040) # sibling isolation control
    target_include_directories(InlineEqC2PairHost PRIVATE "${WINSKD_UM}")
    target_compile_features(InlineEqC2PairHost PRIVATE cxx_std_17)
    target_compile_definitions(InlineEqC2PairHost PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX
        _WIN32_WINNT=0x0A00 WINVER=0x0A00 NTDDI_VERSION=0x0A00000A UNICODE _UNICODE
        INLINEEQ_APO_CHILD=1 INLINEEQ_APO_C1=1 INLINEEQ_APO_C2_JBL=1 INLINEEQ_APO_C2_PAIR_HOST=1)
    if (MSVC)
        target_compile_options(InlineEqC2PairHost PRIVATE /W4 /permissive- /EHsc)
    endif()
    target_link_libraries(InlineEqC2PairHost PRIVATE ole32 propsys mmdevapi advapi32
        "${AUDIOBASEAPO_LIB}" legacy_stdio_definitions)
    if (INLINEEQ_APO_C2_PAIR_TRACE)
        target_sources(InlineEqC2PairHost PRIVATE src/C2PairTrace.cpp src/C2PairTrace.h
            src/C2PairEvidence.h src/C2PairRun.h src/C2Snapshot.h src/ChromeTap.h)
        target_compile_definitions(InlineEqC2PairHost PRIVATE INLINEEQ_APO_C2_PAIR_TRACE=1)
    endif()
endif()

enable_testing()
add_test(NAME NeutralContract COMMAND InlineEqNeutralApoProbe)
add_test(NAME WasapiOffline COMMAND InlineEqWasapiProbe --self-test)
if (INLINEEQ_APO_C2_PAIR_HOST)
    # Offline only. No WM activation, endpoints, capture or trace sessions.
    add_test(NAME WmPairOracle COMMAND InlineEqC2PairHost --self-test)
    add_test(NAME PairFactories COMMAND InlineEqC2PairHost --factory-test)

    # Standalone interruption fixtures; no endpoint, service or registry APIs.
    add_executable(InlineEqPairRecoveryTests tests/PairRecovery.cpp)
    target_compile_features(InlineEqPairRecoveryTests PRIVATE cxx_std_17)
    target_compile_definitions(InlineEqPairRecoveryTests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    if (MSVC)
        target_compile_options(InlineEqPairRecoveryTests PRIVATE /W4 /permissive- /EHsc)
    endif()
    add_test(NAME PairRecovery COMMAND "${CMAKE_COMMAND}"
        "-DPROBE=$<TARGET_FILE:InlineEqPairRecoveryTests>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/PairRecovery.cmake")
    set_tests_properties(PairRecovery PROPERTIES TIMEOUT 90)

    # C2.5 tests the evidence design only. Use the existing v3 record layout
    # without linking any APO, activation, registration or trace code.
    add_executable(InlineEqPairEvidenceTests src/C2PairEvidenceTests.cpp src/C2PairEvidence.h)
    target_compile_features(InlineEqPairEvidenceTests PRIVATE cxx_std_17)
    target_compile_definitions(InlineEqPairEvidenceTests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX
        _WIN32_WINNT=0x0A00 WINVER=0x0A00 UNICODE _UNICODE INLINEEQ_APO_C2_JBL=1 INLINEEQ_C25_MODEL=1)
    if (MSVC)
        target_compile_options(InlineEqPairEvidenceTests PRIVATE /W4 /permissive- /EHsc)
    endif()
    add_test(NAME PairEvidenceModel COMMAND InlineEqPairEvidenceTests)
    if (INLINEEQ_APO_C2_PAIR_TRACE)
        target_compile_definitions(InlineEqPairEvidenceTests PRIVATE INLINEEQ_C26_READER_TEST=1)
        add_test(NAME PairSnapshotReader COMMAND InlineEqPairEvidenceTests --reader-test)
    endif()
endif()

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