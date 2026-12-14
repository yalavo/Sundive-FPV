// Build GPU sampler data. Store just the regions read by the film shaders.
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#include "sampler.h"
#include <cstdio>
int main(int argc,char **argv){ @autoreleasepool {
 if(argc!=3)return 1;
 auto dir=[NSString stringWithUTF8String:argv[1]];
 auto name=[NSString stringWithUTF8String:argv[2]];
 NSArray *files=@[@"mountains",@"valley",@"arch",@"sandstone",@"ground"];
 const int width=sampler::width,height=sampler::height,sz=sampler::bytes;
 NSMutableData *maps=[NSMutableData dataWithLength:5*sz];
 auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
 for(int i=0;i<5;i++){@autoreleasepool{
   NSString *path=[dir stringByAppendingPathComponent:[files[i] stringByAppendingPathExtension:@"jpg"]];
   auto src=CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:path],nil);
   if(!src){fprintf(stderr,"Missing texture source %s\n",path.fileSystemRepresentation);return 2;}
   auto img=CGImageSourceCreateImageAtIndex(src,0,nil);
   if(!img)return 3;
   auto data=(unsigned char *)maps.mutableBytes+sz*i;
   auto ctx=CGBitmapContextCreate(data,width,height,8,width*4,cs,kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
   CGContextSetInterpolationQuality(ctx,kCGInterpolationHigh);
   CGContextDrawImage(ctx,CGRectMake(0,0,width,height),img);
   CGContextRelease(ctx);CGImageRelease(img);CFRelease(src);
   sampler::trim(data,i);
 }}
 CGColorSpaceRelease(cs);
 NSError *err=nil;
 auto out=[maps compressedDataUsingAlgorithm:NSDataCompressionAlgorithmLZFSE error:&err];
 if(!out||![out writeToFile:name options:NSDataWritingWithoutOverwriting error:&err]){NSLog(@"%@",err);return 4;}
 fprintf(stderr,"Packed five sampler layers, %lu bytes\n",(unsigned long)out.length);
 return 0;
}}
