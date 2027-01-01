#include "Simulation/Shots/BouncingShot.h"

namespace Psypher
{
	FBouncingShot::FBouncingShot(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay), Bounces(InLook.Bounce)
	{
		// Its bounces' speeds are its starting speed's unless its look gives them.
		if (Bounces.Across < 0.0f)
		{
			Bounces.Across = StartSpeed;
		}
		if (Bounces.Up < 0.0f)
		{
			Bounces.Up = StartSpeed;
		}
	}

	bool FBouncingShot::FlightEnds(uint32)
	{
		constexpr uint32 Touching = 1u << 4;
		if ((Body.Motion.ContactFlags & Touching) != 0 || Grounded())
		{
			Bounce();
		}
		return false;
	}

	void FBouncingShot::Bounce()
	{
		++Bounced;
		if (Bounces.Bounces <= Bounced && Bounces.bLands)
		{
			Request(ShotAction::Landed);
			return;
		}
		VelocityX = Bounces.Across * Heading[0];
		Body.Ground.VerticalVelocity = -Bounces.Up;
		Request(Bounced < Bounces.Bounces ? ShotAction::Flight : ShotAction::Vanish);
		if (0 <= Bounces.Sound)
		{
			PlaySound(Bounces.Sound, Bounces.SoundLevel);
		}
	}
}
