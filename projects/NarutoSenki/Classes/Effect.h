#pragma once
#include "Defines.h"
#include <memory>

class CharacterBase;

class Effect : public Sprite
{
public:
	bool init(const string &szImage, CharacterBase *attacker);

	static Effect *create(const string &szImage, CharacterBase *attacker);

private:
	FiniteTimeAction *createEffectAnimation(const string &file, size_t frameCount, uint8_t fps, bool isLoop);
	FiniteTimeAction *createFontAnimation();
	void removeEffect();
	void removeFontEffect();

	CharacterBase *at = nullptr;
	// 与角色共用的计数。特效播完时角色可能已经被释放，所以不能通过 at 去改
	std::shared_ptr<uint32_t> _activeCount;
};
