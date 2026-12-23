#import <Cocoa/Cocoa.h>
#import "CCEventDispatcher.h"
#include "GameLayer.h"
#include "Utils/Keyboard.h"
#include <algorithm>

@interface MacKeyboardDelegate : NSObject <CCKeyboardEventDelegate>
@end

@implementation MacKeyboardDelegate

// 用的是按键位置而不是输入的字符，所以中文输入法和其他键盘布局下都一样
- (BOOL)ccKeyDown:(NSEvent *)event
{
    if ([event modifierFlags] & NSEventModifierFlagCommand)
        return NO; // 菜单快捷键

    int key = [event keyCode];
    // 按住不放时只有移动和普通攻击可以连发，避免菜单反复开关、药品连续购买
    static const int repeatable[] = {KEY_W, KEY_A, KEY_S, KEY_D, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_J};
    if ([event isARepeat] && std::find(std::begin(repeatable), std::end(repeatable), key) == std::end(repeatable))
        return NO;

    [NSCursor setHiddenUntilMouseMoves:YES];
    GameLayer::keyEventHandle(key, 1);
    return NO;
}

- (BOOL)ccKeyUp:(NSEvent *)event
{
    GameLayer::keyEventHandle([event keyCode], 0);
    return NO;
}

- (BOOL)ccFlagsChanged:(NSEvent *)event
{
    // 按着 Command 时系统不会发送松键事件
    if ([event modifierFlags] & NSEventModifierFlagCommand)
        GameLayer::releaseAllKeys();
    return NO;
}

@end

static MacKeyboardDelegate *s_keyboardDelegate = nil;

#ifdef __cplusplus
extern "C" {
#endif

void MacKeyboard_register()
{
    if (!s_keyboardDelegate)
        s_keyboardDelegate = [[MacKeyboardDelegate alloc] init];
    [[CCEventDispatcher sharedDispatcher] addKeyboardDelegate:s_keyboardDelegate priority:0];
}

void MacKeyboard_unregister()
{
    if (s_keyboardDelegate)
        [[CCEventDispatcher sharedDispatcher] removeKeyboardDelegate:s_keyboardDelegate];
}

void MacKeyboard_releaseAll()
{
    GameLayer::releaseAllKeys();
}

#ifdef __cplusplus
}
#endif
