#import "zc_ios_appdelegate.h"
#import "zc_ios_glview.h"

@interface ZcRootViewController : UIViewController <UIDocumentPickerDelegate>
@property (nonatomic, strong) ZcIosGLView *glView;
@end

@implementation ZcRootViewController

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor blackColor];
    self.glView = [[ZcIosGLView alloc] initWithFrame:self.view.bounds];
    self.glView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [self.glView setPresentationController:self];
    [self.view addSubview:self.glView];
    [self.glView startDisplayLoop];
}

- (BOOL)prefersStatusBarHidden {
    return YES;
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    (void)controller;
    if (urls.count > 0) {
        [self.glView applyPickedFolderURL:urls.firstObject];
    }
}

@end

@implementation ZcIosAppDelegate

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {
    (void)application; (void)launchOptions;
    self.window = [[UIWindow alloc] initWithFrame:[UIScreen mainScreen].bounds];
    self.window.rootViewController = [[ZcRootViewController alloc] init];
    [self.window makeKeyAndVisible];
    return YES;
}

- (void)applicationDidEnterBackground:(UIApplication *)application {
    (void)application;
    ZcRootViewController *rvc = (ZcRootViewController *)self.window.rootViewController;
    [rvc.glView handleAppDidEnterBackground];
}

- (void)applicationWillEnterForeground:(UIApplication *)application {
    (void)application;
    ZcRootViewController *rvc = (ZcRootViewController *)self.window.rootViewController;
    [rvc.glView handleAppWillEnterForeground];
}

@end
