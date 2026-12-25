// SPDX-License-Identifier: BSD-2-Clause-Patent
// Build with ARC, Foundation, IOKit and Metal for arm64e. Supply an absolute
// NativeMetal executable path. "baseline" tests the earlier lifetime policy.
// "pressure" invokes the device-local warning path, without global VM stress.
#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <Metal/Metal.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <unistd.h>

@interface NSObject (NativePort)
- (instancetype)initWithAcceleratorPort:(io_service_t)port;
- (void)unloadShaderCaches;
- (void)_trimShaderCachesForPressure:(BOOL)force;
@end

static id scratch(id<MTLComputePipelineState> ps) {
    Ivar ivar = class_getInstanceVariable(object_getClass(ps), "_pvtmemBO");
    return ivar ? object_getIvar(ps, ivar) : nil;
}

static int test(id<MTLDevice> dev, BOOL baseline, BOOL pressure) {
    NSError *err = nil;
    // The dynamic read depends on a buffer element. The compiler must keep
    // the whole private array live across the two loops.
    NSString *source = @"#include <metal_stdlib>\nusing namespace metal;\n"
        "kernel void slide(device const uint *in [[buffer(0)]],device uint *out [[buffer(1)]],"
        "uint i [[thread_position_in_grid]]) {"
        " uint a[512]; uint k = in[i];"
        " for(uint j=0; j<512; ++j) { a[j]=in[(i+j)&255] ^ (j*3u); }"
        " uint s=0; for(uint j=0; j<32; ++j) { s+=a[k&511]; k=(k*17u+s); }"
        " out[i]=s; }";
    id<MTLLibrary> lib = [dev newLibraryWithSource:source options:nil error:&err];
    if (!lib) { NSLog(@"library %@", err); return 10; }
    id<MTLFunction> fn = [lib newFunctionWithName:@"slide"];
    id<MTLCommandQueue> q = [dev newCommandQueue];
    uint32_t input[256];
    for (uint32_t i=0; i<256; ++i) input[i] = 3u + 19u * i;
    id<MTLBuffer> src = [dev newBufferWithBytes:input length:sizeof(input) options:MTLResourceStorageModeShared];
    id<MTLBuffer> dst = [dev newBufferWithLength:sizeof(input) options:MTLResourceStorageModeShared];
    if (!fn || !q || !src || !dst || !dst.contents) return 11;
    __weak id weakBO = nil;
    id state = nil;
    id<MTLComputePipelineState> plain = nil;
    id<MTLFunction> copy = nil;
    if (pressure) {
        @autoreleasepool {
            id<MTLCommandBuffer> cb = [q commandBuffer];
            Ivar iv = class_getInstanceVariable(object_getClass(cb), "_deviceState");
            if (!iv || !(state = object_getIvar(cb, iv)) ||
                ![state respondsToSelector:@selector(_trimShaderCachesForPressure:)]) return 18;
        }
        NSString *text = @"#include <metal_stdlib>\nusing namespace metal;\n"
            "kernel void passthrough(device uint *x [[buffer(0)]], uint i [[thread_position_in_grid]])"
            " { x[i] += 1u; }";
        id<MTLLibrary> tiny = [dev newLibraryWithSource:text options:nil error:&err];
        copy = [tiny newFunctionWithName:@"passthrough"];
        if (!copy || !(plain = [dev newComputePipelineStateWithFunction:copy error:&err]) ||
            scratch(plain) || [dev newComputePipelineStateWithFunction:copy error:&err] != plain) return 19;
    }
    for (unsigned n=0; n<3; ++n) {
        @autoreleasepool {
            id<MTLComputePipelineState> ps = [dev newComputePipelineStateWithFunction:fn error:&err];
            if (!ps) { NSLog(@"pipeline %@", err); return 12; }
            if (!scratch(ps)) { fprintf(stderr, "no private spill in compiled kernel\n"); return 13; }
            weakBO = scratch(ps);
            if (pressure) [state _trimShaderCachesForPressure:NO];
            else [(id)dev unloadShaderCaches];
            id<MTLComputePipelineState> twin = [dev newComputePipelineStateWithFunction:fn error:&err];
            if (!twin || twin == ps || scratch(twin) != weakBO) return 14;
            if (pressure) [state _trimShaderCachesForPressure:NO];
            else [(id)dev unloadShaderCaches];
            printf("round=%u shared=1 live=%lu\n", n, (unsigned long)dev.currentAllocatedSize);
            memset(dst.contents, 0, sizeof(input));
            id<MTLCommandBuffer> cb = [q commandBuffer];
            id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
            [enc setComputePipelineState:ps];
            [enc setBuffer:src offset:0 atIndex:0];
            [enc setBuffer:dst offset:0 atIndex:1];
            [enc dispatchThreadgroups:MTLSizeMake(4,1,1) threadsPerThreadgroup:MTLSizeMake(64,1,1)];
            [enc endEncoding];
            if (pressure) {
                // A cached-only spill must be evictable. Leave this third PSO
                // in the cache until after the encoded work loses its callers.
                id<MTLComputePipelineState> third = [dev newComputePipelineStateWithFunction:fn error:&err];
                if (!third || third == twin || third == ps || scratch(third) != weakBO) return 20;
                if ([dev newComputePipelineStateWithFunction:fn error:&err] != third) return 21;
            }
            ps = nil;
            twin = nil;
            [cb commit];
            [cb waitUntilCompleted];
            if (cb.status != MTLCommandBufferStatusCompleted) { NSLog(@"command %@", cb.error); return 15; }
            const uint32_t *words = dst.contents;
            for (uint32_t i=0; i<256; ++i) {
                uint32_t s=0, k=input[i];
                for (uint32_t j=0; j<32; ++j) {
                    uint32_t idx=k&511;
                    s += input[(i+idx)&255] ^ (idx*3u);
                    k=k*17u+s;
                }
                if (words[i]!=s) { fprintf(stderr, "mismatch at %u, %u != %u\n", i, words[i], s); return 16; }
            }
        }
        if (pressure) {
            @autoreleasepool { if (!weakBO) return 22; }
            [state _trimShaderCachesForPressure:NO];
            if ([dev newComputePipelineStateWithFunction:copy error:&err] != plain) return 23;
        } else {
            [(id)dev unloadShaderCaches];
        }
        for (unsigned i=0; i<20; ++i) {
            usleep(50000);
            @autoreleasepool { if (!weakBO) break; }
        }
        @autoreleasepool {
            printf("round=%u retained=%d after=%lu mismatch=0/256\n",
                   n, weakBO!=nil, (unsigned long)dev.currentAllocatedSize);
            if (!baseline && weakBO) return 17;
        }
    }
    if (pressure) {
        [state _trimShaderCachesForPressure:YES];
        id<MTLComputePipelineState> next = [dev newComputePipelineStateWithFunction:copy error:&err];
        if (!next || next == plain) return 24;
        puts("pressure warning=retain-light critical=evict-all live-check=pass");
    }
    return 0;
}
int main(int argc, char **argv) { @autoreleasepool {
    BOOL pressure = argc == 3 && !strcmp(argv[2], "pressure");
    BOOL baseline = argc == 3 && !strcmp(argv[2], "baseline");
    if (argc != 2 && !pressure && !baseline) return 64;
    if (!dlopen(argv[1], RTLD_NOW | RTLD_LOCAL)) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    Class klass = NSClassFromString(@"NativeAdrenoMetalDevice");
    Dl_info image = {};
    if (!klass || !dladdr((__bridge const void *)klass, &image) || strcmp(image.dli_fname, argv[1])) return 2;
    io_service_t port = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AGXAccelerator"));
    if (!port) return 3;
    id<MTLDevice> dev = [[klass alloc] initWithAcceleratorPort:port];
    IOObjectRelease(port);
    if (!dev) return 4;
    return test(dev, baseline, pressure);
}}
