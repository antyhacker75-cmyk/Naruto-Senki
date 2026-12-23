/****************************************************************************
 Copyright (c) 2010 cocos2d-x.org
 
 http://www.cocos2d-x.org
 ****************************************************************************/

#import "AppController.h"
#import "cocos2d.h"
#import "EAGLView.h"
#import "AppDelegate.h"

extern "C" void MacKeyboard_releaseAll();

static NSString *const kAppName = @"火影战绩";

@implementation AppController

@synthesize window;

static AppDelegate s_sharedApplication;

// 自动测试时不抢焦点、不自动暂停
static BOOL isTesting()
{
	return getenv("SENKI_AUTOTEST") != NULL;
}

-(void) applicationDidFinishLaunching:(NSNotification *)aNotification
{
	[NSWindow setAllowsAutomaticWindowTabbing:NO]; // 只有一个窗口，不需要标签页菜单
	[self buildMenu];

	// 游戏画面固定按 1280×720 布局，窗口可以任意缩放
	const NSSize gameSize = NSMakeSize(1280, 720);
	EAGLView *view = [[EAGLView alloc] initWithFrame:NSMakeRect(0, 0, gameSize.width, gameSize.height)];

	NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
		NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
	NSSize available = [NSWindow contentRectForFrameRect:[[NSScreen mainScreen] visibleFrame] styleMask:style].size;
	CGFloat scale = MIN(1, MIN(available.width / gameSize.width, available.height / gameSize.height));

	window = [[NSWindow alloc]
		initWithContentRect:NSMakeRect(0, 0, floor(gameSize.width * scale), floor(gameSize.height * scale))
		styleMask:style
		backing:NSBackingStoreBuffered
		defer:YES];
	[window setTitle:kAppName];
	[window setBackgroundColor:[NSColor blackColor]];
	[window setContentAspectRatio:gameSize];
	[window setContentMinSize:NSMakeSize(640, 360)];
	[window setCollectionBehavior:NSWindowCollectionBehaviorFullScreenPrimary];
	[window setDelegate:self];
	[window setContentView:view];
	[window makeFirstResponder:view];
	[window setAcceptsMouseMovedEvents:YES];
	[window center];
	if (isTesting())
	{
		[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
		[window orderBack:self];
	}
	else
	{
		[window setFrameAutosaveName:@"GameWindow"]; // 记住上次的大小和位置
		[window makeKeyAndOrderFront:self];
	}

	// Must run GL view init before Lua / director access in AppDelegate.
	cocos2d::CCApplication::sharedApplication()->run();
}

-(BOOL) applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)theApplication
{
	return YES;
}

-(BOOL) applicationSupportsSecureRestorableState:(NSApplication *)app
{
	return YES;
}

-(void) dealloc
{
	Director::sharedDirector()->end();
	[super dealloc];
}

#pragma mark - 切换窗口时自动暂停

-(void) leaveGame
{
	if (!isTesting())
		s_sharedApplication.applicationDidEnterBackground();
}

-(void) returnToGame
{
	if (!isTesting())
		s_sharedApplication.applicationWillEnterForeground();
}

-(void) applicationDidResignActive:(NSNotification *)notification { [self leaveGame]; }
-(void) applicationDidHide:(NSNotification *)notification { [self leaveGame]; }
-(void) windowDidMiniaturize:(NSNotification *)notification { [self leaveGame]; }
-(void) applicationDidBecomeActive:(NSNotification *)notification { [self returnToGame]; }
-(void) windowDidDeminiaturize:(NSNotification *)notification { [self returnToGame]; }

-(void) windowDidResignKey:(NSNotification *)notification
{
	// 窗口失去焦点后收不到松键事件，不清掉的话角色会一直往一个方向走
	MacKeyboard_releaseAll();
}

#pragma mark - 全屏

// 不直接用系统的 toggleFullScreen:，否则系统会把菜单标题换成英文
-(void) switchFullScreen:(id)sender
{
	[window toggleFullScreen:sender];
}

