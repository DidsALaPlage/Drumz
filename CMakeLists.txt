cmake_minimum_required(VERSION 3.22)

project(Drumz VERSION 1.1.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(DRUMZ_JUCE_PATH "" CACHE PATH "Path to a JUCE source checkout (the folder containing CMakeLists.txt and modules/)")

if (NOT DRUMZ_JUCE_PATH)
    if (DEFINED ENV{JUCE_DIR} AND EXISTS "$ENV{JUCE_DIR}/CMakeLists.txt")
        set(DRUMZ_JUCE_PATH "$ENV{JUCE_DIR}")
    elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
        set(DRUMZ_JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
    elseif (EXISTS "C:/JUCE/CMakeLists.txt")
        set(DRUMZ_JUCE_PATH "C:/JUCE")
    elseif (EXISTS "/usr/share/juce/CMakeLists.txt")
        set(DRUMZ_JUCE_PATH "/usr/share/juce")
    elseif (EXISTS "/opt/JUCE/CMakeLists.txt")
        set(DRUMZ_JUCE_PATH "/opt/JUCE")
    else()
        message(FATAL_ERROR
            "JUCE was not found. Pass -DDRUMZ_JUCE_PATH=/path/to/JUCE or set the JUCE_DIR environment variable.")
    endif()
endif()

if (NOT EXISTS "${DRUMZ_JUCE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR "DRUMZ_JUCE_PATH does not point to a JUCE checkout: ${DRUMZ_JUCE_PATH}")
endif()

message(STATUS "Drumz: using JUCE from ${DRUMZ_JUCE_PATH}")
add_subdirectory("${DRUMZ_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

set(DRUMZ_CORE_SOURCES
    Source/core/Params.cpp
    Source/core/Voice.cpp
    Source/core/Engine.cpp
    Source/core/WavWriter.cpp
    Source/core/Presets.cpp
    Source/core/Export.cpp
    Source/core/Randomizer.cpp
    Source/core/Transients.cpp
)

juce_add_binary_data(DrumzData
    SOURCES
        resources/factory_presets.json
        resources/transients/transient_clap.wav
        resources/transients/transient_clave.wav
        resources/transients/transient_wood.wav
        resources/transients/transient_slap.wav
        resources/transients/transient_anvil.wav
        resources/transients/transient_brake.wav
        resources/transients/transient_shaker.wav
        resources/transients/transient_tamb.wav
        resources/transients/transient_bongo.wav
        resources/transients/transient_darbuka.wav
        resources/transients/transient_guiro.wav
)

# -----------------------------------------------------------------------------
# Core tests / offline render tool (console)
# -----------------------------------------------------------------------------
add_executable(DrumzTests
    Tests/TestMain.cpp
    ${DRUMZ_CORE_SOURCES}
)

target_include_directories(DrumzTests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/Tests"
)

target_compile_definitions(DrumzTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1
)

target_link_libraries(DrumzTests PRIVATE
    DrumzData
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_formats
)

# -----------------------------------------------------------------------------
# Native GUI application
# -----------------------------------------------------------------------------
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Source/Main.cpp")
    file(GLOB DRUMZ_UI_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/ui/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/ui/*.h"
    )

    juce_add_gui_app(Drumz
        PRODUCT_NAME "Drumz"
        COMPANY_NAME "Drumz"
        BUNDLE_ID "com.drumz.percussionlab"
        VERSION "1.1.2"
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.png"
        ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon-small.png"
    )

    target_sources(Drumz PRIVATE
        Source/Main.cpp
        ${DRUMZ_CORE_SOURCES}
        ${DRUMZ_UI_SOURCES}
    )

    target_include_directories(Drumz PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/core"
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/ui"
    )

    target_compile_definitions(Drumz PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_STANDALONE_APPLICATION=1
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_MODAL_LOOPS_PERMITTED=0
        DRUMZ_VERSION_STRING="1.1.2"
    )

    target_link_libraries(Drumz PRIVATE
        DrumzData
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_gui_extra
    )

    if (MSVC)
        target_compile_options(Drumz PRIVATE /MP)
        target_compile_options(DrumzTests PRIVATE /MP)
    endif()
endif()
