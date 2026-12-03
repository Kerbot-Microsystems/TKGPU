#ifndef TKGPU_ENTERPRISE_COMMAND_H
#define TKGPU_ENTERPRISE_COMMAND_H
#include "TKGPUCompat.H"
#include <stddef.h>

int tg_enterprise_command(Tcl_Interp *i, size_t n, char **a);
void tg_enterprise_cleanup_interp(Tcl_Interp *i);

#endif