-(BOOL) validateMenuItem:(NSMenuItem *)item
{
	if ([item action] == @selector(switchFullScreen:))
		[item setTitle:([window styleMask] & NSWindowStyleMaskFullScreen) ? @"退出全屏幕" : @"进入全屏幕"];
	return YES;
}

-(NSSize) window:(NSWindow *)sender willUseFullScreenContentSize:(NSSize)proposedSize
{
	return proposedSize; // 不受 16:9 限制，铺满整个屏幕，画面居中
}

#pragma mark - 菜单

-(void) showKeys:(id)sender
{
	[self leaveGame];
	NSAlert *alert = [[[NSAlert alloc] init] autorelease];
	[alert setMessageText:@"按键说明"];
	[alert setInformativeText:
		@"移动：W A S D 或方向键\n"
		@"普通攻击：J（按住可连续攻击）\n"
		@"技能 1 / 2 / 3：U / I / O\n"
		@"奥义 1 / 2：K / H\n"
		@"回复药：L\n"
		@"使用装备：M / B / N\n\n"
		@"空格：打开或关闭装备商店\n"
		@"商店里：数字键 1–9 选装备，B 购买\n"
		@"Esc 或回车：暂停 / 继续\n"
		@"⌃⌘F：全屏\n\n"
		@"中文输入法下也能直接操作，不用切换。菜单界面用鼠标点击。"];
	[alert addButtonWithTitle:@"知道了"];
	[alert runModal];
	[window makeKeyAndOrderFront:self];
	[self returnToGame];
}

-(NSMenu *) addMenu:(NSString *)title to:(NSMenu *)bar
{
	NSMenuItem *item = [[[NSMenuItem alloc] initWithTitle:title action:nil keyEquivalent:@""] autorelease];
	NSMenu *menu = [[[NSMenu alloc] initWithTitle:title] autorelease];
	[item setSubmenu:menu];
	[bar addItem:item];
	return menu;
}

-(void) buildMenu
{
	NSMenu *bar = [[[NSMenu alloc] initWithTitle:@""] autorelease];

	NSMenu *app = [self addMenu:kAppName to:bar];
	[app addItemWithTitle:[@"关于" stringByAppendingString:kAppName] action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
	[app addItem:[NSMenuItem separatorItem]];
	[app addItemWithTitle:[@"隐藏" stringByAppendingString:kAppName] action:@selector(hide:) keyEquivalent:@"h"];
	[[app addItemWithTitle:@"隐藏其他" action:@selector(hideOtherApplications:) keyEquivalent:@"h"]
		setKeyEquivalentModifierMask:NSEventModifierFlagCommand | NSEventModifierFlagOption];
	[app addItemWithTitle:@"全部显示" action:@selector(unhideAllApplications:) keyEquivalent:@""];
	[app addItem:[NSMenuItem separatorItem]];
	[app addItemWithTitle:[@"退出" stringByAppendingString:kAppName] action:@selector(terminate:) keyEquivalent:@"q"];

	NSMenu *windows = [self addMenu:@"窗口" to:bar];
	NSMenuItem *fullScreen = [windows addItemWithTitle:@"进入全屏幕" action:@selector(switchFullScreen:) keyEquivalent:@"f"];
	[fullScreen setKeyEquivalentModifierMask:NSEventModifierFlagCommand | NSEventModifierFlagControl];
	[fullScreen setTarget:self];
	[windows addItemWithTitle:@"最小化" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
	[windows addItemWithTitle:@"缩放" action:@selector(performZoom:) keyEquivalent:@""];
	[NSApp setWindowsMenu:windows];

	NSMenu *help = [self addMenu:@"帮助" to:bar];
	[[help addItemWithTitle:@"按键说明" action:@selector(showKeys:) keyEquivalent:@"/"] setTarget:self];

	[NSApp setMainMenu:bar];
}

@end
