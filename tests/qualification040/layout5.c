#include <stdio.h>
#include <stddef.h>
#ifdef STOCK
#define STATIC_BUILD
#include <tk.h>
#else
#include "TKGPUCompat.H"
#endif
#define SIZE(T) printf(#T " %zu %zu\n",sizeof(T),_Alignof(T))
#define FIELD(T,F) printf(#T "." #F " %zu %zu\n",offsetof(T,F),sizeof(((T*)0)->F))
int main(void){
 SIZE(Tcl_DString); SIZE(Tcl_CmdInfo); SIZE(Tcl_DictSearch);
 SIZE(Tcl_RegExpInfo); SIZE(Tcl_RegExpIndices); SIZE(Tcl_Value);
 SIZE(Tcl_Event); SIZE(Tcl_Time); SIZE(Tcl_Namespace); SIZE(Tcl_Config);
 SIZE(Tcl_EncodingType); SIZE(Tcl_NotifierProcs); SIZE(Tcl_ObjType); SIZE(Tk_PhotoImageBlock);
 FIELD(Tcl_DString,string); FIELD(Tcl_DString,length); FIELD(Tcl_DString,spaceAvl); FIELD(Tcl_DString,staticSpace);
 FIELD(Tcl_CmdInfo,objProc); FIELD(Tcl_CmdInfo,clientData); FIELD(Tcl_CmdInfo,deleteProc);
 FIELD(Tcl_DictSearch,epoch); FIELD(Tcl_DictSearch,dictionaryPtr);
 FIELD(Tcl_RegExpInfo,matches); FIELD(Tcl_RegExpInfo,extendStart);
 FIELD(Tcl_Value,intValue); FIELD(Tcl_Value,doubleValue); FIELD(Tcl_Value,wideValue);
 FIELD(Tcl_Event,proc); FIELD(Tcl_Event,nextPtr);
 FIELD(Tcl_Time,sec); FIELD(Tcl_Time,usec);
 FIELD(Tcl_Namespace,parentPtr); FIELD(Tcl_Namespace,deleteProc);
 FIELD(Tcl_EncodingType,clientData); FIELD(Tcl_EncodingType,nullSize);
 FIELD(Tcl_ObjType,freeIntRepProc); FIELD(Tcl_ObjType,setFromAnyProc);
 FIELD(Tk_PhotoImageBlock,pixelPtr); FIELD(Tk_PhotoImageBlock,width); FIELD(Tk_PhotoImageBlock,height);
 FIELD(Tk_PhotoImageBlock,pitch); FIELD(Tk_PhotoImageBlock,pixelSize); FIELD(Tk_PhotoImageBlock,offset);
 return 0;
}
