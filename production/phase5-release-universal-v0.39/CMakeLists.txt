cmake_minimum_required(VERSION 3.20)
project(InlineEqAsioPhase5ReleaseUniversal VERSION 1.0.1 LANGUAGES CXX)

option(
    INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS
    "Enable development-only realtime buffer scans and output-difference tracking"
    OFF
)

if (INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS)
    set(INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS_VALUE 1)
else()
    set(INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS_VALUE 0)
endif()

message(
    STATUS
    "InlineEQ deep callback diagnostics: ${INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS}"
)

if (NOT WIN32)
    message(FATAL_ERROR "InlineEQ ASIO is Windows-only")
endif()

set(ASIO_SDK_DIR "" CACHE PATH
    "Path to ASIO SDK subset root containing common/asio.h and common/asiosys.h")

foreach(req asio.h asiosys.h)
    if (NOT EXISTS "${ASIO_SDK_DIR}/common/${req}")
        message(FATAL_ERROR "Missing ${ASIO_SDK_DIR}/common/${req}")
    endif()
endforeach()

set(PRESET_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../presets/DT770-Oratory1990.json")
set(NEUTRAL_PRESET_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../presets/InlineEQ-Neutral.json")
set(ORATORY_SOURCE_PRESET_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../presets/DT770-Oratory1990-Source-2025-07-30.json")
set(LIVE_PRESET_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/live-preset-v1/DT770-PreampMinus6.json")
set(INLINEEQ_ICON_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../resources/InlineEQ.ico")
if (NOT EXISTS "${PRESET_SOURCE}")
    message(FATAL_ERROR "Missing reference preset: ${PRESET_SOURCE}")
endif()
if (NOT EXISTS "${NEUTRAL_PRESET_SOURCE}")
    message(FATAL_ERROR "Missing neutral preset: ${NEUTRAL_PRESET_SOURCE}")
endif()
if (NOT EXISTS "${ORATORY_SOURCE_PRESET_SOURCE}")
    message(FATAL_ERROR "Missing source-faithful Oratory preset: ${ORATORY_SOURCE_PRESET_SOURCE}")
endif()
if (NOT EXISTS "${LIVE_PRESET_SOURCE}")
    message(FATAL_ERROR "Missing live preset fixture: ${LIVE_PRESET_SOURCE}")
endif()
if (NOT EXISTS "${INLINEEQ_ICON_SOURCE}")
    message(FATAL_ERROR
        "Missing release branding icon: ${INLINEEQ_ICON_SOURCE}. "
        "Create the reviewed project-owned resources/InlineEQ.ico before the v1.0.1 owner build.")
endif()

configure_file(
    src/InlineEqControlPanelResources.rc.in
    "${CMAKE_CURRENT_BINARY_DIR}/InlineEqControlPanelResources.rc"
    @ONLY
)
configure_file(
    src/InlineEqAsioProxyResources.rc.in
    "${CMAKE_CURRENT_BINARY_DIR}/InlineEqAsioProxyResources.rc"
    @ONLY
)
configure_file(
    src/InlineEqBackendPanelLauncherResources.rc.in
    "${CMAKE_CURRENT_BINARY_DIR}/InlineEqBackendPanelLauncherResources.rc"
    @ONLY
)

add_library(InlineEqControlServices STATIC
    src/PresetLoader.cpp
    src/PresetLoader.h
    src/PresetPersistence.cpp
    src/PresetPersistence.h
    src/FilterCapacity.h
    src/EqApoText.cpp
    src/EqApoText.h
    src/HeadroomAnalysis.cpp
    src/HeadroomAnalysis.h
    src/FilterDesign.cpp
    src/FilterDesign.h
    src/BackendCatalog.cpp
    src/BackendCatalog.h
)
target_include_directories(InlineEqControlServices PUBLIC src)
target_compile_features(InlineEqControlServices PUBLIC cxx_std_17)
target_compile_definitions(InlineEqControlServices PRIVATE
    _CRT_SECURE_NO_WARNINGS
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqControlServices PRIVATE /W4 /permissive- /EHsc)
endif()
target_link_libraries(InlineEqControlServices PUBLIC ole32 advapi32)

add_library(InlineEqSampleFormat STATIC
    src/SampleFormatAdapter.cpp
    src/SampleFormatAdapter.h
)
target_include_directories(InlineEqSampleFormat PUBLIC
    src
    "${ASIO_SDK_DIR}/common"
)
target_compile_features(InlineEqSampleFormat PUBLIC cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqSampleFormat PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqBackendInstanceGuard STATIC
    src/BackendInstanceGuard.cpp
    src/BackendInstanceGuard.h
)
target_include_directories(InlineEqBackendInstanceGuard PUBLIC src)
target_compile_features(InlineEqBackendInstanceGuard PUBLIC cxx_std_17)
target_compile_definitions(InlineEqBackendInstanceGuard PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqBackendInstanceGuard PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqBackendPanelClient STATIC
    src/BackendPanelClient.cpp
    src/BackendPanelClient.h
    src/BackendPanelControl.h
)
target_include_directories(InlineEqBackendPanelClient PUBLIC src)
target_compile_features(InlineEqBackendPanelClient PUBLIC cxx_std_17)
target_compile_definitions(InlineEqBackendPanelClient PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
target_link_libraries(InlineEqBackendPanelClient PUBLIC user32)
if (MSVC)
    target_compile_options(InlineEqBackendPanelClient PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqBackendPanelLifetime STATIC
    src/BackendPanelLifetime.cpp
    src/BackendPanelLifetime.h
)
target_include_directories(InlineEqBackendPanelLifetime PUBLIC src)
target_compile_features(InlineEqBackendPanelLifetime PUBLIC cxx_std_17)
target_compile_definitions(InlineEqBackendPanelLifetime PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqBackendPanelLifetime PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqLivePresetClient STATIC
    src/LivePresetClient.cpp
    src/LivePresetClient.h
    src/LivePresetControl.h
)
target_include_directories(InlineEqLivePresetClient PUBLIC src)
target_compile_features(InlineEqLivePresetClient PUBLIC cxx_std_17)
target_compile_definitions(InlineEqLivePresetClient PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqLivePresetClient PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqPreviewClient STATIC
    src/PreviewClient.cpp
    src/PreviewClient.h
    src/PreviewControl.h
)
target_include_directories(InlineEqPreviewClient PUBLIC src)
target_compile_features(InlineEqPreviewClient PUBLIC cxx_std_17)
target_compile_definitions(InlineEqPreviewClient PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqPreviewClient PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqBypassClient STATIC
    src/BypassClient.cpp
    src/BypassClient.h
    src/InlineEqControl.h
)
target_include_directories(InlineEqBypassClient PUBLIC src)
target_compile_features(InlineEqBypassClient PUBLIC cxx_std_17)
target_compile_definitions(InlineEqBypassClient PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqBypassClient PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqRuntimeStatusClient STATIC
    src/RuntimeStatusClient.cpp
    src/RuntimeStatusClient.h
    src/RuntimeStatusControl.h
)
target_include_directories(InlineEqRuntimeStatusClient PUBLIC src)
target_compile_features(InlineEqRuntimeStatusClient PUBLIC cxx_std_17)
target_compile_definitions(InlineEqRuntimeStatusClient PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqRuntimeStatusClient PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqControlPanelModel STATIC
    src/ControlPanelState.cpp
    src/ControlPanelState.h
    src/PreviewLatencyPolicy.h
)
target_include_directories(InlineEqControlPanelModel PUBLIC src)
target_compile_features(InlineEqControlPanelModel PUBLIC cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqControlPanelModel PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqPresetEditorModel STATIC
    src/PresetEditorModel.cpp
    src/PresetEditorModel.h
)
target_include_directories(InlineEqPresetEditorModel PUBLIC src)
target_compile_features(InlineEqPresetEditorModel PUBLIC cxx_std_17)
target_link_libraries(InlineEqPresetEditorModel PUBLIC InlineEqControlServices)
if (MSVC)
    target_compile_options(InlineEqPresetEditorModel PRIVATE /W4 /permissive- /EHsc)
endif()

add_library(InlineEqAsioProxy SHARED
    src/YamahaA1InlineEQProxy.cpp
    src/YamahaA1InlineEQProxy.h
    src/BackendSelection.cpp
    src/BackendSelection.h
    src/OutputPairRouting.cpp
    src/OutputPairRouting.h
    src/LivePresetValidation.cpp
    src/LivePresetValidation.h
    src/LivePresetControl.h
    src/PreviewControl.h
    src/BypassState.cpp
    src/BypassState.h
    src/RuntimeStatusMath.cpp
    src/RuntimeStatusMath.h
    src/RuntimeStatusControl.h
    src/BackendPanelControl.h
    src/CallbackCompletionState.cpp
    src/CallbackCompletionState.h
    src/InlineEqControl.h
    src/InlineEqAsioProxy.def
    "${CMAKE_CURRENT_BINARY_DIR}/InlineEqAsioProxyResources.rc"
)

target_include_directories(InlineEqAsioProxy PRIVATE
    src
    "${ASIO_SDK_DIR}/common"
)

target_compile_features(InlineEqAsioProxy PRIVATE cxx_std_17)

target_compile_definitions(InlineEqAsioProxy PRIVATE
    _CRT_SECURE_NO_WARNINGS
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
    INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS=${INLINEEQ_DEEP_CALLBACK_DIAGNOSTICS_VALUE}
)

if (MSVC)
    target_compile_options(InlineEqAsioProxy PRIVATE /W4 /permissive- /EHsc)
    target_link_options(InlineEqAsioProxy PRIVATE
        "/DEF:${CMAKE_CURRENT_SOURCE_DIR}/src/InlineEqAsioProxy.def"
    )
endif()

target_link_libraries(InlineEqAsioProxy PRIVATE
    InlineEqControlServices
    InlineEqSampleFormat
    InlineEqBackendInstanceGuard
    ole32
    advapi32
    user32
)

set_target_properties(InlineEqAsioProxy PROPERTIES OUTPUT_NAME "InlineEqAsioProxyV101")

add_custom_command(TARGET InlineEqAsioProxy POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "$<TARGET_FILE_DIR:InlineEqAsioProxy>/presets"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${PRESET_SOURCE}"
        "$<TARGET_FILE_DIR:InlineEqAsioProxy>/presets/DT770-Oratory1990.json"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${NEUTRAL_PRESET_SOURCE}"
        "$<TARGET_FILE_DIR:InlineEqAsioProxy>/presets/InlineEQ-Neutral.json"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${ORATORY_SOURCE_PRESET_SOURCE}"
        "$<TARGET_FILE_DIR:InlineEqAsioProxy>/presets/DT770-Oratory1990-Source-2025-07-30.json"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${LIVE_PRESET_SOURCE}"
        "$<TARGET_FILE_DIR:InlineEqAsioProxy>/presets/DT770-PreampMinus6.json"
)

add_executable(YamahaInlineEQControl
    src/YamahaInlineEQControl.cpp
)
target_link_libraries(YamahaInlineEQControl PRIVATE InlineEqBypassClient)
target_include_directories(YamahaInlineEQControl PRIVATE src)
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

add_executable(InlineEqPresetPersistenceProbe
    src/InlineEqPresetPersistenceProbe.cpp
)
target_link_libraries(InlineEqPresetPersistenceProbe PRIVATE InlineEqControlServices)
target_include_directories(InlineEqPresetPersistenceProbe PRIVATE src)
target_compile_features(InlineEqPresetPersistenceProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqPresetPersistenceProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqPresetPersistenceProbe PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqPresetProbe
    src/InlineEqPresetProbe.cpp
)
target_link_libraries(InlineEqPresetProbe PRIVATE InlineEqControlServices)
target_compile_features(InlineEqPresetProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqPresetProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqPresetProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqEqApoProbe
    src/InlineEqEqApoProbe.cpp
)
target_link_libraries(InlineEqEqApoProbe PRIVATE InlineEqControlServices)
target_include_directories(InlineEqEqApoProbe PRIVATE src)
target_compile_features(InlineEqEqApoProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqEqApoProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqEqApoProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqSampleFormatProbe
    src/InlineEqSampleFormatProbe.cpp
)
target_link_libraries(InlineEqSampleFormatProbe PRIVATE InlineEqSampleFormat)
target_include_directories(InlineEqSampleFormatProbe PRIVATE
    src
    "${ASIO_SDK_DIR}/common"
)
target_compile_features(InlineEqSampleFormatProbe PRIVATE cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqSampleFormatProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqPcmFidelityProbe
    src/InlineEqPcmFidelityProbe.cpp
)
target_link_libraries(InlineEqPcmFidelityProbe PRIVATE InlineEqSampleFormat)
target_include_directories(InlineEqPcmFidelityProbe PRIVATE
    src
    "${ASIO_SDK_DIR}/common"
)
target_compile_features(InlineEqPcmFidelityProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqPcmFidelityProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)
if (MSVC)
    target_compile_options(InlineEqPcmFidelityProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqOutputPairProbe
    src/InlineEqOutputPairProbe.cpp
    src/OutputPairRouting.cpp
    src/OutputPairRouting.h
)
target_include_directories(InlineEqOutputPairProbe PRIVATE
    src
    "${ASIO_SDK_DIR}/common"
)
target_compile_features(InlineEqOutputPairProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqOutputPairProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqOutputPairProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqHeadroomProbe
    src/InlineEqHeadroomProbe.cpp
)
target_link_libraries(InlineEqHeadroomProbe PRIVATE InlineEqControlServices)
target_include_directories(InlineEqHeadroomProbe PRIVATE src)
target_compile_features(InlineEqHeadroomProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqHeadroomProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqHeadroomProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqFilterFidelityProbe
    src/InlineEqFilterFidelityProbe.cpp
)
target_link_libraries(InlineEqFilterFidelityProbe PRIVATE InlineEqControlServices)
target_include_directories(InlineEqFilterFidelityProbe PRIVATE src)
target_compile_features(InlineEqFilterFidelityProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqFilterFidelityProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqFilterFidelityProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqPresetControl
    src/InlineEqPresetControl.cpp
)
target_link_libraries(InlineEqPresetControl PRIVATE InlineEqLivePresetClient)
target_include_directories(InlineEqPresetControl PRIVATE src)
target_compile_features(InlineEqPresetControl PRIVATE cxx_std_17)
target_compile_definitions(InlineEqPresetControl PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqPresetControl PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqLivePresetProbe
    src/InlineEqLivePresetProbe.cpp
    src/LivePresetValidation.cpp
    src/LivePresetValidation.h
)
target_link_libraries(InlineEqLivePresetProbe PRIVATE InlineEqControlServices)
target_include_directories(InlineEqLivePresetProbe PRIVATE src)
target_compile_features(InlineEqLivePresetProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqLivePresetProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqLivePresetProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqBypassStateProbe
    src/InlineEqBypassStateProbe.cpp
    src/BypassState.cpp
    src/BypassState.h
)
target_include_directories(InlineEqBypassStateProbe PRIVATE src)
target_compile_features(InlineEqBypassStateProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqBypassStateProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqBypassStateProbe PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqBypassClientProbe
    src/InlineEqBypassClientProbe.cpp
)
target_link_libraries(InlineEqBypassClientProbe PRIVATE InlineEqBypassClient)
target_include_directories(InlineEqBypassClientProbe PRIVATE src)
target_compile_features(InlineEqBypassClientProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqBypassClientProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqBypassClientProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqPreviewStatus
    src/InlineEqPreviewStatus.cpp
)
target_link_libraries(InlineEqPreviewStatus PRIVATE InlineEqPreviewClient)
target_include_directories(InlineEqPreviewStatus PRIVATE src)
target_compile_features(InlineEqPreviewStatus PRIVATE cxx_std_17)
target_compile_definitions(InlineEqPreviewStatus PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqPreviewStatus PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqPreviewControlProbe
    src/InlineEqPreviewControlProbe.cpp
)
target_include_directories(InlineEqPreviewControlProbe PRIVATE src)
target_compile_features(InlineEqPreviewControlProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqPreviewControlProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqPreviewControlProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqRuntimeStatus
    src/InlineEqRuntimeStatus.cpp
)
target_link_libraries(InlineEqRuntimeStatus PRIVATE InlineEqRuntimeStatusClient)
target_include_directories(InlineEqRuntimeStatus PRIVATE src)
target_compile_features(InlineEqRuntimeStatus PRIVATE cxx_std_17)
target_compile_definitions(InlineEqRuntimeStatus PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqRuntimeStatus PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqRuntimeStatusProbe
    src/InlineEqRuntimeStatusProbe.cpp
    src/RuntimeStatusMath.cpp
    src/RuntimeStatusMath.h
)
target_include_directories(InlineEqRuntimeStatusProbe PRIVATE src)
target_compile_features(InlineEqRuntimeStatusProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqRuntimeStatusProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
if (MSVC)
    target_compile_options(InlineEqRuntimeStatusProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqControlServicesProbe
    src/InlineEqControlServicesProbe.cpp
)
target_include_directories(InlineEqControlServicesProbe PRIVATE src)
target_compile_features(InlineEqControlServicesProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqControlServicesProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
target_link_libraries(InlineEqControlServicesProbe PRIVATE InlineEqControlServices)
if (MSVC)
    target_compile_options(InlineEqControlServicesProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqControlPanel WIN32
    src/InlineEqControlPanel.cpp
    src/PreviewLatencyPolicy.h
    src/InlineEqResource.h
    "${CMAKE_CURRENT_BINARY_DIR}/InlineEqControlPanelResources.rc"
)
target_include_directories(InlineEqControlPanel PRIVATE src)
target_compile_features(InlineEqControlPanel PRIVATE cxx_std_17)
target_compile_definitions(InlineEqControlPanel PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
    UNICODE
    _UNICODE
)
target_link_libraries(InlineEqControlPanel PRIVATE
    InlineEqControlServices
    InlineEqLivePresetClient
    InlineEqPreviewClient
    InlineEqBypassClient
    InlineEqRuntimeStatusClient
    InlineEqBackendPanelClient
    InlineEqControlPanelModel
    InlineEqPresetEditorModel
    comctl32
    comdlg32
    d2d1
    dwrite
    dwmapi
)
if (MSVC)
    target_compile_options(InlineEqControlPanel PRIVATE /W4 /permissive- /EHsc)
endif()

add_custom_command(TARGET InlineEqControlPanel POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "$<TARGET_FILE_DIR:InlineEqControlPanel>/presets"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${PRESET_SOURCE}"
        "$<TARGET_FILE_DIR:InlineEqControlPanel>/presets/DT770-Oratory1990.json"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${NEUTRAL_PRESET_SOURCE}"
        "$<TARGET_FILE_DIR:InlineEqControlPanel>/presets/InlineEQ-Neutral.json"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${ORATORY_SOURCE_PRESET_SOURCE}"
        "$<TARGET_FILE_DIR:InlineEqControlPanel>/presets/DT770-Oratory1990-Source-2025-07-30.json"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${LIVE_PRESET_SOURCE}"
        "$<TARGET_FILE_DIR:InlineEqControlPanel>/presets/DT770-PreampMinus6.json"
)

add_executable(InlineEqBackendPanelLauncher WIN32
    src/InlineEqBackendPanelLauncher.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/InlineEqBackendPanelLauncherResources.rc"
)
target_include_directories(InlineEqBackendPanelLauncher PRIVATE
    src
    "${ASIO_SDK_DIR}/common"
)
target_compile_features(InlineEqBackendPanelLauncher PRIVATE cxx_std_17)
target_compile_definitions(InlineEqBackendPanelLauncher PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
    UNICODE
    _UNICODE
)
target_link_libraries(InlineEqBackendPanelLauncher PRIVATE
    InlineEqControlServices
    InlineEqBackendInstanceGuard
    InlineEqBackendPanelLifetime
    ole32
)
if (MSVC)
    target_compile_options(InlineEqBackendPanelLauncher PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqBackendPanelControlProbe
    src/InlineEqBackendPanelControlProbe.cpp
)
target_include_directories(InlineEqBackendPanelControlProbe PRIVATE src)
target_compile_features(InlineEqBackendPanelControlProbe PRIVATE cxx_std_17)
target_link_libraries(InlineEqBackendPanelControlProbe PRIVATE
    InlineEqBackendPanelClient
    user32
)
if (MSVC)
    target_compile_options(InlineEqBackendPanelControlProbe PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqBackendPanelLifetimeProbe
    src/InlineEqBackendPanelLifetimeProbe.cpp
)
target_include_directories(InlineEqBackendPanelLifetimeProbe PRIVATE src)
target_compile_features(InlineEqBackendPanelLifetimeProbe PRIVATE cxx_std_17)
target_link_libraries(InlineEqBackendPanelLifetimeProbe PRIVATE
    InlineEqBackendPanelLifetime
)
if (MSVC)
    target_compile_options(InlineEqBackendPanelLifetimeProbe PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqBackendInstanceGuardProbe
    src/InlineEqBackendInstanceGuardProbe.cpp
)
target_include_directories(InlineEqBackendInstanceGuardProbe PRIVATE src)
target_compile_features(InlineEqBackendInstanceGuardProbe PRIVATE cxx_std_17)
target_link_libraries(InlineEqBackendInstanceGuardProbe PRIVATE
    InlineEqBackendInstanceGuard
)
if (MSVC)
    target_compile_options(InlineEqBackendInstanceGuardProbe PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqControlPanelStateProbe
    src/InlineEqControlPanelStateProbe.cpp
)
target_include_directories(InlineEqControlPanelStateProbe PRIVATE src)
target_compile_features(InlineEqControlPanelStateProbe PRIVATE cxx_std_17)
target_link_libraries(InlineEqControlPanelStateProbe PRIVATE InlineEqControlPanelModel)
if (MSVC)
    target_compile_options(InlineEqControlPanelStateProbe PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqPreviewLatencyProbe
    src/InlineEqPreviewLatencyProbe.cpp
    src/PreviewLatencyPolicy.h
)
target_include_directories(InlineEqPreviewLatencyProbe PRIVATE src)
target_compile_features(InlineEqPreviewLatencyProbe PRIVATE cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqPreviewLatencyProbe PRIVATE /W4 /permissive- /EHsc)
endif()

add_executable(InlineEqTimingObserverProbe
    src/InlineEqTimingObserverProbe.cpp
)
target_compile_features(InlineEqTimingObserverProbe PRIVATE cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqTimingObserverProbe PRIVATE /W4 /permissive- /EHsc)
endif()


add_executable(InlineEqPresetEditorModelProbe
    src/InlineEqPresetEditorModelProbe.cpp
)
target_include_directories(InlineEqPresetEditorModelProbe PRIVATE src)
target_compile_features(InlineEqPresetEditorModelProbe PRIVATE cxx_std_17)
target_link_libraries(InlineEqPresetEditorModelProbe PRIVATE InlineEqPresetEditorModel)
if (MSVC)
    target_compile_options(InlineEqPresetEditorModelProbe PRIVATE /W4 /permissive- /EHsc)
endif()


# Test-only deterministic model of the current ASIO callback bridge.
# It does not load a driver, touch audio hardware, or alter proxy runtime behavior.
add_executable(InlineEqAsioCallbackContractProbe
    src/InlineEqAsioCallbackContractProbe.cpp
)
target_compile_features(InlineEqAsioCallbackContractProbe PRIVATE cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqAsioCallbackContractProbe PRIVATE /W4 /permissive- /EHsc)
endif()


# Test-only deterministic model of the proposed completion-safe bridge.
# This target does not link or build the production proxy.
add_executable(InlineEqCallbackCompletionBridgeProbe
    src/InlineEqCallbackCompletionBridgeProbe.cpp
)
target_compile_features(InlineEqCallbackCompletionBridgeProbe PRIVATE cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqCallbackCompletionBridgeProbe PRIVATE /W4 /permissive- /EHsc)
endif()




# Test-only deterministic model of the sample-rate reconfiguration contract.
# It does not load an ASIO driver or alter runtime behavior.
add_executable(InlineEqSampleRateReconfigurationProbe
    src/InlineEqSampleRateReconfigurationProbe.cpp
    src/SampleRateReconfigurationState.cpp
    src/SampleRateReconfigurationState.h
)
target_include_directories(InlineEqSampleRateReconfigurationProbe PRIVATE src)
target_compile_features(InlineEqSampleRateReconfigurationProbe PRIVATE cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqSampleRateReconfigurationProbe PRIVATE /W4 /permissive- /EHsc)
endif()


# Deterministic product-contract probe for the required buffer-size set and the
# sample-rate/buffer-size target matrix. No driver is loaded.
add_executable(InlineEqBufferSizeContractProbe
    src/InlineEqBufferSizeContractProbe.cpp
    src/BufferSizePolicy.cpp
    src/BufferSizePolicy.h
)
target_include_directories(InlineEqBufferSizeContractProbe PRIVATE src)
target_compile_features(InlineEqBufferSizeContractProbe PRIVATE cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqBufferSizeContractProbe PRIVATE /W4 /permissive- /EHsc)
endif()


# Manual read-only backend capability probe. It initializes only the configured
# backend, queries canSampleRate() for a bounded candidate list, and never calls
# setSampleRate(), start(), createBuffers(), or controlPanel().
add_executable(InlineEqSampleRateCapabilityProbe
    src/InlineEqSampleRateCapabilityProbe.cpp
    src/BufferSizePolicy.cpp
    src/BufferSizePolicy.h
    src/BackendSelection.cpp
    src/BackendSelection.h
)
target_include_directories(InlineEqSampleRateCapabilityProbe PRIVATE
    src
    "${ASIO_SDK_DIR}/common"
)
target_compile_features(InlineEqSampleRateCapabilityProbe PRIVATE cxx_std_17)
target_compile_definitions(InlineEqSampleRateCapabilityProbe PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
    WINVER=0x0A00
)
target_link_libraries(InlineEqSampleRateCapabilityProbe PRIVATE
    InlineEqControlServices
    InlineEqBackendInstanceGuard
    ole32
    user32
)
if (MSVC)
    target_compile_options(InlineEqSampleRateCapabilityProbe PRIVATE /W4 /permissive- /EHsc)
endif()

# Concrete deterministic tests for the production callback-completion state
# helper inherited from the live-accepted v0.34 bridge and used by v0.35.
add_executable(InlineEqCallbackCompletionStateProbe
    src/InlineEqCallbackCompletionStateProbe.cpp
    src/CallbackCompletionState.cpp
    src/CallbackCompletionState.h
)
target_include_directories(InlineEqCallbackCompletionStateProbe PRIVATE src)
target_compile_features(InlineEqCallbackCompletionStateProbe PRIVATE cxx_std_17)
if (MSVC)
    target_compile_options(InlineEqCallbackCompletionStateProbe PRIVATE /W4 /permissive- /EHsc)
endif()
