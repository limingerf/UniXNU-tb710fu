// SPDX-License-Identifier: BSD-2-Clause-Patent
// Build for arm64e with ARC, Foundation, IOKit and Metal. Pass the absolute
// NativeMetal executable path and, for a pre-change run, "baseline".
#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <Metal/Metal.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <unistd.h>

@interface NSObject (NativePort)
- (instancetype)initWithAcceleratorPort:(io_service_t)port;
@end

enum { Slice = 65536, Slots = 128 };

static id root(id<MTLBuffer> b) {
    Ivar ivar = class_getInstanceVariable(object_getClass(b), "_smallSlab");
    return ivar ? object_getIvar(b, ivar) : nil;
}

static BOOL match(id<MTLBuffer> b, unsigned char pattern) {
    if (!b || !b.contents || b.length != Slice) return NO;
    const unsigned char *p = b.contents;
    for (NSUInteger i = 0; i < Slice; i++) if (p[i] != pattern) return NO;
    return YES;
}

static int exercise(id<MTLDevice> dev, BOOL baseline) {
    // Keep one slab live throughout expiry. Weak references count real parent
    // BO owners and do not retain either the test buffers or their storage.
    NSHashTable *released = [NSHashTable weakObjectsHashTable];
    __weak id anchor = nil;
    NSUInteger base = dev.currentAllocatedSize;
    @autoreleasepool {
        id<MTLBuffer> guard = [dev newBufferWithLength:Slice options:MTLResourceStorageModeShared];
        if (!guard || !guard.contents || !(anchor = root(guard))) return 10;
        memset(guard.contents, 0x5a, Slice);
        @autoreleasepool {
            NSMutableArray *held = [NSMutableArray arrayWithCapacity:Slots];
            for (int i = 0; i < Slots; i++) {
                id<MTLBuffer> b = [dev newBufferWithLength:Slice options:MTLResourceStorageModeShared];
                if (!match(b, 0) || !root(b)) return 11;
                if (root(b) != anchor) [released addObject:root(b)];
                memset(b.contents, i + 1, Slice);
                [held addObject:b];
            }
            printf("base=%lu peak=%lu allocated_slabs=%lu\n", (unsigned long)base,
                   (unsigned long)dev.currentAllocatedSize, (unsigned long)released.allObjects.count);
            if (released.allObjects.count != 32) return 12;
        }
        // An immediate reallocation must still be zeroed, even when recycled.
        @autoreleasepool {
            for (int i = 0; i < 8; i++) {
                id<MTLBuffer> b = [dev newBufferWithLength:Slice options:MTLResourceStorageModeShared];
                if (!match(b, 0)) return 13;
            }
        }
        for (int i = 0; i <= 12; i++) {
            if (i) usleep(250000);
            @autoreleasepool {
                NSUInteger left = released.allObjects.count;
                printf("ms=%d idle=%lu bytes=%lu\n", i * 250, (unsigned long)left,
                       (unsigned long)dev.currentAllocatedSize);
                if (!anchor || !match(guard, 0x5a) || root(guard) != anchor) return 14;
                if (!baseline && i == 12 && left) return 15;
            }
        }
    }
    if (!baseline) {
        for (int i = 0; i < 12; i++) {
            usleep(250000);
            @autoreleasepool { if (!anchor) break; }
        }
        if (anchor) return 16;
    }
    printf("final=%lu\n", (unsigned long)dev.currentAllocatedSize);
    return 0;
}

int main(int argc, char **argv) { @autoreleasepool {
    if (argc != 2 && (argc != 3 || strcmp(argv[2], "baseline"))) return 64;
    if (!dlopen(argv[1], RTLD_NOW | RTLD_LOCAL)) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    Class klass = NSClassFromString(@"NativeAdrenoMetalDevice");
    Dl_info image = {};
    if (!klass || !dladdr((__bridge const void *)klass, &image) || strcmp(image.dli_fname, argv[1])) return 2;
    io_service_t port = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AGXAccelerator"));
    if (!port) return 3;
    id<MTLDevice> dev = [[klass alloc] initWithAcceleratorPort:port];
    IOObjectRelease(port);
    if (!dev) return 4;
    return exercise(dev, argc == 3);
}}
