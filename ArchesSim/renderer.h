#pragma once
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <cstdio>
#include <cmath>
#include <vector>
#include <chrono>
#include <algorithm>
#include <random>

#import <QuartzCore/QuartzCore.h>
#include "../Arches/world.h"
#include <stdexcept>
#include <future>
namespace gpu {
[[noreturn]] static void fail(NSString *message) {
 throw std::runtime_error(message.UTF8String ?: "Metal initialization failed");
}
using namespace std;
using namespace world;
using flight::Cam;
struct U {Cam c,past,next,light;float time,k;int w,h;float lx,ly,ld,passes;};
typedef id<MTLTexture> Tex;
typedef id<MTLBuffer> Buf;
typedef id<MTLCommandBuffer> Cmd;
typedef id<MTLComputePipelineState> Pipe;
id<MTLDevice> d; id<MTLCommandQueue> gpuQueue;id<MTLLibrary> lib;
using Clock=std::chrono::steady_clock;
auto t0=Clock::now();
double now(){return chrono::duration<double>(Clock::now()-t0).count();}
static void check(Cmd b){[b commit]; [b waitUntilCompleted]; if(b.error){fail(b.error.localizedDescription);}}
Tex texture(int w,int h,MTLPixelFormat fmt,bool mip=false,bool shared=false){
 auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:mip];
 desc.storageMode=shared?MTLStorageModeShared:MTLStorageModePrivate;
 desc.usage=MTLTextureUsageShaderRead|MTLTextureUsageRenderTarget; if(fmt!=MTLPixelFormatDepth32Float) desc.usage|=MTLTextureUsageShaderWrite;
 auto tex=[d newTextureWithDescriptor:desc]; if(!tex)fail(@"图形内存不足，无法创建 Metal 纹理。"); return tex;
}
Pipe pipeFor(NSString*name){NSError* err=nil;auto fn=[lib newFunctionWithName:name]; if(!fn){fail(name);}
 auto p=[d newComputePipelineStateWithFunction:fn error:&err];if(!p){fail(err.localizedDescription);}return p;}

void launch(Cmd cmd,Pipe pipe,int w,int h,initializer_list<Tex> tex, U *u=nullptr,initializer_list<Buf>buf={}){
 auto en=[cmd computeCommandEncoder];[en setComputePipelineState:pipe];int i=0;
 for(auto t:tex)[en setTexture:t atIndex:i++];
 i=0;
 if(u)[en setBytes:u length:sizeof(U) atIndex:i++];
 for(auto b:buf)[en setBuffer:b offset:0 atIndex:i++];
 [en dispatchThreads:MTLSizeMake(w,h,1) threadsPerThreadgroup:MTLSizeMake(16,8,1)];[en endEncoding];}
Tex photos(NSString* folder){
 auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:2048 height:1536 mipmapped:YES];
 desc.textureType=MTLTextureType2DArray;desc.arrayLength=5;desc.storageMode=MTLStorageModeShared;desc.usage=MTLTextureUsageShaderRead;
 Tex a=[d newTextureWithDescriptor:desc];
 auto file=[NSData dataWithContentsOfFile:[folder stringByAppendingPathComponent:@"Sandstone.lzfse"]];
 NSError*error=nil;
 auto content=[file decompressedDataUsingAlgorithm:NSDataCompressionAlgorithmLZFSE error:&error];
 const int bytes=8192*1536;
 if(!a||content.length!=5*bytes)fail(@"无法加载岩石及远景纹理，请检查应用资源。");
 for(int i=0;i<5;i++)[a replaceRegion:MTLRegionMake2D(0,0,2048,1536) mipmapLevel:0 slice:i withBytes:(const char*)content.bytes+bytes*i bytesPerRow:8192 bytesPerImage:bytes];
 auto cmd=[gpuQueue commandBuffer];auto en=[cmd blitCommandEncoder];[en generateMipmapsForTexture:a];[en endEncoding];check(cmd);return a;
}
void save(void *bytes,int w,int h,NSString*name){
 auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);auto ctx=CGBitmapContextCreate(bytes,w,h,8,w*4,cs,kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);auto img=CGBitmapContextCreateImage(ctx);
 auto dst=CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:name],CFSTR("public.jpeg"),1,nil);
 CGImageDestinationAddImage(dst,img,(__bridge CFDictionaryRef)@{(__bridge NSString*)kCGImageDestinationLossyCompressionQuality:@.955});CGImageDestinationFinalize(dst);
 CFRelease(dst);CGImageRelease(img);CGContextRelease(ctx);CGColorSpaceRelease(cs);}
