#include "Simulation/Enemies/SixEyedBeast.h"

#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Text/GameTables.h"

namespace Psypher
{
	using namespace ObjectFlags;

	// A pillar's pieces.

	FBeastIcePillar::FBeastIcePillar(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FBeastPart(BodyAnimations, InParameters, InRandom, InVariant)
	{
		bScoresNothing = true;
	}

	void FBeastIcePillar::Forget(const FRefinedObject& Gone)
	{
		FBeastPart::Forget(Gone);
		if (static_cast<const FRefinedObject*>(Under) == &Gone)
		{
			Under = nullptr;
		}
	}

	int32 FBeastIcePillar::MapAnimation(int32 Request)
	{
		constexpr int32 FootPose = 0x75, ShatterPose = 0x74;
		return Request == 10000 ? FootPose + Variant - PillarFootVariant : Request == 10030 ? ShatterPose : -1;
	}

	void FBeastIcePillar::StandOn(FBeastPart* On)
	{
		Under = On;
		Maker = On;
	}

	void FBeastIcePillar::ClassFrameFlags()
	{
		ObjectFlags[0] |= Object::NearFallStart | Object::NoPush | Object::OwnMotion;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown | Object1::Unshaken | Object1::Anchored;
		if (Variant == PillarFootVariant)
		{
			ObjectFlags[0] |= Object::KeepsToFloor;
		}
		Gravity = 0.0f;
	}

	float FBeastIcePillar::LeanFrom(std::array<float, 2> Place) const
	{
		constexpr float AboveIt = 100.0f, PerRadian = 57.295776f, PerDegree = 0.017453292f;
		constexpr float Up = 90.0f, LeansLeft = 240.0f, LeansRight = 280.0f, Pi = 3.1415927f, WholeTurn = 6.2831855f;
		const std::array<float, 2>& At = Engaged != nullptr && Engaged->CanBeTargeted() ? Engaged->Body.Motion.Position
			: Body.Motion.Position;
		const float Degrees = static_cast<float>(Simulation::TableArctangent(-(At[1] - AboveIt - Place[1]), At[0] - Place[0]))
			* -9.58738e-05f * PerRadian;
		if (Degrees == Up)
		{
			return 0.0f;
		}
		float Leans = ((Up < Degrees ? LeansLeft : LeansRight) + Up) * PerDegree;
		while (Pi < Leans)
		{
			Leans -= WholeTurn;
		}
		return Leans;
	}

	void FBeastIcePillar::TurnBy(float Angle)
	{
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Angle);
		FacingX = 0.0f <= Way[0] ? 1.0f : -1.0f;
		DrawTurn = Simulation::VectorAngle(Way, FacingX, 0.0f);
	}

	bool FBeastIcePillar::IdleStep(uint32 Level)
	{
		constexpr int32 PillarAttack = 0x18E;
		constexpr uint32 TopBox = 0x10;
		if (Variant != PillarFootVariant && (Under == nullptr || Under->Action() == ObjectAction::Death))
		{
			TakeFinalBlow();
			return false;
		}
		AttackId = PillarAttack;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		// A foot stays where its head looked; the first on it leans toward its target, and each after that further by as
		// much.
		if (Under != nullptr && Under->Variant != IceHeadVariant)
		{
			const std::optional<std::array<float, 2>> Top = Under->BoxCorner(TopBox, 0);
			if (!Top)
			{
				return false;
			}
			if (Under->Variant == PillarFootVariant)
			{
				Lean = Turn = LeanFrom(*Top);
			}
			else if (PillarFootVariant < Under->Variant && Under->Variant <= PillarTopVariant)
			{
				const auto* Piece = static_cast<const FBeastIcePillar*>(Under);
				Lean = Piece->Lean;
				Turn = Piece->Lean + Piece->Turn;
			}
			Body.Motion.Position = *Top;
			TurnBy(Turn);
		}
		Sequence.SetStep(Level, 1);
		return false;
	}

	bool FBeastIcePillar::DeathSequence(uint32 Level)
	{
		TurnBy(Turn);
		return FBeastPart::DeathSequence(Level);
	}

	void FBeastIcePillar::AfterStrike(FHitRecord& /*Hit*/)
	{
		TakeFinalBlow();
	}

	// A spike.

	FBeastSpike::FBeastSpike(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FBeastPart(BodyAnimations, InParameters, InRandom, InVariant)
	{
		bSuppliesStageCollision = true;
		bScoresNothing = true;
	}

	int32 FBeastSpike::MapAnimation(int32 Request)
	{
		// A size's pose, then the one it shatters in.
		constexpr int32 SmallestPose = 0x87;
		return Request == 10000 ? SmallestPose + 2 * Grown : Request == 10030 ? SmallestPose + 2 * Grown + 1 : -1;
	}

	void FBeastSpike::ClassFrameFlags()
	{
		ObjectFlags[0] |= Object::NearFallStart | Object::KeepsToFloor | Object::OwnMotion;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown | Object1::Unshaken | Object1::Anchored;
		Gravity = 0.0f;
	}

	void FBeastSpike::Grow()
	{
		if (Grown < Sizes - 1)
		{
			++Grown;
		}
		else
		{
			bSpent = true;
		}
	}

	bool FBeastSpike::IdleStep(uint32 Level)
	{
		constexpr int32 SpikeAttack = 0x197;
		if (Sequence.Steps()[Level] == 0)
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10000);
			}
			AttackId = SpikeAttack;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
		}
		else if (bSpent)
		{
			TakeFinalBlow();
		}
		else if (BodySprite.Animation != MapAnimation(10000))
		{
			Sequence.SetStep(Level, 0);
		}
		return false;
	}
}
