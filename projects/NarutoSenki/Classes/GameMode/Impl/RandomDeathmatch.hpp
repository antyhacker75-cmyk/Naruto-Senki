#pragma once
#include "Core/Provider.hpp"
#include "Core/Utils/UnitEx.hpp"
#include "GameMode/IGameModeHandler.hpp"

class ModeRandomDeathmatch : public IGameModeHandler
{
public:
	const uint8_t kRebornCount = 40;
	const uint8_t kHeroAmount = 3;

private:
	uint8_t konohaRebornCount;
	uint8_t akatsukiRebornCount;
	// 复活次数用完后，每队不再复活的人数
	uint8_t konohaLostCount;
	uint8_t akatsukiLostCount;

public:
	void init()
	{
		CCLOG("Enter Random Deathmatch mode.");

		konohaRebornCount = kRebornCount;
		akatsukiRebornCount = kRebornCount;

		konohaLostCount = 0;
		akatsukiLostCount = 0;

		gd.isHardCore = true;
	}

	void onInitHeros()
	{
		initHeros(kHeroAmount, kHeroAmount);
	}

	void onGameStart()
	{
	}

	void onGameOver()
	{
	}

	void onCharacterInit(CharacterBase *c)
	{
	}

	void onCharacterDead(CharacterBase *c)
	{
		// CCLOG("[Character Dead] Name: %s, Role: %s, Group: %s", c->getName().c_str(), c->getRole(), c->getGroup());

		if (c->isPlayerOrCom() && c->isNotGuardian() && c->getState() != State::DEAD)
		{
			uint8_t &count = c->isKonohaGroup() ? konohaRebornCount : akatsukiRebornCount;
			uint8_t &lostCount = c->isKonohaGroup() ? konohaLostCount : akatsukiLostCount;
			if (count == 0)
			{
				if (!c->enableReborn)
					return;
				c->enableReborn = false;
				lostCount++;
				if (lostCount == kHeroAmount)
					getGameLayer()->onGameOver(c->getGroup() != playerGroup);
			}
			else
			{
				count--;
				setRandomHero(c);
				c->unschedule(schedule_selector(CharacterBase::resumeAction));
			}
		}
	}

