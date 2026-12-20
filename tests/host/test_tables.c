#include "TKGPUProfile.h"
#include "TKGPUTables.h"
#undef NDEBUG
#include <assert.h>
#include <string.h>
int main(void){
 const TKGPUHostStubs *TKGPUHostApi=TKGPU_QueryTable("TKGPUHostStubs",1,0,sizeof(TKGPUHostStubs));
 assert(TKGPUHostApi && TKGPUHostApi->info.available==1);
 const TKGPUCompatStubs *TKGPUCompatApi=TKGPU_QueryTable("TKGPUCompatStubs",1,0,sizeof(TKGPUCompatStubs));
 assert(TKGPUCompatApi && TKGPUCompatApi->info.available==1);
 const TTKGPUStubs *TTKGPUApi=TKGPU_QueryTable("TTKGPUStubs",1,0,sizeof(TTKGPUStubs));
 assert(TTKGPUApi && TTKGPUApi->info.available==1);
 const TKGPURenderStubs *TKGPURenderApi=TKGPU_QueryTable("TKGPURenderStubs",1,0,sizeof(TKGPURenderStubs));
 assert(TKGPURenderApi && TKGPURenderApi->info.available==1);
 const TKGPUCanvasStubs *TKGPUCanvasApi=TKGPU_QueryTable("TKGPUCanvasStubs",1,0,sizeof(TKGPUCanvasStubs));
 assert(TKGPUCanvasApi && TKGPUCanvasApi->info.available==1);
 const TKGPUPlatformStubs *TKGPUPlatformApi=TKGPU_QueryTable("TKGPUPlatformStubs",1,0,sizeof(TKGPUPlatformStubs));
 assert(TKGPUPlatformApi && TKGPUPlatformApi->info.available==1);
 const TKGPUAnimationStubs *TKGPUAnimationApi=TKGPU_QueryTable("TKGPUAnimationStubs",1,0,sizeof(TKGPUAnimationStubs));
 assert(TKGPUAnimationApi && TKGPUAnimationApi->info.available==1);
 const TKGPUAdaptiveStubs *TKGPUAdaptiveApi=TKGPU_QueryTable("TKGPUAdaptiveStubs",1,0,sizeof(TKGPUAdaptiveStubs));
 assert(TKGPUAdaptiveApi && TKGPUAdaptiveApi->info.available==1);
 const TKGPUFontStubs *TKGPUFontApi=TKGPU_QueryTable("TKGPUFontStubs",1,0,sizeof(TKGPUFontStubs));
 assert(TKGPUFontApi && TKGPUFontApi->info.available==1);
 const TKGPUAccessibilityStubs *TKGPUAccessibilityApi=TKGPU_QueryTable("TKGPUAccessibilityStubs",1,0,sizeof(TKGPUAccessibilityStubs));
 assert(TKGPUAccessibilityApi && TKGPUAccessibilityApi->info.available==1);
 const TKGPUMediaStubs *TKGPUMediaApi=TKGPU_QueryTable("TKGPUMediaStubs",1,0,sizeof(TKGPUMediaStubs));
 assert(TKGPUMediaApi && TKGPUMediaApi->info.available==1);
 const TKGPUWebStubs *TKGPUWebApi=TKGPU_QueryTable("TKGPUWebStubs",1,0,sizeof(TKGPUWebStubs));
 assert(TKGPUWebApi && TKGPUWebApi->info.available==0);
 const TKGPUProfilerStubs *TKGPUProfilerApi=TKGPU_QueryTable("TKGPUProfilerStubs",1,0,sizeof(TKGPUProfilerStubs));
 assert(TKGPUProfilerApi && TKGPUProfilerApi->info.available==1);
 assert(!TKGPU_QueryTable("TKGPUHostStubs",2,0,0));
 assert(!TKGPU_QueryTable("TKGPUHostStubs",1,2,0));
 assert(!TKGPU_QueryTable("TKGPUHostStubs",1,0,SIZE_MAX));
 assert(!TKGPU_QueryTable("unknown",1,0,0));
 assert(!TKGPUWebApi->navigate);
 assert(TKGPUAdaptiveApi->columns(620,200,10)==3);
 assert(TKGPUAdaptiveApi->columns(0,0,0)==0);
 assert(TKGPUAnimationApi->lerp(2,6,.5)==4);
 assert(TKGPUCompatApi->major()==1);
 unsigned char frame[9]={0};
 TKGPUStream stream={frame,0,sizeof frame};
 assert(TKGPUCanvasApi->rect1bpp(&stream,-1,0,10,1,1));
 assert(stream.used==8&&frame[3]==255&&frame[7]==128&&frame[8]==0);
 assert(!TKGPUCanvasApi->rect1bpp(&stream,0,0,1,1,0));
 assert(stream.used==8&&frame[8]==0);
 unsigned cuts[]={480,768,1200};
 assert(TKGPU_QueryTable("TKGPUHostStubs",1,1,sizeof(TKGPUHostStubs)));
 assert(TKGPU_QueryTable("TKGPUHostStubs",1,0,offsetof(TKGPUHostStubs,isOwner)));
 assert(TKGPUAdaptiveApi->breakpoint(767,cuts,3)==1);
 assert(TKGPUAdaptiveApi->breakpoint(768,cuts,3)==2);
 assert(TKGPUAnimationApi->smoothstep(.5)==.5);
 assert(TKGPUCompatApi->version()!=NULL);
 assert(TKGPUMediaApi->bgra&&TKGPUMediaApi->nv12);
 const char *args[]={"set","x","a ; [literal]"};
 for(int i=0;i<100;i++){
  TKGPUHost *h=TKGPUHostApi->create();
  assert(h&&TKGPUHostApi->isOwner(h));
  assert(!TKGPUHostApi->eval(h,"expr {2+3}"));
  assert(h && !TKGPUHostApi->call(h,3,args));
  assert(!strcmp(TKGPUHostApi->result(h),args[2]));
  assert(!TKGPUHostApi->close(h));
 }
 return 0;
}