typedef id<MTLRenderPipelineState> PS;
id<MTLDepthStencilState> depthTest;
Buf vtx,idx;
PS program(NSString *vs,NSString *fs){
 auto r=[MTLRenderPipelineDescriptor new];r.vertexFunction=[lib newFunctionWithName:vs];
 if(fs){r.fragmentFunction=[lib newFunctionWithName:fs];r.colorAttachments[0].pixelFormat=MTLPixelFormatRGBA16Float;}
 r.depthAttachmentPixelFormat=MTLPixelFormatDepth32Float;
 NSError*e=nil;auto p=[d newRenderPipelineStateWithDescriptor:r error:&e];if(!p){fail(e.localizedDescription);}return p;
}
Cam light(V sun,V center){
 V f=unit(sun);V r=unit({f.z,0.f,-f.x});
 return {center,f,r,cross(f,r)};
}
void raster(Cmd cmd,U&u,PS p,Tex depth,Tex image=nil,initializer_list<Tex> tex={},bool justSolid=false){
 auto rp=[MTLRenderPassDescriptor renderPassDescriptor];
 auto z=rp.depthAttachment;z.texture=depth;z.loadAction=MTLLoadActionClear;z.storeAction=image?MTLStoreActionDontCare:MTLStoreActionStore;z.clearDepth=0;
 if(image){
  auto col=rp.colorAttachments[0];col.texture=image;col.loadAction=MTLLoadActionClear;col.storeAction=MTLStoreActionStore;col.clearColor=MTLClearColorMake(0,0,0,0);
 }
 auto enc=[cmd renderCommandEncoderWithDescriptor:rp];[enc setRenderPipelineState:p];[enc setDepthStencilState:depthTest];[enc setCullMode:MTLCullModeNone];
 [enc setVertexBuffer:vtx offset:0 atIndex:0];[enc setVertexBytes:&u length:sizeof(U) atIndex:1];
 if(image){
  [enc setFragmentBytes:&u length:sizeof(U) atIndex:0];
  int i=0;for(auto t:tex)[enc setFragmentTexture:t atIndex:i++];
  for(auto &g:groups){
    V dir=g.p-u.c.o; float z=dot(dir,u.c.f);
    if(z < -g.r)continue;
    if(abs(dot(dir,u.c.u))>2.42f*z+g.r*2.68f || abs(dot(dir,u.c.r))>4.21f*z+g.r*4.4f)continue;
    if(g.first>=solidFaces*3&&len(dir)>260.f+g.r)continue;
    [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:g.count indexType:MTLIndexTypeUInt32 indexBuffer:idx indexBufferOffset:g.first*4ull];
  }
 }else{
  [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:justSolid?solidFaces*3:indices.size() indexType:MTLIndexTypeUInt32 indexBuffer:idx indexBufferOffset:0];
 }
 [enc endEncoding];
}
void mip(Cmd cmd,Tex t){
 auto b=[cmd blitCommandEncoder];[b generateMipmapsForTexture:t];[b endEncoding];
}

static_assert(sizeof(U)==224, "Cam / shader layout mismatch");
U uniforms={};
PS geo;
Pipe expose,grade;
Tex pic,panorama,shadows,detail,distant;
struct Targets {
 int w=0,h=0;
 Tex depth=nil,frame=nil,full=nil;
 Buf pixels=nil;
 void resize(int width) {
   if(w==width)return;
   w=width; h=w*9/16;
   depth=texture(w,h,MTLPixelFormatDepth32Float);
   frame=texture(w,h,MTLPixelFormatRGBA16Float);
   full=texture(w,h,MTLPixelFormatRGBA16Float,true);
   pixels=[d newBufferWithLength:w*h*4 options:MTLResourceStorageModeShared];
   if(!pixels)fail(@"无法创建显示缓冲区。");
 }
} targets;
float lensFactor(float degrees){return 2*tanf(degrees*M_PI/720.f)/hypotf(1.f,9.f/16.f);}

