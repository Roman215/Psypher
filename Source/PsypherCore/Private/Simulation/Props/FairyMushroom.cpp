#include "Simulation/Props/FairyMushroom.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"

namespace Psypher
{
	namespace
	{
		/** How near the player comes to be shrunk, and for how many frames. */
		constexpr std::size_t Reach = 0x9D, SmallFrames = 0x9E;
		/** Its standing animation. */
		constexpr int32 Standing = 0;
	}

	FFairyMushroom::FFairyMushroom(const FSpriteAnimationSet& MushroomAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FWorldItem(MushroomAnimations, InParameters, InRandom, Type)
	{
		DrawRank = 1;
		Sign = ERadarSign::Shape;
	}

	void FFairyMushroom::Rest()
	{
		ChangeAnimation(Standing);
		const float Within = Parameters.Float(Reach);
		const float Frames = Parameters.Float(SmallFrames);
		FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player == nullptr)
		{
			return;
		}
		const std::array<float, 2> Own = Body.Motion.Position;
		const std::array<float, 2> Theirs{StagePlaces::NearerX(StageLayout(), Own[0], Player->Body.Motion.Position[0]),
			Player->Body.Motion.Position[1]};
		const float Distance = StagePlaces::Distance(Own, Theirs, StagePlaces::EMeasure::Straight);
		switch (Sequence.Steps()[1])
		{
		case 0:
			// She comes within its reach: she is made small, and it waits for her to leave.
			if (Distance < Within)
			{
				Player->MakeEffect(StatusNumber::EffectOf(StatusNumber::Small), static_cast<int32>(Frames));
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
			if (Within <= Distance)
			{
				Sequence.SetStep(1, 0);
			}
			return;
		default:
			return;
		}
	}
}
