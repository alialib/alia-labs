# Alia's own CMakeLists.txt adds this directory when it's in Alia's `labs`
# directory.

add_executable(alia_surfaces_lab main.cpp)
target_link_libraries(alia_surfaces_lab PRIVATE alia_cpp alia_platform)
if(EMSCRIPTEN)
    alia_configure_web_app(alia_surfaces_lab)
endif()