void load(NSString*folder,void(*indexWorld)(),void(^progress)(int)) {
 if(!d)fail(@"无法创建 Metal 设备。");
 gpuQueue=[d newCommandQueue];
 progress(1);
 // Generate solid geometry and vegetation in parallel with shader preparation.
 auto terrainJob=async(std::launch::async,[]{world::build();});
 NSError* err=nil;
 auto read=[&](NSString *file){
   NSError *readError=nil;
   auto txt=[NSString stringWithContentsOfFile:[folder stringByAppendingPathComponent:file] encoding:NSUTF8StringEncoding error:&readError];
   if(!txt)fail(readError.localizedDescription);return txt;
 };
 auto src=[read(@"film.metal") stringByReplacingOccurrencesOfString:@"// SKY_SOURCE" withString:read(@"sky.metal")];
 lib=[d newLibraryWithSource:src options:nil error:&err];if(!lib)fail(err.localizedDescription);
 geo=program(@"lens",@"surface");auto occ=program(@"sunview",nil);
 auto shade=pipeFor(@"visibility"),bake=pipeFor(@"atmosphere");
 expose=pipeFor(@"expose");grade=pipeFor(@"grade");
 auto dd=[MTLDepthStencilDescriptor new];dd.depthCompareFunction=MTLCompareFunctionGreater;dd.depthWriteEnabled=YES;
 depthTest=[d newDepthStencilStateWithDescriptor:dd];
 auto sun=unit({.64f,.29f,-.77f});auto center=V{-134,16,1};
 U &u=uniforms;u.light=light(sun,center);
 progress(2);
 @autoreleasepool{pic=photos(folder);}
 auto format=MTLPixelFormatRGBA16Float;auto df=MTLPixelFormatDepth32Float;
 panorama=texture(8192,4096,format,true);
 auto skyCmd=[gpuQueue commandBuffer];launch(skyCmd,bake,8192,4096,{pic,panorama},&u);mip(skyCmd,panorama);[skyCmd commit];
 terrainJob.get(); progress(3);
 auto collisions=async(std::launch::async,indexWorld);
 vtx=[d newBufferWithBytes:vertices.data() length:vertices.size()*sizeof(Vertex) options:MTLResourceStorageModeShared];
 idx=[d newBufferWithBytes:indices.data() length:indices.size()*4 options:MTLResourceStorageModeShared];
 if(!vtx||!idx)fail(@"无法分配地形缓冲区。");
 [skyCmd waitUntilCompleted];if(skyCmd.error)fail(skyCmd.error.localizedDescription);
 @autoreleasepool{
   auto amb=texture(4096,4096,df);
   const int N=32;
   u.lx=440;u.ly=400;u.ld=4100;u.passes=N;
   for(int i=0;i<N;i++){@autoreleasepool{
    float y=(i+.55f)/N,r=sqrtf(1-y*y),ang=2.39996323f*i;
    u.light=light({r*cosf(ang),y,r*sinf(ang)},center);
    auto cmd=[gpuQueue commandBuffer];raster(cmd,u,occ,amb,nil,{},true);
    launch(cmd,shade,solidN,1,{amb},&u,{vtx});check(cmd);
    if(i%4==3)progress(4+i/4);
   }}
 }
 shadows=texture(16384,8192,df);detail=texture(4096,4096,df);distant=texture(8192,8192,df);
 u.light=light(sun,center);u.lx=515;u.ly=210;u.ld=4100;
 @autoreleasepool{
   auto cmd=[gpuQueue commandBuffer];raster(cmd,u,occ,shadows);
   u.lx=1820;u.ly=1520;raster(cmd,u,occ,distant,nil,{},true);
   u.light=light(sun,{-291,50,228});u.lx=33;u.ly=34;raster(cmd,u,occ,detail);check(cmd);
 }
 u.light=light(sun,center);u.lx=515;u.ly=210;
 collisions.get();
 vector<Vertex>().swap(vertices); vector<unsigned>().swap(indices);
 progress(12);
 fprintf(stderr,"Loaded in %.2fs on %s\n",now(),d.name.UTF8String);
}
Cam interpolated(Cam cur,Cam prev,float q) {
 return {cur.o+(prev.o-cur.o)*q,unit(cur.f+(prev.f-cur.f)*q),
         unit(cur.r+(prev.r-cur.r)*q),unit(cur.u+(prev.u-cur.u)*q)};
}
// The same serial Metal queue owns all render targets across frames. Encoders
// retain their resources, including when changing resolution mid-flight.
Cmd encode(Cam cam,Cam prev,double elapsed,float dt,int width,float fov,bool blur,id<CAMetalDrawable> dest=nil) {
 targets.resize(width);
 int w=targets.w,h=targets.h;
 U u=uniforms;u.w=w;u.h=h;u.time=elapsed;u.k=lensFactor(fov);u.c=cam;
 float q=blur && dt>.0005f && dt<.075f && len(cam.o-prev.o)<3 && dot(cam.f,prev.f)>.87f ? min(.45f,.00235f/dt) : 0;
 u.past=interpolated(cam,prev,q);u.next=interpolated(cam,prev,-q);
 auto cmd=[gpuQueue commandBuffer];
 raster(cmd,u,geo,targets.depth,targets.frame,{pic,shadows,detail,distant});
 launch(cmd,expose,w,h,{targets.frame,panorama,targets.full},&u);mip(cmd,targets.full);
 launch(cmd,grade,w,h,{targets.full},&u,{targets.pixels});
 if(dest){
   auto blit=[cmd blitCommandEncoder];
   [blit copyFromBuffer:targets.pixels sourceOffset:0 sourceBytesPerRow:w*4 sourceBytesPerImage:w*h*4
     sourceSize:MTLSizeMake(w,h,1) toTexture:dest.texture destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];
   [blit endEncoding];[cmd presentDrawable:dest];
 }
 return cmd;
}
} // gpu
