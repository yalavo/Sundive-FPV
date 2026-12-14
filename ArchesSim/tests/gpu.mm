#include "../renderer.h"
int main(int argc, char **argv){@autoreleasepool{
 gpu::d=MTLCreateSystemDefaultDevice();
 if(!gpu::d){fprintf(stderr,"No Metal device.\n");return 10;}
 gpu::load(@"Assets",+[]{},^(int){});
 for(int w:{1920,1600,1280,2560,3840}){
   double elapsed=0,peak=0,host=gpu::now();
   for(int i=0;i<40;i++){@autoreleasepool{
     double t=(i%40)*1.96;
     auto cmd=gpu::encode(flight::camera(t),flight::camera(t-1./60),t,1./60,w,155,true);
     gpu::check(cmd);
     double time=cmd.GPUEndTime-cmd.GPUStartTime;
     if(i){elapsed+=time;peak=std::max(peak,time);}
   }}
   fprintf(stderr,"%d mean %.2f ms GPU, peak %.2f ms GPU, %.1f fps sync\n",w,elapsed*1000/39,peak*1000,40/(gpu::now()-host));
 }
 return 0;
}}
