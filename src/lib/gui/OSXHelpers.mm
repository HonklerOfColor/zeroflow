/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2015 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#import "OSXHelpers.h"
#import "common/Constants.h"

#import <Cocoa/Cocoa.h>
#import <CoreData/CoreData.h>
#import <Foundation/Foundation.h>
#import <UserNotifications/UNNotification.h>
#import <UserNotifications/UNNotificationContent.h>
#import <UserNotifications/UNNotificationTrigger.h>
#import <UserNotifications/UNUserNotificationCenter.h>
#import <objc/runtime.h>

#import <QMenu>
#import <QtGlobal>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace {
std::function<bool()> s_shouldQuit;
IMP s_originalShouldTerminate = nullptr;
BOOL s_isSystemShuttingDown = NO;
} // namespace

void requestOSXNotificationPermission()
{
#if OSX_DEPLOYMENT_TARGET >= 1014
  if (isOSXDevelopmentBuild()) {
    qWarning("Not requesting notification permission in dev build");
    return;
  }

  UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
  [center requestAuthorizationWithOptions:(UNAuthorizationOptionAlert + UNAuthorizationOptionSound)
                        completionHandler:^(BOOL granted, NSError *_Nullable error) {
                          if (error != nil) {
                            qWarning(
                                "Notification permission request error: %s",
                                [[NSString stringWithFormat:@"%@", error] UTF8String]
                            );
                          }
                        }];
#endif
}

bool isOSXDevelopmentBuild()
{
  std::string bundleURL = [[[NSBundle mainBundle] bundleURL].absoluteString UTF8String];
  return (bundleURL.find(std::string("Applications/") + kAppName + ".app") == std::string::npos);
}

bool showOSXNotification(const QString &title, const QString &body)
{
#if OSX_DEPLOYMENT_TARGET >= 1014
  // accessing notification center on unsigned build causes an immidiate
  // application shutodown (in this case, server) and cannot be caught
  // to avoid issues with it need to first check if this is a dev build
  if (isOSXDevelopmentBuild()) {
    qWarning("Not showing notification in dev build");
    return false;
  }

  requestOSXNotificationPermission();

  UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];

  UNMutableNotificationContent *content = [[UNMutableNotificationContent alloc] init];
  content.title = title.toNSString();
  content.body = body.toNSString();

  // Create the request object.
  UNNotificationRequest *request = [UNNotificationRequest requestWithIdentifier:@"SecureInput"
                                                                        content:content
                                                                        trigger:nil];

  [center
      addNotificationRequest:request
       withCompletionHandler:^(NSError *_Nullable error) {
         if (error != nil) {
           qWarning("Notification display request error: %s", [[NSString stringWithFormat:@"%@", error] UTF8String]);
         }
       }];
#else
  NSUserNotification *notification = [[NSUserNotification alloc] init];
  notification.title = title.toNSString();
  notification.informativeText = body.toNSString();
  notification.soundName = NSUserNotificationDefaultSoundName; // Will play a default sound
  [[NSUserNotificationCenter defaultUserNotificationCenter] deliverNotification:notification];
  [notification autorelease];
#endif
  return true;
}

bool isOSXInterfaceStyleDark()
{
  // Implementation from http://stackoverflow.com/a/26472651
  NSDictionary *dict = [[NSUserDefaults standardUserDefaults] persistentDomainForName:NSGlobalDomain];
  id style = [dict objectForKey:@"AppleInterfaceStyle"];
  return (style && [style isKindOfClass:[NSString class]] && NSOrderedSame == [style caseInsensitiveCompare:@"dark"]);
}

void forceAppActive()
{
  [[NSApplication sharedApplication] activateIgnoringOtherApps:YES];
  [[NSApplication sharedApplication] setActivationPolicy:NSApplicationActivationPolicyRegular];
}

void macOSNativeHide()
{
  [NSApp hide:nil];
  [[NSApplication sharedApplication] setActivationPolicy:NSApplicationActivationPolicyAccessory];
}

