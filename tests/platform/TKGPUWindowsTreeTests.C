#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "TKGPUCompat.H"
#include "../../src/platform/window/win32/TKGPUWinCursor.H"
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FAIL %d: %s (%s)\n",__LINE__,#x,Tcl_GetStringResult(i)); return 1; } } while(0)
int main(void) {
    SetEnvironmentVariableA("TKGPU_PROBE","1");
    Tcl_Interp *i=Tcl_CreateInterp(); CHECK(i);
    CHECK(Tcl_Init(i)==0&&Tk_Init(i)==0);
    CHECK(Tcl_Eval(i,"wm geometry . 400x300+20+20; ttk::treeview .tree -columns {model other} -show headings; place .tree -x 20 -y 20 -width 240 -height 200; .tree column model -width 100 -stretch 0; .tree column other -width 100 -stretch 0; .tree insert {} end -id row -values {Controller Other}; bind .tree <Double-1> {set chosen [.tree selection]}; update")==0);
    CHECK(Tcl_Eval(i,"winfo id .")==0);
    HWND hwnd=(HWND)(UINT_PTR)strtoull(Tcl_GetStringResult(i),NULL,0); CHECK(hwnd);
    CHECK(Tcl_Eval(i,".tree bbox row")==0);
    int x,y,width,height; CHECK(sscanf(Tcl_GetStringResult(i),"%d %d %d %d",&x,&y,&width,&height)==4);
    LPARAM row=MAKELPARAM(20+x+8,20+y+height/2);
    for(int k=0;k<2;k++) {
        SendMessageA(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,row);
        SendMessageA(hwnd,WM_LBUTTONUP,0,row);
        CHECK(Tcl_Eval(i,"update")==0);
    }
    CHECK(Tcl_Eval(i,"set chosen")==0&&!strcmp(Tcl_GetStringResult(i),"row"));
    tg_ui *ui=tg_interp_ui(i);
    CHECK(tg_win_cursor_resource(ui,120,25)==32644);
    CHECK(tg_win_cursor_resource(ui,350,250)==32512);
    CHECK(Tcl_Eval(i,".tree configure -cursor hand2")==0);
    CHECK(tg_win_cursor_resource(ui,20+x+8,20+y+height/2)==32649);
    CHECK(tg_win_cursor_resource(ui,120,25)==32644);
    CHECK(Tcl_Eval(i,".tree configure -cursor none")==0);
    CHECK(tg_win_cursor_resource(ui,20+x+8,20+y+height/2)==0);
    CHECK(Tcl_Eval(i,".tree configure -cursor {}; .tree state disabled")==0);
    CHECK(tg_win_cursor_resource(ui,120,25)==32512);
    CHECK(Tcl_Eval(i,".tree state !disabled")==0);
    SendMessageA(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(120,25));
    CHECK(Tcl_Eval(i,"update")==0);
    CHECK(tg_win_cursor_resource(ui,350,250)==32644);
    SendMessageA(hwnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(150,25));
    SendMessageA(hwnd,WM_LBUTTONUP,0,MAKELPARAM(150,25));
    CHECK(Tcl_Eval(i,"update; .tree column model -width")==0);
    CHECK(!strcmp(Tcl_GetStringResult(i),"130"));
    CHECK(Tcl_Eval(i,"destroy .; update")==0);
    Tcl_DeleteInterp(i);
    puts("PASS: native double click, deterministic cursor selection and column dragging"); return 0;
}
