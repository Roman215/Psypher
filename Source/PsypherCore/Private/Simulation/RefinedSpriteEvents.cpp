#include "Simulation/RefinedSpriteEvents.h"

namespace Psypher
{
	void FRefinedSpriteEvents::BeginAnimation()
	{
		Flags &= ~0xffu;
		LastPoint = {100000,100000};
	}

	void FRefinedSpriteEvents::OnSpriteEvent(const FSpriteEventValues& Values)
	{
		if (Values[3] != 0) { return; }
		FirstValue = SecondValue = 0;
		if (Values[0] != 0) { return; }
		switch (Values[1])
		{
		case 0: Flags |= 2; break;
		case 1: Flags |= 5; break;
		case 2: Flags |= 8; FirstValue = static_cast<uint16>(Values[2]); break;
		case 3: Flags |= 16; SecondValue = static_cast<uint16>(Values[2]); break;
		case 7: Flags |= 128; break;
		case 8: Flags |= 64; break;
		case 9: Flags |= 32; break;
		case 10: Flags |= 256; break;
		}
	}

	bool SetRefinedSpritePose(Simulation::FSprite& Sprite, int32 Number, float Time, FRefinedSpriteEvents* Events)
	{
		if (Events) { Events->BeginAnimation(); }
		if (!Sprite.SetAnimation(Number, Time, Events)) { return false; }
		Sprite.Update(false, Events);
		return true;
	}
}
