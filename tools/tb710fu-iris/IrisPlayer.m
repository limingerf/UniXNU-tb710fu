#import <AVKit/AVKit.h>
#import <AVFoundation/AVFoundation.h>
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@interface PlayerDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate, WKNavigationDelegate>
@property(strong) NSWindow *window;
@property(strong) AVPlayerView *view;
@property(strong) WKWebView *web;
@property(strong) NSTextField *address;
@property(strong) NSButton *switchMode;
@property(strong) NSView *container;
@property(strong) AVPlayerItem *observed;
@end

@implementation PlayerDelegate
- (void)applicationWillFinishLaunching:(NSNotification *)notification {
    NSMenu *menu = [NSMenu new];
    for (NSString *title in @[@"Iris Player", @"文件", @"窗口"]) {
        NSMenuItem *item = [menu addItemWithTitle:title action:nil keyEquivalent:@""];
        item.submenu = [[NSMenu alloc] initWithTitle:title];
    }
    [[menu itemAtIndex:0].submenu addItemWithTitle:@"退出 Iris Player" action:@selector(terminate:) keyEquivalent:@"q"];
    [[menu itemAtIndex:1].submenu addItemWithTitle:@"打开视频…" action:@selector(choose:) keyEquivalent:@"o"].target = self;
    [[menu itemAtIndex:1].submenu addItemWithTitle:@"打开网页…" action:@selector(focus:) keyEquivalent:@"l"].target = self;
    NSMenu *edit = [[NSMenu alloc] initWithTitle:@"编辑"];
    [menu insertItemWithTitle:@"编辑" action:nil keyEquivalent:@"" atIndex:2].submenu = edit;
    [edit addItemWithTitle:@"拷贝" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"粘贴" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"全选" action:@selector(selectAll:) keyEquivalent:@"a"];
    [[menu itemAtIndex:3].submenu addItemWithTitle:@"关闭" action:@selector(performClose:) keyEquivalent:@"w"];
    NSApp.mainMenu = menu;
    NSRect frame = NSMakeRect(0, 0, 960, 540);
    self.window = [[NSWindow alloc] initWithContentRect:frame styleMask:
        NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable |
        NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    self.window.releasedWhenClosed = NO;
    self.window.delegate = self;
    self.window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    self.view = [[AVPlayerView alloc] initWithFrame:frame];
    self.view.controlsStyle = AVPlayerViewControlsStyleFloating;
    self.view.showsFullScreenToggleButton = YES;
    self.window.contentMinSize = NSMakeSize(540, 300);
    self.window.title = @"Iris Player";
    NSView *root = self.window.contentView;
    self.address = [NSTextField textFieldWithString:@""];
    self.address.placeholderString = @"输入 HTTPS 网页地址后回车";
    self.address.target = self;
    self.address.cell.sendsActionOnEndEditing = NO;
    self.address.action = @selector(navigate:);
    self.switchMode = [NSButton buttonWithTitle:@"原生播放" target:self action:@selector(toggle:)];
    self.switchMode.enabled = NO;
    NSButton *file = [NSButton buttonWithTitle:@"打开文件…" target:self action:@selector(choose:)];
    NSStackView *bar = [NSStackView stackViewWithViews:@[file,self.address,self.switchMode]];
    bar.orientation = NSUserInterfaceLayoutOrientationHorizontal;
    self.container = [NSView new];
    bar.translatesAutoresizingMaskIntoConstraints = self.container.translatesAutoresizingMaskIntoConstraints = NO;
    [root addSubview:bar];
    [root addSubview:self.container];
    [NSLayoutConstraint activateConstraints:@[
        [bar.topAnchor constraintEqualToAnchor:root.topAnchor constant:8],
        [bar.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:10],
        [bar.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-10],
        [self.container.topAnchor constraintEqualToAnchor:bar.bottomAnchor constant:8],
        [self.container.bottomAnchor constraintEqualToAnchor:root.bottomAnchor],
        [self.container.leadingAnchor constraintEqualToAnchor:root.leadingAnchor],
        [self.container.trailingAnchor constraintEqualToAnchor:root.trailingAnchor]]];
    self.view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    self.view.frame = self.container.bounds;
    [self.container addSubview:self.view];
    [self.window center];
}
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    [self.window makeKeyAndOrderFront:nil];
    if (!self.view.player) {
        [self prepareBrowser];
        [self showPage];
        // Render a single WebGL frame while the address field is idle. Navigation
        // can replace this local document immediately, even before the first draw.
        [self.web loadHTMLString:@"<!doctype html><meta charset=utf-8><style>"
            "body{background:#142437;color:#edf5ff;font:17px system-ui;padding:9%}"
            "canvas{border-radius:12px}p{color:#bbcede;line-height:1.7}</style>"
            "<canvas width=72 height=12></canvas><h1>Iris Player</h1>"
            "<p>输入 HTTPS 网页地址，载入视频后点击「原生播放」。<br>"
            "支持公开的视频直链。网页会话仅在本次使用期间保留。</p>"
            "<script>const gl=document.querySelector('canvas').getContext('webgl2');"
            "if(gl){gl.clearColor(.28,.85,.78,1);gl.clear(gl.COLOR_BUFFER_BIT)}</script>" baseURL:nil];
        [self focus:nil];
    }
}
- (void)focus:(id)sender { [self.address selectText:nil]; }
- (void)notice:(NSString *)text {
    NSAlert *a = [NSAlert new];
    a.messageText = text;
    [a beginSheetModalForWindow:self.window completionHandler:nil];
}
- (void)showPage {
    [self.view.player pause];
    if (self.observed) [self.observed removeObserver:self forKeyPath:@"status"];
    self.observed = nil;
    self.view.player = nil;
    self.view.hidden = YES;
    self.web.hidden = NO;
    self.switchMode.title = @"原生播放";
    self.window.title = @"Iris Player";
}
- (void)prepareBrowser {
    if (self.web) return;
    WKWebViewConfiguration *cfg = [WKWebViewConfiguration new];
    cfg.websiteDataStore = WKWebsiteDataStore.nonPersistentDataStore;
    self.web = [[WKWebView alloc] initWithFrame:self.container.bounds configuration:cfg];
    self.web.navigationDelegate = self;
    self.web.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    self.web.allowsBackForwardNavigationGestures = YES;
    [self.container addSubview:self.web];
}
- (void)navigate:(id)sender {
    NSString *s = [self.address.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if (!s.length) return;
    if (![s containsString:@"://"]) s = [@"https://" stringByAppendingString:s];
    NSURL *url = [NSURL URLWithString:s];
    if (![url.scheme.lowercaseString isEqual:@"https"] || !url.host.length || url.user || url.password) {
        [self notice:@"请输入有效的 HTTPS 网页地址"]; return;
    }
    [self prepareBrowser];
    [self showPage];
    [self.web loadRequest:[NSURLRequest requestWithURL:url]];
}
- (void)webView:(WKWebView *)web didFinishNavigation:(WKNavigation *)navigation {
    if (![web.URL.scheme.lowercaseString isEqual:@"https"]) return;
    if (!self.address.currentEditor) self.address.stringValue = web.URL.absoluteString ?: @"";
    self.switchMode.enabled = YES;
}
- (void)webView:(WKWebView *)web didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error {
    if (error.code != NSURLErrorCancelled) [self notice:error.localizedDescription];
}
- (void)toggle:(id)sender {
    if (self.view.player) { [self showPage]; return; }
    NSURL *page = self.web.URL;
    if (![page.scheme.lowercaseString isEqual:@"https"]) return;
    NSString *script = @"(()=>{const v=[...document.querySelectorAll('video')]"
        ".filter(x=>(x.currentSrc||x.src)&&!x.mediaKeys&&!x.srcObject)"
        ".sort((a,b)=>Number(a.paused)-Number(b.paused)||b.clientWidth-a.clientWidth)[0];"
        "return v?[v.currentSrc||v.src,Number.isFinite(v.currentTime)?v.currentTime:0]:null})()";
    [self.web evaluateJavaScript:script inFrame:nil inContentWorld:WKContentWorld.defaultClientWorld completionHandler:^(id value,NSError *error){
        if (![page isEqual:self.web.URL] || self.view.player) return;
        if (![value isKindOfClass:NSArray.class] || [value count] != 2 || ![value[0] isKindOfClass:NSString.class]) {
            [self notice:@"请先在网页中加载可直接播放的视频"]; return;
        }
        NSURL *url = [NSURL URLWithString:value[0]];
        if (![url.scheme.lowercaseString isEqual:@"https"] || !url.host.length || url.user || url.password) {
            [self notice:@"仅支持 HTTPS 视频直链，暂不支持 blob、加密流或媒体流对象"]; return;
        }
        double position = [value[1] isKindOfClass:NSNumber.class] ? [value[1] doubleValue] : 0;
        NSAlert *a = [NSAlert new];
        a.messageText = [NSString stringWithFormat:@"用原生播放器打开来自 %@ 的视频？",url.host];
        a.informativeText = @"播放器独立请求视频，不继承网页登录状态。";
        [a addButtonWithTitle:@"播放"]; [a addButtonWithTitle:@"取消"];
        [a beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse choice){
            if (choice != NSAlertFirstButtonReturn || ![page isEqual:self.web.URL]) return;
            [self play:url];
            if (position > 0 && isfinite(position)) [self.view.player seekToTime:CMTimeMakeWithSeconds(position,600)];
        }];
    }];
}
- (void)observeValueForKeyPath:(NSString *)path ofObject:(id)object change:(NSDictionary *)change context:(void *)context {
    if (object == self.observed && self.observed.status == AVPlayerItemStatusFailed)
        dispatch_async(dispatch_get_main_queue(), ^{
            if (object != self.observed) return;
            NSString *message = self.observed.error.localizedDescription ?: @"无法播放视频";
            if (self.web) [self showPage];
            [self notice:message];
        });
}
- (void)choose:(id)sender {
    NSOpenPanel *panel = NSOpenPanel.openPanel;
    panel.allowedContentTypes = @[UTTypeMovie];
    if ([panel runModal] == NSModalResponseOK) [self play:panel.URL];
}
- (void)play:(NSURL *)url {
    if (!url.isFileURL && ![url.scheme.lowercaseString isEqual:@"https"]) return;
    [self showPage];
    [self.web pauseAllMediaPlaybackWithCompletionHandler:nil];
    self.web.hidden = YES;
    self.view.hidden = NO;
    self.switchMode.title = @"返回网页";
    self.switchMode.enabled = self.web != nil;
    self.window.title = url.isFileURL ? url.lastPathComponent : url.host;
    self.view.player = [AVPlayer playerWithURL:url];
    self.observed = self.view.player.currentItem;
    [self.observed addObserver:self forKeyPath:@"status" options:NSKeyValueObservingOptionInitial context:NULL];
    [self.window makeKeyAndOrderFront:nil];
    [self.view.player play];
}
- (void)application:(NSApplication *)app openURLs:(NSArray<NSURL *> *)urls {
    if (urls.firstObject.isFileURL) [self play:urls.firstObject];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender { return YES; }
@end

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __attribute__((objc_precise_lifetime)) PlayerDelegate *delegate = [PlayerDelegate new];
        NSApp.delegate = delegate;
        [NSApp run];
    }
    return 0;
}
