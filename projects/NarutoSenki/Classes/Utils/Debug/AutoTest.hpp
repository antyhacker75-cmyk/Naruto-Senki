#pragma once
// 自动对战测试。只有设置了环境变量 SENKI_AUTOTEST 才会启动，平时不起任何作用。
//
//   SENKI_AUTOTEST          要打的对局，逗号分隔，每项是「模式序号:角色名」，例如 0:Naruto,7:Pain
//   SENKI_AUTOTEST_SECONDS  每局打多少秒游戏时间，默认 80
//   SENKI_AUTOTEST_SPEED    游戏加速倍数，默认 4
//   SENKI_AUTOTEST_INPUT    设为 keys 时模拟真人按键（含暂停和买装备），否则由电脑代打
//   SENKI_AUTOTEST_SHOTS    截图存放的文件夹，不设置就不截图
//   SENKI_AUTOTEST_QUIT     在第一局的哪一步退出游戏：select loading fight pause gear over，不设置就全部打完再退
#include "Core/Hero.hpp"
#include "GameLayer.h"
#include "GameMode/GameModeImpl.h"
#include "GameOver.h"
#include "HudLayer.h"
#include "SelectLayer.h"
#include "Constants/UiFlowKeys.hpp"
#include "Utils/Keyboard.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <deque>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <unistd.h>
#include <objc/message.h>
#include <objc/runtime.h>

class AutoTest : public Ref
{
	enum class Phase
	{
		Boot,
		Menu,
		Select,
		Loading,
		Fight,
		Over,
		Leaving
	};

	struct Item
	{
		int mode;
		string hero;
	};

	struct Watch
	{
		State state = State::IDLE;
		float since = 0;
		bool reported = false;
		bool ready[3] = {false, false, false};
		unsigned int actions = 0;
		uint32_t chakra = 0;
		string puppet; // 山椒鱼或蝎的名字，用来检查在场时长
		float alive = 0;
		float idleSince = 0; // 处于动作状态却没有任何动作在播放的时间
		std::deque<string> history;
	};

	vector<Item> _items;
	size_t _next = 0;
	Phase _phase = Phase::Boot;
	float _phaseTime = 0;
	float _refill = 0;
	float _seconds = 80;
	bool _useKeys = false;
	string _shots;
	string _quitAt;
	int _shotCount = 0;
	int _fightShots = 0;
	std::mt19937 _random{20261223};
	std::map<Hero *, Watch> _watch;
	std::map<string, std::set<string>> _used;
	int _heldKey = -1;
	float _keyTime = 0;
	unsigned int _clock = 0;
	float _clockStill = 0;
	bool _isAway = false; // 模拟载入时切到别的 App
	float _lockedTime = 0;

public:
	static bool isRequested()
	{
		auto plan = getenv("SENKI_AUTOTEST");
		return plan && *plan;
	}

	static void startIfRequested()
	{
		if (!isRequested())
			return;
		auto test = new AutoTest(); // 一直存在到程序退出
		std::stringstream plan(getenv("SENKI_AUTOTEST"));
		string part;
		while (std::getline(plan, part, ','))
		{
			auto colon = part.find(':');
			if (colon != string::npos)
				test->_items.push_back({atoi(part.substr(0, colon).c_str()), part.substr(colon + 1)});
		}
		if (auto value = getenv("SENKI_AUTOTEST_SECONDS"))
			test->_seconds = atof(value);
		if (auto value = getenv("SENKI_AUTOTEST_INPUT"))
			test->_useKeys = is_same(value, "keys");
		if (auto value = getenv("SENKI_AUTOTEST_SHOTS"))
			test->_shots = value;
		if (auto value = getenv("SENKI_AUTOTEST_QUIT"))
			test->_quitAt = value;
		auto speed = getenv("SENKI_AUTOTEST_SPEED");
		auto scheduler = Director::sharedDirector()->getScheduler();
		scheduler->setTimeScale(speed ? atof(speed) : 4);
		scheduler->scheduleSelector(schedule_selector(AutoTest::tick), test, 0.1f, false);
		say("BEGIN %zu matches", test->_items.size());
	}

private:
	static void say(const char *text, ...)
	{
		va_list args;
		va_start(args, text);
		printf("AUTOTEST ");
		vprintf(text, args);
		printf("\n");
		fflush(stdout);
		va_end(args);
	}

