# Alia's own CMakeLists.txt adds this directory when it's in Alia's `labs`
# directory.

# The font picker has to download and generate a lot of fonts, so it's only
# built when it's asked for by name.
alia_add_font_set(alia_font_picker_fonts
    MANIFESTS
        "${ALIA_FONT_MANIFEST_UI_ICONS}"
        "${ALIA_FONT_MANIFEST_ROBOTO}"
        "${CMAKE_CURRENT_SOURCE_DIR}/fonts.yaml")
add_executable(alia_font_picker main.cpp)
target_link_libraries(alia_font_picker PRIVATE
    alia_cpp alia_platform alia_font_picker_fonts)
# Without this, MSVC doesn't encode the accented letters as UTF-8.
if(MSVC)
    target_compile_options(alia_font_picker PRIVATE /utf-8)
endif()
set_target_properties(
    alia_font_picker alia_font_picker_fonts
    PROPERTIES EXCLUDE_FROM_ALL ON)
if(TARGET alia_font_picker_fonts_atlas)
    set_target_properties(alia_font_picker_fonts_atlas
        PROPERTIES EXCLUDE_FROM_ALL ON)
endif()
if(EMSCRIPTEN)
    alia_configure_web_app(alia_font_picker FONTS alia_font_picker_fonts)
endif()
