#include "Simulation/Props/StageTrap.h"

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** Each variant's attack and poses: standing, striking, and the strike's second pose (-1: none). */
		struct FTrapLook
		{
			int32 Attack, Standing, Striking, Following;
		};
		constexpr FTrapLook Looks[FStageTrap::Variants] = {
			{0x5AE, 0, 1, -1}, {0x5AF, 0, 1, 2}, {0x5AF, 3, 4, 5}, {0x5B0, 6, 7, 8},
		};

		/** A draw below a bound, from a base: the framework's. */
		int32 Below(Simulation::FMersenneTwister& Random, uint32 Bound, int32 Base)
		{
			return Bound == 0 ? 0 : static_cast<int32>(Random.Next() % Bound) + Base;
		}
	}

	FStageTrap::FStageTrap(const FSpriteAnimationSet& TrapAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 TrapVariant)
		: FRefinedObject(TrapAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = TrapVariant;
	}

	bool FStageTrap::Floats() const
	{
		const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant);
		return Row != nullptr && (Row->Int(0x44) & 0xFF) != 0;
	}

	int32 FStageTrap::MapAnimation(int32 Request)
	{
		if (Request != 10000 || Variant < 0 || Variants <= Variant)
		{
			return -1;
		}
		return Looks[Variant].Standing;
	}

	void FStageTrap::EndAction(int32)
	{
		Request(Strike);
	}

	void FStageTrap::Wait(int32 Frames)
	{
		Request(ObjectAction::Idle);
		IdleFrames = Frames;
	}

	void FStageTrap::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Step();
				// After each pass of its action, a floating trap floats.
				if (Floats())
				{
					ObjectFlags[0] |= Object::Floating;
				}
			}
			return true;
		});
	}

	void FStageTrap::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
		{
			// Its files are the stage's own: loaded at once, then it appears readied.
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Request(ObjectAction::Readied);
			Appear();
			return;
		}
		case ObjectAction::Readied:
			// Readied, it waits a first while (60 to 179 frames).
			ObjectFlags[0] |= Object::Sixteen;
			ObjectFlags[1] |= Object1::Weightless;
			Wait(0);
			IdleFrames = Below(Random, 120, 60);
			return;
		case Strike:
			StrikeAction();
			return;
		default:
			RunObjectAction();
			return;
		}
	}

	void FStageTrap::StrikeAction()
	{
		constexpr uint32 Level = 1;
		if (Variant < 0 || Variants <= Variant)
		{
			return;
		}
		const FTrapLook& Look = Looks[Variant];
		AttackId = Look.Attack;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, Look.Striking))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			if (Look.Following < 0 || PlayToEnd(Level + 1, Look.Following))
			{
				Sequence.SetStep(Level, 2);
			}
			return;
		case 2:
			// Struck, it waits 300 to 479 frames.
			Wait(0);
			IdleFrames = Below(Random, 180, 300);
			return;
		default:
			return;
		}
	}
}