	// 和按 ⌘Q 一样退出，能测到退出时的清理有没有问题
	static void quit()
	{
		auto app = ((id(*)(Class, SEL))objc_msgSend)(objc_getClass("NSApplication"), sel_registerName("sharedApplication"));
		((void (*)(id, SEL, id))objc_msgSend)(app, sel_registerName("terminate:"), nullptr);
	}

	bool quitIfAt(const char *step)
	{
		if (_quitAt != step)
			return false;
		say("QUIT at %s", step);
		quit();
		return true;
	}

	void enter(Phase phase)
	{
		_phase = phase;
		_phaseTime = 0;
	}

	const Item &current() { return _items.at(_next); }

	template <typename T>
	static T *findNode(Node *node)
	{
		if (!node)
			return nullptr;
		if (auto found = dynamic_cast<T *>(node))
			return found;
		auto children = node->getChildren();
		if (!children)
			return nullptr;
		for (unsigned int i = 0; i < children->count(); i++)
			if (auto found = findNode<T>((Node *)children->objectAtIndex(i)))
				return found;
		return nullptr;
	}

	template <typename T>
	static T *findInScene() { return findNode<T>(Director::sharedDirector()->getRunningScene()); }

	void tick(float dt)
	{
		_phaseTime += dt;
		SimpleAudioEngine::sharedEngine()->setEffectsVolume(0);
		SimpleAudioEngine::sharedEngine()->setBackgroundMusicVolume(0);

		switch (_phase)
		{
		case Phase::Boot:
			if (_phaseTime > 1)
			{
				get_luastack->executeString("tools.initSqliteDB()");
				lua_call_func(UiFlowKeys::kOnGameOver); // 进入主菜单
				enter(Phase::Menu);
			}
			break;
		case Phase::Menu:
			if (_phaseTime > 3)
				chooseMode();
			break;
		case Phase::Select:
			if (_phaseTime > 3 && !quitIfAt("select"))
				chooseHero();
			break;
		case Phase::Loading:
			if (quitIfAt("loading"))
				return;
			if (_useKeys && !_isAway && _phaseTime > 0.5f)
			{
				_isAway = true;
				GameLayer::onAppInactive();
			}
			if (getGameLayer() && getGameLayer()->_isStarted)
			{
				beginFight();
				enter(Phase::Fight);
			}
			else if (_phaseTime > 60)
			{
				say("HANG loading %d:%s", current().mode, current().hero.c_str());
				_exit(3);
			}
			break;
		case Phase::Fight:
			fight(dt);
			break;
		case Phase::Over:
			if (_phaseTime > 3)
			{
				if (quitIfAt("over"))
					return;
				shot("over");
				// 与 GameOver::onLeft 相同
				getGameLayer()->_isExiting = true;
				Director::sharedDirector()->popScene();
				enter(Phase::Leaving);
			}
			break;
		case Phase::Leaving:
			if (!getGameLayer() && _phaseTime > 3)
			{
				say("END %d:%s", current().mode, current().hero.c_str());
				_next++;
				enter(Phase::Menu);
			}
			else if (_phaseTime > 30)
			{
				say("HANG leaving %d:%s", current().mode, current().hero.c_str());
				_exit(4);
			}
			break;
		}
	}

	void chooseMode()
	{
		if (_next >= _items.size())
		{
			for (auto &pair : _used)
			{
				string list;
				for (auto &name : pair.second)
					list += " " + name;
				say("USED %s%s", pair.first.c_str(), list.c_str());
			}
			say("DONE");
			quit();
			return;
		}
		say("START %d:%s", current().mode, current().hero.c_str());
		// 与 GameModeLayer::selectMode 的顺序一致
		auto mode = (GameMode)current().mode;
		s_GameMode = mode;
		auto pStack = get_luastack;
		lua_getglobal(pStack->getLuaState(), UiFlowKeys::kEnterSelectLayer);
		pStack->pushInt(mode);
		pStack->pushBoolean(mode != GameMode::RandomDeathmatch && mode != GameMode::Clone);
		pStack->executeFunction(2);
		auto handler = getGameModeHandler();
		handler->setOldCheats(Cheats);
		handler->init();
		enter(Phase::Select);
	}

