set(NANAFEY_LIB_SOURCES
  src/hanabi.cpp
  src/intro/intro.cpp
  src/intro/beauty_material.cpp
  src/intro/beauty.cpp
  src/intro/character_openings.cpp
  src/intro/opening_draw.cpp
  src/assets/fonts.cpp
  src/assets/embedded.cpp
  src/ui/style.cpp
  src/ui/paint.cpp
  src/ui/widgets.cpp
  src/ui/shell.cpp
  src/ui/tray.cpp
  src/ui/ornaments.cpp
  src/gfx/texture.cpp
  src/gfx/background.cpp
  src/gfx/video_motion.cpp
  src/characters/characters.cpp
  src/characters/nanafey/nanafey_intro.cpp
  src/characters/nanafey/nanafey_ui.cpp
)

if(POLICY CMP0091)
  cmake_policy(SET CMP0091 NEW)
endif()

if(NOT DEFINED NANAFEY_ENABLE_OFFSCREEN_TESTS)
  option(NANAFEY_ENABLE_OFFSCREEN_TESTS "Compile offscreen rendering and self-test entry points" ON)
endif()

set(NANAFEY_IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui" CACHE PATH "Dear ImGui source directory")
if(NOT EXISTS "${NANAFEY_IMGUI_DIR}/imgui.cpp")
  set(NANAFEY_IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
endif()

set(NANAFEY_IMGUI_SOURCES
  ${NANAFEY_IMGUI_DIR}/imgui.cpp
  ${NANAFEY_IMGUI_DIR}/imgui_draw.cpp
  ${NANAFEY_IMGUI_DIR}/imgui_tables.cpp
  ${NANAFEY_IMGUI_DIR}/imgui_widgets.cpp
  ${NANAFEY_IMGUI_DIR}/backends/imgui_impl_win32.cpp
  ${NANAFEY_IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)

add_library(HanaBi-ui-Nanafey STATIC
  ${NANAFEY_LIB_SOURCES}
  ${NANAFEY_IMGUI_SOURCES}
)

set(NANAFEY_RESOURCE_RC "${CMAKE_CURRENT_BINARY_DIR}/nanafey_resources.rc")
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/resources/resources.rc.in"
  "${NANAFEY_RESOURCE_RC}"
  @ONLY
)

add_library(nanafey_resources MODULE
  "${NANAFEY_RESOURCE_RC}"
  src/assets/resource_dll.cpp
)

set_target_properties(nanafey_resources PROPERTIES
  OUTPUT_NAME "resources"
  PREFIX ""
  SUFFIX ".dll"
)

if(MSVC)
  target_compile_options(nanafey_resources PRIVATE /W4 /utf-8 /permissive-)
endif()

function(nanafey_attach_resources target)
  if(NOT TARGET ${target})
    message(FATAL_ERROR "nanafey_attach_resources: target '${target}' does not exist")
  endif()
  if(NOT TARGET nanafey_resources)
    message(FATAL_ERROR "nanafey_attach_resources: nanafey_resources target is missing")
  endif()
  add_dependencies(${target} nanafey_resources)
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:nanafey_resources>"
            "$<TARGET_FILE_DIR:${target}>/resources.dll"
    COMMENT "Copying HanaBi-ui-Nanafey resources DLL"
    VERBATIM)
endfunction()

target_compile_features(HanaBi-ui-Nanafey PUBLIC cxx_std_20)
set(NANAFEY_MSVC_RUNTIME_LIBRARY "" CACHE STRING "Override MSVC runtime for HanaBi-ui-Nanafey; empty follows the host")
if(NANAFEY_MSVC_RUNTIME_LIBRARY)
  set_property(TARGET HanaBi-ui-Nanafey PROPERTY MSVC_RUNTIME_LIBRARY "${NANAFEY_MSVC_RUNTIME_LIBRARY}")
endif()

target_include_directories(HanaBi-ui-Nanafey
  PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${NANAFEY_IMGUI_DIR}"
    "${NANAFEY_IMGUI_DIR}/backends"
)

target_compile_definitions(HanaBi-ui-Nanafey PUBLIC
  WIN32
  _WINDOWS
  UNICODE
  _UNICODE
  NOMINMAX
  WIN32_LEAN_AND_MEAN
  NANAFEY_ENABLE_OFFSCREEN_TESTS=$<BOOL:${NANAFEY_ENABLE_OFFSCREEN_TESTS}>
  $<$<CONFIG:Debug>:_DEBUG>
  $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

if(MSVC)
  target_compile_options(HanaBi-ui-Nanafey PRIVATE /W3 /permissive- /utf-8 /MP /Gy)
  set_property(TARGET HanaBi-ui-Nanafey PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
endif()

target_link_libraries(HanaBi-ui-Nanafey PUBLIC
  d3d11
  dxgi
  d3dcompiler
  dwmapi
  gdiplus
  shell32
  ole32
  windowscodecs
  shlwapi
  oleaut32
  mfplat
  mf
  mfuuid
)
