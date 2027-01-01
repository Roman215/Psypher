#include "Simulation/Classic/ClassicFighter.h"

namespace Psypher::Simulation
{
	void FClassicFighter::MoveAs(const FClassicMotion& Motion)
	{
		bDown = Fall(Motion.Gravity, Motion.MostFall);
		if (bDown || !bThrown) { Slow(Motion.Slowing); }
	}

	bool FClassicFighter::Blown(std::span<const int16> Animations)
	{
		const auto Take = [&]
		{
			if (Animations.size() <= Part()) { return; }
			if (Part() == 0 && Steps() == 0) { SetAnimation(Animations[0]); }
			else { ChangeAnimation(Animations[Part()]); }
		};
		Take();
		bool bOver = false;
		switch (Part())
		{
			case 0:
			case 3: bOver = AnimationOver(); break;
			case 1: bOver = 0.0f <= Speed[1]; break;
			case 2: bOver = bDown; break;
			default: break;
		}
		if (!bOver) { return false; }
		if (Part() == 3) { return true; }
		Next();
		Take();
		return false;
	}

	void FClassicFighter::Move()
	{
		bThrown = false;
		FClassicActor::Move();
	}
}
