# The style model lab is a prototype of the proposed style system (see
# docs/design/style_model.md in Alia's repo). Alia's own CMakeLists.txt adds
# this directory when it's in Alia's `labs` directory.

set(STYLE_MODEL_SOURCES
    color_math.cpp
    model.cpp
    fast.cpp
    defaults.cpp
    palettes.cpp)

# This is a command-line program that compares the resolver with the JavaScript
# prototype and times it.
add_executable(alia_style_model_check
    check.cpp
    steps.cpp
    ${STYLE_MODEL_SOURCES})
target_link_libraries(alia_style_model_check PRIVATE alia_core)

# This uses the draft of the style system's C ABI, which isn't implemented, so
# it's compiled but never linked.
add_library(alia_style_model_draft OBJECT draft_example.c)
target_link_libraries(alia_style_model_draft PRIVATE alia_core)
add_dependencies(alia_style_model_check alia_style_model_draft)

# The lab itself is a sample UI that Alia's widgets draw in the styles that the
# prototype resolves.
add_executable(alia_style_model_lab
    main.cpp
    ${STYLE_MODEL_SOURCES}
    ${ALIA_DEMO_COMMON_SOURCES})
target_link_libraries(alia_style_model_lab PRIVATE alia_cpp alia_platform)
target_include_directories(alia_style_model_lab PRIVATE
    ${ALIA_DEMO_COMMON_INCLUDE})

if(EMSCRIPTEN)
    alia_configure_web_app(alia_style_model_lab)

    # This is a page that times the lab's resolver on a phone.
    add_executable(alia_style_model_timing
        timing.cpp
        ${STYLE_MODEL_SOURCES})
    target_link_libraries(alia_style_model_timing PRIVATE alia_core)
    set(_timing_page "${CMAKE_CURRENT_SOURCE_DIR}/timing.html")
    target_compile_options(alia_style_model_timing PRIVATE
        "-fwasm-exceptions")
    target_link_options(alia_style_model_timing PRIVATE
        "-fwasm-exceptions"
        "-sALLOW_MEMORY_GROWTH=1"
        "--no-entry"
        "--shell-file" "${_timing_page}")
    set_target_properties(alia_style_model_timing PROPERTIES
        OUTPUT_NAME "index"
        SUFFIX ".html"
        RUNTIME_OUTPUT_DIRECTORY
            "${ALIA_WEB_OUTPUT_DIR}/alia_style_model_timing"
        LINK_DEPENDS "${_timing_page}")
endif()
