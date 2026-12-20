#include "TKGPURetro.h"
#include <stdio.h>
int main(void){
 static unsigned char buffer[0x5000];
 TKGPUStream stream={buffer,0,sizeof buffer};
 int x,y,w,h,on;
 while(scanf("%d%d%d%d%d",&x,&y,&w,&h,&on)==5)
  if(!tkgpu_rect(&stream,x,y,w,h,on))return 2;
 FILE *out=fopen("scene.bin","wb");
 if(!out||fwrite(buffer,1,stream.used+1,out)!=stream.used+1)return 3;
 return fclose(out);
}
