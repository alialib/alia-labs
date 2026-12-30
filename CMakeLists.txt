# Alia's own CMakeLists.txt adds this directory when it's in Alia's `labs`
# directory.

if(EMSCRIPTEN OR NOT ALIA_ENABLE_GLFW OR NOT ALIA_ENABLE_OPENGL
        OR NOT TARGET alia_glfw)
    return()
endif()

# Alia turns off vcpkg's step that copies DLLs next to each program (see its
# CMakeLists.txt). This needs GLFW's DLL, so go back to the cached setting.
unset(VCPKG_APPLOCAL_DEPS)

add_executable(alia_glfw_gl_embed main.cpp)
target_link_libraries(alia_glfw_gl_embed PRIVATE
    alia_glfw
    alia_gl_renderer
    alia_stock_fonts)
target_include_directories(alia_glfw_gl_embed PRIVATE
    ${ALIA_SOURCE_DIR}/core/src)
