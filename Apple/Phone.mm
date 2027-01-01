#include "../Common.h"

#import <UIKit/UIKit.h>
#import <QuartzCore/CAMetalLayer.h>
#import <QuartzCore/CADisplayLink.h>

@interface UnifyView : UIView
@end

@implementation UnifyView

+ (Class)layerClass {
    return [CAMetalLayer class];
}

- (void)layoutSubviews {
    [super layoutSubviews];

    CGSize size = self.bounds.size;

    if (size.width <= 0 || size.height <= 0) return;
    if (!self.window) return;

    UIScreen* screen = self.window.windowScene.screen;
    CGFloat scale = screen.nativeScale;

    self.contentScaleFactor = scale;

    CAMetalLayer* metal = (CAMetalLayer*)self.layer;

    metal.contentsScale = scale;
    metal.drawableSize = CGSizeMake(round(size.width * scale), round(size.height * scale));
}

// ========================================================
// TOUCH INPUT
// ========================================================

- (void)handleTouch:(UITouch*)touch {
    CGSize size = self.bounds.size;

    if (!touch || size.width <= 0 || size.height <= 0) return;

    CGPoint point = [touch locationInView:self];

    float x = 2.0f * point.x / size.width - 1.0f;
    float y = 2.0f * point.y / size.height - 1.0f;

    switch (touch.phase) {
        case UITouchPhaseBegan:
            EM.press(x, y, animationTime());
            break;

        case UITouchPhaseMoved:
            EM.moveRipple(x, y);
            break;

        case UITouchPhaseEnded:
            EM.moveRipple(x, y);
            EM.release(EM.checkLocation(x, y), animationTime());
            break;

        case UITouchPhaseCancelled:
            EM.release(-1, animationTime());
            break;

        default:
            break;
    }
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self handleTouch:touches.anyObject];
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self handleTouch:touches.anyObject];
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self handleTouch:touches.anyObject];
}

- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    EM.release(-1, animationTime());
}

@end

// ========================================================
// APPLICATION SCENE
// ========================================================

@interface UnifyScene : UIResponder <UIWindowSceneDelegate>

@property(nonatomic, strong) UIWindow* window;

@end

@implementation UnifyScene {
    Application* _app;
    UnifyView* _view;
    CADisplayLink* _displayLink;

    BOOL _ready;
    BOOL _failed;

    uint64_t _frames;
    double _lastReport;
}

- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)options {
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];

    UIViewController* controller = [UIViewController new];

    _view = [[UnifyView alloc] initWithFrame:self.window.bounds];
    _view.multipleTouchEnabled = NO;

    controller.view = _view;

    self.window.rootViewController = controller;

    [self.window makeKeyAndVisible];
}

// ========================================================
// START AND RESUME
// ========================================================

- (void)sceneDidBecomeActive:(UIScene*)scene {
    if (_failed || _displayLink) return;

    [_view setNeedsLayout];

    _frames = 0;
    _lastReport = 0.0;

    _displayLink = [CADisplayLink displayLinkWithTarget:self selector:@selector(render:)];

    if (@available(iOS 15.0, *)) {
        int maximum = self.window.windowScene.screen.maximumFramesPerSecond;
        _displayLink.preferredFrameRateRange = CAFrameRateRangeMake(30, maximum, maximum);
    }

    [_displayLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

// ========================================================
// FRAME EXECUTION
// ========================================================

- (void)render:(CADisplayLink*)sender {
    @autoreleasepool {
        [_view layoutIfNeeded];

        CAMetalLayer* layer = (CAMetalLayer*)_view.layer;
        CGSize size = layer.drawableSize;

        if (size.width < 1 || size.height < 1) return;

        VkExtent2D extent{
            static_cast<uint32_t>(size.width),
            static_cast<uint32_t>(size.height)
        };

        try {
            if (!_ready) {
                NSString* root = NSBundle.mainBundle.resourcePath;

                if (![[NSFileManager defaultManager] changeCurrentDirectoryPath:root]) {
                    throw std::runtime_error("Failed to locate application resources!");
                }

                _app = new Application();

                _app->startIOS((__bridge const void*)layer, extent);

                _ready = YES;

                NSLog(@"Unify initialised at %u x %u", extent.width, extent.height);
            }

            _app->frameIOS(extent);

            double now = CACurrentMediaTime();

            if (_lastReport == 0.0) {
                _lastReport = now;
                _frames = 0;
            }
            else {
                _frames++;

                double elapsed = now - _lastReport;

                if (elapsed >= 1.0) {
                    double fps = _frames / elapsed;
                    double frameTime = 1000.0 * elapsed / _frames;

                    double gpuTime = _app->consumeGPUTimeIOS();

                    if (gpuTime > 0.0) {
                        double theoreticalFPS = 1000.0 / gpuTime;
                        double budgetUsage = 100.0 * gpuTime / frameTime;
                        NSLog(@"Unify | FPS: %.2f | Frame: %.3f ms | GPU: %.3f ms | GPU budget: %.1f%% | GPU equivalent: %.1f FPS", fps, frameTime, gpuTime, budgetUsage, theoreticalFPS);
                    }
                    else {
                        NSLog(@"Unify | FPS: %.2f | Frame: %.3f ms | GPU timing unavailable", fps, frameTime);
                    }

                    _frames = 0;
                    _lastReport = now;
                }
            }
        }
        catch (const std::exception& error) {
            _failed = YES;

            [_displayLink invalidate];
            _displayLink = nil;

            NSLog(@"Unify error: %s", error.what());

            UILabel* message = [[UILabel alloc] initWithFrame:CGRectInset(_view.bounds, 30, 30)];

            message.backgroundColor = UIColor.blackColor;
            message.textColor = UIColor.whiteColor;
            message.numberOfLines = 0;
            message.text = [NSString stringWithUTF8String:error.what()];

            [_view addSubview:message];
        }
    }
}

// ========================================================
// SUSPEND AND CLEANUP
// ========================================================

- (void)sceneWillResignActive:(UIScene*)scene {
    [_displayLink invalidate];
    _displayLink = nil;

    EM.release(-1, animationTime());

    if (_ready) _app->pauseIOS();
}

- (void)sceneDidDisconnect:(UIScene*)scene {
    [_displayLink invalidate];
    _displayLink = nil;

    if (_ready) _app->stopIOS();

    delete _app;

    _app = nullptr;
    _ready = NO;

    EM = ElementManager{};

    self.window = nil;
}

@end

// ========================================================
// APPLICATION DELEGATE
// ========================================================

@interface UnifyDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation UnifyDelegate
@end

// ========================================================
// ENTRY POINT
// ========================================================

int main(int argc, char** argv) {
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(UnifyDelegate.class));
    }
}
