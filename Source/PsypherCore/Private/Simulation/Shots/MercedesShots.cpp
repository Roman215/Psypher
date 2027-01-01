#include "Simulation/Shots/MercedesShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/Mercedes.h"
#include "Simulation/Player/MercedesParameters.h"
#include "Text/GameTables.h"

#include <cmath>
#include <cstdlib>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = MercedesParameter;

	namespace
	{
		/** The glow her spirits and pods raise: the first of the common effects' four looks. */
		constexpr int32 FirstGlow = 0x294;
		/** The box whose first corner is a spirit's or a pod's point. */
		constexpr uint32 PointBox = 3;

		/** The tint of a helper's glow by its kind: each spirit's and pod's colour, white for others. */
		uint32 GlowColour(int32 Kind)
		{
			switch (Kind)
			{
			case MercedesShot::Spirit:
			case 0x141:
				return 0xFF0079FFu;
			case 0x13D:
				return 0xFF4AD500u;
			case MercedesShot::BansheePod:
				return 0xFF6266FFu;
			case MercedesShot::PixiePod:
				return 0xFF009F88u;
			default:
				return 0xFFFFFFFFu;
			}
		}

		/** A way along (1, 0) turned by an angle in degrees, as the game's vectors turn. */
		std::array<float, 2> TurnedWay(std::array<float, 2> Way, float Degrees)
		{
			Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Way[0], Way[1]);
			return Way;
		}
	}

	bool FMercedesPowerBolt::FlightEnds(uint32 /*Level*/)
	{
		// Through all but one of its bodies, its last strike is the heavier one.
		if (Strikes == MostStrikes - 1)
		{
			StrikeWith(LastAttack);
		}
		return false;
	}

	bool FMercedesPowerBolt::PassesThrough(const FHitRecord& Hit)
	{
		if (FRefinedShot::PassesThrough(Hit))
		{
			return true;
		}
		++Strikes;
		if (Strikes == MostStrikes - 1)
		{
			StrikeWith(LastAttack);
		}
		return Strikes < MostStrikes;
	}

	bool FMercedesChargedBolt::FlightEnds(uint32 Level)
	{
		const bool bEnds = FHomingShot::FlightEnds(Level);
		const float Across = VelocityX;
		const float Down = Body.Ground.VerticalVelocity;
		// Its quarry gone, it falls.
		if (Homing.Target == nullptr)
		{
			SetLookGravity(0.7f);
		}
		if (Objects != nullptr)
		{
			const bool bLit = Wake.Lit();
			FLightTrail& Trail = Wake.In(Objects->Trails());
			if (!bLit)
			{
				Trail.Width = DrawScale[0];
			}
			// Where this frame takes it.
			Objects->LeadTrail(Trail, {Across + Body.Motion.Position[0], Down + Body.Motion.Position[1]},
				(Sequence.Ages()[0] & 4u) == 0);
		}
		return bEnds || std::sqrt(Across * Across + Down * Down) < 1.0f;
	}

	bool FFlashShot::FlightEnds(uint32 /*Level*/)
	{
		// In flight it strikes nothing.
		AttackId = -1;
		return false;
	}

	void FFlashShot::StruckStep()
	{
		StrikeWith(Record().Attack());
		if (Sequence.OnEntry(0, true))
		{
			// It bursts larger, jolting the view across.
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
			}
			const float Scale = Parameters.Float(Parameter::FlashShotScale);
			DrawScale = {Scale * DrawScale[0], Scale * DrawScale[1]};
			OnStruck();
		}
		if (PlayOut(1, Pose(10004), false))
		{
			bTaskEnded = true;
		}
	}

	bool FSprinkler::FlightEnds(uint32 Level)
	{
		// It slows by its share a frame, and stops once slower than a step a frame.
		float& Across = VelocityX;
		float& Down = Body.Ground.VerticalVelocity;
		const float Keep = Parameters.Float(Parameter::SprinklerKeep);
		if (0.0f < std::sqrt(Across * Across + Down * Down))
		{
			Across *= Keep;
			Down *= Keep;
		}
		else
		{
			Across = 0.0f;
			Down = 0.0f;
		}
		const float Length = std::sqrt(Across * Across + Down * Down);
		if (Length < 1.0f)
		{
			std::array<float, 2> Unit{};
			if (1.1920929e-07f <= Length)
			{
				const float Inverse = 1.0f / Length;
				Unit = {Inverse * Across, Inverse * Down};
			}
			Across = Unit[0] * 0.0f;
			Down = Unit[1] * 0.0f;
		}
		if (Owner() == nullptr)
		{
			return true;
		}
		// Stopped, it rains its owner's bolts down about it.
		if (std::sqrt(Across * Across + Down * Down) != 0.0f)
		{
			return false;
		}
		const int32 Interval = static_cast<int32>(Parameters.Float(Parameter::SprinklerInterval));
		if (static_cast<int32>(Sequence.Ages()[Level]) % Interval != 0)
		{
			return false;
		}
		const float Spread = Parameters.Float(Parameter::SprinklerSpread);
		const float Degrees = Combat::RandomBetween(Random, 90.0f - Spread, Spread + 90.0f);
		LaunchAsOwner(MercedesShot::SprinklerBolt, Body.Motion.Position, TurnedWay({1.0f, 0.0f}, Degrees));
		return false;
	}

	void FSpirit::LooseBolt(std::array<float, 2> Way)
	{
		if (Owner() == nullptr)
		{
			return;
		}
		const std::array<float, 2> From = BoxCorner(PointBox, 0).value_or(Body.Motion.Position);
		LaunchAsOwner(MercedesShot::SpiritBolt, From, Way);
	}

	void FSpirit::Forget(const FRefinedObject& Gone)
	{
		FRefinedShot::Forget(Gone);
		if (Leader == &Gone)
		{
			Leader = nullptr;
		}
	}

	bool FSpirit::FlightEnds(uint32 Level)
	{
		const int32 Lag = static_cast<int32>(Parameters.Float(Parameter::SpiritLag));
		const std::optional<std::array<float, 2>> Posed = BoxCorner(PointBox, 0);
		const std::array<float, 2> Point = Posed.value_or(DamageCentre());
		if (Leader == nullptr)
		{
			return true;
		}
		DrawScale = Leader->BodyScale();
		// Once she has come onto a stage, her flight's flag that says so has the trail filled anew every frame: each
		// spirit closes half the way to its leader.
		const FRefinedObject* Caller = Owner();
		if (Caller != nullptr && Caller->IsPlayer() && Caller->Variant == PlayerCharacter::Mercedes
			&& static_cast<const FMercedes*>(Caller)->EnteredAStage())
		{
			bTrailFilled = false;
		}
		if (!bTrailFilled)
		{
			Trail.fill(Leader->DamageCentre());
			bTrailFilled = true;
		}
		std::array<float, 2> Lead = Leader->DamageCentre();
		const float X = Body.Motion.Position[0];
		Lead[0] = NearerX(X, Lead[0]);
		for (std::array<float, 2>& Place : Trail)
		{
			Place[0] = NearerX(X, Place[0]);
		}
		// Its leader's place kept once it has moved far enough from the last kept.
		const std::array<float, 2>& Last = Trail[Newest];
		if (20 < std::abs(static_cast<int32>(Lead[0]) - static_cast<int32>(Last[0]))
			|| 20 < std::abs(static_cast<int32>(Lead[1]) - static_cast<int32>(Last[1])))
		{
			Newest = (Newest + 1) & 0x7F;
			Trail[Newest] = Lead;
		}
		// It moves halfway to the place kept a few places back.
		const std::array<float, 2> Behind = Trail[(Newest - static_cast<uint32>(Lag)) & 0x7F];
		Body.Motion.Position = {Behind[0] * 0.5f + Body.Motion.Position[0] * 0.5f,
			Behind[1] * 0.5f + Body.Motion.Position[1] * 0.5f};
		Heading = {Leader->Facing(), 0.0f};
		const uint32 Age = Sequence.Ages()[Level];
		if (Age < 30 || (Age & 0xF) != 0)
		{
			return false;
		}
		if (FStageEffect* Glow = RaiseCommonEffect(FirstGlow))
		{
			Glow->Place = Point;
			Glow->Colour = GlowColour(Kind());
			Glow->Scale = DrawScale;
		}
		return false;
	}

	void FPod::Loose()
	{
		if (0 < WaitLeft || Owner() == nullptr)
		{
			return;
		}
		const std::array<float, 2> Way{FacingX, 0.0f};
		FRefinedShot* Shot = nullptr;
		if (Kind() == MercedesShot::BansheePod)
		{
			Shot = LaunchAsOwner(MercedesShot::BounceShot, Body.Motion.Position, Way);
		}
		else
		{
			const float Degrees = FacingX * (Parameters.Float(Parameter::PixieStep) * static_cast<float>(PodSlot)
				+ Parameters.Float(Parameter::PixieDegrees));
			Shot = LaunchAsOwner(MercedesShot::Mortar, Body.Motion.Position, TurnedWay(Way, Degrees));
		}
		if (Shot != nullptr)
		{
			WaitLeft = Wait;
		}
	}

	bool FPod::FlightEnds(uint32 Level)
	{
		const std::optional<std::array<float, 2>> Posed = BoxCorner(PointBox, 0);
		const std::array<float, 2> Point = Posed.value_or(DamageCentre());
		if (const FRefinedObject* Holder = Owner())
		{
			// Above and behind her, the second pod further, eased halfway there each frame after its first.
			DrawScale = Holder->BodyScale();
			const float ScaleX = DrawScale[0], ScaleY = DrawScale[1];
			const float Facing = Holder->Facing();
			const float Slot = static_cast<float>(PodSlot);
			const float Y = Parameters.Float(Parameter::PodStepDown) * Slot * ScaleY
				+ Parameters.Float(Parameter::PodDown) * ScaleY + Holder->Body.Motion.Position[1];
			const float X = NearerX(Body.Motion.Position[0],
				Parameters.Float(Parameter::PodStepAcross) * Facing * Slot * ScaleX
					+ Parameters.Float(Parameter::PodAcross) * Facing * ScaleX + Holder->Body.Motion.Position[0]);
			if (!bPlaced)
			{
				Body.Motion.Position = {X, Y};
				bPlaced = true;
			}
			else
			{
				Body.Motion.Position = {X * 0.5f + Body.Motion.Position[0] * 0.5f,
					Y * 0.5f + Body.Motion.Position[1] * 0.5f};
			}
			Heading = {Facing, 0.0f};
		}
		if (0 < WaitLeft)
		{
			--WaitLeft;
		}
		const uint32 Age = Sequence.Ages()[Level];
		if (Age < 30 || !Posed)
		{
			return false;
		}
		// It glows as it goes: every sixteenth frame standing still, more often the faster it moves.
		uint8 Mask = 0xF;
		const int32 Moved = static_cast<int32>(Body.Motion.Position[0]) - static_cast<int32>(RegisteredPlace[0]);
		if (Moved != 0)
		{
			Mask = std::abs(Moved) < 10 ? 7 : 3;
		}
		if ((Mask & static_cast<uint8>(Age)) != 0)
		{
			return false;
		}
		const int32 Look = FirstGlow + static_cast<int32>(Random.Next() & 3u);
		if (FStageEffect* Glow = RaiseCommonEffect(Look))
		{
			Glow->Place = Point;
			Glow->Colour = GlowColour(Kind());
			Glow->Rise = 0.1f;
			Glow->Scale = DrawScale;
		}
		return false;
	}

	bool FMarchShot::FlightEnds(uint32 Level)
	{
		ObjectFlags[0] &= ~Object::Rising;
		const bool bEnds = FHomingShot::FlightEnds(Level);
		// Without its mandragora it falls, and may land.
		if (Homing.Target == nullptr)
		{
			SetLookGravity(0.7f);
			Body.Ground.VerticalVelocity += 0.7f;
			ObjectFlags[0] &= ~Object::PassesFloors;
			ShotFlags() &= ~0x8u;
		}
		return bEnds;
	}

	bool FMarchShot::StrikesTarget(const FRefinedObject& Target) const
	{
		return Target.IsMandragora() && !Target.HasEffect(EffectKind::March);
	}

	void FMarchShot::AfterStrike(FHitRecord& Hit)
	{
		FRefinedShot::AfterStrike(Hit);
		Request(ShotAction::Struck);
	}
}
