find_program(WCL wcl REQUIRED)
# Older Watcom drivers split paths containing spaces. Use local paths throughout.
file(COPY "${PROJECT_SOURCE_DIR}/include/" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/inc")
configure_file(../../src/render/TKGPUFrameBufferInternal.H inc/TKGPUFrameBufferInternal.H COPYONLY)
configure_file(../../src/render/raster/TKGPUClip.C clip.c COPYONLY)
foreach(source demo.c canvas.c canvas.h)
  configure_file(${source} ${source} COPYONLY)
endforeach()
add_custom_target(tkgpu_win16_demo ALL
  COMMAND "${WCL}" -bt=windows -ml -za99 -l=windows -fe=spectrum.exe
          -i=inc demo.c canvas.c clip.c
  BYPRODUCTS spectrum.exe
  VERBATIM)
