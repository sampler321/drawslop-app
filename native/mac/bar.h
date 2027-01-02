// The window has no title bar. Its three buttons lie in the bar at the top of the app, and the window is moved by the empty parts of that bar.
#pragma once

static float lightsEnd;                // how far the three buttons reach in from the left, in points
static std::atomic<bool> plainBar{false}; // full screen: an ordinary title bar comes down with the menu bar

/// The bar as the app drew it last, in pixels from the top left: how tall it is, and where it has buttons of its own.
static std::mutex barLock;
static float barTall;
static std::vector<NSRect> barTaken;

API float ds_lights(void) { return plainBar ? 0 : lightsEnd * dpi; }

API void ds_bar(float tall, const float* taken, size_t n) {
 std::lock_guard<std::mutex> g(barLock);
 barTall = tall;
 barTaken.clear();
 for (size_t i = 0; i + 4 <= n; i += 4) barTaken.push_back(NSMakeRect(taken[i], taken[i + 1], taken[i + 2], taken[i + 3]));
}

static bool movesWindow(NSPoint p) {
 std::lock_guard<std::mutex> g(barLock);
 if (p.y >= barTall) return false;
 for (const NSRect& r : barTaken) if (NSPointInRect(p, r)) return false;
 return true;
}

/// What the system settings say a double click on a title bar does.
static void doubleClickedBar() {
 NSString* does = [NSUserDefaults.standardUserDefaults stringForKey:@"AppleActionOnDoubleClick"];
 if ([does isEqual:@"None"]) return;
 if ([does isEqual:@"Minimize"]) [W performMiniaturize:nil];
 else [W performZoom:nil];
}

/// A press at p, in pixels. Returns whether the window took it; the app then never hears of it.
static bool barPressed(NSEvent* e, NSPoint p) {
 if (e.modifierFlags & NSEventModifierFlagControl || !movesWindow(p)) return false;
 if (e.clickCount == 2) doubleClickedBar();
 else [W performWindowDragWithEvent:e];
 return true;
}

/// plain: an ordinary title bar with the name of the drawing, for full screen.
static void setBar(bool plain) {
 plainBar = plain;
 W.titlebarAppearsTransparent = !plain;
 W.titleVisibility = plain ? NSWindowTitleVisible : NSWindowTitleHidden;
 // An empty toolbar makes room for a bar as tall as that of the app, 52 points, and the system puts the three buttons in the middle of it.
 W.toolbar = plain ? nil : [[NSToolbar alloc] initWithIdentifier:@"Drawslop"];
 say(8);
}

/// Once, as soon as the window is there.
static void barStart() {
 W.toolbarStyle = NSWindowToolbarStyleUnified;
 setBar(false);
 [W layoutIfNeeded];
 NSButton* last = [W standardWindowButton:NSWindowZoomButton];
 lightsEnd = (float)NSMaxX([last convertRect:last.bounds toView:nil]);
}

/// The window is light or dark as the interface is, and the three buttons with it. desk: the colour around the page.
static void windowLook(const float* desk) {
 static int was = -1;
 const bool light = desk[0] + desk[1] + desk[2] > 1.5f;
 if (was == (int)light) return;
 was = light;
 onMain(^{ W.appearance = [NSAppearance appearanceNamed:light ? NSAppearanceNameAqua : NSAppearanceNameDarkAqua]; });
}
