#pragma once
#include "cocos2d.h"
#include "SimpleAudioEngine.h"

#include "Data/Types.h"
#include "Data/UnitDefines.h"
#include "Data/Version.h"
#include "Enums/Audio.hpp"
#include "Enums/Character.h"
#include "Utils/Utils.h"

using namespace cocos2d;
using namespace CocosDenshion;
using namespace std;

#define winSize Director::sharedDirector()->getWinSize()
#if (CC_TARGET_PLATFORM == CC_PLATFORM_MAC)
#include <stdlib.h>
// 原来每次抽取前都用当前秒数重设种子，同一秒内结果全一样，macOS 上还总是偏向固定几个角色
#define random(x) ((int)arc4random_uniform(x))
#define setRand()                                              \
	do                                                         \
	{                                                          \
		static bool seeded = (srand(arc4random()), true);      \
		(void)seeded;                                          \
	} while (0)
#else
#define random(x) (rand() % x)
#define setRand() srand((uint32_t)time(0))
#endif

#define is_same(__Str1, __Str2) (strcmp(__Str1, __Str2) == 0)
#define to_cstr(var) (std::to_string(var).c_str())
