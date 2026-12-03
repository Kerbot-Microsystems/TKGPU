# Native Wayland protocol discovery and C client code generation via wayland-scanner.
set(TKGPU_WAYLAND_FOUND OFF)
set(TKGPU_WAYLAND_HAVE_VIEWPORTER OFF)
set(TKGPU_WAYLAND_HAVE_FRACTIONAL_SCALE OFF)
set(TKGPU_WAYLAND_HAVE_XDG_DECORATION OFF)
set(TKGPU_WAYLAND_HAVE_TEXT_INPUT OFF)
set(TKGPU_WAYLAND_HAVE_CURSOR OFF)
set(TKGPU_WAYLAND_HAVE_EGL OFF)

find_package(PkgConfig QUIET)
find_program(TKGPU_WAYLAND_SCANNER wayland-scanner)

if(PkgConfig_FOUND AND TKGPU_WAYLAND_SCANNER)
  pkg_check_modules(WAYLAND_CLIENT QUIET IMPORTED_TARGET wayland-client)
  pkg_check_modules(XKBCOMMON QUIET IMPORTED_TARGET xkbcommon)
  pkg_check_modules(WAYLAND_PROTOCOLS QUIET wayland-protocols)
  pkg_check_modules(WAYLAND_CURSOR QUIET IMPORTED_TARGET wayland-cursor)
  pkg_check_modules(WAYLAND_EGL QUIET IMPORTED_TARGET wayland-egl egl glesv2)

  if(WAYLAND_CLIENT_FOUND AND XKBCOMMON_FOUND AND WAYLAND_PROTOCOLS_FOUND)
    pkg_get_variable(TKGPU_WL_PROTO_DIR wayland-protocols pkgdatadir)
    set(TKGPU_WL_XDG_SHELL_XML "${TKGPU_WL_PROTO_DIR}/stable/xdg-shell/xdg-shell.xml")
    if(EXISTS "${TKGPU_WL_XDG_SHELL_XML}")
      set(TKGPU_WAYLAND_FOUND ON)
      set(TKGPU_WL_VIEWPORTER_XML "${TKGPU_WL_PROTO_DIR}/stable/viewporter/viewporter.xml")
      if(EXISTS "${TKGPU_WL_VIEWPORTER_XML}")
        set(TKGPU_WAYLAND_HAVE_VIEWPORTER ON)
      endif()
      set(TKGPU_WL_FRACTIONAL_XML "${TKGPU_WL_PROTO_DIR}/staging/fractional-scale/fractional-scale-v1.xml")
      if(EXISTS "${TKGPU_WL_FRACTIONAL_XML}")
        set(TKGPU_WAYLAND_HAVE_FRACTIONAL_SCALE ON)
      endif()
      set(TKGPU_WL_DECORATION_XML "${TKGPU_WL_PROTO_DIR}/unstable/xdg-decoration/xdg-decoration-unstable-v1.xml")
      if(EXISTS "${TKGPU_WL_DECORATION_XML}")
        set(TKGPU_WAYLAND_HAVE_XDG_DECORATION ON)
      endif()
      set(TKGPU_WL_TEXT_INPUT_XML "${TKGPU_WL_PROTO_DIR}/unstable/text-input/text-input-unstable-v3.xml")
      if(EXISTS "${TKGPU_WL_TEXT_INPUT_XML}")
        set(TKGPU_WAYLAND_HAVE_TEXT_INPUT ON)
      endif()
      if(WAYLAND_CURSOR_FOUND)
        set(TKGPU_WAYLAND_HAVE_CURSOR ON)
      endif()
      if(WAYLAND_EGL_FOUND)
        set(TKGPU_WAYLAND_HAVE_EGL ON)
      endif()
    endif()
  endif()
endif()

function(tkgpu_generate_wayland_protocol xml_path base_name out_sources_var)
  set(gen_dir "${CMAKE_BINARY_DIR}/generated/wayland")
  file(MAKE_DIRECTORY "${gen_dir}")
  set(hdr "${gen_dir}/${base_name}-client-protocol.h")
  set(src "${gen_dir}/${base_name}-protocol.c")
  add_custom_command(
    OUTPUT "${hdr}"
    COMMAND "${TKGPU_WAYLAND_SCANNER}" client-header "${xml_path}" "${hdr}"
    DEPENDS "${xml_path}"
    COMMENT "Generating Wayland client header ${base_name}-client-protocol.h"
    VERBATIM)
  add_custom_command(
    OUTPUT "${src}"
    COMMAND "${TKGPU_WAYLAND_SCANNER}" private-code "${xml_path}" "${src}"
    DEPENDS "${xml_path}"
    COMMENT "Generating Wayland protocol code ${base_name}-protocol.c"
    VERBATIM)
  set_source_files_properties("${src}" PROPERTIES GENERATED TRUE LANGUAGE C)
  set_source_files_properties("${hdr}" PROPERTIES GENERATED TRUE)
  list(APPEND ${out_sources_var} "${src}" "${hdr}")
  set(${out_sources_var} "${${out_sources_var}}" PARENT_SCOPE)
endfunction()
