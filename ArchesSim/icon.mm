// clang++ -std=c++17 -fobjc-arc icon.mm -framework Foundation -framework CoreGraphics -framework ImageIO -o /tmp/arches-icon
// /tmp/arches-icon Assets/Arches.icns
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#include <initializer_list>

// All shapes use a 1024-point square with the origin in the upper left.
namespace {
struct Art {
    CGContextRef c;
    CGColorSpaceRef space;

    void gradient(unsigned top, unsigned bottom, CGPoint a, CGPoint b, bool glow=false) {
        CGFloat stops[] = {
            (top>>16)/255., ((top>>8)&255)/255., (top&255)/255., 1.,
            (bottom>>16)/255., ((bottom>>8)&255)/255., (bottom&255)/255., glow?0.:1.
        };
        auto g = CGGradientCreateWithColorComponents(space, stops, nullptr, 2);
        if (glow) CGContextDrawRadialGradient(c,g,a,0,a,b.x,0);
        else CGContextDrawLinearGradient(c,g,a,b,kCGGradientDrawsBeforeStartLocation|kCGGradientDrawsAfterEndLocation);
        CGGradientRelease(g);
    }
    void fill(unsigned rgb, CGFloat alpha=1) {
        CGContextSetRGBFillColor(c,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,alpha);
        CGContextFillPath(c);
    }
    void outline(std::initializer_list<CGPoint> points) {
        CGContextBeginPath(c);
        CGContextAddLines(c,points.begin(),points.size());
        CGContextClosePath(c);
    }
    void draw(bool tiny) {
        auto tile = CGPathCreateWithRoundedRect({{100,100},{824,824}},184,184,nullptr);
        CGContextSaveGState(c);
        CGContextSetShadow(c, {0,-10}, 23);
        CGContextAddPath(c,tile);
        fill(0x14213f);
        CGContextRestoreGState(c);
        CGContextAddPath(c,tile);
        CGContextClip(c);
        gradient(0x0b1939,0x295876,{500,100},{500,640});
        gradient(0xffb75d,0xf6894b,{496,553},{301,0},true);

        // Sunset through the arch. Make the disk a little larger in Finder lists.
        CGFloat sun = tiny ? 82 : 72;
        CGContextAddEllipseInRect(c,{{496-sun,501-sun},{2*sun,2*sun}});
        fill(0xfff1b4);
        outline({{100,537},{182,519},{230,543},{274,548},{377,612},{427,609},{455,588},
                 {507,586},{552,559},{642,575},{714,558},{790,577},{855,516},{924,503},
                 {924,820},{100,820}});
        fill(0xc35948);
        outline({{100,568},{178,570},{258,642},{357,675},{431,632},{469,640},{567,615},
                 {628,599},{711,639},{817,597},{924,549},{924,840},{100,840}});
        fill(0x783e4a);

        // Delicate Arch. The cap, tapered left leg and large right buttress read
        // as a single silhouette even without the lit sandstone facets.
        CGContextSaveGState(c);
        outline({{158,772},{228,661},{263,649},{272,595},{289,532},{313,517},
                 {298,507},{308,408},{336,349},{360,330},{394,275},{417,252},
                 {422,231},{466,218},{505,214},{582,228},{658,249},{663,294},
                 {654,301},{700,355},{713,401},{749,419},{794,504},{790,517},
                 {832,611},{846,676},{872,747},{552,795},{562,723},{577,642},
                 {596,577},{613,534},{601,514},{596,462},{558,406},{536,395},
                 {523,366},{503,356},{475,365},{447,391},{420,440},{387,485},
                 {374,507},{379,539},{407,580},{419,650},{399,671},{411,714},{434,790}});
        CGContextClip(c);
        gradient(0xffb653,0xc54430,{432,240},{609,659});
        outline({{180,715},{293,520},{342,507},{322,612},{360,667},{384,784}});
        fill(0xb13d33);
        outline({{325,513},{380,415},{431,355},{478,337},{538,341},{585,345},{647,410},
                 {687,531},{650,595},{645,650},{670,698},{630,790},{501,788},{534,420},
                 {428,564},{411,664},{378,674},{365,576}});
        fill(0x9b3532);
        outline({{491,322},{609,365},{646,412},{717,414},{794,499},{684,474},{638,449}});
        fill(0xd24b2d);
        outline({{218,539},{285,408},{353,303},{424,211},{602,191},{681,252},
                 {595,253},{489,239},{446,256},{408,317},{359,368},{328,427},{313,491}});
        fill(0xffdb81);
        outline({{522,765},{599,558},{650,596},{694,569},{778,557},{833,537},{909,683},{864,791}});
        fill(0x8d3033,.58);
        if (!tiny) {
            outline({{306,457},{391,371},{447,343},{504,324},{612,357},{670,378},
                     {650,358},{505,302},{433,320},{375,361}});
            fill(0xffca62,.65);
            outline({{567,569},{689,526},{786,513},{807,491},{815,514},{695,546},{616,613}});
            fill(0xf7793a);
            outline({{676,450},{730,461},{784,506},{743,445},{715,435}});
            fill(0xffb347,.74);
            outline({{231,690},{293,609},{302,560},{354,516},{308,521},{260,554}});
            fill(0xff993e);
        }
        CGContextRestoreGState(c);

        // Interlocking sweeps of sandstone across the foreground.
        CGContextMoveToPoint(c,90,623);
        CGContextAddCurveToPoint(c,302,628,368,770,728,691);
        CGContextAddLineToPoint(c,940,604);
        CGContextAddLineToPoint(c,940,940);
        CGContextAddLineToPoint(c,90,940);
        fill(0xff9348);
        CGContextMoveToPoint(c,90,650);
        CGContextAddCurveToPoint(c,373,680,399,825,933,625);
        CGContextAddLineToPoint(c,940,940);
        CGContextAddLineToPoint(c,90,940);
        fill(0xbc3f30);
        CGContextMoveToPoint(c,85,836);
        CGContextAddCurveToPoint(c,337,798,483,822,638,704);
        CGContextAddCurveToPoint(c,729,643,829,626,939,591);
        CGContextAddLineToPoint(c,939,947);
        CGContextAddLineToPoint(c,85,947);
        fill(0xf46a35);
        CGContextMoveToPoint(c,85,845);
        CGContextAddCurveToPoint(c,358,817,519,842,673,706);
        CGContextAddLineToPoint(c,930,623);
        CGContextAddLineToPoint(c,940,940);
        CGContextAddLineToPoint(c,85,940);
        fill(0x812e39);
        CGContextMoveToPoint(c,85,891);
        CGContextAddCurveToPoint(c,401,851,664,872,936,682);
        CGContextAddLineToPoint(c,940,940);
        CGContextAddLineToPoint(c,85,940);
        fill(0x17203c);

        CGContextAddPath(c,tile);
        CGContextSetLineWidth(c,4);
        CGContextSetRGBStrokeColor(c,1,1,1,.18);
        CGContextStrokePath(c);
        CGPathRelease(tile);
    }
};

bool png(NSURL *url, int pixels) {
    auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto make = [space](int n) {
        return CGBitmapContextCreate(nullptr,n,n,8,0,space,kCGImageAlphaPremultipliedLast);
    };
    int n = pixels < 256 ? pixels*4 : pixels;
    auto context = make(n);
    CGContextTranslateCTM(context,0,n);
    CGContextScaleCTM(context,n/1024.,-n/1024.);
    Art{context,space}.draw(pixels<=32);
    CGImageRef image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    if (n != pixels) {
        context = make(pixels);
        CGContextSetInterpolationQuality(context,kCGInterpolationHigh);
        CGContextDrawImage(context,{{0,0},{CGFloat(pixels),CGFloat(pixels)}},image);
        CGImageRelease(image);
        image = CGBitmapContextCreateImage(context);
        CGContextRelease(context);
    }
    auto dest = CGImageDestinationCreateWithURL((__bridge CFURLRef)url, CFSTR("public.png"),1,nullptr);
    bool ok = false;
    if (dest) {
        CGImageDestinationAddImage(dest,image,nullptr);
        ok = CGImageDestinationFinalize(dest);
        CFRelease(dest);
    }
    CGImageRelease(image);
    CGColorSpaceRelease(space);
    return ok;
}
} // namespace

