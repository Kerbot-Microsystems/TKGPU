#include "TKGPUTables.h"
#include <string.h>
#include <time.h>
#include <limits.h>
static int theme(TKGPUHost *h,const char *s){
 const char *v[]={"ttk::style","theme","use",s};
 return s ? TKGPU_HostCall(h,4,v):TKGPU_HOST_ERROR;
}
static int clearCanvas(TKGPUHost *h,const char *p){
 const char *v[]={p,"delete","all"};
 return p && *p=='.' ? TKGPU_HostCall(h,3,v):TKGPU_HOST_ERROR;
}
static int measure(TKGPUHost *h,const char *f,const char *s){
 const char *v[]={"font","measure",f,s};
 return f && s ? TKGPU_HostCall(h,4,v):TKGPU_HOST_ERROR;
}
static int focus(TKGPUHost *h,const char *p){
 const char *v[]={"focus",p};
 return p && *p=='.' ? TKGPU_HostCall(h,2,v):TKGPU_HOST_ERROR;
}
static double lerp(double a,double b,double t){
 return t<=0?a:t>=1?b:(1-t)*a+t*b;
}
static unsigned columns(unsigned w,unsigned cell,unsigned gap){
 if(!cell||w<cell)return 0;
 return 1+(unsigned)((w-cell)/((uint64_t)cell+gap));
}
static double smoothstep(double t){
 return t<=0?0:t>=1?1:t*t*(3-2*t);
}
/* Ascending inclusive thresholds. Invalid input returns UINT_MAX. */
static unsigned breakpoint(unsigned width,const unsigned *cuts,unsigned n){
 unsigned group=0;
 if(!cuts&&n) return UINT_MAX;
 for(unsigned j=0;j<n;j++){
  if(j&&cuts[j]<=cuts[j-1]) return UINT_MAX;
  if(width>=cuts[j]) group++;
 }
 return group;
}
static double cpuSeconds(void){
 clock_t t=clock();
 return t==(clock_t)-1?-1:(double)t/CLOCKS_PER_SEC;
}
static const TKGPUHostStubs TKGPUHostTable={{1,1,sizeof(TKGPUHostStubs),1},TKGPU_HostCreate,TKGPU_HostClose,TKGPU_HostResult,TKGPU_HostCall,TKGPU_HostIsOwner,TKGPU_HostEval};
static const TKGPUCompatStubs TKGPUCompatTable={{1,1,sizeof(TKGPUCompatStubs),1},TKGPU_HostABI,TKGPU_HostABIRevision,TKGPU_HostVersion};
static const TTKGPUStubs TTKGPUTable={{1,0,sizeof(TTKGPUStubs),1},theme};
static const TKGPURenderStubs TKGPURenderTable={{1,0,sizeof(TKGPURenderStubs),1},TKGPU_HostPhotoRead};
static const TKGPUCanvasStubs TKGPUCanvasTable={{1,1,sizeof(TKGPUCanvasStubs),1},clearCanvas,tkgpu_rect};
static const TKGPUPlatformStubs TKGPUPlatformTable={{1,0,sizeof(TKGPUPlatformStubs),1},TKGPU_HostWindows,TKGPU_HostEvent};
static const TKGPUAnimationStubs TKGPUAnimationTable={{1,1,sizeof(TKGPUAnimationStubs),1},lerp,smoothstep};
static const TKGPUAdaptiveStubs TKGPUAdaptiveTable={{1,1,sizeof(TKGPUAdaptiveStubs),1},columns,breakpoint};
static const TKGPUFontStubs TKGPUFontTable={{1,0,sizeof(TKGPUFontStubs),1},measure};
static const TKGPUAccessibilityStubs TKGPUAccessibilityTable={{1,0,sizeof(TKGPUAccessibilityStubs),1},focus};
static const TKGPUMediaStubs TKGPUMediaTable={{1,1,sizeof(TKGPUMediaStubs),1},TKGPU_HostPhotoWrite,TKGPU_HostPhotoBlitBGRA,TKGPU_HostPhotoBlitNV12};
static const TKGPUWebStubs TKGPUWebTable={{1,0,sizeof(TKGPUWebStubs),0},NULL};
static const TKGPUProfilerStubs TKGPUProfilerTable={{1,0,sizeof(TKGPUProfilerStubs),1},cpuSeconds};
const void *TKGPU_QueryTable(const char *name,uint32_t major,uint32_t minor,size_t bytes){
 static const struct {const char *name; const TKGPUTableInfo *info;} registry[]={
  {"TKGPUHostStubs",&TKGPUHostTable.info},
  {"TKGPUCompatStubs",&TKGPUCompatTable.info},
  {"TTKGPUStubs",&TTKGPUTable.info},
  {"TKGPURenderStubs",&TKGPURenderTable.info},
  {"TKGPUCanvasStubs",&TKGPUCanvasTable.info},
  {"TKGPUPlatformStubs",&TKGPUPlatformTable.info},
  {"TKGPUAnimationStubs",&TKGPUAnimationTable.info},
  {"TKGPUAdaptiveStubs",&TKGPUAdaptiveTable.info},
  {"TKGPUFontStubs",&TKGPUFontTable.info},
  {"TKGPUAccessibilityStubs",&TKGPUAccessibilityTable.info},
  {"TKGPUMediaStubs",&TKGPUMediaTable.info},
  {"TKGPUWebStubs",&TKGPUWebTable.info},
  {"TKGPUProfilerStubs",&TKGPUProfilerTable.info},
 };
 if(!name||TKGPU_HostABI()!=1||TKGPU_HostABIRevision()<4)return NULL;
 for(size_t i=0;i<sizeof registry/sizeof *registry;i++){
  const TKGPUTableInfo *p=registry[i].info;
  if(!strcmp(name,registry[i].name))
   return major==p->major && minor<=p->minor && bytes<=p->bytes?p:NULL;
 }
 return NULL;
}
