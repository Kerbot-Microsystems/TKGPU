#define _POSIX_C_SOURCE 200809L
#include "TKGPUUi.H"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.0+t.tv_nsec/1e6;}
int main(void){
 tg_interp*i=tg_create();tg_ui*u=tg_interp_ui(i);tg_canvas*c=tg_canvas_create(1280,720);char cmd[1800];
 if(tg_eval(i,"canvas .c; place .c -x 0 -y 0 -width 1280 -height 720"))return 1;
 for(int k=0;k<96;k++){
  int used=snprintf(cmd,sizeof cmd,".c create line");
  for(int j=0;j<32;j++)used+=snprintf(cmd+used,sizeof cmd-used," %d %d",20+j*38,10+(k*7+j*j*13)%700);
  snprintf(cmd+used,sizeof cmd-used," -smooth 1 -splinesteps 8 -width 2 -fill red");if(tg_eval(i,cmd))return 2;
 }
 if(tg_ui_arrange(u,1280,720))return 3;
 double elapsed[5];for(int r=0;r<5;r++){double t=now();for(int frame=0;frame<15;frame++)if(tg_ui_paint_parallel(u,c,4,NULL))return 4;elapsed[r]=(now()-t)/15;}
 for(int a=0;a<5;a++)for(int b=a+1;b<5;b++)if(elapsed[a]>elapsed[b]){double t=elapsed[a];elapsed[a]=elapsed[b];elapsed[b]=t;}
 unsigned long long hash=0;const uint32_t*p=tg_canvas_pixels(c);for(int k=0;k<1280*720;k++)hash=hash*33+p[k];
 printf("curves median %.3f ms hash %llu\n",elapsed[2],hash);tg_canvas_destroy(c);tg_destroy(i);return 0;
}