int main(int argc, char **argv) { @autoreleasepool {
    if (argc!=2) { fprintf(stderr,"Usage: arches-icon destination.icns|destination.iconset\n"); return 1; }
    auto destination = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
    bool keep = [destination.pathExtension isEqualToString:@"iconset"];
    auto manager = NSFileManager.defaultManager;
    auto name = [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"iconset"];
    auto temp = keep ? destination : [manager.temporaryDirectory URLByAppendingPathComponent:name];
    NSError *error = nil;
    if (![manager createDirectoryAtURL:temp withIntermediateDirectories:NO attributes:nil error:&error]) {
        NSLog(@"%@",error); return 2;
    }
    @try {
        for (int size : {16,32,128,256,512}) for (int scale : {1,2}) {
            auto file = [NSString stringWithFormat:@"icon_%dx%d%@.png",size,size,scale==2?@"@2x":@""];
            if (!png([temp URLByAppendingPathComponent:file],size*scale)) return 3;
        }
        NSTask *tool = [NSTask new];
        tool.executableURL = [NSURL fileURLWithPath:@"/usr/bin/iconutil"];
        if (keep) return 0;
        tool.arguments = @[@"-c",@"icns",@"-o",destination.path,temp.path];
        if (![tool launchAndReturnError:&error]) { NSLog(@"%@",error); return 4; }
        [tool waitUntilExit];
        return tool.terminationStatus;
    } @finally {
        if (!keep) [manager removeItemAtURL:temp error:nil];
    }
} }
