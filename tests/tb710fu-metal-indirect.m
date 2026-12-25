// SPDX-License-Identifier: BSD-2-Clause-Patent
// Build for arm64e. DRIVER [frames [rebind|offset|mixed]] exercises a 20-tile RGBA8 + D32F pass.
// Each indirect record covers a different 80x80 square. Read back the entire grid.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <IOSurface/IOSurface.h>
#import <IOKit/IOKitLib.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <time.h>

@interface NSObject (NativePort)
- (instancetype)initWithAcceleratorPort:(io_service_t)port;
- (id<MTLBuffer>)newBufferWithIOSurface:(IOSurfaceRef)surface;
@end

#include <mach/mach.h>
#include <unistd.h>

// Optional samples around a real GPU submission. currentAllocatedSize counts
// Metal resources. Wired pages also include private backend scratch and OS noise.
static void memorySample(id<MTLDevice> dev, int second) {
    vm_statistics64_data_t v = {};
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    host_t host = mach_host_self();
    kern_return_t kr = host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&v, &count);
    mach_port_deallocate(mach_task_self(), host);
    if (kr != KERN_SUCCESS) { fprintf(stderr, "host_statistics64: %d\n", kr); exit(12); }
    printf("memory second=%d metal=%llu wired=%llu\n", second,
           (unsigned long long)dev.currentAllocatedSize, (unsigned long long)v.wire_count * vm_page_size);
}
static uint64_t ns(void) { return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW); }
// Opt-in CPU timers keep GPU waits and preemption out of the encode cost.
// The process clock also accounts for work on the driver submission thread.
static uint64_t cpuTime(clockid_t clock) {
    struct timespec t;
    if (clock_gettime(clock, &t)) { perror("clock_gettime"); exit(13); }
    return (uint64_t)t.tv_sec * 1000000000ull + t.tv_nsec;
}
enum { W = 3200, H = 2000, Side = 80, Cols = W/Side, Rows = H/Side, N = Cols*Rows };
static id<MTLBuffer> stream(id<MTLDevice> dev, BOOL color) {
    IOSurfaceRef s = IOSurfaceCreate((__bridge CFDictionaryRef)@{
        (__bridge NSString *)kIOSurfaceWidth:@128, (__bridge NSString *)kIOSurfaceHeight:@64,
        (__bridge NSString *)kIOSurfaceBytesPerElement:@4, (__bridge NSString *)kIOSurfaceBytesPerRow:@512,
        (__bridge NSString *)kIOSurfacePixelFormat:@(0x42475241)
    });
    if (!s || IOSurfaceLock(s, 0, NULL)) return nil;
    float *v = IOSurfaceGetBaseAddress(s);
    for (int i=0; i<N; ++i) for (int k=0; k<4; ++k) {
        *v++ = color ? (i & 1) : (i%Cols + (k&1)) * (2.0f/Cols) - 1.0f;
        *v++ = color ? ((i>>1) & 1) : 1.0f - (i/Cols + (k>>1)) * (2.0f/Rows);
    }
    IOSurfaceUnlock(s, 0, NULL);
    id<MTLBuffer> buf = [(id)dev newBufferWithIOSurface:s];
    CFRelease(s);
    return buf;
}
static id<MTLTexture> target(id<MTLDevice> dev, MTLPixelFormat format) {
    MTLTextureDescriptor *td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
        width:W height:H mipmapped:NO];
    td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    td.storageMode = MTLStorageModePrivate;
    return [dev newTextureWithDescriptor:td];
}
static int shiftAt(int i) { return i+1 < N ? ((i/7)&1) : 0; }
static BOOL directFirst(int i) { return i%17 == 5 && i+1 < N && i%Cols != 0; }
int main(int argc, char **argv) { @autoreleasepool {
    if (argc < 2 || argc > 4) return 64;
    BOOL rebind = argc == 4 && !strcmp(argv[3], "rebind");
    BOOL offset = argc == 4 && !strcmp(argv[3], "offset");
    BOOL mixed = argc == 4 && !strcmp(argv[3], "mixed");
    if (argc == 4 && !rebind && !offset && !mixed) return 64;
    int frames = argc > 2 ? atoi(argv[2]) : 3;
    if (frames < 1 || frames > 2000) return 64;
    if (!dlopen(argv[1], RTLD_NOW | RTLD_LOCAL)) { fprintf(stderr, "%s\n",dlerror()); return 1; }
    Class klass = NSClassFromString(@"NativeAdrenoMetalDevice");
    Dl_info image = {};
    if (!klass || !dladdr((__bridge const void *)klass, &image) || strcmp(image.dli_fname, argv[1])) return 2;
    io_service_t port = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AGXAccelerator"));
    if (!port) return 3;
    id<MTLDevice> dev = [[klass alloc] initWithAcceleratorPort:port];
    IOObjectRelease(port);
    if (!dev) return 4;
    NSError *err = nil;
    NSString *src = @"#include <metal_stdlib>\nusing namespace metal;\n"
        "struct In { float2 pos [[attribute(0)]]; float2 rg [[attribute(1)]]; };"
        "struct Out { float4 pos [[position]]; float2 rg; };"
        "vertex Out vs(In v [[stage_in]]) { return {float4(v.pos,0.5,1),v.rg}; }"
        "fragment float4 fs(Out v [[stage_in]]) { return float4(v.rg,1,1); }";
    id<MTLLibrary> lib = [dev newLibraryWithSource:src options:nil error:&err];
    if (!lib) { NSLog(@"library %@",err); return 5; }
    MTLRenderPipelineDescriptor *pd = [MTLRenderPipelineDescriptor new];
    pd.vertexFunction = [lib newFunctionWithName:@"vs"];
    pd.fragmentFunction = [lib newFunctionWithName:@"fs"];
    pd.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
    pd.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    pd.vertexDescriptor = [MTLVertexDescriptor vertexDescriptor];
    for (int i=0;i<2;++i) {
        pd.vertexDescriptor.attributes[i].format = MTLVertexFormatFloat2;
        pd.vertexDescriptor.attributes[i].bufferIndex = i;
        pd.vertexDescriptor.layouts[i].stride = 8;
    }
    pd.vertexDescriptor.layouts[1].stepFunction = MTLVertexStepFunctionPerInstance;
    pd.vertexDescriptor.layouts[1].stepRate = 1;
    pd.vertexDescriptor.layouts[1].stride = 32;
    id<MTLRenderPipelineState> ps = [dev newRenderPipelineStateWithDescriptor:pd error:&err];
    if (!ps) { NSLog(@"pipeline %@",err); return 6; }
    MTLDepthStencilDescriptor *dd = [MTLDepthStencilDescriptor new];
    dd.depthCompareFunction = MTLCompareFunctionLess;
    dd.depthWriteEnabled = YES;
    id<MTLDepthStencilState> ds = [dev newDepthStencilStateWithDescriptor:dd];
    id<MTLBuffer> pos = stream(dev, NO), rg = stream(dev, YES);
    id<MTLTexture> tex = target(dev, MTLPixelFormatRGBA8Unorm);
    id<MTLTexture> depth = target(dev, MTLPixelFormatDepth32Float);
    const uint16_t indices[] = {0,1,2,1,3,2, 4,5,6,5,7,6};
    id<MTLBuffer> ib = [dev newBufferWithBytes:indices length:sizeof(indices) options:MTLResourceStorageModeShared];
    id<MTLBuffer> args = [dev newBufferWithLength:N*sizeof(MTLDrawIndexedPrimitivesIndirectArguments)
                                          options:MTLResourceStorageModeShared];
    id<MTLBuffer> pixels = [dev newBufferWithLength:W*H*4 options:MTLResourceStorageModeShared];
    id<MTLCommandQueue> q = [dev newCommandQueue];
    if (!ds || !pos || !rg || !tex || !depth || !ib || !args || !pixels || !q) return 7;
    MTLDrawIndexedPrimitivesIndirectArguments *a = args.contents;
    for (int i=0;i<N;++i) a[i] = (MTLDrawIndexedPrimitivesIndirectArguments){
        .indexCount = i%73 ? 6u : 0u, .instanceCount = i%97 ? 1u : 0u, .indexStart = (i%2)*6,
        .baseVertex = 4*(i-i%2), .baseInstance = i };
    MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
    rp.colorAttachments[0].texture = tex;
    rp.colorAttachments[0].loadAction = MTLLoadActionClear;
    rp.colorAttachments[0].clearColor = MTLClearColorMake(0,0,0,1);
    rp.colorAttachments[0].storeAction = MTLStoreActionStore;
    rp.depthAttachment.texture = depth;
    rp.depthAttachment.loadAction = MTLLoadActionClear;
    rp.depthAttachment.storeAction = MTLStoreActionStore;
    rp.depthAttachment.clearDepth = 1.0;
    BOOL sample = getenv("TB710FU_GRID_MEMORY") != NULL;
    BOOL cpu = getenv("TB710FU_GRID_CPU") != NULL;
    if (sample) memorySample(dev, -1);
    for (int f=0;f<frames;++f) { @autoreleasepool {
        uint64_t p0 = cpu ? cpuTime(CLOCK_PROCESS_CPUTIME_ID) : 0;
        uint64_t c0 = cpu ? cpuTime(CLOCK_THREAD_CPUTIME_ID) : 0;
        uint64_t t0 = ns();
        id<MTLCommandBuffer> cb = [q commandBuffer];
        id<MTLRenderCommandEncoder> enc = [cb renderCommandEncoderWithDescriptor:rp];
        if (!enc) return 8;
        [enc setRenderPipelineState:ps];
        [enc setDepthStencilState:ds];
        for (int i=0;i<N;++i) {
            if (rebind || i==0) {
                [enc setVertexBuffer:pos offset:0 atIndex:0];
                [enc setVertexBuffer:rg offset:0 atIndex:1];
            }
            if (i%Cols==0) [enc setScissorRect:(MTLScissorRect){0,(NSUInteger)(i/Cols*Side),W,Side}];
            if (offset && i && shiftAt(i) != shiftAt(i-1)) {
                [enc setVertexBufferOffset:32*shiftAt(i) atIndex:1];
            }
            if (mixed && directFirst(i)) {
                // The direct draw has the same depth and a different color.
                // With CompareLess it must win, including when queued in a run.
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:6 indexType:MTLIndexTypeUInt16
                    indexBuffer:ib indexBufferOffset:0 instanceCount:1 baseVertex:4*i baseInstance:i+1];
            }
            [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexType:MTLIndexTypeUInt16
                indexBuffer:ib indexBufferOffset:0 indirectBuffer:args indirectBufferOffset:i*sizeof(*a)];
        }
        [enc endEncoding];
        uint64_t t1 = ns();
        uint64_t c1 = cpu ? cpuTime(CLOCK_THREAD_CPUTIME_ID) : 0;
        [cb commit];
        uint64_t t2 = ns();
        uint64_t c2 = cpu ? cpuTime(CLOCK_THREAD_CPUTIME_ID) : 0;
        [cb waitUntilCompleted];
        uint64_t t3 = ns();
        if (cpu) {
            uint64_t c3 = cpuTime(CLOCK_THREAD_CPUTIME_ID);
            uint64_t p3 = cpuTime(CLOCK_PROCESS_CPUTIME_ID);
            printf("cpu_ns %d encode=%llu commit=%llu wait=%llu process=%llu\n",
                   f, c1-c0, c2-c1, c3-c2, p3-p0);
        }
        if (cb.status != MTLCommandBufferStatusCompleted) { NSLog(@"command %@",cb.error); return 9; }
        printf("frame %d %llu %llu %llu %llu\n",f,t1-t0,t2-t1,t3-t2,t3-t0);
        if (f!=frames-1 && frames>6) continue;
        cb = [q commandBuffer];
        id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
        [blit copyFromTexture:tex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0)
            sourceSize:MTLSizeMake(W,H,1) toBuffer:pixels destinationOffset:0
            destinationBytesPerRow:W*4 destinationBytesPerImage:W*H*4];
        [blit endEncoding];
        [cb commit];
        [cb waitUntilCompleted];
        if (cb.status != MTLCommandBufferStatusCompleted) return 10;
        const uint32_t *p = pixels.contents;
        unsigned errors = 0;
        for (int y=0;y<H;++y) for (int x=0;x<W;++x) {
            int i = (y/Side)*Cols + x/Side;
            BOOL direct = mixed && directFirst(i);
            int c = i + (offset ? shiftAt(i) : direct);
            uint32_t want = direct || (i%73 && i%97)
                ? (0xffff0000u | (c&1 ? 255u : 0u) | (c&2 ? 65280u : 0u)) : 0xff000000u;
            if (p[y*W+x]!=want && !errors++) fprintf(stderr,"first (%d,%d) got %08x want %08x\n",x,y,p[y*W+x],want);
        }
        printf("mismatch=%u/%u\n",errors,W*H);
        if (errors) return 11;
    }}
    if (sample) {
        for (int i=0; i<=8; ++i) {
            if (i) sleep(1);
            memorySample(dev, i);
        }
    }
    return 0;
}}
