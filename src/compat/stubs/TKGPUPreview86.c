/* Restricted test provider. Never registered with Tcl_PkgProvideEx. */
#define STATIC_BUILD
#include <tk.h>
#include <stddef.h>
#include <string.h>
#if TCL_MAJOR_VERSION != 8 || TCL_MINOR_VERSION != 6 || TK_MAJOR_VERSION != 8 || TK_MINOR_VERSION != 6
#error Requires Tcl/Tk 8.6 headers
#endif
#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT __attribute__((visibility("default")))
#endif
static const TclStubs core;
static const TkStubs gui;
static const char *require86(Tcl_Interp *i,const char *name,const char *version,int exact,void *result){
    (void)exact;
    if(!i||!name||!version||strcmp(version,"8.6"))return NULL;
    const void *table=NULL;
    if(!strcmp(name,"Tcl"))table=&core;
    else if(!strcmp(name,"Tk"))table=&gui;
    else return NULL;
    if(result)memcpy(result,&table,sizeof table);
    return "8.6";
}
static const TclStubs core={
    .tcl_PkgRequireEx=require86,
    .magic=TCL_STUB_MAGIC,
#ifdef _WIN32
#define TG_SLOT(index,name) .tcl_##name=Tcl_##name,
#include "TKGPUWinSlots86.inc"
#undef TG_SLOT
#else
    .tcl_CreateInterp=Tcl_CreateInterp,
    .tcl_DeleteInterp=Tcl_DeleteInterp,
    .tcl_Init=Tcl_Init,
    .tcl_Eval=Tcl_Eval,
    .tcl_GetStringResult=Tcl_GetStringResult,
    .tcl_ResetResult=Tcl_ResetResult,
    .tcl_Alloc=Tcl_Alloc,
    .tcl_Free=Tcl_Free,
    .tcl_NewObj=Tcl_NewObj,
    .tcl_NewStringObj=Tcl_NewStringObj,
    .tcl_GetStringFromObj=Tcl_GetStringFromObj,
    .tcl_GetString=Tcl_GetString,
    .tcl_NewIntObj=Tcl_NewIntObj,
    .tcl_GetIntFromObj=Tcl_GetIntFromObj,
    .tcl_NewDoubleObj=Tcl_NewDoubleObj,
    .tcl_GetDoubleFromObj=Tcl_GetDoubleFromObj,
    .tcl_NewWideIntObj=Tcl_NewWideIntObj,
    .tcl_GetWideIntFromObj=Tcl_GetWideIntFromObj,
    .tcl_NewBooleanObj=Tcl_NewBooleanObj,
    .tcl_GetBooleanFromObj=Tcl_GetBooleanFromObj,
    .tcl_NewByteArrayObj=Tcl_NewByteArrayObj,
    .tcl_GetByteArrayFromObj=Tcl_GetByteArrayFromObj,
    .tcl_GetObjResult=Tcl_GetObjResult,
    .tcl_SetObjResult=Tcl_SetObjResult,
    .tcl_NewListObj=Tcl_NewListObj,
    .tcl_ListObjLength=Tcl_ListObjLength,
    .tcl_ListObjIndex=Tcl_ListObjIndex,
    .tcl_ListObjAppendElement=Tcl_ListObjAppendElement,
    .tcl_DuplicateObj=Tcl_DuplicateObj,
    .tcl_GetVersion=Tcl_GetVersion,
    .tcl_EvalObjv=Tcl_EvalObjv,
    .tcl_GetVar2Ex=Tcl_GetVar2Ex,
    .tcl_SetVar2Ex=Tcl_SetVar2Ex,
#endif
    .tclFreeObj=TclFreeObj,
};
static const TkStubs gui={
    .magic=TCL_STUB_MAGIC,
    .tk_GetAnchor=Tk_GetAnchor,
    .tk_NameOfAnchor=Tk_NameOfAnchor,
    .tk_GetAnchorFromObj=Tk_GetAnchorFromObj,
    .tk_GetJustify=Tk_GetJustify,
    .tk_NameOfJustify=Tk_NameOfJustify,
    .tk_GetJustifyFromObj=Tk_GetJustifyFromObj,
    .tk_GetRelief=Tk_GetRelief,
    .tk_NameOfRelief=Tk_NameOfRelief,
    .tk_GetReliefFromObj=Tk_GetReliefFromObj,
    .tk_GetCapStyle=Tk_GetCapStyle,
    .tk_NameOfCapStyle=Tk_NameOfCapStyle,
    .tk_GetJoinStyle=Tk_GetJoinStyle,
    .tk_NameOfJoinStyle=Tk_NameOfJoinStyle,
    .tk_GetScrollInfo=Tk_GetScrollInfo,
    .tk_GetScrollInfoObj=Tk_GetScrollInfoObj,
    .tk_Init=Tk_Init,
    .tk_MainWindow=Tk_MainWindow,
    .tk_GetNumMainWindows=Tk_GetNumMainWindows,
    .tk_FindPhoto=Tk_FindPhoto,
    .tk_PhotoGetImage=Tk_PhotoGetImage,
    .tk_PhotoPutBlock=Tk_PhotoPutBlock,
    .tk_PhotoBlank=Tk_PhotoBlank,
    .tk_PhotoGetSize=Tk_PhotoGetSize,
    .tk_PhotoExpand=Tk_PhotoExpand,
    .tk_PhotoSetSize=Tk_PhotoSetSize,
};
EXPORT const void *TKGPU_Preview86(const char *name,size_t size,const unsigned *slots,size_t count) {
    if(!name||!slots||!count||count>sizeof(core)/sizeof(void *)) return NULL;
    if(!strcmp(name,"TclStubs")&&size==sizeof(core)) {
        for(size_t i=0;i<count;i++) switch(slots[i]) {
            case 1: break; /* tcl_PkgRequireEx */
#ifdef _WIN32
#define TG_SLOT(index,name) case index: break;
#include "TKGPUWinSlots86.inc"
#undef TG_SLOT
#else
            case 94: /* tcl_CreateInterp */ break;
            case 110: /* tcl_DeleteInterp */ break;
            case 180: /* tcl_Init */ break;
            case 129: /* tcl_Eval */ break;
            case 174: /* tcl_GetStringResult */ break;
            case 217: /* tcl_ResetResult */ break;
            case 3: /* tcl_Alloc */ break;
            case 4: /* tcl_Free */ break;
            case 55: /* tcl_NewObj */ break;
            case 56: /* tcl_NewStringObj */ break;
            case 41: /* tcl_GetStringFromObj */ break;
            case 340: /* tcl_GetString */ break;
            case 52: /* tcl_NewIntObj */ break;
            case 38: /* tcl_GetIntFromObj */ break;
            case 51: /* tcl_NewDoubleObj */ break;
            case 35: /* tcl_GetDoubleFromObj */ break;
            case 488: /* tcl_NewWideIntObj */ break;
            case 487: /* tcl_GetWideIntFromObj */ break;
            case 49: /* tcl_NewBooleanObj */ break;
            case 32: /* tcl_GetBooleanFromObj */ break;
            case 50: /* tcl_NewByteArrayObj */ break;
            case 33: /* tcl_GetByteArrayFromObj */ break;
            case 166: /* tcl_GetObjResult */ break;
            case 235: /* tcl_SetObjResult */ break;
            case 53: /* tcl_NewListObj */ break;
            case 47: /* tcl_ListObjLength */ break;
            case 46: /* tcl_ListObjIndex */ break;
            case 44: /* tcl_ListObjAppendElement */ break;
            case 29: /* tcl_DuplicateObj */ break;
            case 279: /* tcl_GetVersion */ break;
            case 292: /* tcl_EvalObjv */ break;
            case 306: /* tcl_GetVar2Ex */ break;
            case 317: /* tcl_SetVar2Ex */ break;
#endif
            case 30: /* tclFreeObj */ break;
            default: return NULL;
        }
        return &core;
    }
    if(!strcmp(name,"TkStubs")&&size==sizeof(gui)&&count<=25) {
        for(size_t i=0;i<count;i++) switch(slots[i]) {
            case 82: /* tk_GetAnchor */ break;
            case 131: /* tk_NameOfAnchor */ break;
            case 200: /* tk_GetAnchorFromObj */ break;
            case 101: /* tk_GetJustify */ break;
            case 139: /* tk_NameOfJustify */ break;
            case 206: /* tk_GetJustifyFromObj */ break;
            case 106: /* tk_GetRelief */ break;
            case 140: /* tk_NameOfRelief */ break;
            case 209: /* tk_GetReliefFromObj */ break;
            case 87: /* tk_GetCapStyle */ break;
            case 133: /* tk_NameOfCapStyle */ break;
            case 100: /* tk_GetJoinStyle */ break;
            case 138: /* tk_NameOfJoinStyle */ break;
            case 108: case 210: break;
            case 118: /* tk_Init */ break;
            case 122: /* tk_MainWindow */ break;
            case 102: /* tk_GetNumMainWindows */ break;
            case 64: /* tk_FindPhoto */ break;
            case 146: /* tk_PhotoGetImage */ break;
            case 266: /* tk_PhotoPutBlock */ break;
            case 147: /* tk_PhotoBlank */ break;
            case 149: /* tk_PhotoGetSize */ break;
            case 265: /* tk_PhotoExpand */ break;
            case 268: /* tk_PhotoSetSize */ break;
            default: return NULL;
        }
        return &gui;
    }
    return NULL;
}
