#include "Simulation/Shots/PhoenixRiderShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/PhoenixRider.h"
#include "Simulation/Enemies/PhoenixRiderParameters.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/RefinedSpriteEvents.h"

namespace Psypher
{
	namespace Parameter = PhoenixRiderParameter;
	using PhoenixRiderParameter::Frames;

	bool FPhoenixVolcano::FlightEnds(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its pose played a while.
			if (45.0f <= BodySprite.Time)
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			// A burst of lava, then a wait.
			if (Sequence.OnEntry(Level, true))
			{
				RainLava(static_cast<int32>(Parameters.Float(Parameter::LavaFirst)));
			}
			if (60u < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			// A few drops every so often.
			if (Sequence.Ages()[Level] % Frames(Parameters.Float(Parameter::LavaInterval)) == 0)
			{
				RainLava(static_cast<int32>(Parameters.Float(Parameter::LavaCount)));
			}
			break;
		default:
			break;
		}
		return false;
	}

	void FPhoenixVolcano::RainLava(int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float SpreadX = Parameters.Float(Parameter::LavaAcross);
			std::array<float, 2> Place = Body.Motion.Position;
			Place[0] = Combat::RandomBetween(Random, -SpreadX, SpreadX) + Place[0];
			Place[1] = Place[1] + -100.0f;
			Place[1] = Place[1] - Combat::RandomBetween(Random, 0.0f, Parameters.Float(Parameter::LavaUp));
			const std::array<float, 2> Way = UnitWayTo(Place);
			const int32 Wait = Combat::RandomInt(Random, 0, static_cast<int32>(Parameters.Float(Parameter::LavaDelay)));
			if (FRefinedShot* Drop = LaunchShot(PhoenixRiderShot::Lava, Place, Way, Wait))
			{
				Drop->SetStartSpeed(Combat::RandomBetween(Random, Drop->Speeds()[0], Drop->Speeds()[1]));
			}
		}
	}

	void FPhoenixVolcano::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == PhoenixRiderShot::Lava)
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0xB;
		}
	}

	FPhoenixBounceOut::FPhoenixBounceOut(int32 Kind, FRefinedObject& Owner, const FShotLook& Look,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 Delay)
		: FRefinedShot(Kind, Owner, Look, Place, Direction, Delay)
	{
		SetSpriteCount(2);
	}

	void FPhoenixBounceOut::AnimationSet()
	{
		// Its splash plays beside its eruption, in layer 1.
		Simulation::FSprite& Splash = *SpriteAt(1);
		if (BodySprite.Animation == 0x4F && Splash.Animation != 0x4E)
		{
			SetRefinedSpritePose(Splash, 0x4E, 0.0f, &ExtraEvents[0]);
		}
		Splash.Priority = 1;
	}

	void FPhoenixBounceOut::SyncSprites()
	{
		Simulation::FSprite& Splash = *SpriteAt(1);
		Splash.Flags |= Simulation::SpriteFlags::OffsetPriority;
		CopySpriteState(Splash, BodySprite, SpritePart::All & ~SpritePart::Layer);
	}

	void FPhoenixLava::OnStruck()
	{
		LaunchShot(PhoenixRiderShot::LavaSplash, Body.Motion.Position, {FacingX, 0.0f});
	}

	void FPhoenixLava::OnGrounded()
	{
		LaunchShot(PhoenixRiderShot::LavaSplash, Body.Motion.Position, {FacingX, 0.0f});
	}

	void FPhoenixLava::OnLanding()
	{
		LaunchShot(PhoenixRiderShot::LavaBurn, Body.Motion.Position, {FacingX, 0.0f});
	}

	void FPhoenixLava::DressShot(int32 Kind, FShotLook& Look)
	{
		const auto Common = [this, &Look](int32 Flying)
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = Flying;
		};
		if (Kind == PhoenixRiderShot::LavaBurn)
		{
			Common(static_cast<int32>(Random.Next() & 1u) + 0xD);
		}
		else if (Kind == PhoenixRiderShot::LavaSplash)
		{
			Common(static_cast<int32>(Random.Next() & 1u) + 0xF);
		}
	}
}
