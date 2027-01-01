#include "Simulation/Props/HiddenItem.h"

#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The hidden items' drop tables: the first's number, the stage level added. */
		constexpr int32 FirstTable = 95;
		/** Its pose on the ground (none floating: its sparkle is the floating one's 0). */
		constexpr int32 GroundPose = 0x334;
	}

	FHiddenItem::FHiddenItem(const FSpriteAnimationSet& ItemAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 ItemVariant)
		: FRefinedObject(ItemAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = ItemVariant;
		// Its end is no kill to be shown.
		bQuietEnd = true;
	}

	int32 FHiddenItem::MapAnimation(int32 Request)
	{
		if (Request != 10000)
		{
			return -1;
		}
		return Floats() ? 0 : GroundPose;
	}

	void FHiddenItem::ClassSetUp()
	{
		Body.Drops.Table = Settings().StageLevel + FirstTable;
	}

	void FHiddenItem::EndAction(int32)
	{
		Request(ObjectAction::Idle);
	}

	void FHiddenItem::AfterHit(FHitRecord&)
	{
		// Its treasure found, what it holds given up where it stood, and it is gone.
		PrepareDropRelease();
		if (Arrangement != nullptr)
		{
			Arrangement->MarkTreasure();
		}
		EndTask();
	}

	void FHiddenItem::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Step();
				// After each pass of its action: unpushed, moving itself, out of the enemies' sight and off the radar,
				// weightless, its shadow and look held as the original's flags have them.
				constexpr uint32 Eleven = 1u << 11, Eight = 1u << 8, Ten = 1u << 10, Fourteen = 1u << 14;
				ObjectFlags[0] |= Object::NoPush | Object::OwnMotion | Object::OutOfSight;
				ObjectFlags[2] |= Eight | Fourteen | Ten | Object2::OffRadar;
				ObjectFlags[1] |= Eleven | Object1::Weightless;
				if (Floats())
				{
					ObjectFlags[0] |= Object::Floating;
				}
			}
			return true;
		});
	}

	void FHiddenItem::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Request(ObjectAction::Readied);
			Appear();
			return;
		case ObjectAction::Readied:
			ObjectFlags[0] |= Object::Sixteen;
			ObjectFlags[1] |= Object1::Weightless;
			EndAction(0);
			return;
		case ObjectAction::Idle:
			IdleAction();
			return;
		default:
			return;
		}
	}
}
