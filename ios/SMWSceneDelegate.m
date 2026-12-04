// iOS 27 stops apps that don't use the UIScene life cycle, which SDL 2 predates. This scene delegate gives SDL's window
// its scene and passes the scene's foreground and background changes to SDL. build.sh patches SDL to call
// SMW_WindowScene when it makes its window.
#import <UIKit/UIKit.h>
#include "SDL_system.h"

static UIWindowScene *g_scene;

UIWindowScene *SMW_WindowScene(void) {
  return g_scene;
}

@interface SMWSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property (strong, nonatomic) UIWindow *window;
@end

@implementation SMWSceneDelegate
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options {
  g_scene = (UIWindowScene *)scene;
  // Windows SDL made before the scene connected join it now.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
  for (UIWindow *w in [UIApplication sharedApplication].windows)
    if (w.windowScene == nil)
      w.windowScene = g_scene;
#pragma clang diagnostic pop
}
- (void)sceneWillResignActive:(UIScene *)scene { SDL_OnApplicationWillResignActive(); }
- (void)sceneDidEnterBackground:(UIScene *)scene { SDL_OnApplicationDidEnterBackground(); }
- (void)sceneWillEnterForeground:(UIScene *)scene { SDL_OnApplicationWillEnterForeground(); }
- (void)sceneDidBecomeActive:(UIScene *)scene { SDL_OnApplicationDidBecomeActive(); }
@end