	void chooseHero()
	{
		auto layer = findInScene<SelectLayer>();
		if (!layer)
		{
			if (_phaseTime > 30)
			{
				say("HANG select %d:%s", current().mode, current().hero.c_str());
				_exit(5);
			}
			return;
		}
		if (current().hero != "*")
			layer->setSelectHero(current().hero.c_str());
		layer->onGameStart();
		enter(Phase::Loading);
	}

	void beginFight()
	{
		auto layer = getGameLayer();
		_watch.clear();
		_refill = 0;
		_fightShots = 0;
		_heldKey = -1;
		string names;
		for (auto hero : layer->_CharacterArray)
		{
			names += " " + hero->getName();
			// 直接升到满级，让所有技能和奥义都能放出来（1v1 模式本来就是满级）
			if (current().mode != GameMode::OneVsOne)
			{
				hero->setEXP(2500);
				for (int i = 1; i < 6; i++)
					hero->changeHPbar();
			}
		}
		say("FIGHT mode=%d map=%d heroes:%s", current().mode, layer->mapId, names.c_str());
	}

	void fight(float dt)
	{
		if (findInScene<GameOver>())
		{
			say("NATURAL_END after %.0fs", _phaseTime);
			enter(Phase::Over);
			return;
		}
		auto layer = getGameLayer();
		if (!layer)
		{
			say("LOST game layer disappeared");
			_exit(6);
		}
		if (_isAway)
		{
			if (_phaseTime < 1)
				return;
			if (!layer->_isPause)
				say("HANG match started unpaused while the player was away");
			GameLayer::onAppActive();
			layer->resumeFromPause();
			_isAway = false;
			return;
		}
		watchLocks(dt);
		if (_quitAt == "pause" && _phaseTime > _seconds / 2 && !layer->_isPause)
			layer->onPause();
		if (_quitAt == "gear" && _phaseTime > _seconds / 2 && !layer->_isGear)
			layer->onGear();
		if (_phaseTime > _seconds * 0.6f && (quitIfAt("fight") || (layer->_isPause && quitIfAt("pause")) || (layer->_isGear && quitIfAt("gear"))))
			return;
		// 暂停和装备界面打开时，对战层不在当前场景里
		bool covered = layer->_isPause || layer->_isGear;

		_refill += dt;
		if (_refill > 6 && !covered)
		{
			_refill = 0;
			for (auto hero : layer->_CharacterArray)
				if (hero->isPlayerOrCom() && hero->getState() != State::DEAD)
					hero->increaseAllCkrs(25000);
		}
		auto player = layer->currentPlayer;
		if (_useKeys)
			pressKeys(dt);
		else if (player && !player->_isAI && !player->_isControlled)
			player->doAI();
		if (!covered)
			watch(dt);
		watchClock(dt, covered);
		if (_fightShots < 3 && _phaseTime > _seconds * (_fightShots + 1) / 4)
		{
			_fightShots++;
			shot(layer->_isPause ? "pause" : layer->_isGear ? "gear" : "fight");
		}
		if (_phaseTime > _seconds && !covered && !layer->ougisChar)
		{
			releaseKey();
			layer->onGameOver(_next % 2 == 0);
			enter(Phase::Over);
		}
	}

	static const char *stateName(State state)
	{
		static const char *names[] = {"DEAD", "IDLE", "WALK", "NATTACK", "SATTACK", "OATTACK", "O2ATTACK",
									  "HURT", "KNOCKDOWN", "FLOAT", "JUMP", "AIRHURT"};
		auto index = (size_t)state;
		return index < std::size(names) ? names[index] : "UNKNOWN";
	}

