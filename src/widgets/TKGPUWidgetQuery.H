#ifndef TKGPU_WIDGET_QUERY_H
#define TKGPU_WIDGET_QUERY_H
#include "TKGPUUi.H"
/* Returns -1 when the ordinary command dispatcher must handle this operation. */
int tg_ui_read_query(tg_ui *,size_t,char **,char *,size_t);
#endif
