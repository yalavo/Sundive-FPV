// clang++ -std=c++17 -O3 -Wno-deprecated-declarations -fobjc-arc -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework CoreGraphics -framework ImageIO encode.mm -o /private/tmp/fpv_encode
// Usage: fpv_encode WIDTH HEIGHT FPS AUDIO.wav OUTPUT.mp4 INPUT.bgra    ("-" for stdin)
//        fpv_encode --check OUTPUT.mp4 [FRAME_STEP JPEG_PREFIX]
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#include <algorithm>
#include <cmath>
#include <unistd.h>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cstdlib>

static NSURL *url(const char *path) {return [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];}
[[noreturn]] static void fail(const char *msg, NSError *err=nil) {
    fprintf(stderr,"Error: %s%s%s\n",msg,err?" ":"",err?[err.description UTF8String]:"");
    exit(1);
}
static void ready(AVAssetWriter *writer, AVAssetWriterInput *input) {
    while(!input.readyForMoreMediaData){
        if(writer.status!=AVAssetWriterStatusWriting) fail("Writer stopped",writer.error);
        usleep(1500);
    }
}
static void saveStill(CVPixelBufferRef buf, NSInteger frame, const char *prefix) {
    CVPixelBufferLockBaseAddress(buf,kCVPixelBufferLock_ReadOnly);
    CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx=CGBitmapContextCreate(CVPixelBufferGetBaseAddress(buf),CVPixelBufferGetWidth(buf),CVPixelBufferGetHeight(buf),8,CVPixelBufferGetBytesPerRow(buf),cs,kCGBitmapByteOrder32Little | (uint32_t)kCGImageAlphaNoneSkipFirst);
    if(!ctx) fail("Frame context");
    CGImageRef image=CGBitmapContextCreateImage(ctx);
    NSString *path=[NSString stringWithFormat:@"%s%04ld.jpg",prefix,long(frame)];
    CGImageDestinationRef dest=CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:path],CFSTR("public.jpeg"),1,nullptr);
    if(!dest) fail("JPEG destination");
    CGImageDestinationAddImage(dest,image,(__bridge CFDictionaryRef)@{(__bridge NSString*)kCGImageDestinationLossyCompressionQuality:@0.96});
    if(!CGImageDestinationFinalize(dest)) fail("JPEG export");
    CFRelease(dest);CGImageRelease(image);CGContextRelease(ctx);CGColorSpaceRelease(cs);
    CVPixelBufferUnlockBaseAddress(buf,kCVPixelBufferLock_ReadOnly);
}
static int probe(const char *file,int step=0,const char *prefix=nullptr){
    AVURLAsset *asset = [AVURLAsset URLAssetWithURL:url(file) options:@{AVURLAssetPreferPreciseDurationAndTimingKey:@YES}];
    printf("Duration %.6fs\n",CMTimeGetSeconds(asset.duration));
    if(!asset.tracks.count) fail("No readable tracks found");
    int bad=0;
    for(AVAssetTrack *track in asset.tracks){
        BOOL isVideo=[track.mediaType isEqualToString:AVMediaTypeVideo];
        BOOL isAudio=[track.mediaType isEqualToString:AVMediaTypeAudio];
        if(!isVideo&&!isAudio)continue;
        CMFormatDescriptionRef fmt=(__bridge CMFormatDescriptionRef)track.formatDescriptions.firstObject;
        uint32_t code=CFSwapInt32HostToBig(CMFormatDescriptionGetMediaSubType(fmt));
        double start=CMTimeGetSeconds(track.timeRange.start),dur=CMTimeGetSeconds(track.timeRange.duration);
        printf("%s %.4s start=%.6f duration=%.6f bitrate=%.3fMbps ",[track.mediaType UTF8String],(char*)&code,start,dur,track.estimatedDataRate/1.0e6);
        NSDictionary *output;
        if(isVideo) {
            NSDictionary *e=(__bridge NSDictionary*)CMFormatDescriptionGetExtensions(fmt);
            printf("%.0fx%.0f %.4ffps %s %s %s\n",track.naturalSize.width,track.naturalSize.height,track.nominalFrameRate,[[e objectForKey:(__bridge NSString *)kCMFormatDescriptionExtension_ColorPrimaries] UTF8String],[[e objectForKey:(__bridge NSString *)kCMFormatDescriptionExtension_TransferFunction] UTF8String],[[e objectForKey:(__bridge NSString *)kCMFormatDescriptionExtension_YCbCrMatrix] UTF8String]);
            output=@{(id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA)};
        } else {
            const AudioStreamBasicDescription *asbd=CMAudioFormatDescriptionGetStreamBasicDescription(fmt);
            printf("%uch %.0fHz\n",asbd->mChannelsPerFrame,asbd->mSampleRate);
            output=@{AVFormatIDKey:@(kAudioFormatLinearPCM),AVLinearPCMBitDepthKey:@16,AVLinearPCMIsFloatKey:@NO,AVLinearPCMIsNonInterleaved:@NO};
        }
        NSError *err=nil;
        AVAssetReader *reader=[[AVAssetReader alloc] initWithAsset:asset error:&err];
        if(!reader)fail("Open reader",err);
        AVAssetReaderTrackOutput *out=[[AVAssetReaderTrackOutput alloc] initWithTrack:track outputSettings:output];
        out.alwaysCopiesSampleData=NO;
        [reader addOutput:out];
        if(![reader startReading])fail("Read check",reader.error);
        long n=0; int timingErr=0;
        int prev[120*68]={}; int repeat=0, worst=0; double mx=0, mn=999, hi=0, lo=255;
        while(true) @autoreleasepool {
            CMSampleBufferRef s=[out copyNextSampleBuffer];
            if(!s)break;
            if(isVideo) {
                double t=CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(s));
                if(std::abs(t-start-n/(double)track.nominalFrameRate)>0.0005)timingErr++;
                auto pbuf=CMSampleBufferGetImageBuffer(s);
                CVPixelBufferLockBaseAddress(pbuf,kCVPixelBufferLock_ReadOnly);
                auto base=(unsigned char*)CVPixelBufferGetBaseAddress(pbuf);
                auto stride=CVPixelBufferGetBytesPerRow(pbuf);
                int k=0,sum=0,delta=0;
                for(int y=4;y<CVPixelBufferGetHeight(pbuf);y+=(CVPixelBufferGetHeight(pbuf)+67)/68)for(int x=4;x<CVPixelBufferGetWidth(pbuf);x+=(CVPixelBufferGetWidth(pbuf)+119)/120){
                  auto col=base+stride*y+x*4;int l=(int(col[0])+int(col[1])*6+int(col[2])*3)/10;
                  sum+=l;delta+=std::abs(prev[k]-l);prev[k++]=l;
                }
                CVPixelBufferUnlockBaseAddress(pbuf,kCVPixelBufferLock_ReadOnly);
                if(n){
                    double change=delta*1./k;
                    if(change>mx){mx=change;worst=n;}
                    if(change<mn)mn=change;
                    if(change<.1)repeat++;
                }
                if(sum*1./k>hi)hi=sum*1./k;
                if(sum*1./k<lo)lo=sum*1./k;
                if(step && prefix && (n%step==0 || n==std::lround(dur*track.nominalFrameRate)-1))
                    saveStill(CMSampleBufferGetImageBuffer(s),n,prefix);
            }
            n+=CMSampleBufferGetNumSamples(s);
            CFRelease(s);
        }
        if(isVideo) printf("Near duplicates: %d. Mean brightness %.1f...%.1f. Per-frame mean luma change %.2f...%.2f. Peak change at frame %d.\n",repeat,lo,hi,mn,mx,worst);
        if(reader.status!=AVAssetReaderStatusCompleted)fail("Decode failed",reader.error);
        printf("decoded %ld %s%s\n",n,isVideo?"frames":"samples",isVideo?[[NSString stringWithFormat:@", timing errors %d",timingErr] UTF8String]:"");
        if(!n || timingErr || std::abs(start)>0.001 || std::abs(dur-CMTimeGetSeconds(asset.duration))>0.001)bad=1;
    }
    return bad;
}