	static string joined(const std::deque<string> &parts)
	{
		string text;
		for (auto &part : parts)
			text += part + " ";
		return text;
	}

	// 勘九郎的山椒鱼、蝎和长门的地狱道在场时，对应的奥义不能再放
	static bool hasSummonThatLocks(CharacterBase *player)
	{
		auto isLocking = [player](CharacterBase *unit) {
			return unit->getMaster() == player && unit->getState() != State::DEAD &&
				   (unit->getName() == KugutsuEnum::Sanshouuo || unit->getName() == KugutsuEnum::Saso || unit->getName() == HeroEnum::NarakaPath);
		};
		for (auto unit : getGameLayer()->_CharacterArray)
			if (isLocking(unit))
				return true;
		for (auto unit : player->getMonsterArray())
			if (isLocking(unit))
				return true;
		return false;
	}

	// 除了李和角都，奥义只会在变身的一小段时间里、或召唤物在场时被锁住
	void watchLocks(float dt)
	{
		auto layer = getGameLayer();
		auto player = layer->currentPlayer;
		auto hud = layer->getHudLayer();
		bool locked = player && player->isPlayer() && player->getName() != HeroEnum::Lee && player->getName() != HeroEnum::RockLee &&
					  player->getName() != HeroEnum::Kakuzu && (hud->skill4Button->_isLock || hud->skill5Button->_isLock) && !hasSummonThatLocks(player);
		float before = _lockedTime;
		float limit = player && player->getName() == HeroEnum::Kankuro ? 3 : 60; // 勘九郎的傀儡一消失就该解锁
		_lockedTime = locked ? _lockedTime + dt : 0;
		if (before < limit && _lockedTime >= limit)
			say("STUCK ougi buttons locked for %.0fs, player %s", limit, player->getName().c_str());
	}

