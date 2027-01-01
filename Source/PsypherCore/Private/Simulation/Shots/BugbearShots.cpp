#include "Simulation/Shots/BugbearShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/StrikeBoxes.h"
#include "Simulation/Enemies/Bugbear.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			/** BUGBEAR.DRAIN_BULLET_HOMINGWAITTIME, _HOMINGLIMITANGLE. */
			constexpr std::size_t DropWait = 0xFFA, DropTurn = 0xFFB;
		}
	}

	FDrainCircle::FDrainCircle(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 Delay)
		: FRefinedShot(Kind, Owner, Look, Place, Direction, Delay)
	{
		SetSpriteCount(3);
	}

	void FDrainCircle::AnimationSet()
	{
		constexpr int32 Flying = 0xE7, Glowing = 0xE6;
		Simulation::FSprite& Glow = *SpriteAt(2);
		if (BodySprite.Animation == Flying && Glow.Animation != Glowing)
		{
			SetRefinedSpritePose(Glow, Glowing, 0.0f, &ExtraEvents[1]);
		}
		Glow.Priority = 2;
	}

	void FDrainCircle::SyncSprites()
	{
		CopySpriteState(*SpriteAt(1), BodySprite, SpritePart::All);
		Simulation::FSprite& Glow = *SpriteAt(2);
		Glow.Flags |= Simulation::SpriteFlags::OffsetPriority;
		CopySpriteState(Glow, BodySprite, SpritePart::All & ~SpritePart::Layer);
	}

	bool FDrainCircle::FlightEnds(uint32)
	{
		if ((Body.Motion.ContactFlags & Contact::Struck) == 0)
		{
			return false;
		}
		if (StruckTarget != nullptr)
		{
			// From a point within the body struck, up and turned away from its middle by a draw of 5 to 60 degrees, at a
			// speed drawn between its kind's own and its top.
			const FStrikeBox Box = StruckTarget->Boxes().Kinds[StrikeKind::Body].At(
				StruckTarget->Body.Motion.Position[0], StruckTarget->Body.Motion.Position[1]);
			const std::array<float, 2> From = PointIn(Box);
			std::array<float, 2> Way{0.0f, -1.0f};
			const float Degrees = Combat::RandomBetween(Random, 5.0f, 60.0f);
			Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Way[0], Way[1]);
			if (From[0] < (Box.X0 + Box.X1) * 0.5f)
			{
				Way[0] = -Way[0];
			}
			if (FRefinedShot* Drop = LaunchShot(BugbearShot::DrainBullet, From, Way))
			{
				const float Speed = Combat::RandomBetween(Random, Drop->Speeds()[0], Drop->Speeds()[1]);
				Drop->SetTopSpeed(Speed);
				Drop->SetStartSpeed(Speed);
			}
		}
		Body.Motion.ContactFlags &= ~Contact::Struck;
		return false;
	}

	void FDrainCircle::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != BugbearShot::DrainBullet)
		{
			return;
		}
		// The common effects' drop (each of its poses one of two, by a draw), homing on the circle's owner after a wait.
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) | 0xE8;
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0xEA;
		Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0xEC;
		Look.Homing.Target = Owner();
		Look.Homing.Wait = static_cast<int32>(Parameters.Float(Parameter::DropWait));
		Look.Homing.Turn = Parameters.Float(Parameter::DropTurn);
	}
}
