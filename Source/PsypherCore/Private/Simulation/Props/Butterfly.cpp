#include "Simulation/Props/Butterfly.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** Readied after its entrance. */
		constexpr uint16 Ready = 1;
		/** Its hovering and flying off, and its sparkle, of the stage's common effects. */
		constexpr int32 Hovering = 0x193, Sparkle = 0x194, FlyingOff = 0x195;
		/** How near the player draws phozons in for it to give one, and its waits between them: its own, and the
		 * shorter one while she holds her absorb. */
		constexpr std::size_t GiveReach = 0x9A, GiveWait = 0x9B, DrawnWait = 0x9C;
		/** It drifts toward this far above the floor under it, a thousandth of the way a frame. */
		constexpr float HoverHeight = 300.0f, Drift = 0.001f;
	}

	FButterfly::FButterfly(const FSpriteAnimationSet& ButterflyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: FRefinedObject(ButterflyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
	}

	int32 FButterfly::MapAnimation(int32 Request)
	{
		return Request == 10000 ? Hovering : -1;
	}

	void FButterfly::EndAction(int32)
	{
		constexpr int32 RestFrames = 180;
		Request(ObjectAction::Idle);
		IdleFrames = RestFrames;
	}

	void FButterfly::RunActions()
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

	void FButterfly::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
		{
			// Its files are the stage's own: it appears at once and is readied.
			constexpr uint32 RunsThroughPause = 1u << 6;
			ObjectFlags[1] |= RunsThroughPause;
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Appear();
			Request(Ready);
			return;
		}
		case Ready:
			ObjectFlags[0] |= Object::Sixteen;
			ObjectFlags[1] |= Object1::Weightless;
			Request(ObjectAction::Idle);
			return;
		case ObjectAction::Idle:
			HoverAction();
			return;
		case ObjectAction::Death:
			DeathAction();
			return;
		default:
			return;
		}
	}

	std::array<float, 2> FButterfly::GivingPoint() const
	{
		constexpr uint32 GivingBox = 5;
		return BoxCorner(GivingBox, 0).value_or(DamageCentre());
	}

	void FButterfly::HoverAction()
	{
		// Its count of phozons taken from its status the first time it hovers.
		if (Sequence.OnEntry(0, true))
		{
			constexpr float HintAbove = -96.0f;
			PhozonsLeft = PhozonsLeft < 0 ? PhozonCount() : PhozonsLeft;
			HangHint(HintNumber::Butterfly, HintAbove);
		}
		// It holds itself up and drifts toward its height above the floor under it.
		ObjectFlags[0] |= Object::OwnMotion | Object::Rising;
		Gravity = 0.0f;
		const float Floor = Body.Ground.Contact.Position[1];
		const float Y = Body.Motion.Position[1];
		Body.Motion.Position[1] = Y + ((Floor - HoverHeight) - Y) * Drift;
		const std::array<float, 2> Point = GivingPoint();
		if (Sequence.Steps()[1] == 1)
		{
			// Flying off, from where it gave its last (its point as it last stood), until its flight has played.
			if (Sequence.OnEntry(1, true))
			{
				const std::array<float, 2> From = GivingPoint();
				ChangeAnimation(FlyingOff);
				Body.Motion.Position = From;
			}
			constexpr uint32 Eleven = 1u << 11;
			ObjectFlags[2] |= Eleven;
			if (AnimationEnded())
			{
				bTaskEnded = true;
			}
			return;
		}
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(Hovering);
		}
		FRefinedPlayer* Player = Objects != nullptr && Objects->Player() != nullptr ? Objects->Player()->AsPlayer()
			: nullptr;
		if (Player != nullptr && Player->DrawsPhozonsIn())
		{
			// While she draws phozons in it gives them more often, the first at once.
			const int32 Drawn = static_cast<int32>(Parameters.Float(DrawnWait));
			if (Drawn < Wait)
			{
				Wait = LastWait = Drawn;
			}
			bool bGives = true;
			if (0 < Wait)
			{
				--Wait;
				bGives = Wait < 1;
			}
			if (bGives)
			{
				const std::array<float, 2> Centre = Player->AbsorbCentre();
				const std::array<float, 2> Near{StagePlaces::NearerX(StageLayout(), Body.Motion.Position[0], Centre[0]),
					Centre[1]};
				if (StagePlaces::Distance(Body.Motion.Position, Near, StagePlaces::EMeasure::Straight)
					<= Parameters.Float(GiveReach))
				{
					if (Arrangement != nullptr)
					{
						Arrangement->MarkTreasure();
					}
					ReleasePhozons(1.0f, 1, 1, &Point, true);
					if (--PhozonsLeft < 1)
					{
						Sequence.SetStep(1, 1);
						return;
					}
					Wait = LastWait = static_cast<int32>(Parameters.Float(GiveWait));
				}
			}
		}
		// It sparkles every 64 frames.
		if ((Sequence.Ages()[1] & 0x3Fu) == 0)
		{
			if (FStageEffect* Glint = RaiseCommonEffect(Sparkle))
			{
				Glint->Place = Point;
			}
		}
	}
}