	void watch(float dt)
	{
		auto layer = getGameLayer();
		std::map<Hero *, Watch> kept;
		for (auto hero : layer->_CharacterArray)
		{
			auto old = _watch.find(hero);
			Watch entry = old == _watch.end() ? Watch() : old->second;
			auto state = hero->getState();
			if (hero->getName() == KugutsuEnum::Sanshouuo || hero->getName() == KugutsuEnum::Saso)
			{
				entry.puppet = hero->getName();
				float before = entry.alive;
				if (!layer->ougisChar)
					entry.alive += dt;
				if (before < 17 && entry.alive >= 17)
					say("STUCK %s still here after 17s", entry.puppet.c_str());
			}
			// 鹿丸的影子抓住人时，他自己最多站着不动 6 秒
			bool binding = hero->getName() == HeroEnum::Shikamaru && entry.state == State::SATTACK;
			if (state != entry.state)
			{
				if (binding && entry.idleSince > 0.5f)
					say("BIND Shikamaru held someone for %.1fs, then %s", entry.idleSince, stateName(state));
				entry.state = state;
				entry.since = 0;
				entry.reported = false;
				entry.idleSince = 0;
			}
			else if (!layer->ougisChar)
			{
				entry.since += dt;
			}
			auto actions = hero->getActionManager()->numberOfRunningActionsInTarget(hero);
			bool castAgain = hero->getCKR2() < entry.chakra; // 查克拉变少，说明刚放了一次奥义
			entry.chakra = hero->getCKR2();
			if (castAgain && state == State::O2ATTACK)
			{
				if (entry.since > 1)
					say("AGAIN %s#%d cast ougi2 again after %.1fs", hero->getName().c_str(), hero->getCharId(), entry.since);
				entry.since = 0;
			}
			if (actions > 0 && entry.actions == 0) // 同一状态里又重新出招，不算卡住
				entry.since = 0;
			if (entry.since == 0 || actions != entry.actions)
			{
				entry.actions = actions;
				entry.history.push_back(format("{:.1f}:{}/{}{}", _phaseTime, stateName(state), actions, hero->_isSticking ? "/held" : ""));
				if (entry.history.size() > 14)
					entry.history.pop_front();
			}
			bool playing = state != State::IDLE && state != State::WALK && state != State::DEAD;
			bool controlling = hero->getName() == HeroEnum::Ino && state == State::O2ATTACK; // 井野控制别人时本来就站着不动
			entry.idleSince = playing && actions == 0 && !controlling && !layer->ougisChar ? entry.idleSince + dt : 0;
			if (entry.idleSince > (binding ? 8 : 1.5f) && !entry.reported)
			{
				entry.reported = true;
				say("FROZEN %s#%d %s history: %s", hero->getName().c_str(), hero->getCharId(), stateName(state), joined(entry.history).c_str());
			}
			if (hero->isPlayerOrCom() && hero->isNotGuardian())
			{
				auto &used = _used[hero->getName()];
				bool ready[3] = {hero->_isCanSkill1, hero->_isCanSkill2, hero->_isCanSkill3};
				for (int i = 0; i < 3; i++)
				{
					if (entry.ready[i] && !ready[i] && state == State::SATTACK)
						used.insert("skill" + std::to_string(i + 1));
					entry.ready[i] = ready[i];
				}
				if (state == State::OATTACK)
					used.insert("ougi1");
				if (state == State::O2ATTACK)
					used.insert("ougi2");
				float limit = state == State::DEAD ? hero->getRebornTime() + 20 : 20;
				bool resting = state == State::IDLE || state == State::WALK || (state == State::DEAD && !hero->enableReborn);
				if (!resting && entry.since > limit && !entry.reported)
				{
					entry.reported = true;
					say("STUCK %s#%d %s for %.0fs armored=%d controlled=%d hp=%u actions=%u schedulerPaused=%d sticking=%d catch=%d originY=%.0f buff=%d player=%d second=%u",
						hero->getName().c_str(), hero->getCharId(), stateName(state), entry.since, hero->_isArmored, hero->_isControlled, hero->getHP(),
						hero->getActionManager()->numberOfRunningActionsInTarget(hero), hero->getScheduler()->isTargetPaused(hero),
						hero->_isSticking, hero->_isCatchOne, hero->_originY, (int)hero->_skillChangeBuffValue, hero->isPlayer(),
						layer->getTotalTime());
					say("  history: %s", joined(entry.history).c_str());
				}
				auto position = hero->getPosition();
				if (!layer->ougisChar && state != State::DEAD && !(position.x > -2 && position.x < 3074 && position.y > -80 && position.y < 420) && !entry.reported)
				{
					entry.reported = true;
					say("OUTSIDE %s %s x=%.0f y=%.0f", hero->getName().c_str(), stateName(state), position.x, position.y);
				}
				if (hero->getHP() > hero->getMaxHP() && !entry.reported)
				{
					entry.reported = true;
					say("BADHP %s hp=%u max=%u", hero->getName().c_str(), hero->getHP(), hero->getMaxHP());
				}
			}
			kept[hero] = entry;
		}
		for (auto &[hero, entry] : _watch)
			if (!entry.puppet.empty() && kept.find(hero) == kept.end())
				say("PUPPET %s stayed %.1fs", entry.puppet.c_str(), entry.alive);
		_watch.swap(kept);
	}

	/// 对战时钟每秒走一格。没有暂停、没有特写却停了好几秒，说明整个对局卡死了。
	void watchClock(float dt, bool covered)
	{
		auto layer = getGameLayer();
		if (layer->getTotalTime() != _clock || covered || layer->ougisChar)
		{
			_clock = layer->getTotalTime();
			_clockStill = 0;
			return;
		}
		_clockStill += dt;
		if (_clockStill > 5 && _clockStill - dt <= 5)
			say("HANG battle clock stopped at %u", _clock);
	}

	bool chance(double probability) { return std::uniform_real_distribution<double>(0, 1)(_random) < probability; }

	static void tap(int key)
	{
		GameLayer::keyEventHandle(key, 1);
		GameLayer::keyEventHandle(key, 0);
	}

	void releaseKey()
	{
		if (_heldKey >= 0)
			GameLayer::keyEventHandle(_heldKey, 0);
		_heldKey = -1;
	}

