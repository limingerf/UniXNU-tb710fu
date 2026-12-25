// SPDX-License-Identifier: BSD-2-Clause-Patent
#import <AVFoundation/AVFoundation.h>
#import <VideoToolbox/VideoToolbox.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <time.h>
#include <string.h>

struct DecodeCounts {
    atomic_uint pictures;
    atomic_uint errors;
    atomic_uint format;
    atomic_uint_fast64_t first_ns;
    atomic_uint_fast64_t last_ns;
};

static void picture(void *context, void *sample, OSStatus status, VTDecodeInfoFlags flags,
                    CVImageBufferRef image, CMTime pts, CMTime duration)
{
    (void)sample;
    (void)pts;
    (void)duration;
    struct DecodeCounts *counts = context;
    if (status != noErr || (flags & kVTDecodeInfo_FrameDropped) || !image)
        atomic_fetch_add_explicit(&counts->errors, 1u, memory_order_relaxed);
    else {
        uint64_t now = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW);
        uint_fast64_t zero = 0;
        atomic_compare_exchange_strong(&counts->first_ns, &zero, now);
        atomic_store(&counts->last_ns, now);
        atomic_store(&counts->format, CVPixelBufferGetPixelFormatType(image));
        atomic_fetch_add_explicit(&counts->pictures, 1u, memory_order_relaxed);
    }
}

static AVAssetTrack *video_track(AVURLAsset *asset)
{
    __block AVAssetTrack *track = nil;
    dispatch_semaphore_t ready = dispatch_semaphore_create(0);
    [asset loadTracksWithMediaType:AVMediaTypeVideo
                 completionHandler:^(NSArray<AVAssetTrack *> *tracks, NSError *error) {
        if (error) fprintf(stderr, "%s\n", error.localizedDescription.UTF8String);
        track = tracks.firstObject;
        dispatch_semaphore_signal(ready);
    }];
    if (dispatch_semaphore_wait(ready, dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC))) return nil;
    return track;
}

static uint64_t now_ns(void)
{
    return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW);
}

