// SPDX-License-Identifier: BSD-2-Clause-Patent
// Build for arm64e. Pass the absolute path of a published NativeMetal executable.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <IOSurface/IOSurface.h>
#import <IOKit/IOKitLib.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <mach/mach.h>
#include <unistd.h>

static void memorySample(int draws) {
    vm_statistics64_data_t v = {};
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    host_t host = mach_host_self();
    kern_return_t kr = host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&v, &count);
    mach_port_deallocate(mach_task_self(), host);
    if (kr != KERN_SUCCESS) { fprintf(stderr, "host_statistics64: %d\n", kr); exit(17); }
    printf("memory draws=%d wired=%llu\n", draws, (unsigned long long)v.wire_count * vm_page_size);
}


@interface NSObject (NativePort)
- (instancetype)initWithAcceleratorPort:(io_service_t)port;
@end
int main(int argc, char **argv) { @autoreleasepool {
    BOOL indirect = argc == 3 && !strcmp(argv[2], "indirect");
    if (argc != 2 && !indirect) return 64;
    void *handle = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!handle) { fprintf(stderr, "load: %s\n",dlerror()); return 1; }
    Class klass = NSClassFromString(@"NativeAdrenoMetalDevice");
    Dl_info image = {};
    if (!klass || !dladdr((__bridge const void *)klass, &image)) return 2;
    if (strcmp(image.dli_fname, argv[1])) return 5;
    printf("Driver %s\n", image.dli_fname);
    io_service_t accelerator = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AGXAccelerator"));
    if (!accelerator) return 3;
    id<MTLDevice> dev = [[klass alloc] initWithAcceleratorPort:accelerator];
    IOObjectRelease(accelerator);
    if (!dev) return 4;
    printf("Device %s\n",dev.name.UTF8String);
    NSError *err = nil;
    NSString *source = @"#include <metal_stdlib>\nusing namespace metal;\n"
        "vertex float4 vs(uint v [[vertex_id]]) {"
        " return float4(v==1?3.0:-1.0, v==2?3.0:-1.0, 0, 1); }"
        "fragment half4 red() { return half4(1,0,0,1); }"
        "fragment half4 swaprb(half4 c [[color(0)]]) { return c.bgra; }";
    id<MTLLibrary> lib = [dev newLibraryWithSource:source options:nil error:&err];
    if (!lib) { NSLog(@"library %@",err); return 6; }
    id<MTLRenderPipelineState> pipes[2];
    for (int i=0; i<2; ++i) {
        MTLRenderPipelineDescriptor *pd = [MTLRenderPipelineDescriptor new];
        pd.vertexFunction = [lib newFunctionWithName:@"vs"];
        pd.fragmentFunction = [lib newFunctionWithName:i ? @"swaprb" : @"red"];
        pd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
        pipes[i] = [dev newRenderPipelineStateWithDescriptor:pd error:&err];
        if (!pipes[i]) { NSLog(@"pipeline %@",err); return 7; }
    }
    const NSUInteger w=3200, h=2000;
    IOSurfaceRef surf = IOSurfaceCreate((__bridge CFDictionaryRef)@{
        (__bridge NSString *)kIOSurfaceWidth:@(w), (__bridge NSString *)kIOSurfaceHeight:@(h),
        (__bridge NSString *)kIOSurfaceBytesPerElement:@4, (__bridge NSString *)kIOSurfaceBytesPerRow:@(4*w),
        (__bridge NSString *)kIOSurfaceAllocSize:@(4*w*h), (__bridge NSString *)kIOSurfacePixelFormat:@(0x42475241)
    });
    if (!surf) return 8;
    MTLTextureDescriptor *td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                               width:w height:h mipmapped:NO];
    td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    id<MTLTexture> tex = [dev newTextureWithDescriptor:td iosurface:surf plane:0];
    id<MTLCommandQueue> q = [dev newCommandQueue];
    if (!tex || !q) return 9;
    // Optional cold-start, threshold and expiry checks. Continue presenting
    // one-draw frames for six seconds after the first larger submission.
    BOOL sample = getenv("TB710FU_FETCH_MEMORY") != NULL;
    id<MTLBuffer> args = nil;
    if (indirect) {
        MTLDrawPrimitivesIndirectArguments a = {3,1,0,0};
        args = [dev newBufferWithBytes:&a length:sizeof(a) options:MTLResourceStorageModeShared];
        if (!args || sample) return 18;
    }
    for (int step=0; step<(sample ? 33 : 6); ++step) { @autoreleasepool {
        int trial = step<6 ? step : (step==32 ? 5 : 0);
        if (step>=6) usleep(250000);
        if (IOSurfaceLock(surf, 0, NULL)) return 10;
        uint32_t *pixels = IOSurfaceGetBaseAddress(surf);
        for (NSUInteger i=0; i<w*h; ++i) pixels[i]=0xff00ff00u;
        if (IOSurfaceUnlock(surf, 0, NULL)) return 11;
        id<MTLCommandBuffer> cb = [q commandBuffer];
        MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = tex;
        rp.colorAttachments[0].loadAction = MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        id<MTLRenderCommandEncoder> enc = [cb renderCommandEncoderWithDescriptor:rp];
        if (!enc) return 12;
        // Alternate ordinary writes and real [[color(0)]] fetches. The final
        // quarter is untouched, so a dropped load or an over-wide draw fails.
        int draws=0;
        for (int j=0; j<=trial; ++j) {
            [enc setRenderPipelineState:pipes[j%2]];
            [enc setScissorRect:(MTLScissorRect){0,0,w*(3-j/2)/4,h}];
            if (indirect && (j & 1)) {
                // Each swap must see the previous write even when the PSO
                // and scissor stay fixed. Exercise both even and odd counts.
                int count = j==3 ? 3 : 2;
                draws += count;
                for (int k=0; k<count; ++k) {
                    [enc drawPrimitives:MTLPrimitiveTypeTriangle indirectBuffer:args indirectBufferOffset:0];
                }
            } else {
                ++draws;
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
            }
        }
        [enc endEncoding];
        if (sample && !step) memorySample(0);
        [cb commit];
        [cb waitUntilCompleted];
        if (cb.status != MTLCommandBufferStatusCompleted) { NSLog(@"command %@",cb.error); return 13; }
        if (sample) memorySample(trial+1);
        if (IOSurfaceLock(surf, kIOSurfaceLockReadOnly, NULL)) return 14;
        pixels = IOSurfaceGetBaseAddress(surf);
        NSUInteger mismatch=0;
        for (NSUInteger x=0; x<w; ++x) {
            uint32_t expected = 0xff00ff00u;
            if (x < w*3/4) {
                // In the indirect case only the middle half-width draw
                // swaps red and blue an odd number of times.
                int last = MIN(trial, x<w/4 ? 5 : (x<w/2 ? 3 : 1));
                BOOL blue = indirect ? last==3 : (last & 1);
                expected = blue ? 0xff0000ffu : 0xffff0000u;
            }
            for (NSUInteger y=0; y<h; ++y) mismatch += pixels[y*w+x] != expected;
        }
        printf("draws=%d mismatch=%lu/%lu samples=%08x,%08x,%08x,%08x\n",draws,
               (unsigned long)mismatch,(unsigned long)(w*h),pixels[0],pixels[w/4],pixels[w/2],pixels[3*w/4]);
        if (IOSurfaceUnlock(surf, kIOSurfaceLockReadOnly, NULL)) return 15;
        if (mismatch) return 16;
    }}
    CFRelease(surf);
    return 0;
}}
