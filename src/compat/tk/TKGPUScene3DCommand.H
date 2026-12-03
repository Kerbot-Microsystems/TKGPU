#ifndef TKGPU_SCENE3D_COMMAND_H
#define TKGPU_SCENE3D_COMMAND_H
#include "TKGPUCompat.H"
#include <stddef.h>

int tg_scene3d_command(Tcl_Interp *i, size_t n, char **a);
void tg_scene3d_cleanup_interp(Tcl_Interp *i);

#endif