int main(int argc,char**argv) { @autoreleasepool {
    if((argc==3||argc==5) && !strcmp(argv[1],"--check"))
        return argc==3?probe(argv[2]):probe(argv[2],atoi(argv[3]),argv[4]);
    if(argc!=7)fail("Usage: fpv_encode W H FPS AUDIO.wav OUTPUT.mp4 INPUT.bgra (use - for stdin)");
    const int w=atoi(argv[1]),h=atoi(argv[2]),fps=atoi(argv[3]);
    if(w<=0||h<=0||w%2||h%2||fps<=0||fps>240)fail("Invalid resolution or fps");
    FILE* input=strcmp(argv[6],"-")?fopen(argv[6],"rb"):stdin;
    if(!input)fail("Cannot open BGRA file");
    NSURL *dest=url(argv[5]);
    if([[NSFileManager defaultManager] fileExistsAtPath:dest.path]) fail("Output already exists");
    AVURLAsset *audio=[AVURLAsset URLAssetWithURL:url(argv[4]) options:@{AVURLAssetPreferPreciseDurationAndTimingKey:@YES}];
    AVAssetTrack *sound=[audio tracksWithMediaType:AVMediaTypeAudio].firstObject;
    if(!sound)fail("Cannot open audio track");
    double soundDuration=CMTimeGetSeconds(sound.timeRange.duration);
    NSError *err=nil;
    AVAssetReader *reader=[[AVAssetReader alloc]initWithAsset:audio error:&err];
    if(!reader)fail("Audio reader",err);
    AVAssetReaderTrackOutput *source=[[AVAssetReaderTrackOutput alloc] initWithTrack:sound outputSettings:@{AVFormatIDKey:@(kAudioFormatLinearPCM),AVLinearPCMBitDepthKey:@16,AVLinearPCMIsFloatKey:@NO,AVLinearPCMIsNonInterleaved:@NO}];
    [reader addOutput:source];
    AVAssetWriter *writer=[[AVAssetWriter alloc]initWithURL:dest fileType:AVFileTypeMPEG4 error:&err];
    if(!writer)fail("Asset writer",err);
    writer.shouldOptimizeForNetworkUse=YES;
    writer.movieTimeScale=48000;
    const int rate=w>=3840?118000000:std::clamp(int(std::lround(62000000.*w*h*fps/(1920.*1080*60))),900000,66000000);
    NSDictionary *settings=@{
        AVVideoCodecKey:(w>=3840?AVVideoCodecTypeHEVC:AVVideoCodecTypeH264),AVVideoWidthKey:@(w),AVVideoHeightKey:@(h),
        AVVideoColorPropertiesKey:@{AVVideoColorPrimariesKey:AVVideoColorPrimaries_ITU_R_709_2,
           AVVideoTransferFunctionKey:AVVideoTransferFunction_ITU_R_709_2,
           AVVideoYCbCrMatrixKey:AVVideoYCbCrMatrix_ITU_R_709_2},
        AVVideoCompressionPropertiesKey:@{AVVideoAverageBitRateKey:@(rate),AVVideoExpectedSourceFrameRateKey:@(fps),
           AVVideoProfileLevelKey:(w>=3840?@"HEVC_Main_AutoLevel":AVVideoProfileLevelH264HighAutoLevel),AVVideoMaxKeyFrameIntervalKey:@(fps),
           AVVideoAllowFrameReorderingKey:@YES}
    };
    AVAssetWriterInput *video=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:settings];
    video.expectsMediaDataInRealTime=NO;
    video.mediaTimeScale=fps*100;
    NSDictionary *attrs=@{(id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA),
        (id)kCVPixelBufferWidthKey:@(w),(id)kCVPixelBufferHeightKey:@(h),(id)kCVPixelBufferIOSurfacePropertiesKey:@{}};
    AVAssetWriterInputPixelBufferAdaptor *adaptor=[AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput:video sourcePixelBufferAttributes:attrs];
    if(![writer canAddInput:video])fail("Video settings",writer.error);
    [writer addInput:video];
    AVAssetWriterInput *audioIn=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeAudio outputSettings:@{AVFormatIDKey:@(kAudioFormatMPEG4AAC),AVNumberOfChannelsKey:@2,AVSampleRateKey:@48000,AVEncoderBitRateKey:@256000}];
    audioIn.expectsMediaDataInRealTime=NO;
    if(![writer canAddInput:audioIn])fail("Audio settings",writer.error);
    [writer addInput:audioIn];
    if(![writer startWriting])fail("Starting encoder",writer.error);
    if(![reader startReading])fail("Starting audio reader",reader.error);
    [writer startSessionAtSourceTime:kCMTimeZero];
    dispatch_group_t group=dispatch_group_create();
    dispatch_group_async(group,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        while(true) @autoreleasepool{
            CMSampleBufferRef s=[source copyNextSampleBuffer];
            if(!s)break;
            ready(writer,audioIn);
            bool ok=[audioIn appendSampleBuffer:s];
            CFRelease(s);
            if(!ok)fail("Append AAC",writer.error);
        }
        if(reader.status!=AVAssetReaderStatusCompleted)fail("Audio read error",reader.error);
        [audioIn markAsFinished];
    });
    long n=0;
    std::vector<unsigned char> raw(size_t(w)*h*4);
    while(true) @autoreleasepool {
        size_t bytes=fread(raw.data(),1,raw.size(),input);
        if(!bytes&&!ferror(input))break;
        if(bytes!=raw.size())fail("Incomplete BGRA frame");
        ready(writer,video);
        CVPixelBufferRef pb=nullptr;
        if(CVPixelBufferPoolCreatePixelBuffer(nullptr,adaptor.pixelBufferPool,&pb)!=kCVReturnSuccess||!pb)fail("Pixel buffer pool",writer.error);
        CVPixelBufferLockBaseAddress(pb,0);
        unsigned char *dst=(unsigned char*)CVPixelBufferGetBaseAddress(pb);
        size_t stride=CVPixelBufferGetBytesPerRow(pb);
        if(stride==w*4)memcpy(dst,raw.data(),raw.size());
        else for(int y=0;y<h;y++)memcpy(dst+stride*y,raw.data()+size_t(w)*4*y,w*4);
        CVPixelBufferUnlockBaseAddress(pb,0);
        bool ok=[adaptor appendPixelBuffer:pb withPresentationTime:CMTimeMake(n,fps)];
        CVPixelBufferRelease(pb);
        if(!ok)fail("Append frame",writer.error);
        if(++n % (fps*2)==0)fprintf(stderr,"Encoded %ld frames / %.2fs\n",n,n/(double)fps);
    }
    if(input!=stdin)fclose(input);
    if(!n)fail("Empty video");
    [video markAsFinished];
    dispatch_group_wait(group,DISPATCH_TIME_FOREVER);
    [writer endSessionAtSourceTime:CMTimeMake(n,fps)];
    dispatch_semaphore_t done=dispatch_semaphore_create(0);
    [writer finishWritingWithCompletionHandler:^{dispatch_semaphore_signal(done);}];
    dispatch_semaphore_wait(done,DISPATCH_TIME_FOREVER);
    if(writer.status!=AVAssetWriterStatusCompleted)fail("Saving MP4",writer.error);
    fprintf(stderr,"Saved %s | %d x %d at %d fps | %.6f s video, %.6f s audio source\n",argv[5],w,h,fps,n/(double)fps,soundDuration);
    if(std::abs(soundDuration-n/(double)fps)>.001)fprintf(stderr,"Warning: audio source duration differs from video\n");
    return 0;
}}
