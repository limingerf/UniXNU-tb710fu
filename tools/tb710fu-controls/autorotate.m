#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <IOKit/pwr_mgt/IOPMLib.h>
#import <IOKit/ps/IOPowerSources.h>
#import <IOKit/ps/IOPSKeys.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <notify.h>

static const char *kDirPath = "/Users/Shared/tb710fu_controls";
static const char *kRotPath = "/Users/Shared/tb710fu_controls/autorotate";
static const char *kAlsPath = "/Users/Shared/tb710fu_controls/autobrightness";
static const char *kAlsReqPath = "/Users/Shared/tb710fu_controls/autobrightness.req";
static const char *kTorchPath = "/Users/Shared/tb710fu_controls/torch";
static const char *kTorchReqPath = "/Users/Shared/tb710fu_controls/torch.req";
static const char *kDtwPath = "/Users/Shared/tb710fu_controls/dtw";
static const char *kDtwReqPath = "/Users/Shared/tb710fu_controls/dtw.req";
static const char *kPenPath = "/Users/Shared/tb710fu_controls/pen";
static const char *kPenReqPath = "/Users/Shared/tb710fu_controls/pen.req";
static const char *kNoSleepPath = "/Users/Shared/tb710fu_controls/nosleep";
static const char *kNoSleepReqPath = "/Users/Shared/tb710fu_controls/nosleep.req";
static const char *kNotifyName = "com.tb710fu.controls.changed";
static const int kTorchDefaultMa = 80;

static IOPMAssertionID gBatteryKeepAwakeID = kIOPMNullAssertionID;

typedef int (*DSIsEnabledFunc)(uint32_t, bool *);
typedef int (*DSEnableFunc)(uint32_t, bool);

static DSIsEnabledFunc gDSGetALS = NULL;
static DSEnableFunc gDSSetALS = NULL;

static void initDisplayServices(void) {
    void *ds = dlopen("/System/Library/PrivateFrameworks/DisplayServices.framework/DisplayServices", RTLD_NOW);
    if (ds) {
        gDSGetALS = (DSIsEnabledFunc)dlsym(ds, "DisplayServicesAmbientLightCompensationEnabled");
        gDSSetALS = (DSEnableFunc)dlsym(ds, "DisplayServicesEnableAmbientLightCompensation");
    }
}

static int readFlag(const char *path, int defVal) {
    FILE *f = fopen(path, "r");
    if (!f) return defVal;
    int v = defVal;
    (void)fscanf(f, "%d", &v);
    fclose(f);
    return v != 0 ? 1 : 0;
}

static void writeFlag(const char *path, int val) {
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%d\n", val ? 1 : 0);
    fclose(f);
    chmod(path, 0666);
}

static void syncAutoBrightness(void) {
    if (!gDSGetALS || !gDSSetALS) return;
    // Apply pending request from Control Center widget if present
    FILE *rf = fopen(kAlsReqPath, "r");
    if (rf) {
        int req = 1;
        if (fscanf(rf, "%d", &req) == 1) {
            gDSSetALS(1, req != 0);
            NSLog(@"tb710fu-autorotate: set AutoBrightness -> %d", req != 0);
        }
        fclose(rf);
        unlink(kAlsReqPath);
    }
    bool en = false;
    if (gDSGetALS(1, &en) == 0) {
        int cur = readFlag(kAlsPath, -1);
        if (cur != (en ? 1 : 0)) {
            writeFlag(kAlsPath, en ? 1 : 0);
        }
    }
}

static void syncTorch(void) {
    FILE *rf = fopen(kTorchReqPath, "r");
    if (rf) {
        int req = 0;
        if (fscanf(rf, "%d", &req) == 1) {
            int ma = req ? kTorchDefaultMa : 0;
            if (sysctlbyname("kern.tb710fu_torch", NULL, NULL, &ma, sizeof(ma)) == 0) {
                NSLog(@"tb710fu-autorotate: set Torch -> %d mA", ma);
            } else {
                NSLog(@"tb710fu-autorotate: set Torch failed (errno=%d)", errno);
            }
        }
        fclose(rf);
        unlink(kTorchReqPath);
    }
    int curMa = 0;
    size_t sz = sizeof(curMa);
    if (sysctlbyname("kern.tb710fu_torch", &curMa, &sz, NULL, 0) == 0) {
        int active = curMa > 0 ? 1 : 0;
        if (readFlag(kTorchPath, -1) != active) {
            writeFlag(kTorchPath, active);
        }
    }
}