static NSApplicationTerminateReply deskflow_applicationShouldTerminate(id self, SEL _cmd, NSApplication *sender)
{
  // Don't intercept a system shutdown (or logoff/restart)
  if (!s_isSystemShuttingDown && s_shouldQuit && !s_shouldQuit()) {
    return NSTerminateCancel;
  }

  // Execute Qt's applicationShouldTerminate
  if (s_originalShouldTerminate) {
    using ShouldTerminateFn = NSApplicationTerminateReply (*)(id, SEL, NSApplication *);
    return reinterpret_cast<ShouldTerminateFn>(s_originalShouldTerminate)(self, _cmd, sender);
  }

  return NSTerminateNow;
}

void installQuitHandler(std::function<bool()> shouldQuit)
{
  s_shouldQuit = std::move(shouldQuit);

  Class cls = [[NSApp delegate] class];
  SEL selector = @selector(applicationShouldTerminate:);

  Method method = class_getInstanceMethod(cls, selector);
  if (method) {
    s_originalShouldTerminate = method_getImplementation(method);
    method_setImplementation(method, (IMP)deskflow_applicationShouldTerminate);
  } else {
    class_addMethod(cls, selector, (IMP)deskflow_applicationShouldTerminate, "l@:@");
  }

  // shutdown is also triggered for logout/restart
  [[[NSWorkspace sharedWorkspace] notificationCenter] addObserverForName:NSWorkspaceWillPowerOffNotification
                                                                  object:nil
                                                                   queue:[NSOperationQueue mainQueue]
                                                              usingBlock:^(NSNotification *note) {
                                                                Q_UNUSED(note)
                                                                s_isSystemShuttingDown = YES;
                                                              }];
}

void setMenuBarStatus(QMenu *menu, double latencyMs, const QString &toolTip)
{
  // created once, so it keeps its place in the menu bar
  static NSStatusItem *item =
      [[[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength] retain];
  if (!item.menu && menu)
    item.menu = menu->toNSMenu();

  // shortcut: fixed thresholds for a local network, make them a setting if slower links need other ones
  NSColor *color = latencyMs < 0    ? nil
                   : latencyMs < 10 ? NSColor.systemGreenColor
                   : latencyMs < 50 ? NSColor.systemYellowColor
                                    : NSColor.systemRedColor;

  NSImage *image = [NSImage imageWithSize:NSMakeSize(34, 18)
                                  flipped:YES
                           drawingHandler:^BOOL(NSRect) {
                             // screens take the menu bar's text color, only the link lights up
                             [(color ? NSColor.labelColor : NSColor.blackColor) setStroke];
                             for (CGFloat x : {2.0, 22.0}) {
                               NSBezierPath *screen =
                                   [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x, 2.5, 10, 8)
                                                                   xRadius:1.5
                                                                   yRadius:1.5];
                               screen.lineWidth = 1.5;
                               [screen stroke];
                               NSBezierPath *stand = [NSBezierPath bezierPath];
                               [stand moveToPoint:NSMakePoint(x + 5, 10.5)];
                               [stand lineToPoint:NSMakePoint(x + 5, 13.5)];
                               [stand moveToPoint:NSMakePoint(x + 2.5, 14.25)];
                               [stand lineToPoint:NSMakePoint(x + 7.5, 14.25)];
                               stand.lineWidth = 1.5;
                               stand.lineCapStyle = NSLineCapStyleRound;
                               [stand stroke];
                             }
                             NSBezierPath *link = [NSBezierPath bezierPath];
                             [link moveToPoint:NSMakePoint(13.5, 6.5)];
                             [link lineToPoint:NSMakePoint(20.5, 6.5)];
                             const CGFloat dash[] = {2.5, 2.0}; // two dashes across the 7 pt gap
                             [link setLineDash:dash count:2 phase:0];
                             link.lineWidth = 1.75;
                             if (color) {
                               [color setStroke];
                               NSShadow *glow = [[[NSShadow alloc] init] autorelease];
                               glow.shadowColor = color;
                               glow.shadowBlurRadius = 3;
                               glow.shadowOffset = NSZeroSize;
                               [glow set];
                             }
                             [link stroke];
                             return YES;
                           }];
  [image setTemplate:color == nil]; // gray follows the menu bar's light or dark look by itself
  image.accessibilityDescription = toolTip.toNSString();
  item.button.image = image;
  item.button.toolTip = toolTip.toNSString();
}
