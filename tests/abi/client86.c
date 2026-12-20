#define USE_TCL_STUBS
#define USE_TK_STUBS
#include <tk.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
extern int TKGPU_Attach86(Tcl_Interp *,size_t,const unsigned *,size_t,size_t,const unsigned *,size_t);
extern const void *TKGPU_Preview86(const char *,size_t,const unsigned *,size_t);
#define CHECK(x) do { if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;} } while(0)
int main(void) {
    unsigned core[]={1,94,110,180,129,174,217,3,4,55,56,41,340,52,38,51,35,488,487,49,32,50,33,166,235,53,47,46,44,29,279,292,306,317,30},gui[]={108,210,82,131,200,101,139,206,106,140,209,87,133,100,138,118,122,102,64,146,266,147,149,265,268},bad[]={999};
    CHECK(!TKGPU_Preview86("TkStubs",sizeof(TkStubs),bad,1));
    CHECK(!TKGPU_Preview86("TclStubs",1,core,1));
    const TclStubs *expected=TKGPU_Preview86("TclStubs",sizeof(TclStubs),core,sizeof core/sizeof *core);
    const TkStubs *expectedTk=TKGPU_Preview86("TkStubs",sizeof(TkStubs),gui,sizeof gui/sizeof *gui);
    CHECK(expected&&expectedTk);
#ifdef _WIN32
    static const unsigned all[]={
        1,30,
#define TG_SLOT(index,name) index,
#include "../../src/compat/stubs/TKGPUWinSlots86.inc"
#undef TG_SLOT
    };
    CHECK(TKGPU_Preview86("TclStubs",sizeof(TclStubs),all,sizeof all/sizeof *all)==expected);
#define TG_SLOT(index,name) CHECK(expected->tcl_##name && offsetof(TclStubs,tcl_##name)==offsetof(TclStubs,tcl_PkgProvideEx)+(index)*sizeof(void *));
#include "../../src/compat/stubs/TKGPUWinSlots86.inc"
#undef TG_SLOT
    fprintf(stdout,"Checked %zu Tcl slots\n",sizeof all/sizeof *all);
#endif
    Tcl_Interp *i=expected->tcl_CreateInterp();
    CHECK(i);
    CHECK(TKGPU_Attach86(i,sizeof(TclStubs),core,sizeof core/sizeof *core,sizeof(TkStubs),bad,1)==TCL_ERROR);
    CHECK(!TKGPU_Attach86(i,sizeof(TclStubs),core,sizeof core/sizeof *core,sizeof(TkStubs),gui,sizeof gui/sizeof *gui));
    CHECK(!Tcl_InitStubs(i,"9.0",0));
    CHECK(Tcl_InitStubs(i,"8.6",1));
    CHECK(!Tk_InitStubs(i,"8.7",0));
    CHECK(Tk_InitStubs(i,"8.6",1));
    CHECK(tclStubsPtr==expected&&tkStubsPtr==expectedTk);
    CHECK(offsetof(TclStubs,tcl_PkgRequireEx)==offsetof(TclStubs,tcl_PkgProvideEx)+sizeof(void *));
    CHECK(tclStubsPtr->magic==TCL_STUB_MAGIC&&tkStubsPtr->magic==TCL_STUB_MAGIC);
    CHECK(offsetof(TkStubs,tk_PhotoPutBlock)==offsetof(TkStubs,tk_MainLoop)+266*sizeof(void *));
    CHECK(offsetof(TclStubs,tcl_CreateInterp)==offsetof(TclStubs,tcl_PkgProvideEx)+94*sizeof(void *));
    CHECK(tclStubsPtr->tcl_CreateInterp!=NULL);
    CHECK(offsetof(TclStubs,tcl_DeleteInterp)==offsetof(TclStubs,tcl_PkgProvideEx)+110*sizeof(void *));
    CHECK(tclStubsPtr->tcl_DeleteInterp!=NULL);
    CHECK(offsetof(TclStubs,tcl_Init)==offsetof(TclStubs,tcl_PkgProvideEx)+180*sizeof(void *));
    CHECK(tclStubsPtr->tcl_Init!=NULL);
    CHECK(offsetof(TclStubs,tcl_Eval)==offsetof(TclStubs,tcl_PkgProvideEx)+129*sizeof(void *));
    CHECK(tclStubsPtr->tcl_Eval!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetStringResult)==offsetof(TclStubs,tcl_PkgProvideEx)+174*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetStringResult!=NULL);
    CHECK(offsetof(TclStubs,tcl_ResetResult)==offsetof(TclStubs,tcl_PkgProvideEx)+217*sizeof(void *));
    CHECK(tclStubsPtr->tcl_ResetResult!=NULL);
    CHECK(offsetof(TclStubs,tcl_Alloc)==offsetof(TclStubs,tcl_PkgProvideEx)+3*sizeof(void *));
    CHECK(tclStubsPtr->tcl_Alloc!=NULL);
    CHECK(offsetof(TclStubs,tcl_Free)==offsetof(TclStubs,tcl_PkgProvideEx)+4*sizeof(void *));
    CHECK(tclStubsPtr->tcl_Free!=NULL);
    CHECK(offsetof(TclStubs,tcl_NewObj)==offsetof(TclStubs,tcl_PkgProvideEx)+55*sizeof(void *));
    CHECK(tclStubsPtr->tcl_NewObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_NewStringObj)==offsetof(TclStubs,tcl_PkgProvideEx)+56*sizeof(void *));
    CHECK(tclStubsPtr->tcl_NewStringObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetStringFromObj)==offsetof(TclStubs,tcl_PkgProvideEx)+41*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetStringFromObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetString)==offsetof(TclStubs,tcl_PkgProvideEx)+340*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetString!=NULL);
    CHECK(offsetof(TclStubs,tcl_NewIntObj)==offsetof(TclStubs,tcl_PkgProvideEx)+52*sizeof(void *));
    CHECK(tclStubsPtr->tcl_NewIntObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetIntFromObj)==offsetof(TclStubs,tcl_PkgProvideEx)+38*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetIntFromObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_NewDoubleObj)==offsetof(TclStubs,tcl_PkgProvideEx)+51*sizeof(void *));
    CHECK(tclStubsPtr->tcl_NewDoubleObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetDoubleFromObj)==offsetof(TclStubs,tcl_PkgProvideEx)+35*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetDoubleFromObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_NewWideIntObj)==offsetof(TclStubs,tcl_PkgProvideEx)+488*sizeof(void *));
    CHECK(tclStubsPtr->tcl_NewWideIntObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetWideIntFromObj)==offsetof(TclStubs,tcl_PkgProvideEx)+487*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetWideIntFromObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_NewBooleanObj)==offsetof(TclStubs,tcl_PkgProvideEx)+49*sizeof(void *));
    CHECK(tclStubsPtr->tcl_NewBooleanObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetBooleanFromObj)==offsetof(TclStubs,tcl_PkgProvideEx)+32*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetBooleanFromObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_NewByteArrayObj)==offsetof(TclStubs,tcl_PkgProvideEx)+50*sizeof(void *));
    CHECK(tclStubsPtr->tcl_NewByteArrayObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetByteArrayFromObj)==offsetof(TclStubs,tcl_PkgProvideEx)+33*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetByteArrayFromObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetObjResult)==offsetof(TclStubs,tcl_PkgProvideEx)+166*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetObjResult!=NULL);
    CHECK(offsetof(TclStubs,tcl_SetObjResult)==offsetof(TclStubs,tcl_PkgProvideEx)+235*sizeof(void *));
    CHECK(tclStubsPtr->tcl_SetObjResult!=NULL);
    CHECK(offsetof(TclStubs,tcl_NewListObj)==offsetof(TclStubs,tcl_PkgProvideEx)+53*sizeof(void *));
    CHECK(tclStubsPtr->tcl_NewListObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_ListObjLength)==offsetof(TclStubs,tcl_PkgProvideEx)+47*sizeof(void *));
    CHECK(tclStubsPtr->tcl_ListObjLength!=NULL);
    CHECK(offsetof(TclStubs,tcl_ListObjIndex)==offsetof(TclStubs,tcl_PkgProvideEx)+46*sizeof(void *));
    CHECK(tclStubsPtr->tcl_ListObjIndex!=NULL);
    CHECK(offsetof(TclStubs,tcl_ListObjAppendElement)==offsetof(TclStubs,tcl_PkgProvideEx)+44*sizeof(void *));
    CHECK(tclStubsPtr->tcl_ListObjAppendElement!=NULL);
    CHECK(offsetof(TclStubs,tcl_DuplicateObj)==offsetof(TclStubs,tcl_PkgProvideEx)+29*sizeof(void *));
    CHECK(tclStubsPtr->tcl_DuplicateObj!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetVersion)==offsetof(TclStubs,tcl_PkgProvideEx)+279*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetVersion!=NULL);
    CHECK(offsetof(TclStubs,tcl_EvalObjv)==offsetof(TclStubs,tcl_PkgProvideEx)+292*sizeof(void *));
    CHECK(tclStubsPtr->tcl_EvalObjv!=NULL);
    CHECK(offsetof(TclStubs,tcl_GetVar2Ex)==offsetof(TclStubs,tcl_PkgProvideEx)+306*sizeof(void *));
    CHECK(tclStubsPtr->tcl_GetVar2Ex!=NULL);
    CHECK(offsetof(TclStubs,tcl_SetVar2Ex)==offsetof(TclStubs,tcl_PkgProvideEx)+317*sizeof(void *));
    CHECK(tclStubsPtr->tcl_SetVar2Ex!=NULL);
    CHECK(offsetof(TclStubs,tclFreeObj)==offsetof(TclStubs,tcl_PkgProvideEx)+30*sizeof(void *));
    CHECK(tclStubsPtr->tclFreeObj!=NULL);
    CHECK(offsetof(TkStubs,tk_Init)==offsetof(TkStubs,tk_MainLoop)+118*sizeof(void *));
    CHECK(tkStubsPtr->tk_Init!=NULL);
    CHECK(offsetof(TkStubs,tk_MainWindow)==offsetof(TkStubs,tk_MainLoop)+122*sizeof(void *));
    CHECK(tkStubsPtr->tk_MainWindow!=NULL);
    CHECK(offsetof(TkStubs,tk_GetNumMainWindows)==offsetof(TkStubs,tk_MainLoop)+102*sizeof(void *));
    CHECK(tkStubsPtr->tk_GetNumMainWindows!=NULL);
    CHECK(offsetof(TkStubs,tk_FindPhoto)==offsetof(TkStubs,tk_MainLoop)+64*sizeof(void *));
    CHECK(tkStubsPtr->tk_FindPhoto!=NULL);
    CHECK(offsetof(TkStubs,tk_PhotoGetImage)==offsetof(TkStubs,tk_MainLoop)+146*sizeof(void *));
    CHECK(tkStubsPtr->tk_PhotoGetImage!=NULL);
    CHECK(offsetof(TkStubs,tk_PhotoPutBlock)==offsetof(TkStubs,tk_MainLoop)+266*sizeof(void *));
    CHECK(tkStubsPtr->tk_PhotoPutBlock!=NULL);
    CHECK(offsetof(TkStubs,tk_PhotoBlank)==offsetof(TkStubs,tk_MainLoop)+147*sizeof(void *));
    CHECK(tkStubsPtr->tk_PhotoBlank!=NULL);
    CHECK(offsetof(TkStubs,tk_PhotoGetSize)==offsetof(TkStubs,tk_MainLoop)+149*sizeof(void *));
    CHECK(tkStubsPtr->tk_PhotoGetSize!=NULL);
    CHECK(offsetof(TkStubs,tk_PhotoExpand)==offsetof(TkStubs,tk_MainLoop)+265*sizeof(void *));
    CHECK(tkStubsPtr->tk_PhotoExpand!=NULL);
    CHECK(offsetof(TkStubs,tk_PhotoSetSize)==offsetof(TkStubs,tk_MainLoop)+268*sizeof(void *));
    CHECK(tkStubsPtr->tk_PhotoSetSize!=NULL);

    CHECK(i&&Tcl_Init(i)==TCL_OK);
    CHECK(expectedTk->tk_GetAnchor&&offsetof(TkStubs,tk_GetAnchor)==offsetof(TkStubs,tk_MainLoop)+82*sizeof(void *));
    CHECK(expectedTk->tk_NameOfAnchor&&offsetof(TkStubs,tk_NameOfAnchor)==offsetof(TkStubs,tk_MainLoop)+131*sizeof(void *));
    CHECK(expectedTk->tk_GetAnchorFromObj&&offsetof(TkStubs,tk_GetAnchorFromObj)==offsetof(TkStubs,tk_MainLoop)+200*sizeof(void *));
    CHECK(expectedTk->tk_GetJustify&&offsetof(TkStubs,tk_GetJustify)==offsetof(TkStubs,tk_MainLoop)+101*sizeof(void *));
    CHECK(expectedTk->tk_NameOfJustify&&offsetof(TkStubs,tk_NameOfJustify)==offsetof(TkStubs,tk_MainLoop)+139*sizeof(void *));
    CHECK(expectedTk->tk_GetJustifyFromObj&&offsetof(TkStubs,tk_GetJustifyFromObj)==offsetof(TkStubs,tk_MainLoop)+206*sizeof(void *));
    CHECK(expectedTk->tk_GetRelief&&offsetof(TkStubs,tk_GetRelief)==offsetof(TkStubs,tk_MainLoop)+106*sizeof(void *));
    CHECK(expectedTk->tk_NameOfRelief&&offsetof(TkStubs,tk_NameOfRelief)==offsetof(TkStubs,tk_MainLoop)+140*sizeof(void *));
    CHECK(expectedTk->tk_GetReliefFromObj&&offsetof(TkStubs,tk_GetReliefFromObj)==offsetof(TkStubs,tk_MainLoop)+209*sizeof(void *));
    CHECK(expectedTk->tk_GetCapStyle&&offsetof(TkStubs,tk_GetCapStyle)==offsetof(TkStubs,tk_MainLoop)+87*sizeof(void *));
    CHECK(expectedTk->tk_NameOfCapStyle&&offsetof(TkStubs,tk_NameOfCapStyle)==offsetof(TkStubs,tk_MainLoop)+133*sizeof(void *));
    CHECK(expectedTk->tk_GetJoinStyle&&offsetof(TkStubs,tk_GetJoinStyle)==offsetof(TkStubs,tk_MainLoop)+100*sizeof(void *));
    CHECK(expectedTk->tk_NameOfJoinStyle&&offsetof(TkStubs,tk_NameOfJoinStyle)==offsetof(TkStubs,tk_MainLoop)+138*sizeof(void *));
    CHECK(offsetof(TkStubs,tk_GetScrollInfo)==offsetof(TkStubs,tk_MainLoop)+108*sizeof(void *));
    CHECK(offsetof(TkStubs,tk_GetScrollInfoObj)==offsetof(TkStubs,tk_MainLoop)+210*sizeof(void *));
    const char *scrollArgs[]={".w","xview","scroll","-2","pages"};
    double fraction=0;
    int steps=0;
    CHECK(Tk_GetScrollInfo(i,5,scrollArgs,&fraction,&steps)==TK_SCROLL_PAGES&&steps==-2);
    Tcl_Obj *scrollObjs[4];
    const char *moveArgs[]={".w","xview","moveto","0.25"};
    for(int j=0;j<4;j++){
        scrollObjs[j]=Tcl_NewStringObj(moveArgs[j],-1);
        Tcl_IncrRefCount(scrollObjs[j]);
    }
    CHECK(Tk_GetScrollInfoObj(i,4,scrollObjs,&fraction,&steps)==TK_SCROLL_MOVETO&&fraction==0.25);
    for(int j=0;j<4;j++) Tcl_DecrRefCount(scrollObjs[j]);
    Tk_Anchor anchor;
    Tk_Justify justify;
    int relief;
    Tcl_Obj *opt=Tcl_NewStringObj("center",-1);
    Tcl_IncrRefCount(opt);
    CHECK(!Tk_GetAnchorFromObj(i,opt,&anchor)&&anchor==TK_ANCHOR_CENTER);
    CHECK(!Tk_GetJustifyFromObj(i,opt,&justify)&&justify==TK_JUSTIFY_CENTER);
    Tcl_DecrRefCount(opt);
    opt=Tcl_NewStringObj("raised",-1);
    Tcl_IncrRefCount(opt);
    CHECK(!Tk_GetReliefFromObj(i,opt,&relief)&&relief==TK_RELIEF_RAISED);
    Tcl_DecrRefCount(opt);