static void syncDoubleTapWake(void) {
    FILE *rf = fopen(kDtwReqPath, "r");
    if (rf) {
        int req = 1;
        if (fscanf(rf, "%d", &req) == 1) {
            int val = req ? 1 : 0;
            if (sysctlbyname("kern.tb710fu_double_tap_wake", NULL, NULL, &val, sizeof(val)) == 0) {
                NSLog(@"tb710fu-autorotate: set DoubleTapWake -> %d", val);
            } else {
                NSLog(@"tb710fu-autorotate: set DoubleTapWake failed (errno=%d)", errno);
            }
        }
        fclose(rf);
        unlink(kDtwReqPath);
    }
    int cur = 1;
    size_t sz = sizeof(cur);
    if (sysctlbyname("kern.tb710fu_double_tap_wake", &cur, &sz, NULL, 0) == 0) {
        int active = cur ? 1 : 0;
        if (readFlag(kDtwPath, -1) != active) {
            writeFlag(kDtwPath, active);
        }
    }
}

static void syncPen(void) {
    FILE *rf = fopen(kPenReqPath, "r");
    if (rf) {
        int req = 1;
        if (fscanf(rf, "%d", &req) == 1) {
            int val = req ? 1 : 0;
            if (sysctlbyname("kern.tb710fu_pen", NULL, NULL, &val, sizeof(val)) == 0) {
                NSLog(@"tb710fu-autorotate: set Pen -> %d", val);
            } else {
                NSLog(@"tb710fu-autorotate: set Pen failed (errno=%d)", errno);
            }
        }
        fclose(rf);
        unlink(kPenReqPath);
    }
    int cur = 1;
    size_t sz = sizeof(cur);
    if (sysctlbyname("kern.tb710fu_pen", &cur, &sz, NULL, 0) == 0) {
        int active = cur ? 1 : 0;
        if (readFlag(kPenPath, -1) != active) {
            writeFlag(kPenPath, active);
        }
    }
}

static BOOL isOnBatteryPower(void) {
    CFTypeRef info = IOPSCopyPowerSourcesInfo();
    if (!info) return NO;
    CFStringRef src = IOPSGetProvidingPowerSourceType(info);
    BOOL onBatt = (src != NULL && CFEqual(src, CFSTR(kIOPSBatteryPowerValue)));
    CFRelease(info);
    return onBatt;
}

static void syncBatteryKeepAwake(void) {
    FILE *rf = fopen(kNoSleepReqPath, "r");
    if (rf) {
        int req = 0;
        if (fscanf(rf, "%d", &req) == 1) {
            writeFlag(kNoSleepPath, req != 0);
            NSLog(@"tb710fu-autorotate: set BatteryKeepAwake -> %d", req != 0);
        }
        fclose(rf);
        unlink(kNoSleepReqPath);
    }

    int enabled = readFlag(kNoSleepPath, 0);
    int curNoSleep = -1;
    size_t szNoSleep = sizeof(curNoSleep);
    if (sysctlbyname("kern.tb710fu_no_sleep", &curNoSleep, &szNoSleep, NULL, 0) == 0) {
        if ((curNoSleep != 0 ? 1 : 0) != enabled) {
            int val = enabled ? 1 : 0;
            if (sysctlbyname("kern.tb710fu_no_sleep", NULL, NULL, &val, sizeof(val)) == 0) {
                NSLog(@"tb710fu-autorotate: set kern.tb710fu_no_sleep -> %d", val);
            }
        }
    }
    BOOL shouldHold = (enabled != 0);
    if (shouldHold && gBatteryKeepAwakeID == kIOPMNullAssertionID) {
        IOReturn kr = IOPMAssertionCreateWithName(
            kIOPMAssertionTypePreventUserIdleSystemSleep,
            kIOPMAssertionLevelOn,
            CFSTR("TB710FU Battery Keep Awake"),
            &gBatteryKeepAwakeID);
        if (kr == kIOReturnSuccess) {
            NSLog(@"tb710fu-autorotate: acquired BatteryKeepAwake assertion (id=%u)", gBatteryKeepAwakeID);
        } else {
            gBatteryKeepAwakeID = kIOPMNullAssertionID;
            NSLog(@"tb710fu-autorotate: failed to acquire BatteryKeepAwake assertion (0x%x)", kr);
        }
    } else if (!shouldHold && gBatteryKeepAwakeID != kIOPMNullAssertionID) {
        IOPMAssertionRelease(gBatteryKeepAwakeID);
        NSLog(@"tb710fu-autorotate: released BatteryKeepAwake assertion (id=%u)", gBatteryKeepAwakeID);
        gBatteryKeepAwakeID = kIOPMNullAssertionID;
    }
}