static int verify_clip(NSString *path, bool firstFrame)
{
    const uint64_t started = now_ns();
    AVURLAsset *asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil];
    AVAssetTrack *track = video_track(asset);
    if (!track) {
        fputs("Could not load a video track\n", stderr);
        return 1;
    }

    const uint64_t trackReady = now_ns();
    AVAssetReader *reader = [[AVAssetReader alloc] initWithAsset:asset error:NULL];
    AVAssetReaderTrackOutput *output = [[AVAssetReaderTrackOutput alloc] initWithTrack:track
                                                                      outputSettings:nil];
    if (!reader || ![reader canAddOutput:output]) {
        fputs("Could not open the compressed video samples\n", stderr);
        return 1;
    }
    [reader addOutput:output];
    if (![reader startReading]) {
        fputs("Could not read the compressed video samples\n", stderr);
        return 1;
    }

    const uint64_t readerReady = now_ns();
    uint64_t firstSample = 0, decoderReady = 0;
    struct DecodeCounts counts = {0};
    VTDecompressionSessionRef decoder = NULL;
    OSStatus status = noErr;
    unsigned submitted = 0;
    unsigned accepted = 0;

    CMSampleBufferRef sample;
    while ((sample = [output copyNextSampleBuffer]) != NULL) {
        // AVAssetReader can return a zero-sample timing marker before the first frame.
        if (CMSampleBufferGetNumSamples(sample) == 0) {
            CFRelease(sample);
            continue;
        }
        if (!decoder) {
            firstSample = now_ns();
            CMFormatDescriptionRef format = CMSampleBufferGetFormatDescription(sample);
            const FourCharCode codec = format ? CMFormatDescriptionGetMediaSubType(format) : 0u;
            if (codec != kCMVideoCodecType_H264 && codec != kCMVideoCodecType_HEVC) {
                fputs("Use an H.264 or HEVC clip\n", stderr);
                CFRelease(sample);
                return 1;
            }
            NSDictionary *requireHardware = @{
                (__bridge NSString *)kVTVideoDecoderSpecification_RequireHardwareAcceleratedVideoDecoder: @YES,
            };
            VTDecompressionOutputCallbackRecord callback = {picture, &counts};
            status = VTDecompressionSessionCreate(kCFAllocatorDefault, format,
                (__bridge CFDictionaryRef)requireHardware, NULL, &callback, &decoder);
            decoderReady = now_ns();
            if (status != noErr) {
                CFRelease(sample);
                break;
            }
        }

        ++submitted;
        status = VTDecompressionSessionDecodeFrame(decoder, sample,
            kVTDecodeFrame_EnableAsynchronousDecompression | kVTDecodeFrame_EnableTemporalProcessing,
            NULL, NULL);
        accepted += (unsigned)CMSampleBufferGetNumSamples(sample);
        CFRelease(sample);
        if (status != noErr || firstFrame) break;
    }

    bool hardware = false;
    if (decoder) {
        const OSStatus flushed = VTDecompressionSessionFinishDelayedFrames(decoder);
        const OSStatus waited = VTDecompressionSessionWaitForAsynchronousFrames(decoder);
        if (status == noErr) status = flushed != noErr ? flushed : waited;
        CFTypeRef property = NULL;
        if (VTSessionCopyProperty(decoder, kVTDecompressionPropertyKey_UsingHardwareAcceleratedVideoDecoder,
                                  kCFAllocatorDefault, &property) == noErr && property)
            hardware = CFEqual(property, kCFBooleanTrue);
        if (property) CFRelease(property);
        VTDecompressionSessionInvalidate(decoder);
        CFRelease(decoder);
    }
    const unsigned decoded = atomic_load_explicit(&counts.pictures, memory_order_relaxed);
    const unsigned errors = atomic_load_explicit(&counts.errors, memory_order_relaxed);
    const uint64_t first = atomic_load(&counts.first_ns), last = atomic_load(&counts.last_ns);
    const unsigned fmt = atomic_load(&counts.format);
    if (decoded > 1 && last > first)
        printf("output=%c%c%c%c callback_fps=%.2f\n", fmt >> 24, (fmt >> 16) & 255,
               (fmt >> 8) & 255, fmt & 255, (decoded - 1) * 1e9 / (last - first));
    printf("hardware=%d submitted=%u input_frames=%u decoded=%u callback_errors=%u status=%d\n",
           hardware, submitted, accepted, decoded, errors, status);
    if (firstFrame) {
        // A single compressed sample can contain more than one frame. Drain the
        // decoder before cancelling and require a callback for every input.
        BOOL readOK = reader.status == AVAssetReaderStatusReading ||
                      reader.status == AVAssetReaderStatusCompleted;
        [reader cancelReading];
        if (!hardware || status != noErr || !readOK || submitted != 1 || !accepted ||
            decoded != accepted || errors || !firstSample || !decoderReady || first < decoderReady)
            return 1;
        printf("track_ms=%.3f reader_ms=%.3f sample_ms=%.3f session_ms=%.3f "
               "decode_ms=%.3f first_output_ms=%.3f\n",
               (trackReady - started) / 1e6, (readerReady - trackReady) / 1e6,
               (firstSample - readerReady) / 1e6, (decoderReady - firstSample) / 1e6,
               (first - decoderReady) / 1e6, (first - started) / 1e6);
        return 0;
    }
    return hardware && status == noErr && reader.status == AVAssetReaderStatusCompleted &&
           accepted > 0 && decoded == accepted && errors == 0 ? 0 : 1;
}

int main(int argc, char **argv)
{
    const bool firstFrame = argc == 3 && !strcmp(argv[1], "--first-frame");
    if (argc != 2 && !firstFrame) {
        fputs("Usage: tb710fu-vt-decode-check [--first-frame] SHORT_H264_OR_HEVC_CLIP\n", stderr);
        return 2;
    }
    @autoreleasepool {
        NSString *path = [NSString stringWithUTF8String:argv[firstFrame ? 2 : 1]];
        return path ? verify_clip(path, firstFrame) : 2;
    }
}
