#include "TKGPUCompat.H"
#include <string.h>

typedef struct { const char *name; int value; } Option86;
static int parse86(Tcl_Interp *i,const char *text,int *out,
                   const Option86 *options,const char *kind,const char *choices) {
    if(!text||!out) return 1;
    size_t n=strlen(text);
    if(n) for(const Option86 *o=options;o->name;o++) {
        if(!strncmp(text,o->name,n)&&!(n==1&&o->name[0]=='g')) { *out=o->value; return 0; }
    }
    if(i) {
        Tcl_ResetResult(i);
        Tcl_AppendResult(i,"bad ",kind," \"",text,"\": must be ",choices,(char *)NULL);
    }
    return 1;
}
static const Option86 optsAnchor[]={{"n",0},{"ne",1},{"e",2},{"s",4},{"se",3},{"sw",5},{"w",6},{"nw",7},{"center",8},{NULL,0}};
int Tk_GetAnchor(Tcl_Interp *i,const char *s,int *out) {
    return parse86(i,s,out,optsAnchor,"anchor position","n, ne, e, se, s, sw, w, nw, or center");
}
const char * Tk_NameOfAnchor(int value) {
    for(const Option86 *o=optsAnchor;o->name;o++) if(o->value==value) return o->name;
    return "unknown anchor position";
}
int Tk_GetAnchorFromObj(Tcl_Interp *i,Tcl_Obj *o,int *out) {
    return o?Tk_GetAnchor(i,Tcl_GetString(o),out):1;
}
static const Option86 optsJustify[]={{"left",0},{"right",1},{"center",2},{NULL,0}};
int Tk_GetJustify(Tcl_Interp *i,const char *s,int *out) {
    return parse86(i,s,out,optsJustify,"justification","left, right, or center");
}
const char * Tk_NameOfJustify(int value) {
    for(const Option86 *o=optsJustify;o->name;o++) if(o->value==value) return o->name;
    return "unknown justification style";
}
int Tk_GetJustifyFromObj(Tcl_Interp *i,Tcl_Obj *o,int *out) {
    return o?Tk_GetJustify(i,Tcl_GetString(o),out):1;
}
static const Option86 optsRelief[]={{"flat",0},{"groove",1},{"ridge",3},{"raised",2},{"solid",4},{"sunken",5},{NULL,0}};
int Tk_GetRelief(Tcl_Interp *i,const char *s,int *out) {
    return parse86(i,s,out,optsRelief,"relief","flat, groove, raised, ridge, solid, or sunken");
}
const char * Tk_NameOfRelief(int value) {
    if(value==-1) return "";
    for(const Option86 *o=optsRelief;o->name;o++) if(o->value==value) return o->name;
    return "unknown relief";
}
int Tk_GetReliefFromObj(Tcl_Interp *i,Tcl_Obj *o,int *out) {
    return o?Tk_GetRelief(i,Tcl_GetString(o),out):1;
}
static const Option86 optsCapStyle[]={{"butt",1},{"projecting",3},{"round",2},{NULL,0}};
int Tk_GetCapStyle(Tcl_Interp *i,const char *s,int *out) {
    return parse86(i,s,out,optsCapStyle,"cap style","butt, projecting, or round");
}
const char * Tk_NameOfCapStyle(int value) {
    for(const Option86 *o=optsCapStyle;o->name;o++) if(o->value==value) return o->name;
    return "unknown cap style";
}
static const Option86 optsJoinStyle[]={{"bevel",2},{"miter",0},{"round",1},{NULL,0}};
int Tk_GetJoinStyle(Tcl_Interp *i,const char *s,int *out) {
    return parse86(i,s,out,optsJoinStyle,"join style","bevel, miter, or round");
}
const char * Tk_NameOfJoinStyle(int value) {
    for(const Option86 *o=optsJoinStyle;o->name;o++) if(o->value==value) return o->name;
    return "unknown join style";
}

static int prefix86(const char *s,const char *word) {
    return *s&&!strncmp(s,word,strlen(s));
}
int Tk_GetScrollInfo(Tcl_Interp *i,int n,const char **a,double *fraction,int *steps) {
    if(!i||!a||n<3||!steps||!fraction) return 4;
    for(int j=0;j<n&&j<5;j++) if(!a[j]) return 4;
    int move=prefix86(a[2],"moveto");
    if(!move&&!prefix86(a[2],"scroll")) {
        Tcl_ResetResult(i);
        Tcl_AppendResult(i,"unknown option \"",a[2],"\": must be moveto or scroll",(char *)NULL);
        return 4;
    }
    if(n!=(move?4:5)){
        Tcl_ResetResult(i);
        Tcl_AppendResult(i,"wrong # args: should be \"",a[0]," ",a[1],
            move?" moveto fraction\"":" scroll number units|pages\"",(char *)NULL);
        return 4;
    }
    if(move) {
        double value;
        if(!Tcl_GetDouble(i,a[3],&value)){ *fraction=value; return 1; }
    } else {
        int value;
        if(!Tcl_GetInt(i,a[3],&value)){
            *steps=value;
            if(prefix86(a[4],"units")) return 3;
            if(prefix86(a[4],"pages")) return 2;
            Tcl_ResetResult(i);
            Tcl_AppendResult(i,"bad argument \"",a[4],"\": must be units or pages",(char *)NULL);
            return 4;
        }
    }
    Tcl_ResetResult(i);
    Tcl_AppendResult(i,move?"expected floating-point number":"expected integer",
        " but got \"",a[3],"\"",(char *)NULL);
    return 4;
}
int Tk_GetScrollInfoObj(Tcl_Interp *i,int n,Tcl_Obj *const *v,double *fraction,int *steps) {
    const char *a[5]={0};
    if(!v) return 4;
    for(int j=0;j<n&&j<5;j++){
        if(!v[j]) return 4;
        a[j]=Tcl_GetString(v[j]);
    }
    return Tk_GetScrollInfo(i,n,a,fraction,steps);
}