	void pressKeys(float dt)
	{
		auto layer = getGameLayer();
		auto player = layer->currentPlayer;
		if (!player)
			return;
		if (layer->_isPause)
		{
			if (chance(0.3))
				tap(KEY_ESCAPE);
			return;
		}
		if (layer->_isGear)
		{
			int choices[] = {KEY_1, KEY_2, KEY_3, KEY_B, KEY_SPACE};
			tap(choices[_random() % 5]);
			return;
		}
		_keyTime -= dt;
		if (_keyTime <= 0)
		{
			_keyTime = 0.3f + (_random() % 10) * 0.1f;
			releaseKey();
			// 大多数时候朝最近的敌人走，这样才打得起来
			CharacterBase *target = nullptr;
			float best = 1e9;
			for (auto hero : layer->_CharacterArray)
			{
				float gap = abs(hero->getPositionX() - player->getPositionX());
				if (hero->getGroup() != player->getGroup() && hero->getState() != State::DEAD && gap < best)
				{
					best = gap;
					target = hero;
				}
			}
			if (target && best > 40 && chance(0.8))
				_heldKey = target->getPositionX() > player->getPositionX() ? KEY_D : KEY_A;
			else if (target && chance(0.6))
				_heldKey = target->getPositionY() > player->getPositionY() ? KEY_W : KEY_S;
			if (_heldKey >= 0)
				GameLayer::keyEventHandle(_heldKey, 1);
		}
		if (chance(0.5))
			tap(KEY_J);
		if (chance(0.25))
		{
			int choices[] = {KEY_U, KEY_I, KEY_O, KEY_K, KEY_H, KEY_L, KEY_M, KEY_B, KEY_N};
			tap(choices[_random() % 9]);
		}
		if (chance(0.002))
		{
			// 同一帧里连着按两下，模拟卡顿时积压的按键
			int choices[] = {KEY_ESCAPE, KEY_SPACE};
			for (int i = 2 + _random() % 2; i > 0; i--)
				tap(choices[_random() % 2]);
		}
		else if (chance(0.006))
			tap(KEY_SPACE);
		else if (chance(0.006))
			tap(KEY_ESCAPE);
	}

	/// 把当前画面存成 BMP。
	void shot(const char *label)
	{
		if (_shots.empty())
			return;
		if (getenv("SENKI_AUTOTEST_LAYERS"))
		{
			auto children = Director::sharedDirector()->getRunningScene()->getChildren();
			for (unsigned int i = 0; i < children->count(); i++)
				shot((string(label) + "_layer" + std::to_string(i)).c_str(), (Node *)children->objectAtIndex(i));
		}
		shot(label, Director::sharedDirector()->getRunningScene());
	}

	void shot(const char *label, Node *target)
	{
		int width = winSize.width, height = winSize.height;
		auto canvas = RenderTexture::create(width, height, kCCTexture2DPixelFormat_RGBA8888, GL_DEPTH24_STENCIL8);
		vector<unsigned char> pixels(width * height * 4);
		canvas->beginWithClear(0, 0, 0, 1);
		target->visit();
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());
		canvas->end();
		for (size_t i = 3; i < pixels.size(); i += 4)
			pixels[i] = 255;
		unsigned char header[54] = {'B', 'M'};
		auto put = [&header](int at, uint32_t value)
		{ memcpy(header + at, &value, 4); };
		put(2, 54 + pixels.size());
		put(10, 54);
		put(14, 40);
		put(18, width);
		put(22, height);
		header[26] = 1;
		header[28] = 32;
		put(34, pixels.size());
		auto path = _shots + "/" + std::to_string(getpid()) + "_" + std::to_string(_shotCount++) + "_m" +
					std::to_string(current().mode) + "_" + (current().hero == "*" ? "any" : current().hero) + "_" + label + ".bmp";
		std::ofstream file(path, std::ios::binary);
		file.write((char *)header, sizeof(header));
		file.write((char *)pixels.data(), pixels.size());
	}
};
