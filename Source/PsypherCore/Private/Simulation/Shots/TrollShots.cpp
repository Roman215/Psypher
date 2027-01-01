#include "Simulation/Shots/TrollShots.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Math/SingleFloat.h"

namespace Psypher
{
	namespace
	{
		/** TROLL.SNOWBALL_LANDROLL_*: its growth a frame on the ground, its largest scale, its speed and frames knocked
		 * back. */
		namespace Parameter
		{
			constexpr std::size_t Growth = 0xEC1, MostScale = 0xEC2, BackSpeed = 0xEC3, BackFrames = 0xEC4;
		}

		/** Its strikes as it grows: middling, then large. */
		constexpr int32 MiddleAttack = 0x5B6, LargeAttack = 0x5B7;
		/** Knocked back, it goes out of play and on through what it strikes, and may strike its troll. */
		constexpr uint32 OutOfPlay = 0x20u, Pierces = 0x04u, StrikesOwner = 0x40u;
		constexpr int32 KnockedBackFlash = 0xB9;
		constexpr int32 Rolling = 0x51;
	}

	FRollingSnowball::FRollingSnowball(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 Delay)
		: FRefinedShot(Kind, Owner, Look, Place, Direction, Delay)
	{
		SetSpriteCount(2);
	}

	bool FRollingSnowball::FlightEnds(uint32 Level)
	{
		const float Scale = DrawScale[0];
		const float Largest = Parameters.Float(Parameter::MostScale) * 0.5f;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetRefinedSpritePose(*SpriteAt(1), Rolling, 0.0f, &ExtraEvents[0]);
			}
			if (Largest * 0.4f < Scale)
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetDurability(1.0f);
			}
			StrikeWith(MiddleAttack);
			if (Largest * 0.9f < Scale)
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetDurability(3.0f);
			}
			StrikeWith(LargeAttack);
			break;
		default:
			break;
		}
		// Rolling along the ground it grows, to its largest.
		if (Grounded())
		{
			const float Grown = Simulation::MinimumOf(Largest, Parameters.Float(Parameter::Growth) * 0.5f + Scale);
			DrawScale = {Grown, Grown};
		}
		return false;
	}

	bool FRollingSnowball::Reflect()
	{
		const float Scale = DrawScale[0];
		if (Scale < Parameters.Float(Parameter::MostScale) * 0.5f * 0.4f)
		{
			Request(ShotAction::Spent);
			return false;
		}
		// Knocked back the other way, on the other side, held a moment, for a while more.
		ShotFlags() |= OutOfPlay;
		Group = Group != 1 ? 1 : 0;
		ShotFlags() |= Pierces | StrikesOwner;
		const float Back = -FacingX;
		HeadAcross(Back);
		VelocityX = Parameters.Float(Parameter::BackSpeed) * Back;
		SetStopTimer(nullptr, -1, 20);
		ExpireIn(static_cast<int32>(Parameters.Float(Parameter::BackFrames)));
		// A flash behind it, sized by it.
		const float Grown = Scale * 0.7f;
		const float Size = 0.8f <= Grown ? Simulation::MinimumOf(1.5f, Grown) : 0.8f;
		if (FStageEffect* Flash = RaiseCommonEffect(KnockedBackFlash, true))
		{
			const std::array<float, 2> Centre = DamageCentre();
			Flash->Place = {Size * -30.0f * Back + Centre[0], Centre[1]};
			Flash->Direction[0] = -Back;
			Flash->Scale = {Size, Size};
		}
		return false;
	}
}
