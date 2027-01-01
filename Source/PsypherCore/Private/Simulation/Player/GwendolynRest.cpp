#include "Gwendolyn.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Player/PlayerFlags.h"

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** The first of her ways of passing the time: a bird comes to her hand. */
		constexpr uint32 WithBird = 0, Ways = 3;
		constexpr int32 BirdComes = 0xF4, BirdLeaves = 0xF6;
	}

	int32 FGwendolyn::TimePassingPose(uint32 Count) const
	{
		constexpr int32 Poses[Ways] = {0xF3, 0xF7, 0xF9};
		return Poses[Count % Ways];
	}

	int32 FGwendolyn::TimePassedPose(uint32 Count) const
	{
		constexpr int32 Poses[Ways] = {0xF5, 0xF8, 0xFA};
		return Poses[Count % Ways];
	}

	void FGwendolyn::RaiseBird(int32 Animation)
	{
		if (const std::shared_ptr<FStageEffect> Held = Bird.lock())
		{
			Held->End();
		}
		Bird.reset();
		if (FStageEffect* Raised = RaiseOwnEffect(Animation, true))
		{
			Raised->Place = Body.Motion.Position;
			Raised->Layer = DrawLayer;
			Raised->Depth = SortKey();
			// Once it flies off it is no longer hers.
			if (Animation == BirdComes)
			{
				Bird = Raised->weak_from_this();
			}
		}
	}

	void FGwendolyn::TimePassing(ETimePassed Part, bool bEntered)
	{
		if (Part == ETimePassed::BrokenOff)
		{
			RaiseBird(BirdLeaves);
			return;
		}
		if (TimesPassed % Ways != WithBird)
		{
			return;
		}
		if (bEntered)
		{
			RaiseBird(Part == ETimePassed::Opening ? BirdComes : BirdLeaves);
		}
		constexpr uint32 BirdGone = 1u << 5;
		if (Part == ETimePassed::Opening && (BodyEvents.Flags & BirdGone) != 0)
		{
			Bird.reset();
		}
	}

	void FGwendolyn::Request(uint16 Action)
	{
		if (!Bird.expired())
		{
			RaiseBird(BirdLeaves);
		}
		FRefinedPlayer::Request(Action);
		constexpr uint16 SideAttack = 105;
		if (Action == SideAttack && this->Action() != SideAttack)
		{
			Body.Motion.ContactFlags &= ~Contact::SkipToMarker;
		}
	}
}
