#include "Simulation/Shots/VelvetShots.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/VelvetParameters.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The kind of a link. */
		constexpr int32 LinkKind = 0x1EE;
		/** The keyframe event a link's pose marks its moment with (its going takes the next link with it). */
		constexpr uint32 MarkEvent = 1u << 5;
		/** A link's step on from the one before it, across (by its facing) and down, at its scale. */
		constexpr float StepAcross = 40.0f, StepDown = 112.0f;
		/** How near the floor (at its scale) a link lands the chain. */
		constexpr float NearFloor = 56.0f;
		constexpr float Epsilon = 1.1920929e-07f;
	}

	void FVelvetChain::Forget(const FRefinedObject& Gone)
	{
		FRefinedShot::Forget(Gone);
		if (PreviousLink == &Gone)
		{
			PreviousLink = nullptr;
		}
		if (NextLink == &Gone)
		{
			NextLink = nullptr;
		}
	}

	void FVelvetChain::ClassStep()
	{
		if (Action() == ShotAction::Vanish && NextLink != nullptr && (BodyEvents.Flags & MarkEvent) != 0)
		{
			NextLink->Request(ShotAction::Vanish);
			NextLink = nullptr;
		}
		if (PreviousLink != nullptr)
		{
			const std::array<float, 2> Scale = PreviousLink->DrawScale;
			const std::array<float, 2>& From = PreviousLink->Body.Motion.Position;
			Body.Motion.Position = {Scale[0] * PreviousLink->FacingX * StepAcross + From[0],
				Scale[1] * StepDown + From[1]};
			DrawScale = Scale;
		}
	}

	bool FVelvetChain::FlightEnds(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.Ages()[1] != 0 || (BodyEvents.Flags & MarkEvent) != 0)
			{
				LooseNext();
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (static_cast<uint32>(Parameters.Int(VelvetParameter::DiveLinkFrames)) < Sequence.Ages()[Level])
			{
				return true;
			}
			// The first link, once the chain has landed, goes after its own wait.
			return PreviousLink == nullptr && bLanded
				&& static_cast<uint32>(Parameters.Int(VelvetParameter::DiveLandedFrames)) < Sequence.Ages()[1];
		default:
			return false;
		}
	}

	void FVelvetChain::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != LinkKind || Owner() == nullptr)
		{
			return;
		}
		Look.Animations = &OwnerAnimations();
		Look.Poses[3] = 0x95;
		Look.Poses[8] = 0x96;
		Look.DrawRank = 3;
	}

	void FVelvetChain::LooseNext()
	{
		if (LinksToGo < 1)
		{
			return;
		}
		const std::array<float, 2> Scale = DrawScale;
		const std::array<float, 2> Place = {FacingX * StepAcross * Scale[0] + Body.Motion.Position[0],
			Scale[1] * StepDown + Body.Motion.Position[1]};
		// Near the floor below it, or where it has none, the chain lands.
		const float Gap = FloorHeightAt(Place) - Place[1];
		bool bReached = std::fabs(Gap) < Scale[1] * NearFloor;
		if (!bReached)
		{
			bReached = std::fabs(Gap + -100000.0f) < Epsilon;
		}
		FRefinedShot* Made = LaunchShot(LinkKind, Place, {FacingX, 0.0f});
		if (Made == nullptr)
		{
			return;
		}
		auto& Link = static_cast<FVelvetChain&>(*Made);
		Link.PreviousLink = this;
		NextLink = &Link;
		if (bReached)
		{
			for (FVelvetChain* Landing = &Link; Landing != nullptr; Landing = Landing->PreviousLink)
			{
				Landing->bLanded = true;
			}
			Link.LinksToGo = 0;
			Link.DrawScale = Scale;
		}
		else
		{
			Link.LinksToGo = LinksToGo - 1;
		}
	}

	void FDecoyTrap::StruckStep()
	{
		// Its burst takes its own scale as it begins, and its own attack; its strike's own beginning is passed over.
		if (Sequence.OnEntry(0, true))
		{
			DrawScale = {BurstScale, BurstScale};
		}
		StrikeWith(BurstAttack);
		ObjectFlags[2] |= 1u << 11;
		if (PlayOut(1, Pose(10004), false))
		{
			bTaskEnded = true;
		}
	}

	void FTornado::Accelerate()
	{
		float X = VelocityX, Y = Body.Ground.VerticalVelocity;
		const float Gained = Acceleration + std::sqrt(X * X + Y * Y);
		float Next = -TopSpeed;
		if (Next <= Gained)
		{
			Next = std::min(TopSpeed, Gained);
		}
		if (Next < 0.0f)
		{
			// Through none it turns about, now gathering speed.
			Next = -Next;
			Acceleration = -Acceleration;
			X = -X;
			Y = -Y;
			Heading[0] = -Heading[0];
		}
		const float Length = std::sqrt(X * X + Y * Y);
		float UnitX = 0.0f, UnitY = 0.0f;
		if (1.1920929e-07f <= Length)
		{
			const float Inverse = 1.0f / Length;
			UnitX = X * Inverse;
			UnitY = Y * Inverse;
		}
		VelocityX = Next * UnitX;
		Body.Ground.VerticalVelocity = Next * UnitY;
	}

	void FVelvetFire::AfterStrike(FHitRecord& Hit)
	{
		FRefinedShot::AfterStrike(Hit);
		float& Y = Body.Ground.VerticalVelocity;
		VelocityX *= 0.3f;
		Y *= 0.3f;
		const float Length = std::sqrt(VelocityX * VelocityX + Y * Y);
		if (1.0f <= Length)
		{
			return;
		}
		if (1.1920929e-07f <= Length)
		{
			const float Inverse = 1.0f / Length;
			VelocityX *= Inverse;
			Y *= Inverse;
			return;
		}
		VelocityX = 0.0f;
		Y = 0.0f;
	}

	bool FChainShot::FlightEnds(uint32 /*Level*/)
	{
		if (!bStruck && BoxCorner(1, 0))
		{
			bStruck = true;
			if (Objects != nullptr)
			{
				Objects->RequestHitStop(30);
				FStageCameraShake& Shake = Objects->Camera().Sequence.Shake;
				Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
				Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
			}
		}
		return false;
	}

	bool FWhipSlam::FlightEnds(uint32 Level)
	{
		if (!bJolted && 0 < Sequence.Ages()[Level])
		{
			bJolted = true;
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
			}
		}
		return false;
	}
}
