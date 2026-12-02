#ifndef TKGPU_WIN_CURSOR_H
#define TKGPU_WIN_CURSOR_H
#include "../../../widgets/TKGPUWidgetInternal.H"
#include "../../../widgets/ttk/tree/TKGPUTree.H"
#include <string.h>
/* Select a Win32 system cursor from client coordinates. Zero hides it.
   Shared by WM_SETCURSOR and deterministic tests; no desktop access needed. */
static unsigned tg_win_cursor_resource(const tg_ui *u,int x,int y) {
    int edges=tg_base_dialog_resize_hit(u,x,y);
    if(edges) {
        if(edges==(1|4)||edges==(2|8)) return 32642;
        if(edges==(2|4)||edges==(1|8)) return 32643;
        if(edges&(1|2)) return 32644;
        if(edges&(4|8)) return 32645;
        return 32512;
    }
    const tg_widget *g=tg_ui_get(u,tg_ui_hit(u,x,y));
    if(u->drag_tree||(g&&g->kind==TG_TREEVIEW&&tg_tree_resize_hit(u,g,x,y)>=0)) return 32644;
    int sizegrip=g&&g->kind==TG_SIZEGRIP;
    while(g&&!g->cursor_name[0]) g=tg_ui_get(u,g->parent);
    if(g) {
        const char *name=g->cursor_name;
        if(!strcmp(name,"none")) return 0;
        if(!strcmp(name,"fleur")||!strcmp(name,"size_all")||!strcmp(name,"move")) return 32646;
        if(!strcmp(name,"hand2")||!strcmp(name,"hand1")||!strcmp(name,"hand")) return 32649;
        if(!strcmp(name,"xterm")||!strcmp(name,"ibeam")) return 32513;
        if(!strcmp(name,"cross")||!strcmp(name,"crosshair")) return 32515;
        if(!strcmp(name,"watch")||!strcmp(name,"wait")) return 32514;
        if(!strcmp(name,"sb_h_double_arrow")||!strcmp(name,"size_we")) return 32644;
        if(!strcmp(name,"sb_v_double_arrow")||!strcmp(name,"size_ns")) return 32645;
        if(!strcmp(name,"size_nw_se")||!strcmp(name,"bottom_right_corner")||!strcmp(name,"top_left_corner")) return 32642;
        if(!strcmp(name,"size_ne_sw")||!strcmp(name,"bottom_left_corner")||!strcmp(name,"top_right_corner")) return 32643;
        if(!strcmp(name,"no")||!strcmp(name,"not_allowed")) return 32648;
    } else if(sizegrip) return 32642;
    return 32512;
}
#endif