#ifdef _WIN32
    Tcl_DString d;
    Tcl_DStringInit(&d);
    CHECK(d.string==d.staticSpace&&d.length==0);
    char data[513]; memset(data,'X',sizeof data);
    Tcl_DStringAppend(&d,data,sizeof data);
    CHECK(d.length==513&&d.string!=d.staticSpace&&d.string[513]==0);
    Tcl_DStringSetLength(&d,2);
    CHECK(!strcmp(d.string,"XX"));
    Tcl_DStringFree(&d);
    CHECK(d.string==d.staticSpace&&d.length==0);
#endif
    int major,minor,patch,release,iv,len;
    Tcl_GetVersion(&major,&minor,&patch,&release);
    CHECK(major==8&&minor==6);
    char *mem=Tcl_Alloc(32);
    CHECK(mem); memset(mem,7,32); Tcl_Free(mem);
    Tcl_Obj *empty=Tcl_NewObj();
    Tcl_IncrRefCount(empty);
    CHECK(!strcmp(Tcl_GetString(empty),""));
    Tcl_DecrRefCount(empty);
    Tcl_Obj *nums[]={Tcl_NewIntObj(-42),Tcl_NewBooleanObj(1),
                     Tcl_NewWideIntObj(((Tcl_WideInt)1<<44)),Tcl_NewDoubleObj(2.5)};
    for(int k=0;k<4;k++) Tcl_IncrRefCount(nums[k]);
    double dv;
    Tcl_WideInt wv;
    CHECK(!Tcl_GetIntFromObj(i,nums[0],&iv)&&iv==-42);
    CHECK(!Tcl_GetBooleanFromObj(i,nums[1],&iv)&&iv==1);
    CHECK(!Tcl_GetWideIntFromObj(i,nums[2],&wv)&&wv==((Tcl_WideInt)1<<44));
    CHECK(!Tcl_GetDoubleFromObj(i,nums[3],&dv)&&dv==2.5);
    Tcl_Obj *copy=Tcl_DuplicateObj(nums[0]);
    Tcl_IncrRefCount(copy);
    Tcl_SetObjResult(i,copy);
    CHECK(!strcmp(Tcl_GetString(Tcl_GetObjResult(i)),"-42"));
    Tcl_ResetResult(i);
    CHECK(!strcmp(Tcl_GetStringResult(i),""));
    Tcl_DecrRefCount(copy);
    unsigned char bytes[]={0,1,255,0};
    Tcl_Obj *binary=Tcl_NewByteArrayObj(bytes,4);
    Tcl_IncrRefCount(binary);
    unsigned char *buf=Tcl_GetByteArrayFromObj(binary,&len);
    CHECK(buf&&len==4&&!memcmp(bytes,buf,4));
    Tcl_DecrRefCount(binary);
    CHECK(Tcl_SetVar2Ex(i,"answer",NULL,nums[0],0));
    Tcl_Obj *answer=Tcl_GetVar2Ex(i,"answer",NULL,0);
    CHECK(answer&&!strcmp(Tcl_GetString(answer),"-42"));
    Tcl_Obj *args[]={Tcl_NewStringObj("set",-1),Tcl_NewStringObj("answer",-1)};
    for(int k=0;k<2;k++) Tcl_IncrRefCount(args[k]);
    CHECK(!Tcl_EvalObjv(i,2,args,0)&&!strcmp(Tcl_GetStringResult(i),"-42"));
    for(int k=0;k<2;k++) Tcl_DecrRefCount(args[k]);
    Tcl_Obj *list=Tcl_NewListObj(0,NULL);
    Tcl_IncrRefCount(list);
    CHECK(!Tcl_ListObjAppendElement(i,list,nums[0]));
    CHECK(!Tcl_ListObjLength(i,list,&len)&&len==1);
    Tcl_DecrRefCount(list);
    for(int k=0;k<4;k++) Tcl_DecrRefCount(nums[k]);
    CHECK(Tk_GetNumMainWindows()>=0);
    for(int k=0;k<1000;k++){
        Tcl_Obj *o=Tcl_NewStringObj("a\0b",3);
        CHECK(o&&o->refCount==0&&o->length==3);
        Tcl_IncrRefCount(o);
        Tcl_Obj *v=Tcl_NewListObj(1,&o),*item=NULL;
        Tcl_IncrRefCount(v);
        int n=0;
        CHECK(Tcl_ListObjLength(i,v,&n)==0&&n==1);
        CHECK(!Tcl_ListObjIndex(i,v,0,&item)&&item);
        CHECK(!memcmp(Tcl_GetStringFromObj(item,&n),"a\0b",3)&&n==3);
        Tcl_DecrRefCount(v);
        CHECK(o->refCount==1);
        Tcl_DecrRefCount(o);
    }
    if(Tcl_Eval(i,"image create photo pic -width 2 -height 2")){
        fprintf(stderr,"%s\n",Tcl_GetStringResult(i));return 1;
    }
    Tk_PhotoHandle p=Tk_FindPhoto(i,"pic");
    CHECK(p);
    unsigned char rgba[]={7,19,31,255};
    Tk_PhotoImageBlock src={rgba,1,1,4,4,{0,1,2,3}},dst;
    CHECK(!Tk_PhotoPutBlock(i,p,&src,0,0,1,1,TK_PHOTO_COMPOSITE_SET));
    CHECK(!Tk_PhotoExpand(i,p,4,1));
    int w,h;
    Tk_PhotoGetSize(p,&w,&h);
    CHECK(w==4&&h==2);
    CHECK(Tk_PhotoGetImage(p,&dst)&&!memcmp(dst.pixelPtr,rgba,4));
    CHECK(Tk_PhotoSetSize(i,p,-1,1)==TCL_ERROR);
    CHECK(!Tk_PhotoSetSize(i,p,1,1));
    Tk_PhotoBlank(p);
    CHECK(Tk_PhotoGetImage(p,&dst)&&dst.width==1&&dst.height==1&&!dst.pixelPtr[3]);
    Tcl_DeleteInterp(i);
    printf("PASS pointer=%zu TclStubs=%zu TkStubs=%zu Tcl_Obj=%zu Tk_PhotoImageBlock=%zu\n",
           sizeof(void *),sizeof(TclStubs),sizeof(TkStubs),sizeof(Tcl_Obj),sizeof(Tk_PhotoImageBlock));
    return 0;
}
