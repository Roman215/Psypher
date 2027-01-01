#include "Simulation/Effects/DrainEffect.h"

#include "Formats/RefinedParameters.h"
#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The drains' parameters (the taken item's icon's, PLAYER.GETITEMEFFECT_*): its pace, its homing's first share
		 * and the frames it sharpens over. */
		constexpr std::size_t FlightSpeed = 348, HomingRate = 349, HomingRateFrames = 350;
		/** It has come to its receiver. */
		constexpr float Reached = 32.0f;
		/** Its phases (the second level of its sequence): setting off, homing, come. */
		constexpr uint16 SettingOff = 0, Homing = 1, Come = 2;
		/** The common effects' looks of a drain that flies (the second its last) and of one held on its body, a pair
		 * each, taken in turn. */
		constexpr int32 FlyingLook = 0xEA, FlyingLastLook = 0xEC, HeldLook = 0xF3;

		std::array<float, 2> Unit(std::array<float, 2> Vector)
		{
			const float Length = std::sqrt(Vector[0] * Vector[0] + Vector[1] * Vector[1]);
			if (Length < 1.1920929e-07f)
			{
				return {0.0f, 0.0f};
			}
			const float Inverse = 1.0f / Length;
			return {Vector[0] * Inverse, Vector[1] * Inverse};
		}
	}

	FDrainEffect::FDrainEffect(FStageEffects& Manager, int32 Kind, uint16 Serial, const FRefinedParameters& Parameters)
		: FStageEffect(Manager, Kind, Serial), Pace(Parameters.Float(FlightSpeed)),
		  FirstShare(Parameters.Float(HomingRate)), ShareFrames(Parameters.Int(HomingRateFrames))
	{
	}

	void FDrainEffect::DrainFor(FRefinedObject& To, int32 Value, int32 Look)
	{
		Receiver = &To;
		Brought = Value;
		LastLook = Look;
	}

	void FDrainEffect::Forget(const FRefinedObject& Gone)
	{
		FStageEffect::Forget(Gone);
		if (Receiver == &Gone)
		{
			Receiver = nullptr;
		}
	}

	void FDrainEffect::ClassStep(uint16)
	{
		if (Receiver != nullptr)
		{
			Target = Receiver->DamageCentre();
		}
		switch (Sequence.Steps()[1])
		{
		case SettingOff:
			// It springs away from its receiver first.
			if (Receiver != nullptr)
			{
				const std::array<float, 2> Away = Unit({Place[0] - Target[0], Place[1] - Target[1]});
				Direction = Away;
				Speed = {Pace * Away[0], Pace * Away[1]};
			}
			Sequence.SetStep(1, Homing);
			return;
		case Homing:
			if (HomeOn(Target, Pace, FirstShare, Reached, ShareFrames))
			{
				Sequence.SetStep(1, Come);
			}
			return;
		case Come:
			if (Sequence.OnEntry(1, true))
			{
				const std::array<float, 2> Way = Unit(Speed);
				Speed = {Way[0] * 0.0f, Way[1] * 0.0f};
				if (LastLook != -1 && EffectSprite.Animation != LastLook)
				{
					SetRefinedSpritePose(EffectSprite, LastLook, 0.0f, &Events);
				}
				if (Receiver != nullptr)
				{
					Receiver->DrainReturned(Kind(), Brought);
				}
			}
			if (LastLook == -1 || (EffectSprite.Flags & Simulation::SpriteFlags::Marked) != 0)
			{
				End();
			}
			return;
		default:
			return;
		}
	}

	void FRefinedObject::SendDrain(FRefinedObject& Receiver, int32 Kind, int32 Value)
	{
		if (Objects == nullptr)
		{
			return;
		}
		FStageEffects& Manager = Objects->Effects();
		const std::array<float, 2> Centre = DamageCentre();
		const auto Make = [&](int32 Look) -> FDrainEffect&
		{
			FDrainEffect& Effect = Manager.MakeOf<FDrainEffect>(Kind, Parameters);
			if (const FSpriteAnimationSet* Common = Manager.CommonEffects())
			{
				Effect.SetAnimation(*Common, Look);
			}
			Effect.Layer = 4;
			Effect.Place = Centre;
			return Effect;
		};
		uint32& Looks = Manager.DrainLooks();
		const int32 First = static_cast<int32>(Looks);
		Make(FlyingLook + First).DrainFor(Receiver, Value, FlyingLastLook + First);
		Looks ^= 1u;
		const int32 Second = static_cast<int32>(Looks);
		FDrainEffect& Held = Make(HeldLook + Second);
		Held.DrainFor(Receiver, 0, HeldLook + Second);
		Held.AttachAtCentre(*this, true, -1);
	}
}
