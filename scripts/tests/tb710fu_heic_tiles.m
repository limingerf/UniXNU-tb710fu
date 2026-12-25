// SPDX-License-Identifier: BSD-2-Clause-Patent
// Render one local HEIC through ImageIO. Compare the RGB digest with
// the same fixture on a verified fallback path, and check Iris deltas.
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
#include <CommonCrypto/CommonDigest.h>
#include <sys/sysctl.h>

struct Counters {
    unsigned creates, input, delivered, errors, mediaErrors, fault;
};

static unsigned field(const char *section, const char *key) {
    const char *p = section ? strstr(section, key) : NULL;
    if (!p || (strchr(section, '\n') && p >= strchr(section, '\n'))) {
        fprintf(stderr, "Missing counter %s\n", key);
        exit(2);
    }
    const char *start = p + strlen(key);
    char *end;
    unsigned long value = strtoul(start, &end, 0);
    if (end == start || value > UINT32_MAX) exit(2);
    return (unsigned)value;
}

static struct Counters sample(void) {
    char buf[16384] = {0};
    size_t size = sizeof(buf) - 1;
    if (sysctlbyname("hw.tb710fu_iris33_status", buf, &size, NULL, 0)) {
        perror("Iris status");
        exit(2);
    }
    const char *avd = strstr(buf, "iris33-avd:");
    return (struct Counters){
        field(avd, " creates="), field(avd, " in="), field(avd, " delivered="),
        field(avd, " err="), field(strstr(buf, "iris33-vtpv:"), strstr(buf, " ioc_errors=") ? " ioc_errors=" : " ioc_err="),
        field(strstr(buf, "iris33-video:"), " fault=")
    };
}

static int render(NSURL *url, unsigned expected, bool ramp) {
    const struct Counters before = sample();
    CGImageSourceRef src = CGImageSourceCreateWithURL((__bridge CFURLRef)url, NULL);
    if (!src) return 2;
    NSDictionary *opts = @{(__bridge NSString *)kCGImageSourceShouldCacheImmediately: @YES};
    CGImageRef image = CGImageSourceCreateImageAtIndex(src, 0, (__bridge CFDictionaryRef)opts);
    CFRelease(src);
    if (!image) return 2;
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
    if (!w || !h || w > 8192 || h > 8192) {
        CGImageRelease(image);
        return 2;
    }
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, w, h, 8, 4*w, rgb,
                                             (CGBitmapInfo)kCGImageAlphaPremultipliedLast |
                                             (CGBitmapInfo)kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(rgb);
    if (!ctx) {
        CGImageRelease(image);
        return 2;
    }
    CGContextClearRect(ctx, CGRectMake(0, 0, w, h));
    CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), image);
    CGImageRelease(image);
    unsigned char *pixels = CGBitmapContextGetData(ctx);
    unsigned max_rgb = 0, max_alpha = 0;
    if (ramp) {
        if (w != 512 || h != 512) {
            CGContextRelease(ctx);
            return 2;
        }
        // Compare premultiplied samples with writeRamp before clearing alpha.
        for (size_t i = 0; i < w*h; ++i) {
            unsigned stripe = (i % w) / 8;
            double a = (stripe + 1) * 255.0 / 64;
            double ref[] = {a * stripe / 64, a * 0.6, a * 0.8, a};
            for (unsigned c = 0; c < 4; ++c) {
                unsigned err = abs((int)pixels[4*i+c] - (int)(ref[c] + 0.5));
                unsigned *maximum = c == 3 ? &max_alpha : &max_rgb;
                if (*maximum < err) *maximum = err;
            }
        }
    }
    unsigned char rgba[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(pixels, (CC_LONG)(4*w*h), rgba);
    unsigned long long sum = 0;
    for (size_t i = 0; i < 4*w*h; i += 4) {
        sum += pixels[i] + pixels[i+1] + pixels[i+2];
        pixels[i+3] = 0;
    }
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(pixels, (CC_LONG)(4*w*h), digest);
    CGContextRelease(ctx);
    [NSThread sleepForTimeInterval:1];
    const struct Counters after = sample();
    const unsigned creates = after.creates - before.creates;
    const unsigned input = after.input - before.input;
    const unsigned delivered = after.delivered - before.delivered;
    const unsigned errors = after.errors - before.errors;
    const unsigned io = after.mediaErrors - before.mediaErrors;
    const bool ok = creates && input == expected && delivered == expected &&
                    !errors && !io && !after.fault;
    if (ramp) fprintf(stderr, "ramp max_rgb=%u max_alpha=%u\n", max_rgb, max_alpha);
    printf("{\"width\":%zu,\"height\":%zu,\"rgb_sum\":%llu,\"rgbx_sha256\":\"", w, h, sum);
    for (unsigned i = 0; i < sizeof digest; ++i) printf("%02x", digest[i]);
    printf("\",\"rgba_sha256\":\"");
    for (unsigned i = 0; i < sizeof rgba; ++i) printf("%02x", rgba[i]);
    printf("\",\"creates\":%u,\"in\":%u,\"delivered\":%u,\"expected\":%u,"
           "\"err\":%u,\"ioc_err\":%u,\"fault\":%u,\"hardware_passed\":%s}\n",
           creates, input, delivered, expected, errors, io, after.fault, ok ? "true" : "false");
    // Preserve the hardware failure exit code even for correct fallback output.
    if (ramp && (max_rgb > 4 || max_alpha > 1)) return 3;
    return ok ? 0 : 1;
}

// Generate a deterministic RGBA ramp to exercise ImageIO's separate
// HEVC color and alpha decoders. Reuse the exact same file across boots.
static int writeRamp(NSURL *url) {
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, 512, 512, 8, 2048, rgb,
                                            (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(rgb);
    if (!ctx) return 2;
    CGContextClearRect(ctx, CGRectMake(0, 0, 512, 512));
    for (int x = 0; x < 512; x += 8) {
        CGContextSetRGBFillColor(ctx, x / 512., 0.6, 0.8, (x + 8) / 512.);
        CGContextFillRect(ctx, CGRectMake(x, 0, 8, 512));
    }
    CGImageRef image = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    if (!image) return 2;
    NSMutableData *data = [NSMutableData data];
    CGImageDestinationRef dest = CGImageDestinationCreateWithData(
        (__bridge CFMutableDataRef)data, CFSTR("public.heic"), 1, NULL);
    if (dest) CGImageDestinationAddImage(dest, image, NULL);
    CGImageRelease(image);
    if (!dest) return 2;
    bool written = CGImageDestinationFinalize(dest);
    CFRelease(dest);
    if (!written) return 2;
    NSError *error = nil;
    if (![data writeToURL:url options:NSDataWritingWithoutOverwriting error:&error]) {
        fprintf(stderr, "%s\n", error.localizedDescription.UTF8String);
        return 2;
    }
    return 0;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc == 3 && !strcmp(argv[1], "--check-alpha"))
            return render([NSURL fileURLWithPath:@(argv[2])], 4, true);
        if (argc != 3) {
            fprintf(stderr, "usage: %s local.heic expected_hardware_pictures | --make-alpha new.heic | --check-alpha ramp.heic\n", argv[0]);
            return 2;
        }
        if (!strcmp(argv[1], "--make-alpha")) return writeRamp([NSURL fileURLWithPath:@(argv[2])]);
        char *end;
        unsigned long count = strtoul(argv[2], &end, 10);
        if (*end || !count || count > 65536) return 2;
        return render([NSURL fileURLWithPath:@(argv[1])], (unsigned)count, false);
    }
}