	void onCharacterReborn(CharacterBase *c)
	{
		// CCLOG("[Character Reborn] Name: %s, Role: %s, Group: %s", c->getName().c_str(), c->getRole(), c->getGroup());

		if (heroVector.empty()) // 对局刚好结束，名单已经清空
			return;

		if (c->changeCharId > -1)
		{
			auto gameLayer = getGameLayer();
			// initial a new random character
			auto newCharName = heroVector.at(c->changeCharId);
			// CCLOG("[Change Character] %s from %s to %s", c->getRole(), c->getName().c_str(), newCharName.c_str());

			if (c->getName() == newCharName)
			{
				c->changeCharId = -1;
				return;
			}
			else
			{
				// If the character has changed, then cleanup
				CCNotificationCenter::sharedNotificationCenter()->removeAllObservers(c);
				c->stopAllActions();
				auto monsters = std::move(c->getMonsterArray());
				c->getMonsterArray().clear();
				for (auto mo : monsters)
				{
					if (auto heroMo = dynamic_cast<Hero *>(mo))
					{
						heroMo->dealloc();
					}
					else
					{
						CCNotificationCenter::sharedNotificationCenter()->removeAllObservers(mo);
						mo->stopAllActions();
						mo->unscheduleAllSelectors();
						mo->removeFromParent();
					}
				}
				// TODO: Remove all Clone

				c->removeAllClones();
				std::erase(getGameLayer()->_CharacterArray, c);
				getGameLayer()->clearAllFlogsMainTarget(c);

				if (c->_shadow)
					c->_shadow->removeFromParent();
				if (c->getMaster())
					c->getMaster()->removeMon(c);
				c->removeFromParent();

				// load new char assets
				LoadLayer::perloadCharIMG(newCharName);
				// 旧角色的图片留到对局结束再卸载：同一角色的变身形态可能还在场上
			}
			auto hudLayer = gameLayer->getHudLayer();
			auto newChar = gameLayer->addHero(newCharName, c->getRole(), c->getGroup(), c->getSpawnPoint(), c->getCharId());
			bool isPlayer = newChar->isPlayer();
			newChar->setCoin(c->getCoin());
			newChar->setCKR(c->getCKR());
			newChar->setCKR2(c->getCKR2());
			newChar->setEXP(c->getEXP());
			newChar->setLV(c->getLV());
			newChar->setKillNum(c->getKillNum());
			newChar->setWalkSpeed(224);
			newChar->setGearArray(c->getGearArray());
			newChar->changeHPbar();
			newChar->updateDataByLVOnly();
			for (auto gear : c->getGearArray())
			{
				if (gear == GearType::Gear00)
				{
					newChar->_isCanGear00 = true;
				}
				else if (gear == GearType::Gear01)
				{
					newChar->gearCKRValue = 25;
				}
				else if (gear == GearType::Gear02)
				{
					newChar->isAttackGainCKR = true;
				}
				else if (gear == GearType::Gear03)
				{
					newChar->_isCanGear03 = true;
				}
				else if (gear == GearType::Gear04)
				{
					if (newChar->getTempAttackValue1())
						newChar->setTempAttackValue1(newChar->getTempAttackValue1() + 160);
					newChar->setNAttackValue(newChar->getNAttackValue() + 160);
					newChar->hasArmorBroken = true;
				}
				else if (gear == GearType::Gear05)
				{
					newChar->isGearCD = true;
					newChar->_sAttackCD1 -= 5;
					newChar->_sAttackCD2 -= 5;
					newChar->_sAttackCD3 -= 5;
				}
				else if (gear == GearType::Gear06)
				{
					newChar->_isCanGear06 = true;
				}
				else if (gear == GearType::Gear07)
				{
					newChar->gearRecoverValue = 3000;
					if (isPlayer)
					{
						hudLayer->item1Button->setCD(3000);
						hudLayer->item1Button->_isColdChanged = true;
					}
				}
				else if (gear == GearType::Gear08)
				{
					newChar->setMaxHPValue(newChar->getMaxHP() + 6000);
					newChar->hasArmor = true;
				}
			}
			newChar->_deadNum = c->_deadNum;
			newChar->_flogNum = c->_flogNum;
			newChar->isBaseDanger = c->isBaseDanger;

			if (isPlayer)
			{
				gameLayer->currentPlayer = newChar;
				// reset hud layer
				hudLayer->updateSkillButtons();
				updateLockedButtons(newChar);
				hudLayer->resetSkillButtons();

				hudLayer->status_hpbar->setOpacity(255);
				hudLayer->status_expbar->setOpacity(255);
				hudLayer->setHPLose(newChar->getHpPercent());
			}
			else if (newChar->isCom())
			{
				newChar->doAI();
			}
		}
	}

private:
	// 上一个角色锁住的奥义不能留给新角色；新角色自己的限制重新加上
	void updateLockedButtons(CharacterBase *c)
	{
		auto hudLayer = getGameLayer()->getHudLayer();
		for (auto button : {hudLayer->skill4Button, hudLayer->skill5Button})
			if (button->_isLock)
				button->unLock();
		c->tryLockSkillButton();
		// 李要先开门，角都的奥义 1 要有心脏、奥义 2 是自动复活
		bool isLee = c->getName() == HeroEnum::Lee;
		bool isKakuzu = c->getName() == HeroEnum::Kakuzu;
		if (c->getLV() >= 2 && (isLee || (isKakuzu && c->hearts < 1)))
			hudLayer->skill4Button->setLock();
		if (c->getLV() >= 4 && (isLee || isKakuzu))
			hudLayer->skill5Button->setLock();
	}

	void setRandomHero(CharacterBase *c)
	{
		auto index = getIndexByHero(c);
		if (index == -1)
		{
			CCLOGERROR("Not found hero %s from hero vector", c->getName().c_str());
			return;
		}
		c->changeCharId = index;

		auto newChar = getRandomHeroExceptAll(heroVector);
		heroVector.at(index) = newChar;
	}

	inline int getIndexByHero(CharacterBase *c)
	{
		return (int)heroVector.size() < c->getCharId() ? -1 : c->getCharId() - 1;
	}
};