static int readGravityTargetRotation(void) {
    char buf[64] = {0};
    size_t sz = sizeof(buf) - 1;
    if (sysctlbyname("kern.tb710fu_gravity", buf, &sz, NULL, 0) != 0) {
        sz = sizeof(buf) - 1;
        if (sysctlbyname("kern.tb710fu_accel", buf, &sz, NULL, 0) != 0)
            return -1;
    }
    int x = 0, y = 0, z = 0;
    if (sscanf(buf, "%d,%d,%d", &x, &y, &z) != 3) return -1;
    int ax = x < 0 ? -x : x;
    int ay = y < 0 ? -y : y;
    int az = z < 0 ? -z : z;
    // Ignore flat/nearly-flat desk poses so the screen never rotates unexpectedly.
    if (az > 7500) return -1;
    // TB710FU IMU: upright landscape (0 deg) has +X down (~+9800).
    if (ax > 6500 && ay < 4000) {
        return (x > 0) ? 0 : 180;
    }
    if (ay > 6500 && ax < 4000) {
        return (y > 0) ? 90 : 270;
    }
    return -1;
}

static void applyDisplayRotation(int targetDeg) {
    uint32_t did = CGMainDisplayID();
    int curDeg = (int)llround(CGDisplayRotation(did));
    if (curDeg == targetDeg) return;

    NSBundle *mp = [NSBundle bundleWithPath:@"/System/Library/PrivateFrameworks/MonitorPanel.framework"];
    [mp load];
    Class mgrCls = NSClassFromString(@"MPDisplayMgr");
    if (!mgrCls) return;
    id mpMgr = [[mgrCls alloc] init];
    if (!mpMgr) return;
    NSArray *displays = [mpMgr performSelector:@selector(displays)];
    id d = displays.firstObject;
    if (!d) return;
    ((void (*)(id, SEL, int))objc_msgSend)(d, @selector(setOrientation:), targetDeg);
    NSLog(@"tb710fu-autorotate: rotated display %d -> %d", curDeg, targetDeg);
}

int main(void) {
    @autoreleasepool {
        mkdir(kDirPath, 0777);
        chmod(kDirPath, 0777);
        initDisplayServices();
        syncAutoBrightness();
        syncTorch();
        syncDoubleTapWake();
        syncPen();
        syncBatteryKeepAwake();

        __block int lastCandidate = -1;
        __block int stableCount = 0;
        __block CFAbsoluteTime lastRotateAt = 0;
        int notifyToken = 0;
        notify_register_check(kNotifyName, &notifyToken);
        NSLog(@"tb710fu-autorotate: started (rot=%d als=%d nosleep=%d)",
              readFlag(kRotPath, 0), readFlag(kAlsPath, 1), readFlag(kNoSleepPath, 0));

        // Pump NSRunLoop so SkyLight/CoreGraphics display notifications keep CGDisplayRotation fresh.
        [NSTimer scheduledTimerWithTimeInterval:0.30 repeats:YES block:^(NSTimer * _Nonnull t) {
            (void)t;
            @autoreleasepool {
                syncAutoBrightness();
                syncTorch();
                syncDoubleTapWake();
                syncPen();
                syncBatteryKeepAwake();
                if (!readFlag(kRotPath, 0)) {
                    lastCandidate = -1;
                    stableCount = 0;
                    return;
                }
                CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
                if (now - lastRotateAt < 2.0) return;
                int target = readGravityTargetRotation();
                if (target >= 0) {
                    if (target == lastCandidate) {
                        stableCount++;
                        if (stableCount == 3) {
                            applyDisplayRotation(target);
                            lastRotateAt = CFAbsoluteTimeGetCurrent();
                        }
                    } else {
                        lastCandidate = target;
                        stableCount = 1;
                    }
                }
            }
        }];
        [[NSRunLoop currentRunLoop] run];
    }
    return 0;
}
