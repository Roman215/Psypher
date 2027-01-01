#include "Simulation/Shots/OdinShots.h"

#include "Simulation/Enemies/Odin.h"
#include "Simulation/Enemies/OdinParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCamera.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The bolt's poses (flying, and as it lands or is struck) and its attack. */
		constexpr int32 BoltFlying = 0x57, BoltEnding = 0x58, BoltAttack = 0x444;
		/** The ball's three sprites beyond its body, by their place. */
		constexpr int32 BallSprites[] = {0x9F, 0xA3, 0xA2};
	}

	bool FOdinBeam::SteeringEnds(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(BoltFlying);
			SetLookPose(10004, BoltEnding);
			SetLookPose(10007, BoltEnding);
			SetReflectKind(OdinShot::BeamBolt);
			// Straight on along its heading at the bolt's speed, gaining none.
			const float Speed = Parameters.Float(OdinParameter::BeamBoltSpeed);
			TopSpeed = Speed;
			Acceleration = 0.0f;
			VelocityX = Speed * Heading[0];
			Body.Ground.VerticalVelocity = Speed * Heading[1];
		}
		StrikeWith(BoltAttack);
		return false;
	}

	FOdinBall::FOdinBall(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FBouncingShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		SetSpriteCount(4);
	}

	void FOdinBall::AnimationSet()
	{
		// Its other sprites keep their own poses, whatever its body's.
		for (std::size_t Index = 0; Index < std::size(BallSprites); ++Index)
		{
			Simulation::FSprite& Sprite = *SpriteAt(static_cast<int32>(Index + 1));
			if (Sprite.Animation != BallSprites[Index])
			{
				SetRefinedSpritePose(Sprite, BallSprites[Index], 0.0f, &ExtraEvents[Index]);
			}
		}
	}

	void FOdinBall::BeforeSteps()
	{
		const FRefinedObject* const Thrower = Owner();
		if (Thrower == nullptr || Thrower->HitPoints == 0)
		{
			ObjectFlags[0] |= Object::Seventeen;
		}
	}

	void FOdinBall::LandedStep()
	{
		// Up and away at twice its bounce's speed, gone once above the view or against a ceiling.
		constexpr uint32 Ceiling = 1u << 3;
		if (Sequence.OnEntry(0, true))
		{
			Body.Ground.VerticalVelocity = Bounces.Up * -2.0f;
		}
		if ((Body.Motion.ContactFlags & (Contact::AboveView | Ceiling)) != 0)
		{
			EndTask();
		}
	}

	void FOdinBall::Bounce()
	{
		FBouncingShot::Bounce();
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Vertical, {0.0f, 6.0f, 6.0f, 0.9f, 60});
		}
		if ((Body.Motion.ContactFlags & (Contact::LeftOfView | Contact::RightOfView)) == 0 || Owner() == nullptr)
		{
			return;
		}
		const FRefinedEnemy* const Thrower = Owner()->AsEnemy();
		if (Thrower == nullptr || Thrower->Target == nullptr)
		{
			return;
		}
		const float Side = SideOf(Body.Motion.Position[0], Thrower->Target->Body.Motion.Position[0]);
		Heading[0] = Side;
		VelocityX = Side * Bounces.Across;
		Body.Ground.VerticalVelocity = -Bounces.Up;
	}

	void FOdinBall::SyncSprites()
	{
		FBouncingShot::SyncSprites();
		// Its last sprite is meant half clear, but the sync has just given it the body's colours.
		Simulation::FSprite* const Layer = SpriteAt(3);
		if (Layer == nullptr || Settings().BalorBallLayer != EBalorBallLayer::SeeThrough)
		{
			return;
		}
		const uint8 Alpha = static_cast<uint8>(BodySprite.Colours[0].A * 0x80u / 0xFFu);
		Layer->Colours[0].A = Alpha;
		Layer->ColourTargets[0].A = Alpha;
	}
}
