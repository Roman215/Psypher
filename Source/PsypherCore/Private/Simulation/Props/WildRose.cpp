#include "Simulation/Props/WildRose.h"

#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** Its bloom and its fading, of the stage's on-memory sprite. */
		constexpr int32 Blooming = 0xCE, Fading = 0xCF;
		/** How near a planted seed must come, and the frames between its phozons. */
		constexpr std::size_t SeedReach = 0x145A, GiveInterval = 0x145B;
		/** Its phozons come off this far above it. */
		constexpr float GivenAbove = 200.0f;
	}

	FWildRose::FWildRose(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedObject(OnMemory, InParameters, InRandom)
	{
		ObjectType = Type;
	}

	void FWildRose::EndAction(int32)
	{
		constexpr int32 RestFrames = 180;
		Request(ObjectAction::Idle);
		IdleFrames = RestFrames;
	}

	void FWildRose::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Step();
			}
			return true;
		});
	}

	void FWildRose::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
			// Its files are the stage's own: it appears at once and is readied.
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Appear();
			Request(ObjectAction::Readied);
			return;
		case ObjectAction::Readied:
			ObjectFlags[0] |= Object::Sixteen;
			ObjectFlags[1] |= Object1::Weightless;
			Request(ObjectAction::Idle);
			return;
		case ObjectAction::Idle:
			BloomAction();
			return;
		default:
			RunObjectAction();
			return;
		}
	}

	bool FWildRose::SeedWithinReach() const
	{
		if (Objects == nullptr)
		{
			return false;
		}
		const float Reach = static_cast<float>(Parameters.Int(SeedReach));
		bool bFound = false;
		Objects->ForEach([&](FRefinedObject& Object)
		{
			if (bFound || &Object == this || !Object.IsWorldItem())
			{
				return;
			}
			const FWorldItem& Item = static_cast<const FWorldItem&>(Object);
			if (Item.Kind() == 0 && Item.Action() == FWorldItem::Planted && !Item.RefusesPhozons()
				&& DistanceTo(Item) < Reach)
			{
				bFound = true;
			}
		});
		return bFound;
	}

	void FWildRose::BloomAction()
	{
		DrawRank = 1;
		// Its count of phozons taken from its status the first time it blooms.
		if (Sequence.OnEntry(0, true))
		{
			constexpr float HintAbove = -250.0f;
			PhozonsLeft = PhozonsLeft < 0 ? PhozonCount() : PhozonsLeft;
			HangHint(HintNumber::WildRose, HintAbove);
		}
		constexpr uint32 Level = 1;
		if (Sequence.Steps()[Level] == 1)
		{
			// Fading, then gone.
			ChangeAnimation(Fading);
			if (AnimationEnded())
			{
				EndTask();
			}
			return;
		}
		if (Sequence.Steps()[Level] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(Blooming);
		}
		if (Sequence.Ages()[Level] % static_cast<uint32>(static_cast<int32>(Parameters.Float(GiveInterval))) != 0)
		{
			return;
		}
		// Once a planted seed taking phozons has come within its reach, one phozon each time, for the seeds first.
		if (SeedWithinReach())
		{
			bSeedCame = true;
		}
		if (bSeedCame && 0 < PhozonsLeft)
		{
			const std::array<float, 2> Above{Body.Motion.Position[0], Body.Motion.Position[1] - GivenAbove};
			ReleasePhozons(1.0f, 1, 1, &Above, true, true);
			--PhozonsLeft;
			if (Arrangement != nullptr)
			{
				Arrangement->MarkTreasure();
			}
		}
		if (PhozonsLeft == 0)
		{
			Sequence.SetStep(Level, 1);
		}
	}
}
