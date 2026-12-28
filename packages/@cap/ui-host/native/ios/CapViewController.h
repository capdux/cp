// Origin: Ported from _ref/blood/pkg/ui/ios/BloodViewController.h (MIT, anomalyco/blood, commit 302a713fa5f2)
#import <UIKit/UIKit.h>

/// One `@cap/ui/ios` window per controller. Link the app's generated `CapIosApp.h` archive,
/// this UIKit adapter (`CapViewController.m`), and `mac/metal_mac.m`. Main thread only.
@interface CapViewController : UIViewController
- (instancetype)initWithSnapshotURL:(NSURL *)url;
@end
