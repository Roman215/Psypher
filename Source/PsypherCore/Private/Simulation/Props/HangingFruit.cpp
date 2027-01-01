#include "Simulation/Props/HangingFruit.h"

#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher
{
	using namespace ObjectFlags;

	FHangingFruit::FHangingFruit(const FSpriteAnimationSet& OnMemory, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, FRefinedObject& InPlant, std::array<float, 2> InOffset)
		: FRefinedObject(OnMemory, InParameters, InRandom), Offset(InOffset), Plant(&InPlant)
	{
		ObjectType = Type;
	}

	void FHangingFruit::EndAction(int32)
	{
		constexpr int32 RestFrames = 180;
		Request(ObjectAction::Idle);
		IdleFrames = RestFrames;
	}

	void FHangingFruit::Forget(const FRefinedObject& Gone)
	{
		FRefinedObject::Forget(Gone);
		if (Plant == &Gone)
		{
			Plant = nullptr;
		}
	}

	bool FHangingFruit::AdmitsStrike(FHitRecord&)
	{
		bStruck = true;
		return false;
	}

	void FHangingFruit::ThirdPass()
	{
		if (Plant != nullptr)
		{
			const std::array<float, 2>& At = Plant->Body.Motion.Position;
			Body.Motion.Position = {Plant->Facing() * Offset[0] + At[0], Offset[1] + At[1]};
			DrawLayer = Plant->DrawLayer;
			DrawRank = Plant->CurrentDrawRank();
		}
		FRefinedObject::ThirdPass();
	}

	void FHangingFruit::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Step();
				// After each pass of its action: gone with its plant; floating still, unpushed, out of play and out of
				// the enemies' sight, weightless.
				if (Plant == nullptr)
				{
					EndTask();
				}
				constexpr uint32 Zero = 1u << 0, Two = 1u << 2, Three = 1u << 3, Eight = 1u << 8, Twenty = 1u << 20;
				ObjectFlags[0] |= Object::Floating | Object::Rising | Object::NoPush | Twenty | Object::OutOfSight
					| Object::OwnMotion;
				ObjectFlags[1] |= Zero | Object1::Weightless | Two | Three | Twenty;
				ObjectFlags[2] |= Eight;
			}
			return true;
		});
	}

	void FHangingFruit::Step()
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
			ChangeAnimation(Pose);
			return;
		default:
			return;
		}
	}
}
