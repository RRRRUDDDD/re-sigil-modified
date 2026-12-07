if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.10)
    project(SigilSecurityTests LANGUAGES CXX)
    enable_testing()
    set(SIGIL_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../src")
else()
    set(SIGIL_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src")
endif()

add_executable(zip_extraction_limits_test
    ZipExtractionLimitsTest.cpp
    ${SIGIL_SOURCE_DIR}/Misc/ZipExtractionLimits.cpp
)

target_include_directories(zip_extraction_limits_test PRIVATE
    ${SIGIL_SOURCE_DIR}
)

set_target_properties(zip_extraction_limits_test PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

add_test(NAME zip_extraction_limits_test COMMAND zip_extraction_limits_test)

if(USE_QT6)
    find_package(Qt6 COMPONENTS Core Gui QUIET)
    set(FONT_PREVIEW_QT_LIBS Qt6::Core Qt6::Gui)
    set(FONT_PREVIEW_CXX_STD 17)
else()
    find_package(Qt5 COMPONENTS Core Gui QUIET)
    if(Qt5_FOUND)
        set(FONT_PREVIEW_QT_LIBS Qt5::Core Qt5::Gui)
        set(FONT_PREVIEW_CXX_STD 11)
    else()
        find_package(Qt6 COMPONENTS Core Gui QUIET)
        if(Qt6_FOUND)
            set(FONT_PREVIEW_QT_LIBS Qt6::Core Qt6::Gui)
            set(FONT_PREVIEW_CXX_STD 17)
        endif()
    endif()
endif()

if(Qt5_FOUND OR Qt6_FOUND)
    add_executable(font_preview_test
        FontPreviewTest.cpp
        ${SIGIL_SOURCE_DIR}/FontPreview/FontPreviewLanguage.cpp
        ${SIGIL_SOURCE_DIR}/FontPreview/FontPreviewLanguage.h
        ${SIGIL_SOURCE_DIR}/FontPreview/FontPreviewSamples.cpp
        ${SIGIL_SOURCE_DIR}/FontPreview/FontPreviewSamples.h
        ${SIGIL_SOURCE_DIR}/FontPreview/FontGlyphCoverage.cpp
        ${SIGIL_SOURCE_DIR}/FontPreview/FontGlyphCoverage.h
        ${SIGIL_SOURCE_DIR}/FontPreview/FontPreviewHtml.cpp
        ${SIGIL_SOURCE_DIR}/FontPreview/FontPreviewHtml.h
    )
    target_include_directories(font_preview_test PRIVATE ${SIGIL_SOURCE_DIR})
    target_link_libraries(font_preview_test PRIVATE ${FONT_PREVIEW_QT_LIBS})
    if(MSVC)
        target_compile_options(font_preview_test PRIVATE /utf-8)
    endif()
    set_target_properties(font_preview_test PROPERTIES
        CXX_STANDARD ${FONT_PREVIEW_CXX_STD}
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    add_test(NAME font_preview_test COMMAND font_preview_test)
    set_tests_properties(font_preview_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()
